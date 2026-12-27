// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "overlay.h"

#include <LayerShellQt/Window>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QGuiApplication>
#include <QScreen>

using namespace Qt::StringLiterals;

Overlay::Overlay(QObject *parent)
    : QObject(parent)
{
}

void Overlay::place(QQuickWindow *window, int corner, int sizePercent, qreal aspect)
{
    QScreen *screen = QGuiApplication::primaryScreen();
    const QRect area = screen ? screen->geometry() : QRect(0, 0, 1920, 1080);
    const int height = area.height() * qBound(10, sizePercent, 80) / 100;
    const int width = qMin(area.width() / 2, int(height * (aspect > 0.2 ? aspect : 16.0 / 9.0)));
    placeSized(window, corner, width, height);
}

void Overlay::placeSized(QQuickWindow *window, int corner, int width, int height)
{
    if (!window) {
        return;
    }
    QScreen *screen = QGuiApplication::primaryScreen();
    const QRect area = screen ? screen->geometry() : QRect(0, 0, 1920, 1080);
    const int margin = area.height() * 3 / 100;
    const bool right = corner == 1 || corner == 3;
    const bool bottom = corner >= 2;
    window->resize(width, height);

    if (QGuiApplication::platformName().startsWith(u"wayland"_s)) {
        auto *layer = LayerShellQt::Window::get(window);
        layer->setScope(u"planksecurity"_s);
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        layer->setExclusiveZone(-1);
        layer->setActivateOnShow(false);
        layer->setAnchors(LayerShellQt::Window::Anchors((bottom ? LayerShellQt::Window::AnchorBottom : LayerShellQt::Window::AnchorTop)
                                                        | (right ? LayerShellQt::Window::AnchorRight : LayerShellQt::Window::AnchorLeft)));
        layer->setMargins(QMargins(margin, margin, margin, margin));
        if (screen) {
            layer->setScreen(screen);
        }
    } else {
        // X11: a frameless window that stays on top and doesn't take the focus
        window->setFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus | Qt::Tool);
        window->setPosition(right ? area.right() - width - margin : area.left() + margin, bottom ? area.bottom() - height - margin : area.top() + margin);
    }
}

void Overlay::wakeScreen()
{
    const QDBusMessage message = QDBusMessage::createMethodCall(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s, u"org.freedesktop.ScreenSaver"_s,
                                                                u"SimulateUserActivity"_s);
    QDBusConnection::sessionBus().asyncCall(message);
}
