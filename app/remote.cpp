// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "remote.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusServiceWatcher>
#include <QProcess>

using namespace Qt::StringLiterals;

namespace
{
const QString Service = u"io.github.plankstream.PlankSecurity"_s;
const QString Path = u"/Doorbell"_s;
}

Remote::Remote(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    m_running = bus.interface() && bus.interface()->isServiceRegistered(Service);
    auto *watcher = new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &owner) {
        const bool running = !owner.isEmpty();
        if (running != m_running) {
            m_running = running;
            Q_EMIT backgroundRunningChanged();
        }
    });
}

bool Remote::backgroundRunning() const
{
    return m_running;
}

bool Remote::listen()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerService(Service)) {
        return false;
    }
    return bus.registerObject(Path, this, QDBusConnection::ExportScriptableSlots);
}

void Remote::showNow()
{
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(Service, Path, u"io.github.plankstream.PlankSecurity.Doorbell"_s, u"Show"_s));
}

void Remote::turnOnTvNow()
{
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(Service, Path, u"io.github.plankstream.PlankSecurity.Doorbell"_s, u"TurnOnTv"_s));
}

void Remote::startBackground()
{
    if (!m_running) {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {u"--background"_s});
    }
}

void Remote::Show()
{
    Q_EMIT showRequested();
}

void Remote::TurnOnTv()
{
    Q_EMIT turnOnTvRequested();
}
