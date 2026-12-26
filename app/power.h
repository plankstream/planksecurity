// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QDBusUnixFileDescriptor>
#include <QObject>
#include <QQmlEngine>

// This computer going to sleep and waking, from logind, and the Wake-on-LAN signal that turns a TV on
// over the home network.
class Power : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Power(QObject *parent = nullptr);

    // While held, going to sleep waits (a few seconds at most) until releaseSleep(), so the TV can be
    // told to go to standby first
    Q_INVOKABLE void holdSleep(bool hold);
    Q_INVOKABLE void releaseSleep();

    // Sends the Wake-on-LAN signal for this network address, such as d4:9d:c0:89:8d:ea, to every local network;
    // false when the address isn't one
    Q_INVOKABLE bool wakeOnLan(const QString &mac);

    // Turns the screens back on after they were turned off for being idle, as a key press would
    Q_INVOKABLE void wakeScreen();

Q_SIGNALS:
    // Going to sleep: call releaseSleep() when done, if sleep was held
    void goingToSleep();
    void wokeUp();

private Q_SLOTS:
    void onPrepareForSleep(bool sleeping);

private:
    void takeLock();

    bool m_hold = false;
    QDBusUnixFileDescriptor m_lock;
};
