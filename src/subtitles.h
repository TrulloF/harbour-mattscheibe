#ifndef SUBTITLES_H
#define SUBTITLES_H

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

// Subtitles of Mediathek videos: the broadcasters deliver EBU-TT-D / TTML (ARD, ZDF,
// KiKA, SRF, ORF), WebVTT (arte) or SRT. FFmpeg cannot read TTML, so everything is
// converted to SRT, which mpv shows reliably (colours are kept as <font> tags).
class Subtitles : public QObject
{
    Q_OBJECT

public:
    explicit Subtitles(QObject *parent = nullptr);

    // Downloads url, converts it to SRT and writes it to target (empty: cache file).
    // Emits ready(url, file) or failed(url).
    Q_INVOKABLE void fetch(const QString &url, const QString &target = QString());
    // SRT file in the cache if url was fetched before, else empty.
    Q_INVOKABLE QString cachedFile(const QString &url) const;

    // Converts EBU-TT/TTML, WebVTT or SRT to SRT (UTF-8). Empty if nothing usable.
    static QByteArray toSrt(const QByteArray &data);

signals:
    void ready(const QString &url, const QString &file);
    void failed(const QString &url);

private:
    QString cachePath(const QString &url) const;
    void cleanCache();

    QNetworkAccessManager m_nam;
    QString m_cacheDir;
};

#endif
