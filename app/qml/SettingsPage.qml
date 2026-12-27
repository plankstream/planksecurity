// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

import org.kde.kirigami as Kirigami
import org.kde.bigscreen.ui as BigscreenUI

import io.github.plankstream.planksecurity

BigscreenUI.ScrollablePage {
    id: root

    readonly property T.ApplicationWindow window: T.ApplicationWindow.window

    // From Home Assistant: [{ id, name, state }]
    property var sensors: []
    property var cameras: []
    property var players: []
    property var buttons: []
    property var texts: []
    property bool textsLoaded: false

    // The remote's buttons in Home Assistant: making the missing ones
    readonly property var remoteKeys: [
        { key: "up", label: "Up", icon: "mdi:arrow-up-bold" },
        { key: "down", label: "Down", icon: "mdi:arrow-down-bold" },
        { key: "left", label: "Left", icon: "mdi:arrow-left-bold" },
        { key: "right", label: "Right", icon: "mdi:arrow-right-bold" },
        { key: "ok", label: "OK", icon: "mdi:circle-medium" },
        { key: "back", label: "Back", icon: "mdi:arrow-u-left-top" },
        { key: "home", label: "Home", icon: "mdi:home" },
        { key: "play_pause", label: "Play/Pause", icon: "mdi:play-pause" },
    ]
    readonly property var missingRemoteKeys: remoteKeys.filter(item =>
        !buttons.some(button => button.id === "input_button." + Config.remotePrefix + "_" + item.key))
    property bool makingButtons: false
    property string remoteProblem: ""

    function makeRemoteButtons(): void {
        remoteProblem = "";
        makingButtons = true;
        if (HomeAssistant.connected) {
            createNextButton();
        } else {
            // Making helpers needs the live connection, which opens while something is watched
            HomeAssistant.watch(["input_button." + Config.remotePrefix + "_up"]);
        }
    }

    function createNextButton(): void {
        const item = missingRemoteKeys[0];
        if (item === undefined) {
            makingButtons = false;
            return;
        }
        // Home Assistant makes the entity id from the name, so the name follows the prefix, in English
        const words = Config.remotePrefix === "tv_remote" ? "TV remote" : Config.remotePrefix.replace(/_/g, " ");
        HomeAssistant.createButton(words + " " + item.label, item.icon, (error, entityId) => {
            if (error.length > 0) {
                root.remoteProblem = error;
                root.makingButtons = false;
                return;
            }
            root.buttons = root.buttons.concat([{ id: entityId, name: words + " " + item.label }]);
            root.createNextButton();
        });
    }

    // The Text helper for messages: making it when it's missing
    readonly property bool messageHelperMissing: !texts.some(item => item.id === Config.messageEntity)
    property bool makingText: false
    property string messageProblem: ""
    property string messageSent: ""

    function makeMessageHelper(): void {
        messageProblem = "";
        makingText = true;
        if (HomeAssistant.connected) {
            createMessageHelper();
        } else {
            HomeAssistant.watch([Config.messageEntity]);
        }
    }

    function createMessageHelper(): void {
        // Home Assistant makes the entity id from the name
        const name = Config.messageHelper === "tv_message" ? "TV message" : Config.messageHelper.replace(/_/g, " ");
        HomeAssistant.createText(name, "mdi:message-text", (error, entityId) => {
            root.makingText = false;
            if (error.length > 0) {
                root.messageProblem = error;
                return;
            }
            root.texts = root.texts.concat([{ id: entityId, name: name }]);
        });
    }

    function sendTestMessage(): void {
        messageSent = "";
        HomeAssistant.callService("input_text", "set_value",
            { entity_id: Config.messageEntity, value: i18n("This is how a message from Home Assistant looks.") },
            error => root.messageSent = error.length > 0 ? i18n("Couldn't send it: %1", error) : i18n("Sent. It shows in a moment."));
    }

    Connections {
        target: HomeAssistant
        function onConnectedChanged(): void {
            if (root.makingText && HomeAssistant.connected) {
                root.createMessageHelper();
            } else if (root.makingText && HomeAssistant.problem.length > 0) {
                root.messageProblem = HomeAssistant.problem;
                root.makingText = false;
            }
            if (root.makingButtons && HomeAssistant.connected) {
                root.createNextButton();
            } else if (root.makingButtons && HomeAssistant.problem.length > 0) {
                root.remoteProblem = HomeAssistant.problem;
                root.makingButtons = false;
            }
        }
    }
    property string loadError: ""

    // Doorbell-like entities first, then the rest
    function sortDoorbellsFirst(list: var): var {
        const likely = item => /doorbell|visitor|ring|bell|ding|press/i.test(item.id + " " + item.name);
        return list.filter(likely).concat(list.filter(item => !likely(item)));
    }

    function load(): void {
        if (!HomeAssistant.signedIn) {
            sensors = [];
            cameras = [];
            players = [];
            buttons = [];
            texts = [];
            textsLoaded = false;
            return;
        }
        HomeAssistant.entities(["binary_sensor", "event"], (error, found) => {
            root.loadError = error;
            root.sensors = error.length > 0 ? [] : root.sortDoorbellsFirst(found);
        });
        HomeAssistant.entities(["camera"], (error, found) => {
            root.loadError = error;
            root.cameras = error.length > 0 ? [] : root.sortDoorbellsFirst(found);
        });
        HomeAssistant.entities(["input_button", "button"], (error, found) => {
            // Helpers made for this first, then devices' buttons
            root.buttons = error.length > 0 ? [] : found.filter(item => item.id.startsWith("input_button."))
                .concat(found.filter(item => !item.id.startsWith("input_button.")));
        });
        HomeAssistant.entities(["input_text"], (error, found) => {
            root.texts = error.length > 0 ? [] : found;
            root.textsLoaded = error.length === 0;
        });
        HomeAssistant.entities(["media_player"], (error, found) => {
            root.loadError = error;
            // TVs first
            const likely = item => /\btv\b|television/i.test(item.id.replace(/_/g, " ") + " " + item.name);
            root.players = error.length > 0 ? [] : found.filter(likely).concat(found.filter(item => !likely(item)));
        });
    }

    function nameOf(list: var, id: string): string {
        const found = list.find(item => item.id === id);
        return found ? found.name : id;
    }

    Component.onCompleted: load()
    Connections {
        target: HomeAssistant
        function onAccountChanged(): void {
            root.load();
        }
    }

    background: BigscreenUI.AmbientBackground {}

    // Choices are saved as they're made, so Back (Esc, or the remote's Back button) just closes it
    BigscreenUI.BackHandler.enabled: visible
    BigscreenUI.BackHandler.onActivated: Qt.quit()

    T.StackView.onActivated: {
        accountDelegate.forceActiveFocus();
        settle.restart();
    }

    // Focusing the first row scrolls to it before the rows have their places, and the lists from
    // Home Assistant arrive a moment later, so go back to the top once it all has settled
    Timer {
        id: settle
        interval: 400
        onTriggered: {
            if (accountDelegate.activeFocus) {
                root.scrollToTop();
            }
        }
    }
    onSensorsChanged: settle.restart()
    onCamerasChanged: settle.restart()

    ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        BigscreenUI.KeyNavigationGroup.orientation: Qt.Vertical

        BigscreenUI.Label {
            Layout.fillWidth: true
            text: i18n("Plank Security")
            type: BigscreenUI.Label.Section
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            text: i18n("When someone rings, the doorbell camera shows in a corner of the TV over whatever is playing, and goes away by itself. The remote keeps working the show behind it.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
        }

        BigscreenUI.ButtonDelegate {
            id: accountDelegate
            Layout.fillWidth: true
            focus: true
            icon.name: "go-home"
            text: i18n("Home Assistant")
            description: {
                if (!HomeAssistant.signedIn) {
                    return i18n("Not signed in. Select to sign in.");
                }
                if (HomeAssistant.problem.length > 0) {
                    return HomeAssistant.problem;
                }
                return i18n("Signed in at %1", HomeAssistant.address);
            }
            onClicked: root.window.pageStack.push(root.window.signInPageComponent)
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            visible: root.loadError.length > 0
            text: root.loadError
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.Wrap
        }

        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            icon.name: "camera-web"
            text: i18n("Show the doorbell camera")
            description: Config.bigscreenSession || Config.alsoOnDesktop ? "" : i18n("Only in Plasma Bigscreen; this is the desktop session")
            checked: Config.enabled
            onToggled: Config.enabled = checked
        }
        BigscreenUI.ComboBoxDelegate {
            Layout.fillWidth: true
            enabled: HomeAssistant.signedIn && root.sensors.length > 0
            icon.name: "notification-active"
            text: i18n("Doorbell")
            descriptionItem.text: Config.sensor.length > 0 ? root.nameOf(root.sensors, Config.sensor) : i18n("Choose what turns on when someone rings")
            model: root.sensors.map(item => item.name)
            currentIndex: root.sensors.findIndex(item => item.id === Config.sensor)
            onActivated: index => Config.sensor = root.sensors[index].id
        }
        BigscreenUI.ComboBoxDelegate {
            Layout.fillWidth: true
            enabled: HomeAssistant.signedIn && root.cameras.length > 0
            icon.name: "camera-video"
            text: i18n("Camera")
            descriptionItem.text: Config.camera.length > 0 ? root.nameOf(root.cameras, Config.camera) : i18n("Choose the camera to show")
            model: root.cameras.map(item => item.name)
            currentIndex: root.cameras.findIndex(item => item.id === Config.camera)
            onActivated: index => Config.camera = root.cameras[index].id
        }
        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            icon.name: "network-connect"
            text: i18n("Faster stream address")
            description: Config.streamAddress.length > 0 ? Config.streamAddress : i18n("Optional, such as Frigate's rtsp://frigate:8554/front_door. Without it, the stream comes through Home Assistant, a few seconds slower.")
            onClicked: streamDialog.open()
        }

        BigscreenUI.ComboBoxDelegate {
            readonly property var corners: [i18n("Top left"), i18n("Top right"), i18n("Bottom left"), i18n("Bottom right")]
            Layout.fillWidth: true
            icon.name: "transform-move"
            text: i18n("Corner")
            model: corners
            currentIndex: Config.corner
            onActivated: index => Config.corner = index
        }
        BigscreenUI.ComboBoxDelegate {
            readonly property var sizes: [25, 33, 45]
            Layout.fillWidth: true
            icon.name: "zoom-fit-best"
            text: i18n("Size")
            model: [i18n("Small"), i18n("Medium"), i18n("Large")]
            currentIndex: Math.max(0, sizes.indexOf(Config.size))
            onActivated: index => Config.size = sizes[index]
        }
        BigscreenUI.ComboBoxDelegate {
            readonly property var choices: [20, 45, 60, 120]
            Layout.fillWidth: true
            icon.name: "chronometer"
            text: i18n("Stays up for")
            model: choices.map(s => s < 60 ? i18np("%1 second", "%1 seconds", s) : i18np("%1 minute", "%1 minutes", s / 60))
            currentIndex: Math.max(0, choices.indexOf(Config.seconds))
            onActivated: index => Config.seconds = choices[index]
        }
        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            icon.name: "audio-volume-high"
            text: i18n("Camera sound")
            description: i18n("Plays the doorbell camera's microphone over the TV's sound")
            checked: Config.sound
            onToggled: Config.sound = checked
        }
        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            icon.name: "computer"
            text: i18n("Also on the desktop")
            description: i18n("Shows it in the Plasma desktop session too, not only in Plasma Bigscreen")
            checked: Config.alsoOnDesktop
            onToggled: Config.alsoOnDesktop = checked
        }
        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            enabled: Config.camera.length > 0 || Config.streamAddress.length > 0
            icon.name: "media-playback-start"
            text: i18n("Show it now")
            description: Remote.backgroundRunning ? i18n("Shows the camera the way a ring does") : i18n("Starting the part that shows the camera…")
            onClicked: Remote.backgroundRunning ? Remote.showNow() : Remote.startBackground()
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing * 2
            text: i18n("TV")
            type: BigscreenUI.Label.Section
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            text: i18n("Home Assistant can turn the TV on and switch it to this computer, for TVs it can wake over the network. On the TV, allow it to be turned on over the network: on Samsung TVs this is Power On with Mobile.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
        }
        BigscreenUI.ComboBoxDelegate {
            Layout.fillWidth: true
            enabled: HomeAssistant.signedIn && root.players.length > 0
            icon.name: "video-television"
            text: i18n("This TV")
            descriptionItem.text: Config.tvEntity.length > 0 ? root.nameOf(root.players, Config.tvEntity) : i18n("Choose the TV this computer is plugged into")
            model: root.players.map(item => item.name)
            currentIndex: root.players.findIndex(item => item.id === Config.tvEntity)
            onActivated: index => Config.tvEntity = root.players[index].id
        }
        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            enabled: Config.tvEntity.length > 0
            icon.name: "system-shutdown"
            text: i18n("Turn on the TV")
            description: i18n("When Plasma Bigscreen starts and when this computer wakes")
            checked: Config.tvTurnOn
            onToggled: Config.tvTurnOn = checked
        }
        BigscreenUI.ComboBoxDelegate {
            Layout.fillWidth: true
            enabled: Config.tvEntity.length > 0
            icon.name: "video-display"
            text: i18n("Switch to input")
            descriptionItem.text: Config.tvInput > 0 && Config.tvRemote.length === 0 && Config.tvEntity.length > 0
                ? i18n("Home Assistant has no remote for this TV, so the input can't be changed")
                : model[Config.tvInput]
            model: [i18n("Leave it as it is"), i18n("HDMI 1"), i18n("HDMI 2"), i18n("HDMI 3"), i18n("HDMI 4")]
            currentIndex: Config.tvInput
            onActivated: index => Config.tvInput = index
        }
        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            enabled: Config.tvEntity.length > 0
            icon.name: "system-suspend"
            text: i18n("Standby when this computer sleeps")
            description: i18n("Puts the TV to standby as this computer goes to sleep")
            checked: Config.tvStandby
            onToggled: Config.tvStandby = checked
        }
        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            enabled: Config.tvEntity.length > 0
            icon.name: "media-playback-start"
            text: i18n("Turn on the TV now")
            description: Remote.backgroundRunning ? i18n("Turns it on and switches the input, the way waking this computer does") : i18n("Starting the part that turns it on…")
            onClicked: Remote.backgroundRunning ? Remote.turnOnTvNow() : Remote.startBackground()
        }
        BigscreenUI.ComboBoxDelegate {
            Layout.fillWidth: true
            enabled: HomeAssistant.signedIn
            icon.name: "input-touchpad"
            text: i18n("Wake from Home Assistant")
            descriptionItem.text: Config.wakeButton.length > 0
                ? i18n("Pressing %1 in Home Assistant turns this computer's screen on, and the TV too when chosen above", root.nameOf(root.buttons, Config.wakeButton))
                : i18n("Choose a button in Home Assistant, such as a Button helper, that turns this computer's screen on")
            model: [i18n("None")].concat(root.buttons.map(item => item.name))
            currentIndex: Config.wakeButton.length > 0 ? root.buttons.findIndex(item => item.id === Config.wakeButton) + 1 : 0
            onActivated: index => Config.wakeButton = index > 0 ? root.buttons[index - 1].id : ""
        }

        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing * 2
            text: i18n("Remote from Home Assistant")
            type: BigscreenUI.Label.Section
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            text: i18n("Buttons on a Home Assistant dashboard can move around Plasma Bigscreen like the remote: up, down, left, right, OK, back, home and play or pause. Each is a Button helper in Home Assistant, named %1 and so on.", "input_button." + Config.remotePrefix + "_up")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
        }
        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            enabled: HomeAssistant.signedIn
            icon.name: "input-gamepad"
            text: i18n("Remote from Home Assistant")
            description: Config.homeAssistantRemote && root.missingRemoteKeys.length > 0 && root.buttons.length > 0
                ? i18n("Home Assistant doesn't have all the buttons yet: %1", root.missingRemoteKeys.map(item => item.label).join(", "))
                : i18n("Presses this computer's keys when the buttons are pressed")
            checked: Config.homeAssistantRemote
            onToggled: Config.homeAssistantRemote = checked
        }
        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            visible: root.missingRemoteKeys.length > 0
            enabled: HomeAssistant.signedIn && !root.makingButtons
            icon.name: "list-add"
            text: i18n("Make the buttons in Home Assistant")
            description: root.makingButtons ? i18n("Making them…")
                : root.remoteProblem.length > 0 ? i18n("Couldn't make them: %1. It needs an administrator's account in Home Assistant; otherwise make them under Settings, Devices & services, Helpers.", root.remoteProblem)
                : i18np("Adds the missing button", "Adds the %1 missing buttons", root.missingRemoteKeys.length)
            onClicked: root.makeRemoteButtons()
        }

        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing * 2
            text: i18n("Messages from Home Assistant")
            type: BigscreenUI.Label.Section
        }
        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            text: i18n("Home Assistant can show a message on the TV, such as \"The washer is done\": an automation or script sets the Text helper %1 to it, or you type it on a dashboard. It shows in a corner for a few seconds without taking the remote.", Config.messageEntity)
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
        }
        BigscreenUI.SwitchDelegate {
            Layout.fillWidth: true
            enabled: HomeAssistant.signedIn
            icon.name: "mail-message"
            text: i18n("Messages from Home Assistant")
            description: Config.messages && root.messageHelperMissing && root.textsLoaded
                ? i18n("Home Assistant doesn't have the helper %1 yet", Config.messageEntity)
                : i18n("Shows what's put in the helper on the TV")
            checked: Config.messages
            onToggled: Config.messages = checked
        }
        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            visible: root.messageHelperMissing && root.textsLoaded
            enabled: HomeAssistant.signedIn && !root.makingText
            icon.name: "list-add"
            text: i18n("Make the helper in Home Assistant")
            description: root.makingText ? i18n("Making it…")
                : root.messageProblem.length > 0 ? i18n("Couldn't make it: %1. It needs an administrator's account in Home Assistant; otherwise make a Text helper named \"TV message\" under Settings, Devices & services, Helpers.", root.messageProblem)
                : i18n("Adds a Text helper named %1", Config.messageEntity)
            onClicked: root.makeMessageHelper()
        }
        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            visible: Config.messages && !root.messageHelperMissing
            enabled: HomeAssistant.signedIn && Remote.backgroundRunning
            icon.name: "mail-send"
            text: i18n("Send a test message")
            description: root.messageSent.length > 0 ? root.messageSent : i18n("Sets the helper through Home Assistant, the way an automation would")
            onClicked: root.sendTestMessage()
        }

        BigscreenUI.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing * 2
            text: i18n("Language")
            type: BigscreenUI.Label.Section
        }
        BigscreenUI.ComboBoxDelegate {
            id: languageDelegate

            // The system's language first, then each language there's a translation for
            readonly property var choices: [{ code: "", name: i18nc("@item:inlistbox language", "System language") }].concat(Translations.languages)

            Layout.fillWidth: true
            text: i18n("Language")
            icon.name: "preferences-desktop-locale"
            model: choices
            textRole: "name"
            valueRole: "code"
            currentIndex: Math.max(0, choices.findIndex(choice => choice.code === Translations.language))
            descriptionItem.text: i18n("To add a language, put its translation (such as de.po) in %1 and restart PlankSecurity. The camera window changes from the next sign-in.", Translations.folder)

            onActivated: index => Translations.language = choices[index].code
        }

        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            visible: Translations.restartNeeded
            icon.name: "view-refresh"
            text: i18n("Restart to change the language")
            onClicked: Translations.restart()
        }

        BigscreenUI.ButtonDelegate {
            Layout.fillWidth: true
            icon.name: "dialog-ok-apply"
            text: i18n("Done")
            description: i18n("Your choices are saved as you make them. The camera still shows when someone rings.")
            onClicked: Qt.quit()
        }
    }

    BigscreenUI.Dialog {
        id: streamDialog

        title: i18n("Faster stream address")
        openFocusItem: streamField
        standardButtons: T.Dialog.Save | T.Dialog.Cancel

        onAboutToShow: streamField.text = Config.streamAddress
        onAccepted: Config.streamAddress = streamField.text

        ColumnLayout {
            spacing: Kirigami.Units.largeSpacing

            BigscreenUI.Label {
                Layout.fillWidth: true
                Layout.preferredWidth: Kirigami.Units.gridUnit * 30
                text: i18n("Frigate can send the camera straight to the TV, which starts faster than through Home Assistant. Its address is usually rtsp:// then Frigate's address, :8554/ and the camera's name in Frigate. Leave it empty to use Home Assistant.")
                wrapMode: Text.Wrap
            }
            BigscreenUI.TextField {
                id: streamField
                Layout.fillWidth: true
                placeholderText: "rtsp://192.168.1.7:8554/front_door"
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                onAccepted: streamDialog.accept()
            }
        }
    }
}
