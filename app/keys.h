// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QObject>
#include <QQmlEngine>

struct wl_event_queue;
struct org_kde_kwin_fake_input;

// Presses keys on this computer as if from a keyboard or remote, through KWin's fake input, so Home
// Assistant can move around Plasma Bigscreen. Only in a Plasma Wayland session.
class Keys : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Keys(QObject *parent = nullptr);
    ~Keys() override;

    // The keys there are: up, down, left, right, ok, back, home and play_pause
    Q_INVOKABLE static QStringList names();
    // Presses and releases one; false when the key is unknown or keys can't be sent here
    Q_INVOKABLE bool press(const QString &name);

    // Called by Wayland when the compositor lists what it offers
    void offered(void *registry, quint32 name, const char *interface, quint32 version);

private:
    bool connectInput();

    wl_event_queue *m_queue = nullptr;
    org_kde_kwin_fake_input *m_input = nullptr;
};
