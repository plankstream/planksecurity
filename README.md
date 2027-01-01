# PlankSecurity

When someone rings the doorbell, the doorbell camera shows in a corner of the TV, over whatever is playing in [Plasma Bigscreen](https://plasma-bigscreen.org). The remote keeps working the show behind it, and the camera goes away by itself after a while.

It works with [Home Assistant](https://www.home-assistant.io): any doorbell that Home Assistant sees (a sensor that turns on, or an event), and any camera in Home Assistant, such as one from [Frigate](https://frigate.video). Frigate's own stream can be played directly, which starts faster.

Not made by KDE, Home Assistant or Frigate.

## How it works

- A small part runs in the background from sign-in. It keeps a connection open to Home Assistant and watches only the doorbell, so a ring arrives at once. Home Assistant doesn't need to reach the TV, and there's nothing to add to Home Assistant.
- On a ring it wakes the screen if it went off for being idle and shows the camera in a corner. It's a layer above everything, the kind Plasma's own panels use, so it shows over full-screen video and never takes the remote.
- The settings, used with the remote, sign in to Home Assistant with a user name and password (and a code, with two-step sign-in), or with a long-lived access token. Only a token is kept, in `~/.config/planksecurity/account.json`, readable only by you; you can remove it in Home Assistant under your profile's Security tab.
- **Show it now** in the settings shows the camera the way a ring does. Anything else can do the same over D-Bus:

  ```
  busctl --user call io.github.plankstream.PlankSecurity /Doorbell io.github.plankstream.PlankSecurity.Doorbell Show
  ```

## Turning the TV on

PlankSecurity can also turn the TV on when Plasma Bigscreen starts and whenever the computer wakes, then switch it to the computer's HDMI input, so the TV's own remote isn't needed. It can put the TV to standby when the computer sleeps, too.

- The TV has to be in Home Assistant, with an integration that talks to it over your network, such as Home Assistant's **Samsung Smart TV** integration. Choose it under **This TV**.
- A TV in standby doesn't listen for commands, so it's woken with Wake-on-LAN, sent from the computer and through Home Assistant. The TV must allow this: on Samsung TVs, turn on **Power On with Mobile** (on many models under Settings → General → Network → Expert Settings).
- The input is switched with the TV's HDMI key, through the remote entity Home Assistant has for the TV. The TV's network address and remote are found in Home Assistant once, when the TV is chosen.
- **Turn on the TV now** in the settings does the same as waking the computer. Anything else can do the same over D-Bus:

  ```
  busctl --user call io.github.plankstream.PlankSecurity /Doorbell io.github.plankstream.PlankSecurity.Doorbell TurnOnTv
  ```

### From a Home Assistant dashboard

A computer that's switched on but whose screen went dark from being idle can be woken from Home Assistant, along with the TV:

1. In Home Assistant, make a button: Settings → Devices & services → Helpers → Create helper → **Button**.
2. In PlankSecurity's settings, choose it under **Wake from Home Assistant**.
3. Put the button on a dashboard, or press it from a script. Each press turns the computer's screen on, and the TV on and to the computer's input when **This TV** is chosen.

A script can do the TV's part itself (turn it on and send the HDMI key, as above) and then press the button, so the TV comes on even when the computer isn't running.

### Remote from Home Assistant

Buttons on a Home Assistant dashboard can move around Plasma Bigscreen like the remote: up, down, left, right, OK, back, home and play or pause. Handy when the TV's own remote can't reach the computer, as with most computers on HDMI.

1. In PlankSecurity's settings, turn on **Remote from Home Assistant**.
2. Press **Make the buttons in Home Assistant**. It adds eight Button helpers, `input_button.tv_remote_up`, `_down`, `_left`, `_right`, `_ok`, `_back`, `_home` and `_play_pause`. This needs an administrator's account in Home Assistant; with another account, make them yourself under Settings → Devices & services → Helpers → Create helper → **Button**, named "TV remote Up", "TV remote Down" and so on.
3. Put the buttons on a dashboard, laid out like a remote.

Each press presses that key on the computer, through KWin, in a fraction of a second. It works in Plasma's Wayland session. For more than one TV computer, give each its own buttons: set `ButtonPrefix` under `[Remote]` in `~/.config/planksecurityrc`, such as `bedroom_tv`, and name the buttons "bedroom tv Up" and so on.

### Messages from Home Assistant

Home Assistant can show a message on the TV, such as "The washer is done" or "The garage door is open". It shows in a corner for a few seconds, above or below the doorbell camera's corner, over whatever is playing, and the remote keeps working the show behind it.

1. In PlankSecurity's settings, turn on **Messages from Home Assistant**.
2. Press **Make the helper in Home Assistant**. It adds a Text helper, `input_text.tv_message`, that holds up to 255 characters. This needs an administrator's account in Home Assistant; with another account, make it yourself under Settings → Devices & services → Helpers → Create helper → **Text**, named "TV message", with a maximum length of 255.
3. Set the helper from an automation or script:

   ```yaml
   action: input_text.set_value
   target:
     entity_id: input_text.tv_message
   data:
     value: The washer is done
   ```

   Or put the helper on a dashboard and type a message there.

The helper is emptied once the message shows, so the same message can be sent again. A message sent while the computer was off or asleep is dropped, unless it's less than two minutes old when PlankSecurity connects. Messages don't wake a screen that went dark. For more than one TV computer, give each its own helper: set `Helper` under `[Messages]` in `~/.config/planksecurityrc`, such as `bedroom_tv_message`.

Plasma Bigscreen has no notification display of its own yet, so this is also the only way for Home Assistant to put text on its screen.

## Settings

| Setting | |
|---|---|
| Doorbell | The Home Assistant entity that turns on when someone rings, such as a doorbell's visitor sensor |
| Camera | The Home Assistant camera to show |
| Faster stream address | Optional. Frigate's restream, `rtsp://<frigate address>:8554/<camera name>`, starts in a second or two; through Home Assistant takes a few more |
| Corner, Size, Stays up for | Where it shows, how big, and for how long |
| Camera sound | Plays the camera's microphone over the TV's sound; off by default |
| Also on the desktop | Shows it, and turns the TV on, in the Plasma desktop session too |
| This TV | The Home Assistant media player for the TV this computer is plugged into |
| Turn on the TV | When Plasma Bigscreen starts and when the computer wakes; off by default |
| Switch to input | Leave it as it is, or HDMI 1 to 4 |
| Standby when this computer sleeps | Puts the TV to standby as the computer goes to sleep; off by default |
| Wake from Home Assistant | A Home Assistant button that turns this computer's screen on, and the TV too, when pressed |
| Remote from Home Assistant | Home Assistant buttons that press this computer's keys, like a remote; off by default |
| Messages from Home Assistant | Shows what's put in a Home Assistant Text helper on the TV; off by default |

### From Cockpit

The `cockpit-planksecurity` package adds **Tools › PlankSecurity** to [Cockpit](https://cockpit-project.org/), with the same settings, so typing Home Assistant's address and choosing the doorbell, camera and TV can be done from a browser on a phone or another computer instead of with the remote. It signs in with a long-lived access token (in Home Assistant: your profile › Security › Long-lived access tokens › Create token); signing in with a user name and password is on the TV. The page never shows a saved token, and asks Home Assistant through Cockpit from the TV computer itself. Changes apply on the TV at once.

```
sudo zypper in cockpit-planksecurity
```

## Installing on openSUSE

```
sudo zypper ar -f https://download.opensuse.org/repositories/home:nhaas1234:PlankStream/openSUSE_Tumbleweed/ plank-stream
sudo zypper ref
sudo zypper in plasma6-bigscreen planksecurity
```

On Slowroll, use `openSUSE_Slowroll` in the address instead. Open **PlankSecurity** from the launcher once to sign in and choose the doorbell and camera; from then on it starts by itself.

### On Kalpa

Kalpa's system is read-only, so packages go in with `transactional-update` and take effect after a restart. Plasma Bigscreen isn't there at first, so it goes in too:

```
sudo zypper ar -f https://download.opensuse.org/repositories/home:nhaas1234:PlankStream/openSUSE_Tumbleweed/ plank-stream
sudo transactional-update --continue pkg install plasma6-bigscreen planksecurity
sudo reboot
```

`--continue` builds on the newest snapshot, so an update Kalpa has installed but not yet started isn't lost. Open **PlankSecurity** from the launcher once to sign in and choose the doorbell and camera; from then on it starts by itself.

## Building

Needs Qt 6 (with Multimedia and WebSockets), KDE Frameworks 6 (CoreAddons, I18n, Kirigami), [LayerShellQt](https://invent.kde.org/plasma/layer-shell-qt), [bigscreen-ui](https://invent.kde.org/libraries/bigscreen-ui) and the Wayland client library with `wayland-scanner`. KWin's fake input protocol, `app/protocols/fake-input.xml`, comes from [plasma-wayland-protocols](https://invent.kde.org/libraries/plasma-wayland-protocols) (LGPL-2.1-or-later).

```
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

## Languages

PlankSecurity comes in English, Spanish, German, French and Brazilian Portuguese. The Spanish, German, French and Brazilian Portuguese translations were written as starters, to be checked by native speakers; corrections are welcome.

In Settings, **Language** chooses the language, or follows the system's. It changes after a restart, which the setting offers.

### Adding or correcting a language

No building needed:

1. Copy the template, [`po/planksecurity.pot`](po/planksecurity.pot), and name it for the language: `nl.po`, `it.po`, `pt_PT.po` and so on. A translation tool such as Lokalize or Poedit can start one from the template too.
2. Translate what you like. Lines left empty show in English.
3. Put the file in `~/.local/share/planksecurity/translations/` (for everyone on the computer: `/usr/share/planksecurity/translations/`).
4. Restart PlankSecurity. The language is in the list; choose it.

PlankSecurity compiles the file itself at start-up, so gettext's tools aren't needed. A file there also replaces an installed translation of the same language, so it works for fixing one. Compiled `.mo` files work as well.

To share a translation, send the `.po` file or open a pull request adding it as `po/LANG/planksecurity.po`. When the text changes, `po/update.sh` refreshes the template and every translation from the source.

The window that shows the camera picks up a new language at the next sign-in, as it runs in the background.

## Licence

GPL-2.0-or-later. The metadata and icon are CC0-1.0. `app/protocols/fake-input.xml` is LGPL-2.1-or-later.
