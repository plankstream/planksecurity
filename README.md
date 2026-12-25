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

## Settings

| Setting | |
|---|---|
| Doorbell | The Home Assistant entity that turns on when someone rings, such as a doorbell's visitor sensor |
| Camera | The Home Assistant camera to show |
| Faster stream address | Optional. Frigate's restream, `rtsp://<frigate address>:8554/<camera name>`, starts in a second or two; through Home Assistant takes a few more |
| Corner, Size, Stays up for | Where it shows, how big, and for how long |
| Camera sound | Plays the camera's microphone over the TV's sound; off by default |
| Also on the desktop | Shows it in the Plasma desktop session too |

## Installing on openSUSE

```
sudo zypper ar -f https://download.opensuse.org/repositories/home:nhaas1234:PlankStream/openSUSE_Tumbleweed/ plank-stream
sudo zypper ref
sudo zypper in planksecurity
```

On Slowroll, use `openSUSE_Slowroll` in the address instead. Open **PlankSecurity** from the launcher once to sign in and choose the doorbell and camera; from then on it starts by itself.

## Building

Needs Qt 6 (with Multimedia and WebSockets), KDE Frameworks 6 (CoreAddons, I18n, Kirigami), [LayerShellQt](https://invent.kde.org/plasma/layer-shell-qt) and [bigscreen-ui](https://invent.kde.org/libraries/bigscreen-ui).

```
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

## Licence

GPL-2.0-or-later. The metadata and icon are CC0-1.0.
