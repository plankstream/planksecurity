// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

import io.github.plankstream.planksecurity

// The remote control from Home Assistant: a Button helper for each key, input_button.tv_remote_up and so
// on, and a press of one presses that key here, so a dashboard can move around Plasma Bigscreen.
QtObject {
    id: remote

    // Set by the background part: whether it may act in this session at all
    property bool allowed: false

    readonly property bool active: allowed && Config.homeAssistantRemote
    // Entity id → key
    readonly property var buttons: {
        const found = {};
        for (const key of Keys.names()) {
            found["input_button." + Config.remotePrefix + "_" + key] = key;
        }
        return found;
    }
    readonly property var entityIds: active ? Object.keys(buttons) : []

    property Connections homeAssistant: Connections {
        target: HomeAssistant
        function onEntityChanged(entityId: string, state: string, previous: string): void {
            const key = remote.buttons[entityId];
            // A button's state is when it was last pressed; "" is the first report, when watching starts
            if (!remote.active || key === undefined || previous === "" || state === previous
                    || state === "unavailable" || state === "unknown") {
                return;
            }
            if (!Keys.press(key)) {
                console.warn("Couldn't press", key);
            }
        }
    }
}
