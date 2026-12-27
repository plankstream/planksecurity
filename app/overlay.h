// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QQuickWindow>

// Puts a window in a corner of the screen, above everything, full-screen video included, without
// taking the keyboard or the remote: a layer like Plasma's own panels and notifications use.
class Overlay : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Overlay(QObject *parent = nullptr);

    // Sizes the window to a share of the screen's height, at the given width-to-height ratio, and puts it
    // in the corner: 0 top left, 1 top right, 2 bottom left, 3 bottom right. Called before it shows.
    Q_INVOKABLE void place(QQuickWindow *window, int corner, int sizePercent, qreal aspect);
    // The same, at a size of its own, in pixels
    Q_INVOKABLE void placeSized(QQuickWindow *window, int corner, int width, int height);

    // Wakes the screen if it dimmed or turned off for being idle, so the window is seen
    Q_INVOKABLE void wakeScreen();
};
