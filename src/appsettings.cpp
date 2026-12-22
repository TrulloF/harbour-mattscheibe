#include "appsettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMetaProperty>
#include <QSettings>
#include <QStandardPaths>
#include <mgconfitem.h>

AppSettings::AppSettings(QObject* parent)
    : QObject(parent)
{
}

QString AppSettings::fileName()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(dir);
    return dir + QLatin1Char('/') + QCoreApplication::applicationName() + QStringLiteral(".conf");
}

void AppSettings::componentComplete()
{
    const bool fresh = !QFileInfo::exists(fileName());
    m_settings = new QSettings(fileName(), QSettings::IniFormat, this);
    if (fresh && !m_dconfPath.isEmpty())
        moveFromDconf();

    const QMetaObject* mo = metaObject();
    const int slot = mo->indexOfSlot("save()");
    for (int i = AppSettings::staticMetaObject.propertyCount(); i < mo->propertyCount(); ++i) {
        const QMetaProperty p = mo->property(i);
        const QString key = QString::fromLatin1(p.name());
        if (m_settings->contains(key)) {
            // the ini file has no types: "true", "10", "0.5" become the property's type
            QVariant v = m_settings->value(key);
            if (v.convert(p.userType()))
                p.write(this, v);
        }
        if (p.hasNotifySignal()) {
            m_propertyOfSignal.insert(p.notifySignalIndex(), i);
            QMetaObject::connect(this, p.notifySignalIndex(), this, slot);
        }
    }
}

void AppSettings::save()
{
    const int index = m_propertyOfSignal.value(senderSignalIndex(), -1);
    if (index < 0 || !m_settings)
        return;
    const QMetaProperty p = metaObject()->property(index);
    m_settings->setValue(QString::fromLatin1(p.name()), p.read(this));
    m_settings->sync();
}

// Once, when the file does not exist yet: copy what is set in dconf, then
// clear it there, so the settings live in one place only.
void AppSettings::moveFromDconf()
{
    const QMetaObject* mo = metaObject();
    QList<MGConfItem*> moved;
    for (int i = AppSettings::staticMetaObject.propertyCount(); i < mo->propertyCount(); ++i) {
        const QString key = QString::fromLatin1(mo->property(i).name());
        MGConfItem* item = new MGConfItem(m_dconfPath + QLatin1Char('/') + key, this);
        const QVariant v = item->value();
        if (v.isValid()) {
            m_settings->setValue(key, v);
            moved << item;
        } else {
            delete item;
        }
    }
    m_settings->sync();
    if (m_settings->status() == QSettings::NoError) {
        for (MGConfItem* item : moved)
            item->unset();
        if (!moved.isEmpty())
            moved.first()->sync(); // writes everything pending to dconf
    }
    qDeleteAll(moved);
}
