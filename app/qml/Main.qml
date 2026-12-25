// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

import org.kde.bigscreen.ui as BigscreenUI

import io.github.plankstream.planksecurity

// The settings, for the remote: sign in to Home Assistant, pick the doorbell and camera, and how it shows
BigscreenUI.ApplicationWindow {
    id: root

    width: 1280
    height: 720
    minimumWidth: 600
    minimumHeight: 500
    visible: true
    title: i18n("PlankSecurity")

    readonly property Component signInPageComponent: SignInPage {}

    readonly property list<BigscreenUI.Page> pages: [
        SettingsPage { id: settingsPage }
    ]
    initialPage: settingsPage

    // The part that shows the camera runs in the background; make sure it does
    Component.onCompleted: Remote.startBackground()
}
