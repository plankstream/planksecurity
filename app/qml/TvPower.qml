// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

import io.github.plankstream.planksecurity

// Turns the TV on through Home Assistant when Plasma Bigscreen starts and when this computer wakes, and
// switches it to this computer's input; puts it to standby when this computer sleeps, if asked.
//
// A TV in standby doesn't listen for commands, so it's woken with Wake-on-LAN, sent both from here and
// through Home Assistant, again every few seconds until Home Assistant sees it on.
QtObject {
    id: tv

    // Set by the background part: whether it may act in this session at all
    property bool allowed: false

    readonly property bool chosen: allowed && Config.tvEntity.length > 0
    readonly property bool turnsOn: chosen && Config.tvTurnOn
    readonly property bool standsBy: chosen && Config.tvStandby
    // A button in Home Assistant that wakes this computer's screen and turns the TV on
    readonly property bool wakeChosen: allowed && Config.wakeButton.length > 0

    // While waking: tries so far
    property int attempts: 0
    readonly property int maxAttempts: 12
    property bool waking: false

    function turnOn(): void {
        if (!chosen) {
            return;
        }
        attempts = 0;
        waking = true;
        tryAgain.stop();
        tick();
    }

    function tick(): void {
        if (!waking) {
            return;
        }
        if (HomeAssistant.stateOf(Config.tvEntity) === "on") {
            switchInput();
            return;
        }
        if (attempts >= maxAttempts) {
            console.warn("The TV didn't turn on");
            waking = false;
            return;
        }
        attempts += 1;
        // Media players that can turn themselves on, and Wake-on-LAN for those that can't; refusals are fine
        HomeAssistant.callService("media_player", "turn_on", { entity_id: Config.tvEntity }, error => {});
        if (Config.tvMac.length > 0) {
            Power.wakeOnLan(Config.tvMac);
            HomeAssistant.callService("wake_on_lan", "send_magic_packet", { mac: Config.tvMac }, error => {});
        }
        tryAgain.restart();
    }

    // The TV is on: pick this computer's input, once it has settled enough to take keys
    function switchInput(): void {
        waking = false;
        tryAgain.stop();
        if (Config.tvInput > 0 && Config.tvRemote.length > 0) {
            inputKey.count = 0;
            inputKey.restart();
        }
    }

    function sendInputKey(): void {
        HomeAssistant.callService("remote", "send_command", { entity_id: Config.tvRemote, command: "KEY_HDMI" + Config.tvInput }, error => {
            if (error.length > 0) {
                console.warn("The TV didn't take the input key:", error);
            }
        });
    }

    // What Home Assistant knows of the TV's device: found once, then kept in the settings
    function findDetails(): void {
        if (!chosen || !HomeAssistant.connected || (Config.tvMac.length > 0 && Config.tvRemote.length > 0)) {
            return;
        }
        const entity = Config.tvEntity;
        HomeAssistant.deviceDetails(entity, (error, mac, remote) => {
            if (error.length > 0 || entity !== Config.tvEntity) {
                if (error.length > 0) {
                    console.warn("No details for the TV:", error);
                }
                return;
            }
            if (mac.length > 0) {
                Config.tvMac = mac;
            }
            if (remote.length > 0) {
                Config.tvRemote = remote;
            }
        });
    }

    function goingToSleep(): void {
        if (!standsBy || HomeAssistant.stateOf(Config.tvEntity) === "off") {
            Power.releaseSleep();
            return;
        }
        waking = false;
        tryAgain.stop();
        sleepLimit.restart();
        HomeAssistant.callService("media_player", "turn_off", { entity_id: Config.tvEntity }, error => {
            if (error.length > 0) {
                console.warn("The TV didn't go to standby:", error);
            }
            sleepLimit.stop();
            Power.releaseSleep();
        });
    }

    onStandsByChanged: Power.holdSleep(standsBy)
    onChosenChanged: findDetails()

    property Connections homeAssistant: Connections {
        target: HomeAssistant
        function onConnectedChanged(): void {
            tv.findDetails();
            tv.tick();
        }
        function onEntityChanged(entityId: string, state: string, previous: string): void {
            if (entityId === Config.tvEntity && state === "on") {
                tv.tick();
            }
            // A button's state is when it was last pressed; "" is the first report, when watching starts
            if (tv.wakeChosen && entityId === Config.wakeButton && previous !== "" && state !== previous
                    && state !== "unavailable" && state !== "unknown") {
                Power.wakeScreen();
                tv.turnOn();
            }
        }
    }
    property Connections config: Connections {
        target: Config
        function onChanged(): void {
            tv.findDetails();
        }
    }
    property Connections power: Connections {
        target: Power
        function onWokeUp(): void {
            if (tv.turnsOn) {
                // The network can take a few seconds to come back; tries carry on until then
                tv.turnOn();
            }
        }
        function onGoingToSleep(): void {
            tv.goingToSleep();
        }
    }
    property Connections remote: Connections {
        target: Remote
        function onTurnOnTvRequested(): void {
            tv.turnOn();
        }
    }

    property Timer tryAgain: Timer {
        interval: 5000
        onTriggered: tv.tick()
    }
    // A key now, and again in case the TV was still starting up and missed it
    property Timer inputKey: Timer {
        property int count: 0
        interval: 4000
        repeat: true
        onTriggered: {
            tv.sendInputKey();
            count += 1;
            if (count >= 2) {
                stop();
            }
        }
    }
    // Sleep isn't kept waiting for long
    property Timer sleepLimit: Timer {
        interval: 3000
        onTriggered: Power.releaseSleep()
    }

    // At login: once everything is loaded
    property Timer atStart: Timer {
        running: true
        interval: 0
        onTriggered: {
            Power.holdSleep(tv.standsBy);
            tv.findDetails();
            if (tv.turnsOn) {
                tv.turnOn();
            }
        }
    }
}
