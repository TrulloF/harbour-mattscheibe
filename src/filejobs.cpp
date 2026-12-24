#include "filejobs.h"
#include <QCoreApplication>
#include "fileops.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QThread>

#include <sys/vfs.h>

namespace {

class Worker : public QThread
{
public:
    Worker(std::function<void()> work, QObject *parent) : QThread(parent), m_work(work) {}
protected:
    void run() override { m_work(); }
private:
    std::function<void()> m_work;
};

// In the sandbox the home folder itself is a temporary file system: only the
// folders the app may use are real. A file put beside them would be gone as
// soon as the app closes.
bool isTemporary(const QString &folder)
{
    struct statfs fs;
    return ::statfs(QFile::encodeName(folder).constData(), &fs) == 0 && quint32(fs.f_type) == 0x01021994u; // tmpfs
}

const QRegularExpression &subtitleSuffix()
{
    static const QRegularExpression re(QStringLiteral("^(\\.[A-Za-z0-9_-]{1,12}){0,2}\\.(srt|ass|ssa|vtt|sub|idx|sup|smi)$"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

} // namespace

FileJobs::FileJobs(QObject *parent)
    : QObject(parent)
{
    subtitleSuffix(); // created here, used from any thread
    m_timer.setInterval(200);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        const qint64 total = m_total.load();
        const double p = total > 0 ? qBound(0.0, double(m_done.load()) / double(total), 1.0) : 0.0;
        if (p != m_progress) {
            m_progress = p;
            emit progressChanged();
        }
    });
}

FileJobs::~FileJobs()
{
    m_queue.clear();
    if (m_worker) {
        m_worker->disconnect(this);
        m_cancel = true;
        m_worker->wait();
    }
}

QString FileJobs::name() const
{
    return m_worker ? QFileInfo(m_job.path).fileName() : QString();
}

void FileJobs::transfer(const QString &path, const QString &folder, bool move, const QStringList &companions)
{
    m_queue.enqueue({ move ? QStringLiteral("move") : QStringLiteral("copy"), path, folder, companions });
    next();
}

void FileJobs::remove(const QString &path, const QStringList &companions)
{
    m_queue.enqueue({ QStringLiteral("delete"), path, QString(), companions });
    next();
}

void FileJobs::cancel()
{
    m_cancel = true;
}

bool FileJobs::exists(const QString &path) const
{
    return QFileInfo::exists(path);
}

QStringList FileJobs::subtitlesOf(const QString &path) const
{
    const QFileInfo video(path);
    const QString base = video.completeBaseName();
    const QFileInfoList all = video.dir().entryInfoList(QDir::Files | QDir::Hidden);
    QStringList out;
    if (base.isEmpty())
        return out;
    for (const QFileInfo &fi : all) {
        if (fi.fileName() == video.fileName() || !fi.fileName().startsWith(base + QLatin1Char('.'))
            || !subtitleSuffix().match(fi.fileName().mid(base.size())).hasMatch())
            continue;
        // "Film.2.srt" belongs to "Film.2.mkv" if that exists, not to "Film.mkv"
        bool other = false;
        for (const QFileInfo &v : all)
            other = other || (v.completeBaseName() != base && fi.fileName().startsWith(v.completeBaseName() + QLatin1Char('.'))
                              && v.completeBaseName().size() > base.size()
                              && !subtitleSuffix().match(QLatin1Char('.') + v.suffix()).hasMatch());
        if (!other)
            out << fi.absoluteFilePath();
    }
    return out;
}

void FileJobs::next()
{
    if (m_worker || m_queue.isEmpty())
        return;
    m_job = m_queue.dequeue();
    m_result = Result();
    m_cancel = false;
    m_done = 0;
    m_total = 0;
    m_progress = 0;
    m_worker = new Worker([this]() { m_result = work(m_job); }, this);
    connect(m_worker, &QThread::finished, this, &FileJobs::onFinished);
    emit changed();
    emit progressChanged();
    m_timer.start();
    m_worker->start();
}

void FileJobs::onFinished()
{
    const Job job = m_job;
    const Result r = m_result;
    m_timer.stop();
    m_worker->deleteLater();
    m_worker = nullptr;
    emit changed();
    emit finished(job.op, job.path, r.target, r.ok, r.error);
    next();
}

// in the worker thread
FileJobs::Result FileJobs::work(const Job &job)
{
    Result r;
    const FileOps::Progress progress = [this](qint64 done, qint64 total) {
        if (done >= 0) { // -1: only asking whether to go on
            m_done = done;
            m_total = total;
        }
        return !m_cancel.load();
    };
    QString err;
    if (job.op == QLatin1String("delete")) {
        r.ok = FileOps::remove(job.path, progress, &r.error);
        for (const QString &c : job.companions)
            if (r.ok && QFileInfo::exists(c) && !FileOps::remove(c, nullptr, &err))
                r.error = err;
        return r;
    }

    const bool move = job.op == QLatin1String("move");
    if (isTemporary(job.folder)) {
        r.error = QCoreApplication::translate("FileJobs", "Hier kann nichts dauerhaft gespeichert werden. Bitte einen Ordner darin wählen, "
                                                          "zum Beispiel „Videos“ oder „Downloads“, oder die Speicherkarte.");
        return r;
    }
    r.ok = FileOps::transfer(job.path, job.folder, move, progress, &r.target, &r.error);
    if (!r.ok)
        return r;
    const QString oldBase = QFileInfo(job.path).completeBaseName();
    const QString newBase = QFileInfo(r.target).completeBaseName();
    for (const QString &c : job.companions) {
        if (!QFileInfo::exists(c))
            continue;
        const QString name = QFileInfo(c).fileName();
        const QString as = name.startsWith(oldBase) ? newBase + name.mid(oldBase.size()) : name;
        QString target;
        if (!FileOps::transfer(c, job.folder, move, nullptr, &target, &err, as))
            r.error = QCoreApplication::translate("FileJobs", "„%1“ konnte nicht mitgenommen werden: %2").arg(name, err);
    }
    return r;
}
