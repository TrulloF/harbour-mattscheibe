#ifndef FILEJOBS_H
#define FILEJOBS_H

// Copy, move and delete for QML (context property "fileJobs"), one job after
// the other in a worker thread. The file work itself is in fileops.*.
// Shared by several apps, see "File actions" in harbour-flimmer/CLAUDE.md.

#include <QObject>
#include <QQueue>
#include <QStringList>
#include <QTimer>
#include <atomic>

class QThread;

class FileJobs : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString op READ op NOTIFY changed)     // copy, move, delete of the running job
    Q_PROPERTY(QString name READ name NOTIFY changed) // its file
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)

public:
    explicit FileJobs(QObject *parent = nullptr);
    ~FileJobs() override; // cancels and waits: a move never stops half way

    bool busy() const { return m_worker || !m_queue.isEmpty(); }
    QString op() const { return m_worker ? m_job.op : QString(); }
    QString name() const;
    double progress() const { return m_progress; }

    // companions: files that belong to path (subtitles); they follow it and
    // keep matching its name, even if it got a new one at the destination
    Q_INVOKABLE void transfer(const QString &path, const QString &folder, bool move,
                              const QStringList &companions = QStringList());
    Q_INVOKABLE void remove(const QString &path, const QStringList &companions = QStringList());
    Q_INVOKABLE void cancel(); // the running job
    Q_INVOKABLE bool exists(const QString &path) const;
    // subtitle files beside a video: "Film.srt", "Film.de.srt" for "Film.mkv"
    Q_INVOKABLE QStringList subtitlesOf(const QString &path) const;

signals:
    void changed();
    void progressChanged();
    // target: final path after copy and move. With ok, error may still hold a
    // remark about a companion that could not follow.
    void finished(const QString &op, const QString &path, const QString &target, bool ok, const QString &error);

private:
    struct Job {
        QString op;
        QString path;
        QString folder;
        QStringList companions;
    };
    struct Result {
        bool ok = false;
        QString target;
        QString error;
    };

    void next();
    void onFinished();
    Result work(const Job &job);

    QQueue<Job> m_queue;
    Job m_job;
    Result m_result;
    QThread *m_worker = nullptr;
    std::atomic<bool> m_cancel{false};
    std::atomic<qint64> m_done{0};
    std::atomic<qint64> m_total{0};
    double m_progress = 0;
    QTimer m_timer;
};

#endif
