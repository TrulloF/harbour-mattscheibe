#include "downloads.h"
#include "subtitles.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
const int kMaxParallel = 2;

QString partName(const QString &file) { return file + QStringLiteral(".part"); }
QString srtName(const QString &file)
{
    const QFileInfo fi(file);
    return fi.path() + QLatin1Char('/') + fi.completeBaseName() + QStringLiteral(".srt");
}

// file on a memory card (/run/media/<user>/<card>/...) that is not inserted
bool cardMissing(const QString &file)
{
    return file.startsWith(QLatin1String("/run/media/")) && !QFileInfo(file.section(QLatin1Char('/'), 0, 4)).isDir();
}
} // namespace

Downloads::Downloads(QObject *parent)
    : QObject(parent)
{
    m_folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + QStringLiteral("/Mattscheibe");
    QDir().mkpath(m_folder);
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(data);
    m_stateFile = data + QStringLiteral("/downloads.json");

    m_notifyTimer.setSingleShot(true);
    m_notifyTimer.setInterval(500);
    connect(&m_notifyTimer, &QTimer::timeout, this, [this]() { emit itemsChanged(); });

    load();
}

Downloads::~Downloads()
{
    for (auto it = m_items.begin(); it != m_items.end(); ++it) {
        if (it->state == Running || it->state == Queued) {
            stopReply(*it);
            it->state = Paused; // continues on next start when the user taps it
        }
    }
    save();
}

QVariantList Downloads::items() const
{
    QVariantList out;
    for (const QString &id : m_order) {
        const Item &i = m_items[id];
        QVariantMap m;
        m.insert(QStringLiteral("id"), i.id);
        m.insert(QStringLiteral("video"), i.video);
        m.insert(QStringLiteral("title"), i.video.value(QStringLiteral("title")));
        m.insert(QStringLiteral("topic"), i.video.value(QStringLiteral("topic")));
        m.insert(QStringLiteral("channel"), i.video.value(QStringLiteral("channel")));
        m.insert(QStringLiteral("quality"), i.quality);
        m.insert(QStringLiteral("file"), i.file);
        m.insert(QStringLiteral("subtitleFile"), QFileInfo::exists(srtName(i.file)) ? srtName(i.file) : QString());
        m.insert(QStringLiteral("received"), double(i.received));
        m.insert(QStringLiteral("total"), double(i.total));
        m.insert(QStringLiteral("progress"), i.total > 0 ? double(i.received) / double(i.total) : 0.0);
        m.insert(QStringLiteral("state"), i.state);
        m.insert(QStringLiteral("error"), i.error);
        out << m;
    }
    return out;
}

int Downloads::activeCount() const
{
    int n = 0;
    for (const Item &i : m_items)
        n += (i.state == Running || i.state == Queued) ? 1 : 0;
    return n;
}

int Downloads::state(const QString &id) const
{
    return m_items.contains(id) ? m_items[id].state : -1;
}

double Downloads::progress(const QString &id) const
{
    if (!m_items.contains(id))
        return 0;
    const Item &i = m_items[id];
    return i.total > 0 ? double(i.received) / double(i.total) : 0;
}

QString Downloads::localFile(const QString &id) const
{
    if (!m_items.contains(id) || m_items[id].state != Done)
        return QString();
    const QString f = m_items[id].file;
    return QFileInfo::exists(f) ? f : QString();
}

QString Downloads::localSubtitle(const QString &id) const
{
    if (!m_items.contains(id))
        return QString();
    const QString f = srtName(m_items[id].file);
    return QFileInfo::exists(f) ? f : QString();
}

void Downloads::setSubtitles(Subtitles *subtitles)
{
    m_subtitles = subtitles;
    for (const QString &id : m_order)
        fetchSubtitle(m_items[id]);
}

void Downloads::fetchSubtitle(const Item &item)
{
    const QString url = item.video.value(QStringLiteral("url_subtitle")).toString();
    if (!m_subtitles || url.isEmpty() || QFileInfo::exists(srtName(item.file)))
        return;
    m_subtitles->fetch(url, srtName(item.file));
}

QString Downloads::uniqueFileName(const QVariantMap &video) const
{
    QString topic = video.value(QStringLiteral("topic")).toString().trimmed();
    QString title = video.value(QStringLiteral("title")).toString().trimmed();
    QString name = (topic.isEmpty() || title.startsWith(topic)) ? title : topic + QStringLiteral(" - ") + title;
    const qint64 ts = video.value(QStringLiteral("timestamp")).toLongLong();
    if (ts > 0)
        name += QStringLiteral(" (") + QDateTime::fromMSecsSinceEpoch(ts * 1000).toString(QStringLiteral("yyyy-MM-dd")) + QLatin1Char(')');
    name.replace(QRegularExpression(QStringLiteral("[/\\\\:*?\"<>|\\x00-\\x1f]")), QStringLiteral("_"));
    name = name.simplified().left(150);
    if (name.isEmpty())
        name = QStringLiteral("Video");

    QString file = m_folder + QLatin1Char('/') + name + QStringLiteral(".mp4");
    for (int n = 2; QFileInfo::exists(file) || QFileInfo::exists(partName(file)); ++n)
        file = m_folder + QLatin1Char('/') + name + QStringLiteral(" (%1).mp4").arg(n);
    return file;
}

void Downloads::start(const QVariantMap &video, const QString &url, const QString &quality)
{
    const QString id = video.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || url.isEmpty())
        return;
    if (m_items.contains(id)) {
        resume(id);
        return;
    }
    Item item;
    item.id = id;
    item.video = video;
    item.url = url;
    item.quality = quality;
    item.file = uniqueFileName(video);
    item.total = video.value(QStringLiteral("size")).toLongLong(); // estimate until the server answers
    item.addedAt = QDateTime::currentMSecsSinceEpoch();
    m_items.insert(id, item);
    m_order.prepend(id);
    fetchSubtitle(item);
    save();
    schedule();
    emit itemsChanged();
}

void Downloads::pause(const QString &id)
{
    if (!m_items.contains(id))
        return;
    Item &i = m_items[id];
    if (i.state == Running || i.state == Queued) {
        stopReply(i);
        i.state = Paused;
        save();
        schedule();
        emit itemsChanged();
    }
}

void Downloads::resume(const QString &id)
{
    if (!m_items.contains(id))
        return;
    Item &i = m_items[id];
    fetchSubtitle(i);
    if (i.state == Paused || i.state == Failed) {
        i.state = Queued;
        i.error.clear();
        save();
        schedule();
        emit itemsChanged();
    }
}

void Downloads::remove(const QString &id)
{
    if (!m_items.contains(id))
        return;
    Item &i = m_items[id];
    stopReply(i);
    QFile::remove(i.file);
    QFile::remove(partName(i.file));
    QFile::remove(srtName(i.file));
    m_items.remove(id);
    m_order.removeAll(id);
    save();
    schedule();
    emit itemsChanged();
}

void Downloads::fileMoved(const QString &file, const QString &target)
{
    for (Item &i : m_items) {
        if (i.file == file && i.state == Done) {
            i.file = target;
            save();
            emit itemsChanged();
            return;
        }
    }
}

void Downloads::schedule()
{
    int running = 0;
    for (const Item &i : m_items)
        running += i.state == Running ? 1 : 0;
    // oldest queued first
    for (int k = m_order.size() - 1; k >= 0 && running < kMaxParallel; --k) {
        Item &i = m_items[m_order.at(k)];
        if (i.state == Queued) {
            run(i);
            ++running;
        }
    }
}

void Downloads::run(Item &item)
{
    const QString part = partName(item.file);
    item.out = new QFile(part);
    if (!item.out->open(QIODevice::ReadWrite)) {
        item.state = Failed;
        item.error = item.out->errorString();
        delete item.out;
        item.out = nullptr;
        emit failed(item.id, item.video.value(QStringLiteral("title")).toString(), item.error);
        return;
    }
    item.received = item.out->size();
    item.out->seek(item.received);

    QNetworkRequest req{QUrl(item.url)};
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    req.setRawHeader("User-Agent", "Mozilla/5.0 (Sailfish OS) Mattscheibe");
    if (item.received > 0)
        req.setRawHeader("Range", "bytes=" + QByteArray::number(item.received) + '-');

    item.state = Running;
    item.error.clear();
    item.reply = m_nam.get(req);
    const QString id = item.id;
    connect(item.reply, &QNetworkReply::readyRead, this, [this, id]() { onReadyRead(id); });
    connect(item.reply, &QNetworkReply::finished, this, [this, id]() { onFinished(id); });
    connect(item.reply, &QNetworkReply::metaDataChanged, this, [this, id]() {
        if (!m_items.contains(id))
            return;
        Item &i = m_items[id];
        if (!i.reply || !i.out)
            return;
        const int status = i.reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const qint64 length = i.reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        if (status == 200 && i.received > 0) {
            // server ignored the Range request: start over
            i.out->resize(0);
            i.out->seek(0);
            i.received = 0;
        }
        if (length > 0)
            i.total = i.received + length;
    });
    emit itemsChanged();
}

void Downloads::stopReply(Item &item)
{
    if (item.reply) {
        QNetworkReply *r = item.reply;
        item.reply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
    if (item.out) {
        item.out->close();
        delete item.out;
        item.out = nullptr;
    }
}

void Downloads::onReadyRead(const QString &id)
{
    if (!m_items.contains(id))
        return;
    Item &i = m_items[id];
    if (!i.reply || !i.out)
        return;
    const int status = i.reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 400)
        return;
    const QByteArray data = i.reply->readAll();
    if (i.out->write(data) != data.size()) {
        i.error = i.out->errorString();
        stopReply(i);
        i.state = Failed;
        save();
        emit failed(id, i.video.value(QStringLiteral("title")).toString(), i.error);
        emit itemsChanged();
        schedule();
        return;
    }
    i.received += data.size();
    notifySoon();
}

void Downloads::onFinished(const QString &id)
{
    if (!m_items.contains(id))
        return;
    Item &i = m_items[id];
    QNetworkReply *r = i.reply;
    if (!r)
        return;
    const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (r->error() == QNetworkReply::NoError && status < 400) {
        onReadyRead(id);
        if (!m_items.contains(id) || m_items[id].state != Running)
            return;
    }
    const bool ok = r->error() == QNetworkReply::NoError && status < 400;
    const QString err = ok ? QString() : (status >= 400 ? QStringLiteral("HTTP %1").arg(status) : r->errorString());
    i.reply = nullptr;
    r->deleteLater();
    if (i.out) {
        i.out->close();
        delete i.out;
        i.out = nullptr;
    }
    if (ok) {
        QFile::remove(i.file);
        QFile::rename(partName(i.file), i.file);
        i.state = Done;
        i.total = i.received;
        emit finished(id, i.video.value(QStringLiteral("title")).toString());
    } else if (status == 416 && i.received > 0) {
        // range not satisfiable: the part file is already complete
        QFile::rename(partName(i.file), i.file);
        i.state = Done;
        i.total = i.received;
        emit finished(id, i.video.value(QStringLiteral("title")).toString());
    } else {
        i.state = Failed;
        i.error = err;
        emit failed(id, i.video.value(QStringLiteral("title")).toString(), err);
    }
    save();
    schedule();
    emit itemsChanged();
}

void Downloads::notifySoon()
{
    if (!m_notifyTimer.isActive())
        m_notifyTimer.start();
}

void Downloads::load()
{
    QFile f(m_stateFile);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).array();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Item i;
        i.id = o.value(QStringLiteral("id")).toString();
        i.video = o.value(QStringLiteral("video")).toObject().toVariantMap();
        i.url = o.value(QStringLiteral("url")).toString();
        i.quality = o.value(QStringLiteral("quality")).toString();
        i.file = o.value(QStringLiteral("file")).toString();
        i.total = qint64(o.value(QStringLiteral("total")).toDouble());
        i.state = o.value(QStringLiteral("state")).toInt();
        i.error = o.value(QStringLiteral("error")).toString();
        i.addedAt = qint64(o.value(QStringLiteral("addedAt")).toDouble());
        if (i.id.isEmpty())
            continue;
        if (i.state == Done) {
            if (!QFileInfo::exists(i.file) && !cardMissing(i.file))
                continue; // deleted outside the app
            i.received = i.total;
        } else {
            if (i.state == Running || i.state == Queued)
                i.state = Paused;
            i.received = QFileInfo(partName(i.file)).size();
        }
        m_items.insert(i.id, i);
        m_order << i.id;
    }
}

void Downloads::save()
{
    QJsonArray arr;
    for (const QString &id : m_order) {
        const Item &i = m_items[id];
        QJsonObject o;
        o.insert(QStringLiteral("id"), i.id);
        o.insert(QStringLiteral("video"), QJsonObject::fromVariantMap(i.video));
        o.insert(QStringLiteral("url"), i.url);
        o.insert(QStringLiteral("quality"), i.quality);
        o.insert(QStringLiteral("file"), i.file);
        o.insert(QStringLiteral("total"), double(i.total));
        o.insert(QStringLiteral("state"), i.state);
        o.insert(QStringLiteral("error"), i.error);
        o.insert(QStringLiteral("addedAt"), double(i.addedAt));
        arr << o;
    }
    QSaveFile f(m_stateFile);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
        f.commit();
    }
}
