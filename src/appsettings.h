#ifndef APPSETTINGS_H
#define APPSETTINGS_H

// Settings in a file in the app's own config folder, like in all of our apps
// (github/CLAUDE.md, "Folders"): ~/.config/io.github.trullof/<app>/<app>.conf.
// Used in QML like Nemo's ConfigurationGroup: the properties declared on the
// object are the settings, read at start and written on every change.
// dconfPath names the old dconf place; its values move into the file once.
//
// The master copy is in harbour-flimmer; Mattscheibe and Klangfaenger have
// identical copies.

#include <QHash>
#include <QObject>
#include <QQmlParserStatus>
#include <QString>

class QSettings;

class AppSettings : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QString dconfPath READ dconfPath WRITE setDconfPath)

public:
    explicit AppSettings(QObject* parent = nullptr);

    QString dconfPath() const { return m_dconfPath; }
    void setDconfPath(const QString& path) { m_dconfPath = path; }

    static QString fileName();

    void classBegin() override {}
    void componentComplete() override;

private slots:
    void save();

private:
    void moveFromDconf();

    QSettings* m_settings = nullptr;
    QString m_dconfPath;
    QHash<int, int> m_propertyOfSignal; // notify signal index -> property index
};

#endif
