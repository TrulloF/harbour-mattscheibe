#ifndef LIBRARY_H
#define LIBRARY_H

#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Remembers playback positions, watched state and bookmarks of Mediathek videos.
// Videos are MediathekViewWeb result maps; their "id" field is the key.
class Library : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList continueWatching READ continueWatching NOTIFY changed)
    Q_PROPERTY(QVariantList bookmarks READ bookmarks NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    explicit Library(QObject *parent = nullptr);
    ~Library() override;

    QVariantList continueWatching() const;
    QVariantList bookmarks() const;
    int revision() const { return m_revision; }

    Q_INVOKABLE double position(const QString &id) const;
    Q_INVOKABLE bool isBookmarked(const QString &id) const;
    Q_INVOKABLE bool isWatched(const QString &id) const;

    Q_INVOKABLE void savePosition(const QVariantMap &video, double seconds, double duration);
    Q_INVOKABLE void setBookmarked(const QVariantMap &video, bool bookmarked);
    Q_INVOKABLE void setWatched(const QVariantMap &video, bool watched);
    Q_INVOKABLE void forgetProgress(const QString &id);

signals:
    void changed();

private:
    QJsonObject entry(const QVariantMap &video) const;
    void store(const QString &id, const QJsonObject &e);
    void load();
    void save();

    QJsonObject m_entries;
    QTimer m_saveTimer;
    QString m_file;
    int m_revision = 0;
};

#endif
