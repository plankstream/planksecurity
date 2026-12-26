// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "power.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QUdpSocket>

using namespace Qt::StringLiterals;

namespace
{
const QString Login = u"org.freedesktop.login1"_s;
const QString LoginPath = u"/org/freedesktop/login1"_s;
const QString LoginManager = u"org.freedesktop.login1.Manager"_s;
}

Power::Power(QObject *parent)
    : QObject(parent)
{
    QDBusConnection::systemBus().connect(Login, LoginPath, LoginManager, u"PrepareForSleep"_s, this, SLOT(onPrepareForSleep(bool)));
}

void Power::holdSleep(bool hold)
{
    m_hold = hold;
    if (hold) {
        takeLock();
    } else {
        releaseSleep();
    }
}

void Power::takeLock()
{
    if (m_lock.isValid()) {
        return;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(Login, LoginPath, LoginManager, u"Inhibit"_s);
    call << u"sleep"_s << u"PlankSecurity"_s << u"Putting the TV to standby"_s << u"delay"_s;
    const QDBusReply<QDBusUnixFileDescriptor> reply = QDBusConnection::systemBus().call(call);
    if (reply.isValid()) {
        m_lock = reply.value();
    } else {
        qWarning() << "Can't wait for the TV before sleeping:" << reply.error().message();
    }
}

void Power::releaseSleep()
{
    // Closing the descriptor lets sleep go on
    m_lock = QDBusUnixFileDescriptor();
}

void Power::onPrepareForSleep(bool sleeping)
{
    if (sleeping) {
        Q_EMIT goingToSleep();
        if (!m_hold) {
            releaseSleep();
        }
    } else {
        if (m_hold) {
            takeLock();
        }
        Q_EMIT wokeUp();
    }
}

bool Power::wakeOnLan(const QString &mac)
{
    static const QRegularExpression format(u"^([0-9A-Fa-f]{2})([:-]?[0-9A-Fa-f]{2}){5}$"_s);
    if (!format.match(mac.trimmed()).hasMatch()) {
        return false;
    }
    const QByteArray address = QByteArray::fromHex(mac.trimmed().remove(u':').remove(u'-').toLatin1());

    // Six 0xFF, then the address sixteen times
    QByteArray packet(6, char(0xFF));
    for (int i = 0; i < 16; ++i) {
        packet.append(address);
    }

    QList<QHostAddress> targets{QHostAddress::Broadcast};
    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        if (!(interface.flags() & QNetworkInterface::IsUp) || (interface.flags() & QNetworkInterface::IsLoopBack)) {
            continue;
        }
        for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
            if (!entry.broadcast().isNull() && !targets.contains(entry.broadcast())) {
                targets.append(entry.broadcast());
            }
        }
    }
    QUdpSocket socket;
    for (const QHostAddress &target : std::as_const(targets)) {
        socket.writeDatagram(packet, target, 9);
    }
    return true;
}

void Power::wakeScreen()
{
    // Counts as the person doing something, so the screens stay on for the idle time again
    QDBusMessage activity = QDBusMessage::createMethodCall(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s,
                                                           u"org.freedesktop.ScreenSaver"_s, u"SimulateUserActivity"_s);
    QDBusConnection::sessionBus().asyncCall(activity);
    // And turns the screens on, which activity alone may not do in Plasma
    if (!QProcess::startDetached(u"kscreen-doctor"_s, {u"--dpms"_s, u"on"_s})) {
        qWarning() << "Couldn't run kscreen-doctor to turn the screen on";
    }
}
