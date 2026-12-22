#ifdef QT_QML_DEBUG
#include <QtQuick>
#endif

#include <sailfishapp.h>
#include "appsettings.h"
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QtQml>

#include "mpvobject.h"
#include <clocale>
#include "downloads.h"
#include "filejobs.h"
#include "library.h"
#include "subtitles.h"

namespace {
int s_crashFd = -1;

// Writes a native stack trace to stderr and AppDataLocation/crash.log, then crashes as before
void crashHandler(int sig)
{
    void *frames[64];
    const int n = backtrace(frames, 64);
    const char header[] = "\n=== Mattscheibe crashed, signal ";
    char num[4] = {char('0' + sig / 10), char('0' + sig % 10), '\n', 0};
    for (int fd : {2, s_crashFd}) {
        if (fd < 0)
            continue;
        ssize_t r = write(fd, header, sizeof(header) - 1);
        r = write(fd, num, 3);
        (void)r;
        backtrace_symbols_fd(frames, n, fd);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}
} // namespace

Q_DECL_EXPORT int main(int argc, char *argv[])
{
    // Classify our PulseAudio stream as media playback (volume keys, audio policy)
    qputenv("PULSE_PROP_media.role", "x-maemo");

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("io.github.trullof"));
    app->setApplicationName(QStringLiteral("harbour-mattscheibe"));

    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        s_crashFd = open(QFile::encodeName(dir + QStringLiteral("/crash.log")).constData(),
                         O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
        for (int sig : {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE})
            signal(sig, crashHandler);
    }

    // libmpv requires the C locale for numbers
    std::setlocale(LC_NUMERIC, "C");
    // settings file of the app, the same type in all of our dconf-free apps
    qmlRegisterType<AppSettings>("io.github.trullof", 1, 0, "AppSettings");
    qmlRegisterType<MpvObject>("harbour.mattscheibe", 1, 0, "MpvPlayer");
    qmlRegisterUncreatableType<Downloads>("harbour.mattscheibe", 1, 0, "Downloads",
                                          QStringLiteral("use the downloads context property"));

    // declared before the view, so they outlive the QML engine
    Library library;
    Downloads downloads;
    Subtitles subtitles;
    downloads.setSubtitles(&subtitles);
    FileJobs fileJobs;
    QObject::connect(&fileJobs, &FileJobs::finished, &downloads,
                     [&downloads](const QString &op, const QString &path, const QString &target, bool ok) {
        if (ok && op == QLatin1String("move"))
            downloads.fileMoved(path, target);
    });

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->rootContext()->setContextProperty(QStringLiteral("library"), &library);
    view->rootContext()->setContextProperty(QStringLiteral("downloads"), &downloads);
    view->rootContext()->setContextProperty(QStringLiteral("subtitles"), &subtitles);
    view->rootContext()->setContextProperty(QStringLiteral("fileJobs"), &fileJobs);
    view->setSource(SailfishApp::pathToMainQml());
    view->showFullScreen();

    return app->exec();
}
