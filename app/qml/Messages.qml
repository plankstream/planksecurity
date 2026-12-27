// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Window

import org.kde.kirigami as Kirigami

import io.github.plankstream.planksecurity

// Messages from Home Assistant: what's put in a Text helper, input_text.tv_message, shows in a corner of the
// TV for a few seconds, over whatever plays and without taking the remote. The helper is emptied once it
// shows, so the same message can come again.
Window {
    id: root

    // Set by the background part: whether it may show in this session at all
    property bool allowed: false

    readonly property bool active: allowed && Config.messages
    readonly property var entityIds: active ? [Config.messageEntity] : []
    property string message: ""

    // A message put in while this computer was off or starting, if it's this recent, still shows
    readonly property int recentSeconds: 120

    function showMessage(text: string): void {
        message = text;
        const screenWidth = Screen.width > 0 ? Screen.width : 1920;
        width = Math.round(screenWidth * 0.36);
        // The column sizes itself a moment later on its own; it's needed now
        column.forceLayout();
        height = Math.ceil(content.implicitHeight);
        // Above or below the doorbell camera's corner, on the same side, so the two don't cover each other
        Overlay.placeSized(root, Config.corner ^ 2, width, height);
        hideTimer.interval = Math.min(20000, 6000 + text.length * 60);
        hideTimer.restart();
        countdown.restart();
        visible = true;
    }

    function hide(): void {
        hideTimer.stop();
        visible = false;
    }

    function clear(entityId: string): void {
        HomeAssistant.callService("input_text", "set_value", { entity_id: entityId, value: "" });
    }

    function isMessage(state: string): bool {
        return state.trim().length > 0 && state !== "unknown" && state !== "unavailable";
    }

    // A window of its own: declared in the doorbell's, it would otherwise wait for that to show
    transientParent: null
    title: i18n("Message")
    color: "transparent"
    visible: false
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus

    onActiveChanged: {
        if (!active) {
            hide();
        }
    }

    Connections {
        target: HomeAssistant
        function onEntityChanged(entityId: string, state: string, previous: string): void {
            if (!root.active || entityId !== Config.messageEntity || !root.isMessage(state)) {
                return;
            }
            root.showMessage(state.trim());
            root.clear(entityId);
        }
        // Left in the helper from before: shown only if it's new, and emptied either way
        function onEntityLoaded(entityId: string, state: string, lastChanged: real): void {
            if (!root.active || entityId !== Config.messageEntity || !root.isMessage(state)) {
                return;
            }
            if (Date.now() / 1000 - lastChanged < root.recentSeconds) {
                root.showMessage(state.trim());
            }
            root.clear(entityId);
        }
    }

    Timer {
        id: hideTimer
        onTriggered: root.hide()
    }

    Rectangle {
        id: content

        readonly property real padding: Kirigami.Units.gridUnit * 1.2

        width: root.width
        implicitHeight: column.implicitHeight + padding * 2
        height: root.height
        radius: Kirigami.Units.cornerRadius * 3
        color: Qt.rgba(0.08, 0.08, 0.1, 0.88)
        border.width: 2
        border.color: Qt.rgba(1, 1, 1, 0.35)
        clip: true

        Column {
            id: column
            x: content.padding
            y: content.padding
            width: parent.width - content.padding * 2
            spacing: Kirigami.Units.smallSpacing

            Text {
                width: parent.width
                color: Qt.rgba(1, 1, 1, 0.7)
                font.pixelSize: Math.max(16, (Screen.height > 0 ? Screen.height : 1080) / 40)
                font.weight: Font.DemiBold
                text: i18n("Home Assistant")
            }
            Text {
                width: parent.width
                color: "white"
                wrapMode: Text.Wrap
                maximumLineCount: 6
                elide: Text.ElideRight
                font.pixelSize: Math.max(22, (Screen.height > 0 ? Screen.height : 1080) / 24)
                text: root.message
            }
        }

        // Shrinks to nothing as the time runs out
        Rectangle {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.leftMargin: parent.radius
            width: parent.width - parent.radius * 2
            height: Math.max(4, (Screen.height > 0 ? Screen.height : 1080) / 220)
            radius: height / 2
            color: Kirigami.Theme.highlightColor
            transform: Scale {
                id: countdownScale
                origin.x: 0
            }
            NumberAnimation {
                id: countdown
                target: countdownScale
                property: "xScale"
                from: 1
                to: 0
                duration: hideTimer.interval
            }
        }
    }
}
