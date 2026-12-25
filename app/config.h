// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QSettings>

// The choices, in ~/.config/planksecurityrc. Both the settings screen and the part running in the
// background use them; each sees the other's changes, as the file is watched.
class Config : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Whether the doorbell camera shows at all
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    // Shows in the desktop session too, not only in Plasma Bigscreen
    Q_PROPERTY(bool alsoOnDesktop READ alsoOnDesktop WRITE setAlsoOnDesktop NOTIFY changed)
    // The Home Assistant entity that turns on when someone rings, such as binary_sensor.front_door_visitor
    Q_PROPERTY(QString sensor READ sensor WRITE setSensor NOTIFY changed)
    // The Home Assistant camera to show, such as camera.front_door
    Q_PROPERTY(QString camera READ camera WRITE setCamera NOTIFY changed)
    // A stream to play instead of Home Assistant's, such as Frigate's rtsp://frigate:8554/front_door: faster to start
    Q_PROPERTY(QString streamAddress READ streamAddress WRITE setStreamAddress NOTIFY changed)
    // 0 top left, 1 top right, 2 bottom left, 3 bottom right
    Q_PROPERTY(int corner READ corner WRITE setCorner NOTIFY changed)
    // Height as a percentage of the screen's
    Q_PROPERTY(int size READ size WRITE setSize NOTIFY changed)
    // How long it stays up
    Q_PROPERTY(int seconds READ seconds WRITE setSeconds NOTIFY changed)
    // Plays the camera's sound
    Q_PROPERTY(bool sound READ sound WRITE setSound NOTIFY changed)
    // Whether this is Plasma Bigscreen
    Q_PROPERTY(bool bigscreenSession READ bigscreenSession CONSTANT)

public:
    explicit Config(QObject *parent = nullptr);

    bool enabled() const;
    void setEnabled(bool value);
    bool alsoOnDesktop() const;
    void setAlsoOnDesktop(bool value);
    QString sensor() const;
    void setSensor(const QString &value);
    QString camera() const;
    void setCamera(const QString &value);
    QString streamAddress() const;
    void setStreamAddress(const QString &value);
    int corner() const;
    void setCorner(int value);
    int size() const;
    void setSize(int value);
    int seconds() const;
    void setSeconds(int value);
    bool sound() const;
    void setSound(bool value);
    bool bigscreenSession() const;

Q_SIGNALS:
    void changed();

private:
    QVariant value(const QString &key, const QVariant &fallback) const;
    void setValue(const QString &key, const QVariant &value);
    void watch();

    QSettings m_settings;
    QFileSystemWatcher m_watcher;
};
