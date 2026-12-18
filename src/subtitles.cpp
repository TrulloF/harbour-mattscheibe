#include "subtitles.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <QXmlStreamReader>
#include <QtAlgorithms>
#include <QtDebug>

#include <algorithm>

namespace {

struct Cue {
    double begin;
    double end;
    QString text;
};

// Colours that need no <font> tag: white is the default, black would be invisible.
bool plainColour(const QString &c)
{
    const QString l = c.toLower();
    return l.isEmpty() || l == QLatin1String("white") || l == QLatin1String("#ffffff")
            || l == QLatin1String("#ffffffff") || l == QLatin1String("black")
            || l == QLatin1String("#000000") || l == QLatin1String("#000000ff")
            || l == QLatin1String("transparent");
}

QString htmlColour(const QString &c)
{
    // TTML may use #rrggbbaa; SRT/ASS understand #rrggbb or names
    if (c.startsWith(QLatin1Char('#')) && c.length() == 9)
        return c.left(7);
    return c;
}

// TTML time expressions: "hh:mm:ss.fff", "hh:mm:ss:ff" (frames), "12.3s", "450ms", "1.5h"
double ttmlTime(const QString &s, double frameRate)
{
    const QString t = s.trimmed();
    if (t.isEmpty())
        return -1;
    static const QRegularExpression clock(QStringLiteral("^(\\d+):(\\d{2}):(\\d{2}(?:\\.\\d+)?)(?::(\\d+(?:\\.\\d+)?))?$"));
    const QRegularExpressionMatch m = clock.match(t);
    if (m.hasMatch()) {
        double v = m.captured(1).toDouble() * 3600 + m.captured(2).toDouble() * 60 + m.captured(3).toDouble();
        if (!m.captured(4).isEmpty())
            v += m.captured(4).toDouble() / frameRate;
        return v;
    }
    static const QRegularExpression offset(QStringLiteral("^(\\d+(?:\\.\\d+)?)(h|m|s|ms|f)$"));
    const QRegularExpressionMatch o = offset.match(t);
    if (o.hasMatch()) {
        const double v = o.captured(1).toDouble();
        const QString u = o.captured(2);
        if (u == QLatin1String("h")) return v * 3600;
        if (u == QLatin1String("m")) return v * 60;
        if (u == QLatin1String("ms")) return v / 1000;
        if (u == QLatin1String("f")) return v / frameRate;
        return v;
    }
    return -1;
}

QString attr(const QXmlStreamAttributes &attrs, const char *localName)
{
    for (const QXmlStreamAttribute &a : attrs)
        if (a.name() == QLatin1String(localName))
            return a.value().toString();
    return QString();
}

// Text of one cue: collapse XML whitespace, trim every line, drop empty lines.
QString tidy(const QString &raw)
{
    QStringList lines;
    for (QString l : raw.split(QLatin1Char('\n'))) {
        l = l.simplified();
        // a tag-only line like "<font color=...></font>" carries no text
        QString plain = l;
        plain.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
        if (!plain.trimmed().isEmpty())
            lines << l;
    }
    return lines.join(QLatin1Char('\n'));
}

QVector<Cue> parseTtml(const QByteArray &data)
{
    QVector<Cue> cues;
    QXmlStreamReader xml(data);
    QHash<QString, QString> styleColour;
    double frameRate = 25;

    bool inP = false;
    Cue cue{0, 0, QString()};
    QStringList colourStack; // colour of each open span/p, "" = none

    while (!xml.atEnd()) {
        const QXmlStreamReader::TokenType tok = xml.readNext();
        if (tok == QXmlStreamReader::StartElement) {
            const QString name = xml.name().toString();
            const QXmlStreamAttributes a = xml.attributes();
            if (name == QLatin1String("tt")) {
                const double fr = attr(a, "frameRate").toDouble();
                if (fr > 0)
                    frameRate = fr;
            } else if (name == QLatin1String("style") && !inP) {
                const QString id = attr(a, "id");
                const QString colour = attr(a, "color");
                if (!id.isEmpty() && !colour.isEmpty())
                    styleColour.insert(id, colour);
            } else if (name == QLatin1String("p")) {
                inP = true;
                cue.begin = ttmlTime(attr(a, "begin"), frameRate);
                cue.end = ttmlTime(attr(a, "end"), frameRate);
                cue.text.clear();
                colourStack.clear();
                colourStack << styleColour.value(attr(a, "style"), attr(a, "color"));
            } else if (inP && name == QLatin1String("br")) {
                cue.text += QLatin1Char('\n');
            } else if (inP && name == QLatin1String("span")) {
                QString colour = attr(a, "color");
                if (colour.isEmpty()) {
                    // style may list several ids
                    for (const QString &id : attr(a, "style").split(QLatin1Char(' '), QString::SkipEmptyParts))
                        if (styleColour.contains(id))
                            colour = styleColour.value(id);
                }
                const QString inherited = colourStack.isEmpty() ? QString() : colourStack.last();
                if (colour.isEmpty())
                    colour = inherited;
                colourStack << colour;
                if (!plainColour(colour) && colour != inherited)
                    cue.text += QStringLiteral("<font color=\"%1\">").arg(htmlColour(colour));
            }
        } else if (tok == QXmlStreamReader::EndElement) {
            const QString name = xml.name().toString();
            if (inP && name == QLatin1String("span")) {
                const QString colour = colourStack.isEmpty() ? QString() : colourStack.takeLast();
                const QString outer = colourStack.isEmpty() ? QString() : colourStack.last();
                if (!plainColour(colour) && colour != outer)
                    cue.text += QStringLiteral("</font>");
            } else if (inP && name == QLatin1String("p")) {
                inP = false;
                // the outer p colour applies to text outside spans as well
                const QString pColour = colourStack.isEmpty() ? QString() : colourStack.first();
                QString text = tidy(cue.text);
                if (!text.isEmpty() && !plainColour(pColour))
                    text = QStringLiteral("<font color=\"%1\">%2</font>").arg(htmlColour(pColour), text);
                if (!text.isEmpty() && cue.begin >= 0 && cue.end > cue.begin)
                    cues.append(Cue{cue.begin, cue.end, text});
            }
        } else if (tok == QXmlStreamReader::Characters && inP) {
            QString t = xml.text().toString();
            // XML whitespace (indentation, newlines) is a single space ...
            t.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
            // ... while ORF writes real line breaks as escaped markup: "&lt;br/&gt;"
            t.replace(QRegularExpression(QStringLiteral("\\s*<br\\s*/?>\\s*"), QRegularExpression::CaseInsensitiveOption),
                      QStringLiteral("\n"));
            cue.text += t;
        }
    }
    if (xml.hasError() && cues.isEmpty())
        qWarning() << "[mattscheibe] subtitle XML error:" << xml.errorString();

    // ARD counts from the broadcast timecode 10:00:00
    if (!cues.isEmpty()) {
        double first = cues.first().begin;
        for (const Cue &c : cues)
            first = qMin(first, c.begin);
        if (first >= 36000) {
            for (Cue &c : cues) {
                c.begin -= 36000;
                c.end -= 36000;
            }
        }
    }
    return cues;
}

double vttTime(const QString &s)
{
    // "hh:mm:ss.ttt" or "mm:ss.ttt"; SRT uses a comma
    QString t = s.trimmed();
    t.replace(QLatin1Char(','), QLatin1Char('.'));
    const QStringList p = t.split(QLatin1Char(':'));
    if (p.size() == 3)
        return p[0].toDouble() * 3600 + p[1].toDouble() * 60 + p[2].toDouble();
    if (p.size() == 2)
        return p[0].toDouble() * 60 + p[1].toDouble();
    return -1;
}

QString vttText(QString t)
{
    static const QHash<QString, QString> colours = {
        { "red", "#ff0000" }, { "green", "#00ff00" }, { "yellow", "#ffff00" },
        { "blue", "#0000ff" }, { "magenta", "#ff00ff" }, { "cyan", "#00ffff" },
        { "lime", "#00ff00" },
    };
    // <c.yellow.bg_black>text</c> -> <font color="#ffff00">text</font>
    static const QRegularExpression classTag(QStringLiteral("<c((?:\\.[\\w-]+)*)>"));
    QRegularExpressionMatch m;
    int from = 0;
    while ((m = classTag.match(t, from)).hasMatch()) {
        QString colour;
        for (const QString &c : m.captured(1).split(QLatin1Char('.'), QString::SkipEmptyParts))
            if (colours.contains(c))
                colour = colours.value(c);
        const QString repl = colour.isEmpty() ? QStringLiteral("<font>") : QStringLiteral("<font color=\"%1\">").arg(colour);
        t.replace(m.capturedStart(), m.capturedLength(), repl);
        from = m.capturedStart() + repl.length();
    }
    t.replace(QStringLiteral("</c>"), QStringLiteral("</font>"));
    t.replace(QStringLiteral("<font>"), QString());
    // voice tags, karaoke timestamps, ruby, language spans
    t.remove(QRegularExpression(QStringLiteral("</?(v|lang|ruby|rt)(\\s[^>]*)?>")));
    t.remove(QRegularExpression(QStringLiteral("<\\d[\\d:.]*>")));
    // drop </font> left over from removed <font> placeholders
    const int opens = t.count(QStringLiteral("<font "));
    while (t.count(QStringLiteral("</font>")) > opens)
        t.remove(t.lastIndexOf(QStringLiteral("</font>")), 7);
    t.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    t.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    t.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    t.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    return tidy(t);
}

// WebVTT and SRT: blocks separated by blank lines, timing line "a --> b".
QVector<Cue> parseCueText(const QString &data)
{
    QVector<Cue> cues;
    QString text = data;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList blocks = text.split(QRegularExpression(QStringLiteral("\\n\\s*\\n")));
    for (const QString &block : blocks) {
        const QStringList lines = block.split(QLatin1Char('\n'));
        int i = 0;
        while (i < lines.size() && !lines[i].contains(QLatin1String("-->")))
            ++i;
        if (i >= lines.size())
            continue; // header, STYLE, NOTE, REGION
        const QStringList times = lines[i].split(QStringLiteral("-->"));
        const double b = vttTime(times.value(0));
        const double e = vttTime(times.value(1).trimmed().section(QLatin1Char(' '), 0, 0));
        const QString t = vttText(lines.mid(i + 1).join(QLatin1Char('\n')));
        if (b >= 0 && e > b && !t.isEmpty())
            cues.append(Cue{b, e, t});
    }
    return cues;
}

QString srtTime(double s)
{
    qint64 ms = qRound64(s * 1000);
    if (ms < 0)
        ms = 0;
    return QStringLiteral("%1:%2:%3,%4")
            .arg(ms / 3600000, 2, 10, QLatin1Char('0'))
            .arg(ms / 60000 % 60, 2, 10, QLatin1Char('0'))
            .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'))
            .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}

} // namespace

QByteArray Subtitles::toSrt(const QByteArray &data)
{
    QByteArray head = data.left(2048).trimmed();
    if (head.startsWith("\xEF\xBB\xBF"))
        head = head.mid(3);

    QVector<Cue> cues;
    if (head.startsWith("WEBVTT"))
        cues = parseCueText(QString::fromUtf8(data));
    else if (head.contains("<tt") || head.contains(":tt "))
        cues = parseTtml(data);
    else if (head.contains("-->"))
        cues = parseCueText(QString::fromUtf8(data));
    if (cues.isEmpty())
        return QByteArray();

    std::stable_sort(cues.begin(), cues.end(), [](const Cue &a, const Cue &b) { return a.begin < b.begin; });
    QString out;
    int n = 0;
    for (const Cue &c : cues) {
        out += QString::number(++n) + QLatin1Char('\n')
                + srtTime(c.begin) + QStringLiteral(" --> ") + srtTime(c.end) + QLatin1Char('\n')
                + c.text + QStringLiteral("\n\n");
    }
    return out.toUtf8();
}

Subtitles::Subtitles(QObject *parent)
    : QObject(parent)
{
    m_cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/subtitles");
    QDir().mkpath(m_cacheDir);
    cleanCache();
}

QString Subtitles::cachePath(const QString &url) const
{
    return m_cacheDir + QLatin1Char('/')
            + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex())
            + QStringLiteral(".srt");
}

QString Subtitles::cachedFile(const QString &url) const
{
    const QString f = cachePath(url);
    return QFileInfo::exists(f) ? f : QString();
}

void Subtitles::cleanCache()
{
    // streamed videos only: keep a week
    const QDateTime limit = QDateTime::currentDateTime().addDays(-7);
    for (const QFileInfo &fi : QDir(m_cacheDir).entryInfoList(QDir::Files))
        if (fi.lastModified() < limit)
            QFile::remove(fi.absoluteFilePath());
}

void Subtitles::fetch(const QString &url, const QString &target)
{
    const QString scheme = QUrl(url).scheme();
    if (scheme != QLatin1String("https") && scheme != QLatin1String("http")) {
        emit failed(url);
        return;
    }
    const QString file = target.isEmpty() ? cachePath(url) : target;
    if (QFileInfo(file).size() > 0) {
        emit ready(url, file);
        return;
    }
    QNetworkRequest req{QUrl(url)};
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    req.setRawHeader("User-Agent", "Mattscheibe (Sailfish OS)");
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, url, file]() {
        reply->deleteLater();
        const QByteArray srt = reply->error() == QNetworkReply::NoError ? toSrt(reply->readAll()) : QByteArray();
        if (srt.isEmpty()) {
            qWarning() << "[mattscheibe] no subtitles from" << url << reply->errorString();
            emit failed(url);
            return;
        }
        QSaveFile out(file);
        if (!out.open(QIODevice::WriteOnly) || out.write(srt) != srt.size() || !out.commit()) {
            emit failed(url);
            return;
        }
        emit ready(url, file);
    });
}
