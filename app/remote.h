// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QObject>
#include <QQmlEngine>

// The background part's D-Bus name, io.github.plankstream.PlankSecurity, with Show() and TurnOnTv() at
// /Doorbell: the settings screen's "Show it now" and "Turn on the TV now" call them, and so can anything
// else, such as a shortcut.
class Remote : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.plankstream.PlankSecurity.Doorbell")
    QML_ELEMENT
    QML_SINGLETON

    // Whether the background part runs, as far as D-Bus knows
    Q_PROPERTY(bool backgroundRunning READ backgroundRunning NOTIFY backgroundRunningChanged)

public:
    explicit Remote(QObject *parent = nullptr);

    bool backgroundRunning() const;

    // Takes the name, in the background part; false when another has it
    Q_INVOKABLE bool listen();
    // Asks the background part to show the camera now; callback-free, as it shows there
    Q_INVOKABLE void showNow();
    // Asks the background part to turn the TV on now
    Q_INVOKABLE void turnOnTvNow();
    // Starts the background part if it isn't running
    Q_INVOKABLE void startBackground();

public Q_SLOTS:
    Q_SCRIPTABLE void Show();
    Q_SCRIPTABLE void TurnOnTv();

Q_SIGNALS:
    void showRequested();
    void turnOnTvRequested();
    void backgroundRunningChanged();

private:
    bool m_running = false;
};
