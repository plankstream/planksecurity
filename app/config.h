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
    // The TV this computer is plugged into, a Home Assistant media player such as media_player.living_room_tv
    Q_PROPERTY(QString tvEntity READ tvEntity WRITE setTvEntity NOTIFY changed)
    // Turns the TV on when Plasma Bigscreen starts and when this computer wakes
    Q_PROPERTY(bool tvTurnOn READ tvTurnOn WRITE setTvTurnOn NOTIFY changed)
    // The input to switch the TV to once it's on: 0 leaves it, 1 to 4 are HDMI 1 to 4
    Q_PROPERTY(int tvInput READ tvInput WRITE setTvInput NOTIFY changed)
    // Puts the TV to standby when this computer goes to sleep
    Q_PROPERTY(bool tvStandby READ tvStandby WRITE setTvStandby NOTIFY changed)
    // Found in Home Assistant for the chosen TV: its network address, for Wake-on-LAN, and its remote entity
    Q_PROPERTY(QString tvMac READ tvMac WRITE setTvMac NOTIFY changed)
    Q_PROPERTY(QString tvRemote READ tvRemote WRITE setTvRemote NOTIFY changed)
    // A button in Home Assistant (input_button or button) that, when pressed, wakes this computer's screen
    // and turns the TV on; empty for none
    Q_PROPERTY(QString wakeButton READ wakeButton WRITE setWakeButton NOTIFY changed)
    // Buttons in Home Assistant, input_button.<prefix>_up and so on, press this computer's keys like a remote
    Q_PROPERTY(bool homeAssistantRemote READ homeAssistantRemote WRITE setHomeAssistantRemote NOTIFY changed)
    Q_PROPERTY(QString remotePrefix READ remotePrefix WRITE setRemotePrefix NOTIFY changed)
    // A Text helper in Home Assistant, input_text.<name>: what's put in it shows on the TV as a message
    Q_PROPERTY(bool messages READ messages WRITE setMessages NOTIFY changed)
    Q_PROPERTY(QString messageHelper READ messageHelper WRITE setMessageHelper NOTIFY changed)
    // input_text.<messageHelper>
    Q_PROPERTY(QString messageEntity READ messageEntity NOTIFY changed)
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
    QString tvEntity() const;
    void setTvEntity(const QString &value);
    bool tvTurnOn() const;
    void setTvTurnOn(bool value);
    int tvInput() const;
    void setTvInput(int value);
    bool tvStandby() const;
    void setTvStandby(bool value);
    QString tvMac() const;
    void setTvMac(const QString &value);
    QString tvRemote() const;
    void setTvRemote(const QString &value);
    QString wakeButton() const;
    void setWakeButton(const QString &value);
    bool homeAssistantRemote() const;
    void setHomeAssistantRemote(bool value);
    QString remotePrefix() const;
    void setRemotePrefix(const QString &value);
    bool messages() const;
    void setMessages(bool value);
    QString messageHelper() const;
    void setMessageHelper(const QString &value);
    QString messageEntity() const;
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
