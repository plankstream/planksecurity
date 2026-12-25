// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "config.h"

#include <QFileInfo>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace
{
QString configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/planksecurityrc"_s;
}
}

Config::Config(QObject *parent)
    : QObject(parent)
    , m_settings(configPath(), QSettings::IniFormat)
{
    // The file is replaced rather than written in place, so it's watched again after each change
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        watch();
        m_settings.sync();
        Q_EMIT changed();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (QFileInfo::exists(configPath())) {
            watch();
            m_settings.sync();
            Q_EMIT changed();
        }
    });
    watch();
}

void Config::watch()
{
    const QString path = configPath();
    const QString folder = QFileInfo(path).path();
    if (QFileInfo::exists(path)) {
        if (!m_watcher.files().contains(path)) {
            m_watcher.addPath(path);
        }
        if (m_watcher.directories().contains(folder)) {
            m_watcher.removePath(folder);
        }
    } else if (!m_watcher.directories().contains(folder)) {
        m_watcher.addPath(folder);
    }
}

QVariant Config::value(const QString &key, const QVariant &fallback) const
{
    return m_settings.value(key, fallback);
}

void Config::setValue(const QString &key, const QVariant &value)
{
    if (m_settings.value(key) == value) {
        return;
    }
    m_settings.setValue(key, value);
    m_settings.sync();
    watch();
    Q_EMIT changed();
}

bool Config::enabled() const
{
    return value(u"Doorbell/Enabled"_s, true).toBool();
}

void Config::setEnabled(bool value)
{
    setValue(u"Doorbell/Enabled"_s, value);
}

bool Config::alsoOnDesktop() const
{
    return value(u"Doorbell/AlsoOnDesktop"_s, false).toBool();
}

void Config::setAlsoOnDesktop(bool value)
{
    setValue(u"Doorbell/AlsoOnDesktop"_s, value);
}

QString Config::sensor() const
{
    return value(u"Doorbell/Sensor"_s, QString()).toString();
}

void Config::setSensor(const QString &value)
{
    setValue(u"Doorbell/Sensor"_s, value);
}

QString Config::camera() const
{
    return value(u"Doorbell/Camera"_s, QString()).toString();
}

void Config::setCamera(const QString &value)
{
    setValue(u"Doorbell/Camera"_s, value);
}

QString Config::streamAddress() const
{
    return value(u"Doorbell/StreamAddress"_s, QString()).toString();
}

void Config::setStreamAddress(const QString &value)
{
    setValue(u"Doorbell/StreamAddress"_s, value.trimmed());
}

int Config::corner() const
{
    return qBound(0, value(u"Window/Corner"_s, 3).toInt(), 3);
}

void Config::setCorner(int value)
{
    setValue(u"Window/Corner"_s, value);
}

int Config::size() const
{
    return qBound(15, value(u"Window/Size"_s, 33).toInt(), 60);
}

void Config::setSize(int value)
{
    setValue(u"Window/Size"_s, value);
}

int Config::seconds() const
{
    return qBound(10, value(u"Window/Seconds"_s, 45).toInt(), 600);
}

void Config::setSeconds(int value)
{
    setValue(u"Window/Seconds"_s, value);
}

bool Config::sound() const
{
    return value(u"Window/Sound"_s, false).toBool();
}

void Config::setSound(bool value)
{
    setValue(u"Window/Sound"_s, value);
}

bool Config::bigscreenSession() const
{
    return qEnvironmentVariable("PLASMA_PLATFORM").contains(u"mediacenter"_s);
}
