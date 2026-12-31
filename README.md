# ShadowDeck

A dark, hacker-style control panel for Razer devices on Linux, built with Qt6 / C++20.
Unofficial and not affiliated with Razer. Lighting goes through the [OpenRazer](https://openrazer.github.io)
daemon; macros run in a small background daemon of their own.

## Features

* **Lighting** – every effect your device exposes (static, breathing, dual breathing, spectrum, wave, reactive,
  ripple, per-key), a full colour picker with saved favourites, brightness, and separate logo / scroll-wheel zones
  on mice. A live animated preview shows what the effect looks like.
* **Per-key colours** – paint individual keys, fill, or apply rainbows.
* **Sensor** – DPI and polling rate.
* **Macros & remaps** – one list for all devices. Actions: key combo, media key, mouse button / scroll, macro script
  (with repeat or toggle mode), type text, run command, open app/link, DPI change, lighting change, profile switch,
  or disable a button.
* **Background daemon** – `shadowdeck --daemon` keeps macros active with no window open (systemd user service).
* **Webcam** – V4L2 controls and live preview for Razer webcams such as the Kiyo.
* **Profiles** – `~/.config/shadowdeck/profiles.json`.

## Requirements

Qt 6 (Widgets, DBus, Network, Multimedia), CMake, a C++20 compiler, and the OpenRazer daemon + driver.
Optional: `playerctl` (media-key actions control the active player via MPRIS) and `wpctl` or `pactl` (volume).
Your user must be in the `openrazer` group (lighting) and the `input` group (macros), and `/dev/uinput`
must be writable. Log out and in again after changing groups.

### Arch Linux

```bash
sudo pacman -S --needed base-devel cmake qt6-base qt6-multimedia linux-headers dkms \
    openrazer-daemon openrazer-driver-dkms python-openrazer
sudo gpasswd -a $USER openrazer
sudo gpasswd -a $USER input
systemctl --user enable openrazer-daemon
```

## Build and run

```bash
cmake -S . -B build && cmake --build build -j && ctest --test-dir build
./build/shadowdeck
```

Tick **Run in background at login** in the sidebar to install and enable the macro daemon as a systemd user
service (`~/.config/systemd/user/shadowdeck.service`).

## Macro script

One step per line:

```
tap ctrl+c          # press and release a combo
down shift / up shift
wait 100            # milliseconds
wait_random 40 90
text hello world
mouse left          # click: left|right|middle|back|forward
scroll down 3
move 20 0
run notify-send hi
```

Key names: `a-z 0-9 f1-f24 ctrl shift alt super enter space tab esc up down left right` and `mouse_*`, or `key_<code>`.
Use **Learn** in the binding dialog to capture a button instead of typing its code.

## Side buttons not working?

Some mice (e.g. DeathAdder V2) keep their button settings in onboard memory, and in the default mode the side buttons
may send nothing to Linux. The ShadowDeck daemon switches mice to OpenRazer's "driver mode" so every button reports
to the OS. Run the daemon (or `shadowdeck --daemon`) once and they start working.

## How macros work

The daemon grabs only the input devices that have bindings (`EVIOCGRAB`), forwards every unbound event through a
uinput clone, and injects macro output through a separate virtual device. Nothing is sent over the network.

## License

MIT
