#ifndef MPVOBJECT_H
#define MPVOBJECT_H

#include <QQuickFramebufferObject>
#include <QSharedPointer>
#include <QVariant>
#include <QMutex>
#include <QSize>

#include <mpv/client.h>

class MpvObject;

// State shared between the QML item (GUI thread) and its renderer (render
// thread). mpv's update callback may fire on any thread, and the renderer may
// outlive the item, so the item is only reached through this, under the lock.
struct MpvRenderShared
{
    QMutex lock;
    MpvObject *item = nullptr;
};

// QML type "MpvPlayer" (taken from Flimmer): one libmpv instance rendered with the mpv OpenGL
// render API into the item's framebuffer object.
class MpvObject : public QQuickFramebufferObject
{
    Q_OBJECT

    Q_PROPERTY(QString source READ source NOTIFY sourceChanged)
    Q_PROPERTY(QString mediaTitle READ mediaTitle NOTIFY mediaTitleChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(int bufferingPercent READ bufferingPercent NOTIFY bufferingPercentChanged)
    Q_PROPERTY(bool seeking READ seeking NOTIFY seekingChanged)
    Q_PROPERTY(bool eof READ eof NOTIFY eofChanged)
    Q_PROPERTY(bool seekable READ seekable NOTIFY seekableChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double cachedUntil READ cachedUntil NOTIFY cachedUntilChanged)

    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int audioId READ audioId WRITE setAudioId NOTIFY tracksChanged)
    Q_PROPERTY(int subtitleId READ subtitleId WRITE setSubtitleId NOTIFY tracksChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec NOTIFY tracksChanged)
    Q_PROPERTY(QString audioCodec READ audioCodec NOTIFY tracksChanged)
    Q_PROPERTY(QSize videoSize READ videoSize NOTIFY videoSizeChanged)
    Q_PROPERTY(QString hwdecCurrent READ hwdecCurrent NOTIFY hwdecCurrentChanged)

    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(double subDelay READ subDelay WRITE setSubDelay NOTIFY subDelayChanged)
    Q_PROPERTY(double subScale READ subScale WRITE setSubScale NOTIFY subScaleChanged)
    Q_PROPERTY(double subPos READ subPos WRITE setSubPos NOTIFY subPosChanged)
    Q_PROPERTY(double audioDelay READ audioDelay WRITE setAudioDelay NOTIFY audioDelayChanged)
    Q_PROPERTY(FillMode fillMode READ fillMode WRITE setFillMode NOTIFY fillModeChanged)

public:
    enum FillMode { Fit, Crop, Stretch };
    Q_ENUM(FillMode)

    explicit MpvObject(QQuickItem *parent = nullptr);
    ~MpvObject() override;

    Renderer *createRenderer() const override;

    QString source() const { return m_source; }
    QString mediaTitle() const;
    bool loaded() const { return m_loaded; }
    bool paused() const { return m_paused; }
    bool buffering() const { return m_buffering; }
    int bufferingPercent() const { return m_bufferingPercent; }
    bool seeking() const { return m_seeking; }
    bool eof() const { return m_eof; }
    bool seekable() const { return m_seekable; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double cachedUntil() const { return m_cachedUntil; }
    QVariantList audioTracks() const { return m_audioTracks; }
    QVariantList subtitleTracks() const { return m_subtitleTracks; }
    QVariantList chapters() const { return m_chapters; }
    int audioId() const { return m_audioId; }
    int subtitleId() const { return m_subtitleId; }
    QString videoCodec() const { return m_videoCodec; }
    QString audioCodec() const { return m_audioCodec; }
    QSize videoSize() const { return m_videoSize; }
    QString hwdecCurrent() const { return m_hwdecCurrent; }
    double speed() const { return m_speed; }
    double subDelay() const { return m_subDelay; }
    double subScale() const { return m_subScale; }
    double subPos() const { return m_subPos; }
    double audioDelay() const { return m_audioDelay; }
    FillMode fillMode() const { return m_fillMode; }

    void setPaused(bool paused);
    void setAudioId(int id);
    void setSubtitleId(int id);
    void setSpeed(double speed);
    void setSubDelay(double delay);
    void setSubScale(double scale);
    void setSubPos(double pos);
    void setAudioDelay(double delay);
    void setFillMode(FillMode mode);

    // Opens url (local path or any URL FFmpeg understands). Resumes at the
    // last position if mpv has one stored for it.
    Q_INVOKABLE void load(const QString &url);
    Q_INVOKABLE void stop();
    // Selects the video track again if mpv switched video off (lost video output).
    Q_INVOKABLE void restoreVideo(bool force = false);
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seek(double seconds, bool fast = false);
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void addSubtitle(const QString &url);
    Q_INVOKABLE void cycleSubtitle();
    // Raw access for settings that have no dedicated property.
    Q_INVOKABLE void setOption(const QString &name, const QVariant &value);
    Q_INVOKABLE QVariant getProperty(const QString &name) const;
    Q_INVOKABLE void command(const QVariantList &args);

signals:
    void sourceChanged();
    void mediaTitleChanged();
    void loadedChanged();
    void pausedChanged();
    void bufferingChanged();
    void bufferingPercentChanged();
    void seekingChanged();
    void eofChanged();
    void seekableChanged();
    void positionChanged();
    void durationChanged();
    void cachedUntilChanged();
    void tracksChanged();
    void chaptersChanged();
    void videoSizeChanged();
    void hwdecCurrentChanged();
    void speedChanged();
    void subDelayChanged();
    void subScaleChanged();
    void subPosChanged();
    void audioDelayChanged();
    void fillModeChanged();

    void fileLoaded();
    void endReached();
    void errorOccurred(const QString &message);

private slots:
    void processEvents();
    void onRendererReady();
    void onRendererLost();

private:
    friend class MpvRenderer;

    void handlePropertyChange(int id, const mpv_node *node);
    void updateTracks(const QVariantList &list);
    void saveWatchLater();
    void commandAsync(const QStringList &args);

    mpv_handle *m_mpv = nullptr;
    QSharedPointer<MpvRenderShared> m_shared;
    bool m_rendererReady = false;
    bool m_rendererLost = false;
    int m_lastVideoId = -1;
    QString m_pendingUrl;

    QString m_source;
    QString m_mediaTitle;
    QString m_fileName;
    bool m_loaded = false;
    bool m_paused = false;
    bool m_buffering = false;
    int m_bufferingPercent = 0;
    bool m_seeking = false;
    bool m_eof = false;
    bool m_seekable = false;
    double m_position = 0;
    double m_duration = 0;
    double m_cachedUntil = 0;
    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    QVariantList m_chapters;
    int m_audioId = -1;
    int m_subtitleId = -1;
    QString m_videoCodec;
    QString m_audioCodec;
    QSize m_videoSize;
    QString m_hwdecCurrent;
    double m_speed = 1.0;
    double m_subDelay = 0;
    double m_subScale = 1.0;
    double m_subPos = 100;
    double m_audioDelay = 0;
    FillMode m_fillMode = Fit;
};

#endif // MPVOBJECT_H
