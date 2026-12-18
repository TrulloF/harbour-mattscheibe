#ifndef DOWNLOADS_H
#define DOWNLOADS_H

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class QNetworkReply;
class Subtitles;

// Downloads Mediathek videos into ~/Videos/Mattscheibe. Unfinished downloads are kept
// as "<file>.part" and continue with an HTTP Range request. Subtitles are stored as
// "<file>.srt" next to the video (converted from the broadcaster's format).
class Downloads : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY itemsChanged)
    // Changes while a download runs; itemsChanged would rebuild the whole list.
    Q_PROPERTY(int progressTick READ progressTick NOTIFY progressChanged)
    Q_PROPERTY(QString folder READ folder CONSTANT)

public:
    enum State { Queued = 0, Running = 1, Done = 2, Failed = 3, Paused = 4 };
    Q_ENUM(State)

    explicit Downloads(QObject *parent = nullptr);
    ~Downloads() override;

    QVariantList items() const;
    int activeCount() const;
    int progressTick() const { return m_progressTick; }
    QString folder() const { return m_folder; }

    Q_INVOKABLE void start(const QVariantMap &video, const QString &url, const QString &quality);
    Q_INVOKABLE void pause(const QString &id);
    Q_INVOKABLE void resume(const QString &id);
    Q_INVOKABLE void remove(const QString &id); // cancels and deletes the file
    Q_INVOKABLE int state(const QString &id) const; // -1 when unknown
    Q_INVOKABLE double progress(const QString &id) const;
    Q_INVOKABLE double received(const QString &id) const;
    Q_INVOKABLE double total(const QString &id) const;
    Q_INVOKABLE QString localFile(const QString &id) const; // only for finished downloads
    Q_INVOKABLE QString localSubtitle(const QString &id) const; // SRT next to the video, if any

    // a finished download was moved, its subtitle with it
    void fileMoved(const QString &file, const QString &target);

    // Also fetches missing subtitles of earlier downloads.
    void setSubtitles(Subtitles *subtitles);

signals:
    void itemsChanged();
    void progressChanged();
    void finished(const QString &id, const QString &title);
    void failed(const QString &id, const QString &title, const QString &error);

private:
    struct Item {
        QString id;
        QVariantMap video;
        QString url;
        QString quality;
        QString file;
        qint64 received = 0;
        qint64 total = 0;       // may be an estimate
        qint64 expected = 0;    // what the server said, 0 = nothing yet
        QString validator;      // Last-Modified or ETag of the file the part belongs to
        int state = Queued;
        QString error;
        qint64 addedAt = 0;
        QNetworkReply *reply = nullptr;
        QFile *out = nullptr;
    };

    void schedule();
    void run(Item &item);
    void stopReply(Item &item);
    void onReadyRead(const QString &id);
    void onFinished(const QString &id);
    void notifySoon();
    void load();
    void save();
    QString uniqueFileName(const QVariantMap &video) const;
    void fetchSubtitle(const Item &item);

    QNetworkAccessManager m_nam;
    QHash<QString, Item> m_items;
    QStringList m_order;
    QString m_folder;
    QString m_stateFile;
    QTimer m_notifyTimer;
    int m_progressTick = 0;
    Subtitles *m_subtitles = nullptr;
};

#endif
