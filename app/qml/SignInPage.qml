// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

import org.kde.kirigami as Kirigami
import org.kde.bigscreen.ui as BigscreenUI

import io.github.plankstream.planksecurity

// Signing in to Home Assistant: its address, then a user name and password (and a code, with two-step
// sign-in), or a long-lived access token
BigscreenUI.ScrollablePage {
    id: root

    readonly property T.StackView stack: T.StackView.view
    property bool busy: false
    property bool needsCode: false
    property bool withToken: false
    property string error: ""

    function finished(failure: string, code: bool): void {
        busy = false;
        error = failure;
        needsCode = code;
        if (failure.length === 0 && !code) {
            stack.pop();
        } else if (code) {
            codeField.forceActiveFocus();
        }
    }

    function submit(): void {
        if (busy) {
            return;
        }
        busy = true;
        error = "";
        if (needsCode) {
            HomeAssistant.submitCode(codeField.text, finished);
        } else if (withToken) {
            HomeAssistant.useToken(addressField.text, tokenField.text, failure => finished(failure, false));
        } else {
            HomeAssistant.signIn(addressField.text, userField.text, passwordField.text, finished);
        }
    }

    background: BigscreenUI.AmbientBackground {}

    BigscreenUI.BackHandler.enabled: visible
    BigscreenUI.BackHandler.onActivated: root.stack.pop()

    T.StackView.onActivated: addressField.forceActiveFocus()

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        BigscreenUI.KeyNavigationGroup.orientation: Qt.Vertical

        BigscreenUI.Label {
            Layout.fillWidth: true
            text: i18n("Sign in to Home Assistant")
            type: BigscreenUI.Label.Section
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            text: root.withToken
                ? i18n("Make a long-lived access token in Home Assistant, under your profile's Security tab, and type it here.")
                : i18n("Use a Home Assistant user. Its password is never kept on this computer, only a token that you can remove in Home Assistant, under your profile's Security tab.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
        }

        BigscreenUI.TextField {
            id: addressField
            Layout.fillWidth: true
            enabled: !root.needsCode
            placeholderText: i18n("Address, such as 192.168.1.10 or homeassistant.local")
            text: HomeAssistant.address
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
            onAccepted: (root.withToken ? tokenField : userField).forceActiveFocus()
        }
        BigscreenUI.TextField {
            id: userField
            Layout.fillWidth: true
            visible: !root.withToken
            enabled: !root.needsCode
            placeholderText: i18n("User name")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onAccepted: passwordField.forceActiveFocus()
        }
        BigscreenUI.TextField {
            id: passwordField
            Layout.fillWidth: true
            visible: !root.withToken
            enabled: !root.needsCode
            placeholderText: i18n("Password")
            echoMode: TextInput.Password
            onAccepted: root.submit()
        }
        BigscreenUI.TextField {
            id: codeField
            Layout.fillWidth: true
            visible: root.needsCode
            placeholderText: i18n("Code from your authenticator app")
            inputMethodHints: Qt.ImhDigitsOnly
            onAccepted: root.submit()
        }
        BigscreenUI.TextField {
            id: tokenField
            Layout.fillWidth: true
            visible: root.withToken
            placeholderText: i18n("Long-lived access token")
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            onAccepted: root.submit()
        }

        RowLayout {
            spacing: Kirigami.Units.largeSpacing

            BigscreenUI.KeyNavigationGroup.orientation: Qt.Horizontal

            BigscreenUI.Button {
                enabled: !root.busy
                icon.name: "dialog-ok"
                text: root.needsCode ? i18n("Confirm") : i18n("Sign in")
                onClicked: root.submit()
            }
            BigscreenUI.Button {
                visible: !root.needsCode
                enabled: !root.busy
                icon.name: root.withToken ? "user-identity" : "password-copy"
                text: root.withToken ? i18n("Use a user name instead") : i18n("Use an access token instead")
                onClicked: {
                    root.withToken = !root.withToken;
                    root.error = "";
                }
            }
            BigscreenUI.Button {
                visible: HomeAssistant.signedIn && !root.needsCode
                enabled: !root.busy
                icon.name: "system-log-out"
                text: i18n("Sign out")
                onClicked: {
                    HomeAssistant.signOut();
                    root.stack.pop();
                }
            }
            BigscreenUI.BusyIndicator {
                visible: root.busy
                running: visible
            }
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            visible: root.error.length > 0
            text: root.error
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.Wrap
        }
    }
}
