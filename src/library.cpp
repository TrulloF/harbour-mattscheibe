#include "library.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace {
const char *const kVideo = "video";
const char *const kPosition = "position";
const char *const kDuration = "duration";
const char *const kWatched = "watched";
const char *const kBookmarked = "bookmarked";
const char *const kPlayedAt = "playedAt";
const char *const kBookmarkedAt = "bookmarkedAt";

qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }

QVariantMap withState(const QJsonObject &e)
{
    QVariantMap m = e.value(kVideo).toObject().toVariantMap();
    m.insert(QStringLiteral("position"), e.value(kPosition).toDouble());
    m.insert(QStringLiteral("playedDuration"), e.value(kDuration).toDouble());
    m.insert(QStringLiteral("watched"), e.value(kWatched).toBool());
    m.insert(QStringLiteral("bookmarked"), e.value(kBookmarked).toBool());
    return m;
}
} // namespace

Library::Library(QObject *parent)
    : QObject(parent)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    m_file = dir + QStringLiteral("/library.json");
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(2000);
    connect(&m_saveTimer, &QTimer::timeout, this, &Library::save);
    load();
}

Library::~Library()
{
    if (m_saveTimer.isActive())
        save();
}

void Library::load()
{
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly))
        m_entries = QJsonDocument::fromJson(f.readAll()).object();
}

void Library::save()
{
    QSaveFile f(m_file);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(m_entries).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

QJsonObject Library::entry(const QVariantMap &video) const
{
    const QString id = video.value(QStringLiteral("id")).toString();
    QJsonObject e = m_entries.value(id).toObject();
    // keep only the fields needed to show and replay the video
    QJsonObject v;
    for (const char *key : {"id", "channel", "topic", "title", "description", "timestamp", "duration",
                            "url_video", "url_video_low", "url_video_hd", "url_subtitle", "url_website"}) {
        const QString k = QString::fromLatin1(key);
        if (video.contains(k))
            v.insert(k, QJsonValue::fromVariant(video.value(k)));
    }
    if (!v.isEmpty())
        e.insert(kVideo, v);
    return e;
}

void Library::store(const QString &id, const QJsonObject &e)
{
    if (id.isEmpty())
        return;
    const bool keep = e.value(kBookmarked).toBool() || e.value(kWatched).toBool()
                      || e.value(kPosition).toDouble() > 0;
    if (keep)
        m_entries.insert(id, e);
    else
        m_entries.remove(id);
    ++m_revision;
    m_saveTimer.start();
    emit changed();
}

double Library::position(const QString &id) const
{
    return m_entries.value(id).toObject().value(kPosition).toDouble();
}

bool Library::isBookmarked(const QString &id) const
{
    return m_entries.value(id).toObject().value(kBookmarked).toBool();
}

bool Library::isWatched(const QString &id) const
{
    return m_entries.value(id).toObject().value(kWatched).toBool();
}

void Library::savePosition(const QVariantMap &video, double seconds, double duration)
{
    const QString id = video.value(QStringLiteral("id")).toString();
    QJsonObject e = entry(video);
    if (duration > 0 && seconds > duration * 0.95) {
        // finished: mark watched and drop out of "continue watching"
        e.insert(kWatched, true);
        e.insert(kPosition, 0);
    } else {
        e.insert(kPosition, seconds < 30 ? 0 : seconds); // a few seconds is not worth resuming
    }
    e.insert(kDuration, duration);
    e.insert(kPlayedAt, double(now()));
    store(id, e);
}

void Library::setBookmarked(const QVariantMap &video, bool bookmarked)
{
    QJsonObject e = entry(video);
    e.insert(kBookmarked, bookmarked);
    e.insert(kBookmarkedAt, double(now()));
    store(video.value(QStringLiteral("id")).toString(), e);
}

void Library::setWatched(const QVariantMap &video, bool watched)
{
    QJsonObject e = entry(video);
    e.insert(kWatched, watched);
    if (watched)
        e.insert(kPosition, 0);
    store(video.value(QStringLiteral("id")).toString(), e);
}

void Library::forgetProgress(const QString &id)
{
    QJsonObject e = m_entries.value(id).toObject();
    e.insert(kPosition, 0);
    store(id, e);
}

QVariantList Library::continueWatching() const
{
    QList<QJsonObject> list;
    for (auto it = m_entries.constBegin(); it != m_entries.constEnd(); ++it) {
        const QJsonObject e = it.value().toObject();
        if (e.value(kPosition).toDouble() > 0 && !e.value(kWatched).toBool() && e.contains(kVideo))
            list << e;
    }
    std::sort(list.begin(), list.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(kPlayedAt).toDouble() > b.value(kPlayedAt).toDouble();
    });
    QVariantList out;
    for (int i = 0; i < list.size() && i < 30; ++i)
        out << withState(list.at(i));
    return out;
}

QVariantList Library::bookmarks() const
{
    QList<QJsonObject> list;
    for (auto it = m_entries.constBegin(); it != m_entries.constEnd(); ++it) {
        const QJsonObject e = it.value().toObject();
        if (e.value(kBookmarked).toBool() && e.contains(kVideo))
            list << e;
    }
    std::sort(list.begin(), list.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(kBookmarkedAt).toDouble() > b.value(kBookmarkedAt).toDouble();
    });
    QVariantList out;
    for (const QJsonObject &e : list)
        out << withState(e);
    return out;
}
