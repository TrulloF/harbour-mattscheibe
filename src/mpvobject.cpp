#include "mpvobject.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QtDebug>
#include <QtMath>

#include <mpv/render_gl.h>

#include <dlfcn.h>
#include <vector>

namespace {

enum Prop {
    P_MediaTitle = 1,
    P_Filename,
    P_IdleActive,
    P_Pause,
    P_PausedForCache,
    P_CacheBuffering,
    P_Seeking,
    P_Eof,
    P_Seekable,
    P_TimePos,
    P_Duration,
    P_CacheTime,
    P_TrackList,
    P_ChapterList,
    P_Dwidth,
    P_Dheight,
    P_Hwdec,
    P_Speed,
    P_SubDelay,
    P_SubScale,
    P_SubPos,
    P_AudioDelay,
};

QVariant nodeToVariant(const mpv_node *node)
{
    switch (node->format) {
    case MPV_FORMAT_STRING:
    case MPV_FORMAT_OSD_STRING:
        return QString::fromUtf8(node->u.string);
    case MPV_FORMAT_FLAG:
        return bool(node->u.flag);
    case MPV_FORMAT_INT64:
        return qlonglong(node->u.int64);
    case MPV_FORMAT_DOUBLE:
        return node->u.double_;
    case MPV_FORMAT_NODE_ARRAY: {
        QVariantList list;
        const mpv_node_list *l = node->u.list;
        for (int i = 0; i < l->num; ++i)
            list.append(nodeToVariant(&l->values[i]));
        return list;
    }
    case MPV_FORMAT_NODE_MAP: {
        QVariantMap map;
        const mpv_node_list *l = node->u.list;
        for (int i = 0; i < l->num; ++i)
            map.insert(QString::fromUtf8(l->keys[i]), nodeToVariant(&l->values[i]));
        return map;
    }
    default:
        return QVariant();
    }
}

// mpv's alang/slang take a list of language codes; files use ISO 639-1 and
// both ISO 639-2 variants, so list all of them for the common languages.
QString languageCodes(const QString &lang)
{
    static const QHash<QString, QString> codes = {
        { "de", "de,deu,ger" }, { "en", "en,eng" }, { "fr", "fr,fra,fre" },
        { "es", "es,spa" }, { "it", "it,ita" }, { "nl", "nl,nld,dut" },
        { "pl", "pl,pol" }, { "pt", "pt,por" }, { "ru", "ru,rus" },
        { "fi", "fi,fin" }, { "sv", "sv,swe" }, { "da", "da,dan" },
        { "nb", "nb,no,nor,nob" }, { "cs", "cs,ces,cze" }, { "hu", "hu,hun" },
        { "tr", "tr,tur" }, { "ja", "ja,jpn" }, { "zh", "zh,zho,chi" },
    };
    return codes.value(lang, lang);
}

void *getProcAddress(void *, const char *name)
{
    void *p = nullptr;
    if (QOpenGLContext *ctx = QOpenGLContext::currentContext())
        p = reinterpret_cast<void *>(ctx->getProcAddress(QByteArray(name)));
    // eglGetProcAddress (EGL 1.4, libhybris) need not return core GLES
    // functions; they are exported by the already loaded libGLESv2.
    if (!p)
        p = dlsym(RTLD_DEFAULT, name);
    return p;
}

void onMpvWakeup(void *ctx)
{
    QMetaObject::invokeMethod(static_cast<MpvObject *>(ctx), "processEvents",
                              Qt::QueuedConnection);
}

} // namespace

// ---------------------------------------------------------------- renderer

class MpvRenderer : public QQuickFramebufferObject::Renderer
{
public:
    MpvRenderer(mpv_handle *core, const QSharedPointer<MpvRenderShared> &shared)
        : m_shared(shared)
    {
        // An own client handle keeps the mpv core alive until the render
        // context is gone, even if the QML item is destroyed first.
        m_mpv = mpv_create_client(core, "qtquick");

        mpv_opengl_init_params glInit{};
        glInit.get_proc_address = getProcAddress;
        mpv_render_param params[] = {
            { MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL) },
            { MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit },
            { MPV_RENDER_PARAM_INVALID, nullptr },
        };
        if (mpv_render_context_create(&m_ctx, m_mpv, params) < 0) {
            qWarning() << "[mattscheibe] could not create the mpv render context";
            m_ctx = nullptr;
            return;
        }
        mpv_render_context_set_update_callback(m_ctx, onUpdate, m_shared.data());

        QMutexLocker locker(&m_shared->lock);
        if (m_shared->item)
            QMetaObject::invokeMethod(m_shared->item, "onRendererReady", Qt::QueuedConnection);
    }

    ~MpvRenderer() override
    {
        // Runs on the render thread with the GL context current.
        if (m_ctx)
            mpv_render_context_free(m_ctx);
        mpv_destroy(m_mpv);
        // The scene graph was released (screen off, app in the background):
        // mpv has lost its video output and switched video off.
        QMutexLocker locker(&m_shared->lock);
        if (m_shared->item)
            QMetaObject::invokeMethod(m_shared->item, "onRendererLost", Qt::QueuedConnection);
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        return new QOpenGLFramebufferObject(size);
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        m_window = item->window();
    }

    void render() override
    {
        if (!m_ctx)
            return;
        QOpenGLFramebufferObject *fbo = framebufferObject();
        mpv_opengl_fbo target{};
        target.fbo = static_cast<int>(fbo->handle());
        target.w = fbo->width();
        target.h = fbo->height();
        // FBO content uses OpenGL orientation (origin bottom left), as Qt expects
        int flipY = 0;
        mpv_render_param params[] = {
            { MPV_RENDER_PARAM_OPENGL_FBO, &target },
            { MPV_RENDER_PARAM_FLIP_Y, &flipY },
            { MPV_RENDER_PARAM_INVALID, nullptr },
        };
        mpv_render_context_render(m_ctx, params);
        if (m_window)
            m_window->resetOpenGLState();
    }

private:
    static void onUpdate(void *ctx)
    {
        auto *shared = static_cast<MpvRenderShared *>(ctx);
        QMutexLocker locker(&shared->lock);
        if (shared->item)
            QMetaObject::invokeMethod(shared->item, "update", Qt::QueuedConnection);
    }

    QSharedPointer<MpvRenderShared> m_shared;
    mpv_handle *m_mpv = nullptr;
    mpv_render_context *m_ctx = nullptr;
    QQuickWindow *m_window = nullptr;
};

// ---------------------------------------------------------------- item

MpvObject::MpvObject(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
    , m_shared(new MpvRenderShared)
{
    m_shared->item = this;

    m_mpv = mpv_create();
    if (!m_mpv)
        qFatal("[mattscheibe] could not create mpv instance");

    auto opt = [this](const char *name, const QString &value) {
        if (mpv_set_option_string(m_mpv, name, value.toUtf8().constData()) < 0)
            qWarning() << "[mattscheibe] mpv rejected option" << name << value;
    };

    opt("vo", "libmpv");
    opt("ao", "pulse");
    opt("audio-client-name", "Mattscheibe");
    opt("hwdec", "droidmedia-copy"); // Flimmer's FFmpeg: H.264/HEVC via Android codecs, software fallback
    opt("idle", "yes");
    opt("keep-open", "yes");
    opt("input-default-bindings", "no");
    opt("input-vo-keyboard", "no");
    opt("ytdl", "no");

    // Rendering tuned for phone GPUs and battery rather than quality.
    opt("scale", "bilinear");
    opt("cscale", "bilinear");
    opt("dscale", "bilinear");
    opt("dither-depth", "no");
    opt("correct-downscaling", "no");
    opt("linear-downscaling", "no");
    opt("sigmoid-upscaling", "no");
    opt("deband", "no");
    opt("hdr-compute-peak", "no");

    // Network streams: a decent cache, but bounded for small devices.
    opt("cache", "yes");
    opt("demuxer-max-bytes", "64MiB");
    opt("demuxer-max-back-bytes", "16MiB");
    opt("network-timeout", "20");

    // Subtitles
    opt("sub-auto", "fuzzy");
    opt("sub-codepage", "auto");
    // Also read the subtitle that is already on at the seek target, for every
    // kind of seek (limited by an mpv patch, see Flimmer's 3rdparty/mpv-patches).
    opt("demuxer-mkv-subtitle-preroll", "yes");
    // Size and place subtitles relative to the video, not the window: in
    // portrait the window is much taller than the picture, which would make
    // the font huge and put the text at the bottom of the screen.
    opt("sub-scale-by-window", "no");
    opt("sub-use-margins", "no");
    opt("sub-ass-force-margins", "no");
    // (setFillMode() turns both on while the picture is cropped.)
    opt("sub-font-size", "52");
    opt("sub-border-size", "3");

    const QString lang = QLocale::system().name().section('_', 0, 0);
    const QString langs = lang == "en" ? languageCodes("en") : languageCodes(lang) + "," + languageCodes("en");
    opt("alang", langs);
    opt("slang", langs);

    // Mattscheibe keeps playback positions in its own library (src/library.*)
    opt("resume-playback", "no");
    opt("save-position-on-quit", "no");

    mpv_request_log_messages(m_mpv, "warn");
    mpv_set_wakeup_callback(m_mpv, onMpvWakeup, this);

    if (mpv_initialize(m_mpv) < 0)
        qFatal("[mattscheibe] could not initialize mpv");

    const struct { Prop id; const char *name; } observed[] = {
        { P_MediaTitle, "media-title" },
        { P_Filename, "filename" },
        { P_IdleActive, "idle-active" },
        { P_Pause, "pause" },
        { P_PausedForCache, "paused-for-cache" },
        { P_CacheBuffering, "cache-buffering-state" },
        { P_Seeking, "seeking" },
        { P_Eof, "eof-reached" },
        { P_Seekable, "seekable" },
        { P_TimePos, "time-pos" },
        { P_Duration, "duration" },
        { P_CacheTime, "demuxer-cache-time" },
        { P_TrackList, "track-list" },
        { P_ChapterList, "chapter-list" },
        { P_Dwidth, "dwidth" },
        { P_Dheight, "dheight" },
        { P_Hwdec, "hwdec-current" },
        { P_Speed, "speed" },
        { P_SubDelay, "sub-delay" },
        { P_SubScale, "sub-scale" },
        { P_SubPos, "sub-pos" },
        { P_AudioDelay, "audio-delay" },
    };
    for (const auto &p : observed)
        mpv_observe_property(m_mpv, p.id, p.name, MPV_FORMAT_NODE);
}

MpvObject::~MpvObject()
{
    {
        QMutexLocker locker(&m_shared->lock);
        m_shared->item = nullptr;
    }
    mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);

    const char *stopCmd[] = { "stop", nullptr };
    mpv_command(m_mpv, stopCmd);
    // The core stays alive until the renderer has freed its render context.
    mpv_destroy(m_mpv);
}

QQuickFramebufferObject::Renderer *MpvObject::createRenderer() const
{
    return new MpvRenderer(m_mpv, m_shared);
}

void MpvObject::restoreVideo(bool force)
{
    if (!m_rendererReady || !m_loaded || m_lastVideoId <= 0)
        return;
    if (!force && getProperty(QStringLiteral("current-tracks/video/id")).isValid())
        return;     // video is still on
    setOption(QStringLiteral("vid"), QStringLiteral("no"));
    setOption(QStringLiteral("vid"), m_lastVideoId);
}

void MpvObject::onRendererLost()
{
    m_rendererReady = false;
    m_rendererLost = true;
}

void MpvObject::onRendererReady()
{
    m_rendererReady = true;
    if (m_rendererLost) {
        m_rendererLost = false;
        // Video was disabled while there was no render context: select it again.
        restoreVideo(true);
    }
    if (!m_pendingUrl.isEmpty()) {
        const QString url = m_pendingUrl;
        m_pendingUrl.clear();
        load(url);
    }
}

QString MpvObject::mediaTitle() const
{
    return m_mediaTitle.isEmpty() ? m_fileName : m_mediaTitle;
}

// ---------------------------------------------------------------- commands

void MpvObject::commandAsync(const QStringList &args)
{
    std::vector<QByteArray> storage;
    storage.reserve(args.size());
    std::vector<const char *> argv;
    for (const QString &a : args) {
        storage.push_back(a.toUtf8());
        argv.push_back(storage.back().constData());
    }
    argv.push_back(nullptr);
    mpv_command_async(m_mpv, 0, argv.data());
}

void MpvObject::load(const QString &url)
{
    QString target = url;
    if (target.startsWith(QLatin1String("file://")))
        target = QUrl(target).toLocalFile();

    // Without a render context vo=libmpv cannot start, and mpv would play
    // the file without video. Wait for the first renderer.
    if (!m_rendererReady) {
        m_pendingUrl = target;
        return;
    }
    saveWatchLater();
    m_eof = false;
    m_lastVideoId = -1;
    m_source = target;
    emit sourceChanged();
    commandAsync({ "loadfile", target, "replace" });
}

void MpvObject::stop()
{
    saveWatchLater();
    commandAsync({ "stop" });
}

void MpvObject::saveWatchLater()
{
    // positions are stored by the app's library, not by mpv
}

void MpvObject::togglePause()
{
    if (m_eof) {
        // Replay from the start after the end was reached.
        seek(0);
        setPaused(false);
        return;
    }
    setPaused(!m_paused);
}

void MpvObject::seek(double seconds, bool fast)
{
    commandAsync({ "seek", QString::number(seconds, 'f', 3),
                   fast ? "absolute+keyframes" : "absolute+exact" });
}

void MpvObject::seekRelative(double seconds)
{
    commandAsync({ "seek", QString::number(seconds, 'f', 3), "relative" });
}

void MpvObject::addSubtitle(const QString &url)
{
    QString target = url;
    if (target.startsWith(QLatin1String("file://")))
        target = QUrl(target).toLocalFile();
    commandAsync({ "sub-add", target, "select" });
}

void MpvObject::cycleSubtitle()
{
    commandAsync({ "cycle", "sub" });
}

void MpvObject::command(const QVariantList &args)
{
    QStringList list;
    for (const QVariant &v : args)
        list << v.toString();
    commandAsync(list);
}

void MpvObject::setOption(const QString &name, const QVariant &value)
{
    const QByteArray n = name.toUtf8();
    switch (value.type()) {
    case QVariant::Bool: {
        int flag = value.toBool() ? 1 : 0;
        mpv_set_property_async(m_mpv, 0, n.constData(), MPV_FORMAT_FLAG, &flag);
        break;
    }
    case QVariant::Int:
    case QVariant::LongLong:
    case QVariant::UInt:
    case QVariant::ULongLong: {
        int64_t i = value.toLongLong();
        mpv_set_property_async(m_mpv, 0, n.constData(), MPV_FORMAT_INT64, &i);
        break;
    }
    case QVariant::Double: {
        double d = value.toDouble();
        mpv_set_property_async(m_mpv, 0, n.constData(), MPV_FORMAT_DOUBLE, &d);
        break;
    }
    default: {
        const QByteArray s = value.toString().toUtf8();
        const char *str = s.constData();
        mpv_set_property_async(m_mpv, 0, n.constData(), MPV_FORMAT_STRING, &str);
        break;
    }
    }
}

QVariant MpvObject::getProperty(const QString &name) const
{
    mpv_node node;
    if (mpv_get_property(m_mpv, name.toUtf8().constData(), MPV_FORMAT_NODE, &node) < 0)
        return QVariant();
    const QVariant v = nodeToVariant(&node);
    mpv_free_node_contents(&node);
    return v;
}

// ---------------------------------------------------------------- setters

void MpvObject::setPaused(bool paused)
{
    setOption(QStringLiteral("pause"), paused);
}

void MpvObject::setAudioId(int id)
{
    if (id < 0)
        setOption(QStringLiteral("aid"), QStringLiteral("no"));
    else
        setOption(QStringLiteral("aid"), id);
}

void MpvObject::setSubtitleId(int id)
{
    if (id < 0)
        setOption(QStringLiteral("sid"), QStringLiteral("no"));
    else
        setOption(QStringLiteral("sid"), id);
}

void MpvObject::setSpeed(double speed) { setOption(QStringLiteral("speed"), speed); }
void MpvObject::setSubDelay(double delay) { setOption(QStringLiteral("sub-delay"), delay); }
void MpvObject::setSubScale(double scale) { setOption(QStringLiteral("sub-scale"), scale); }
void MpvObject::setSubPos(double pos) { setOption(QStringLiteral("sub-pos"), qBound(0, qRound(pos), 150)); } // int option
void MpvObject::setAudioDelay(double delay) { setOption(QStringLiteral("audio-delay"), delay); }

void MpvObject::setFillMode(FillMode mode)
{
    if (mode == m_fillMode)
        return;
    m_fillMode = mode;
    setOption(QStringLiteral("keepaspect"), mode != Stretch);
    setOption(QStringLiteral("panscan"), mode == Crop ? 1.0 : 0.0);
    // A cropped picture ends outside the screen, and subtitles placed relative
    // to it would too: place them relative to the screen then. Flimmer's
    // 3rdparty/mpv-patches keep the text size and image subtitles right.
    setOption(QStringLiteral("sub-use-margins"), mode == Crop);
    setOption(QStringLiteral("sub-ass-force-margins"), mode == Crop);
    emit fillModeChanged();
}

// ---------------------------------------------------------------- events

void MpvObject::processEvents()
{
    while (m_mpv) {
        mpv_event *ev = mpv_wait_event(m_mpv, 0);
        if (ev->event_id == MPV_EVENT_NONE)
            break;

        switch (ev->event_id) {
        case MPV_EVENT_PROPERTY_CHANGE: {
            auto *prop = static_cast<mpv_event_property *>(ev->data);
            if (prop->format == MPV_FORMAT_NODE)
                handlePropertyChange(int(ev->reply_userdata), static_cast<mpv_node *>(prop->data));
            else
                handlePropertyChange(int(ev->reply_userdata), nullptr);
            break;
        }
        case MPV_EVENT_FILE_LOADED:
            emit fileLoaded();
            break;
        case MPV_EVENT_END_FILE: {
            auto *end = static_cast<mpv_event_end_file *>(ev->data);
            if (end->reason == MPV_END_FILE_REASON_ERROR)
                emit errorOccurred(QString::fromUtf8(mpv_error_string(end->error)));
            break;
        }
        case MPV_EVENT_LOG_MESSAGE: {
            auto *msg = static_cast<mpv_event_log_message *>(ev->data);
            // URLs may carry user:password@ - never write passwords to the journal.
            static const QRegularExpression credentials(QStringLiteral("(://[^/@:\\s]+):[^/@\\s]+@"));
            const QString text = QString::fromUtf8(msg->text).trimmed()
                    .replace(credentials, QStringLiteral("\\1:***@"));
            qWarning("[mpv/%s] %s: %s", msg->level, msg->prefix, text.toUtf8().constData());
            break;
        }
        default:
            break;
        }
    }
}

void MpvObject::handlePropertyChange(int id, const mpv_node *node)
{
    const QVariant v = node ? nodeToVariant(node) : QVariant();

    auto setBool = [&v](bool &field, void (MpvObject::*sig)(), MpvObject *self) {
        const bool b = v.toBool();
        if (field != b) { field = b; emit (self->*sig)(); }
    };
    auto setDouble = [&v](double &field, void (MpvObject::*sig)(), MpvObject *self) {
        const double d = v.toDouble();
        if (!qFuzzyCompare(field + 1.0, d + 1.0)) { field = d; emit (self->*sig)(); }
    };

    switch (id) {
    case P_MediaTitle:
        m_mediaTitle = v.toString();
        emit mediaTitleChanged();
        break;
    case P_Filename:
        m_fileName = v.toString();
        emit mediaTitleChanged();
        break;
    case P_IdleActive: {
        const bool loaded = !v.toBool();
        if (loaded != m_loaded) { m_loaded = loaded; emit loadedChanged(); }
        break;
    }
    case P_Pause: setBool(m_paused, &MpvObject::pausedChanged, this); break;
    case P_PausedForCache: setBool(m_buffering, &MpvObject::bufferingChanged, this); break;
    case P_CacheBuffering: {
        const int p = v.toInt();
        if (p != m_bufferingPercent) { m_bufferingPercent = p; emit bufferingPercentChanged(); }
        break;
    }
    case P_Seeking: setBool(m_seeking, &MpvObject::seekingChanged, this); break;
    case P_Eof: {
        const bool eof = v.toBool();
        if (eof != m_eof) {
            m_eof = eof;
            emit eofChanged();
            if (eof) {
                emit endReached();
            }
        }
        break;
    }
    case P_Seekable: setBool(m_seekable, &MpvObject::seekableChanged, this); break;
    case P_TimePos: {
        // time-pos changes every frame; QML only needs a few updates a second.
        const double pos = v.toDouble();
        if (qFloor(pos * 4) != qFloor(m_position * 4) || pos < m_position) {
            m_position = pos;
            emit positionChanged();
        } else {
            m_position = pos;
        }
        break;
    }
    case P_Duration: setDouble(m_duration, &MpvObject::durationChanged, this); break;
    case P_CacheTime: setDouble(m_cachedUntil, &MpvObject::cachedUntilChanged, this); break;
    case P_TrackList: updateTracks(v.toList()); break;
    case P_ChapterList:
        m_chapters = v.toList();
        emit chaptersChanged();
        break;
    case P_Dwidth:
    case P_Dheight: {
        QSize s = m_videoSize;
        if (id == P_Dwidth) s.setWidth(v.toInt()); else s.setHeight(v.toInt());
        if (s != m_videoSize) { m_videoSize = s; emit videoSizeChanged(); }
        break;
    }
    case P_Hwdec:
        m_hwdecCurrent = v.toString();
        emit hwdecCurrentChanged();
        break;
    case P_Speed: setDouble(m_speed, &MpvObject::speedChanged, this); break;
    case P_SubDelay: setDouble(m_subDelay, &MpvObject::subDelayChanged, this); break;
    case P_SubScale: setDouble(m_subScale, &MpvObject::subScaleChanged, this); break;
    case P_SubPos: setDouble(m_subPos, &MpvObject::subPosChanged, this); break;
    case P_AudioDelay: setDouble(m_audioDelay, &MpvObject::audioDelayChanged, this); break;
    default:
        break;
    }
}

void MpvObject::updateTracks(const QVariantList &list)
{
    m_audioTracks.clear();
    m_subtitleTracks.clear();
    m_audioId = -1;
    m_subtitleId = -1;
    m_videoCodec.clear();
    m_audioCodec.clear();

    for (const QVariant &entry : list) {
        const QVariantMap t = entry.toMap();
        const QString type = t.value("type").toString();
        const bool selected = t.value("selected").toBool();

        QVariantMap track;
        track["id"] = t.value("id").toInt();
        track["title"] = t.value("title").toString();
        track["lang"] = t.value("lang").toString();
        track["codec"] = t.value("codec").toString();
        track["external"] = t.value("external").toBool();
        track["isDefault"] = t.value("default").toBool();
        track["forced"] = t.value("forced").toBool();
        track["selected"] = selected;
        track["channels"] = t.value("demux-channel-count").toInt();
        if (t.contains("external-filename"))
            track["fileName"] = QFileInfo(t.value("external-filename").toString()).fileName();

        if (type == QLatin1String("audio")) {
            m_audioTracks.append(track);
            if (selected) {
                m_audioId = track["id"].toInt();
                m_audioCodec = track["codec"].toString();
            }
        } else if (type == QLatin1String("sub")) {
            m_subtitleTracks.append(track);
            if (selected)
                m_subtitleId = track["id"].toInt();
        } else if (type == QLatin1String("video") && selected) {
            m_videoCodec = t.value("codec").toString();
            m_lastVideoId = track["id"].toInt();
        }
    }
    emit tracksChanged();
}
