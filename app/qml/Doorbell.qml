// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Window
import QtMultimedia

import org.kde.kirigami as Kirigami

import io.github.plankstream.planksecurity

// The background part: watches the doorbell in Home Assistant, and when it rings shows the camera in a
// corner, above whatever plays, without taking the remote. It goes away by itself after a while.
Window {
    id: root

    // Shows only where chosen: always in Plasma Bigscreen, in the desktop session if asked
    readonly property bool active: Config.enabled && sessionAllowed
    readonly property bool shown: visible
    property string error: ""
    // The camera's width to height, once the stream says; 16:9 until then
    property real aspect: 16 / 9

    function show(): void {
        if (Config.camera.length === 0 && Config.streamAddress.length === 0) {
            return;
        }
        Overlay.wakeScreen();
        hideTimer.restart();
        countdown.restart();
        if (visible) {
            return;
        }
        error = "";
        if (Config.streamAddress.length > 0) {
            play(Config.streamAddress);
        } else {
            HomeAssistant.cameraStream(Config.camera, (failure, url) => {
                if (failure.length > 0) {
                    console.warn("No camera stream:", failure);
                    root.error = failure;
                } else {
                    root.play(url);
                }
            });
        }
        Overlay.place(root, Config.corner, Config.size, aspect);
        visible = true;
    }

    function play(url: string): void {
        player.source = url;
        player.play();
    }

    function hide(): void {
        hideTimer.stop();
        player.stop();
        player.source = "";
        visible = false;
    }

    title: i18n("Doorbell")
    color: "black"
    visible: false
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus

    Component.onCompleted: {
        // One at a time: a second start leaves
        if (!Remote.listen()) {
            console.warn("PlankSecurity is running already");
            Qt.quit();
        }
    }

    // Shows only in Plasma Bigscreen, unless also wanted on the desktop
    readonly property bool sessionAllowed: Config.bigscreenSession || Config.alsoOnDesktop

    // Watch the doorbell while it can show, and the TV while it's turned on or off from here
    function updateWatch(): void {
        if (!HomeAssistant.signedIn) {
            HomeAssistant.watch([]);
            return;
        }
        const watched = [];
        if (root.active) {
            watched.push(Config.sensor);
        }
        if (tvPower.chosen) {
            watched.push(Config.tvEntity);
        }
        if (tvPower.wakeChosen) {
            watched.push(Config.wakeButton);
        }
        watched.push(...homeAssistantRemote.entityIds);
        watched.push(...messages.entityIds);
        HomeAssistant.watch(watched);
    }
    onActiveChanged: updateWatch()

    TvPower {
        id: tvPower
        allowed: root.sessionAllowed
        onChosenChanged: root.updateWatch()
        onWakeChosenChanged: root.updateWatch()
    }

    HomeAssistantRemote {
        id: homeAssistantRemote
        allowed: root.sessionAllowed
        onEntityIdsChanged: root.updateWatch()
    }

    Messages {
        id: messages
        allowed: root.sessionAllowed
        onEntityIdsChanged: root.updateWatch()
    }
    Connections {
        target: Config
        function onChanged(): void {
            root.updateWatch();
            if (!root.active) {
                root.hide();
            } else if (root.visible) {
                Overlay.place(root, Config.corner, Config.size, root.aspect);
            }
        }
    }
    Connections {
        target: HomeAssistant
        function onAccountChanged(): void {
            root.updateWatch();
        }
        // A ring: a sensor turning on, or for an event entity, any new event
        function onEntityChanged(entityId: string, state: string, previous: string): void {
            if (entityId !== Config.sensor || !root.active || state === "unavailable" || state === "unknown") {
                return;
            }
            const isEvent = entityId.startsWith("event.");
            if (isEvent ? state !== previous : (state === "on" && previous !== "on")) {
                root.show();
            }
        }
    }
    Connections {
        target: Remote
        function onShowRequested(): void {
            root.show();
        }
    }
    Component.onDestruction: HomeAssistant.watch([])
    Timer {
        // Started once everything is loaded
        running: true
        interval: 0
        onTriggered: root.updateWatch()
    }

    Timer {
        id: hideTimer
        interval: Config.seconds * 1000
        onTriggered: root.hide()
    }

    MediaPlayer {
        id: player
        videoOutput: video
        audioOutput: AudioOutput {
            muted: !Config.sound
        }
        // Cameras: start as soon as there's a picture, rather than building up a buffer
        playbackOptions.playbackIntent: PlaybackOptions.LowLatencyStreaming

        onErrorOccurred: (code, message) => {
            console.warn("Camera stream failed:", message);
            root.error = message;
        }
        onMetaDataChanged: {
            const size = metaData.value(MediaMetaData.Resolution);
            if (size && size.width > 0 && size.height > 0) {
                const aspect = size.width / size.height;
                if (Math.abs(aspect - root.aspect) > 0.01) {
                    root.aspect = aspect;
                    Overlay.place(root, Config.corner, Config.size, aspect);
                }
            }
        }
    }

    VideoOutput {
        id: video
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectFit
    }

    // Until the picture comes, or when it can't
    Column {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 2
        spacing: Kirigami.Units.largeSpacing
        visible: player.mediaStatus !== MediaPlayer.BufferedMedia || root.error.length > 0

        Kirigami.Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Kirigami.Units.iconSizes.huge
            height: width
            source: "io.github.plankstream.PlankSecurity"
            fallback: "camera-web"
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: "white"
            font.pixelSize: Math.max(16, root.height / 18)
            text: root.error.length > 0 ? i18n("The camera can't be shown: %1", root.error) : i18n("Someone's at the door…")
        }
    }

    // What it is, and how long it stays
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: Kirigami.Units.largeSpacing
        width: label.implicitWidth + Kirigami.Units.largeSpacing * 2
        height: label.implicitHeight + Kirigami.Units.smallSpacing * 2
        radius: height / 2
        color: Qt.rgba(0, 0, 0, 0.6)

        Text {
            id: label
            anchors.centerIn: parent
            color: "white"
            font.pixelSize: Math.max(14, root.height / 22)
            font.weight: Font.DemiBold
            text: i18n("Doorbell")
        }
    }
    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        height: Math.max(5, root.height / 70)
        color: Kirigami.Theme.highlightColor
        width: parent.width
        visible: root.visible

        // Shrinks to nothing as the time runs out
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

    // A border, so it stands apart from the video behind it
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: Math.max(2, root.height / 200)
        border.color: Qt.rgba(1, 1, 1, 0.5)
    }
}
