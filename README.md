# AeroBubbles

A native KWin desktop effect inspired by the **Windows 7 Bubbles** screensaver. AeroBubbles places softly animated, translucent bubbles over the desktop and lets them react to fast pointer movements and desktop-canvas motion.

> **Version:** 0.4.8 · **Target:** KDE Plasma / KWin 6.8.x · **Stack:** C++ · Qt 6 · QML

## Overview

AeroBubbles is a KWin effect plugin, not a standalone application or a regular desktop window. It renders a transparent Qt Quick scene into KWin's workspace overlay using `KWin::OffscreenQuickScene`.

The effect is idle by default. Use its global shortcut to bring a wave of bubbles up from below the screen; trigger it again to send the visible bubbles smoothly off the top edge.

## Features

- **Animated bubbles** — 16 bubbles using blue, red, and purple textures, with gentle buoyancy, subtle horizontal drift, and soft collisions.
- **Pointer shockwaves** — quick mouse swipes create expanding radial waves that push nearby bubbles away. Ordinary, slow pointer movement is ignored.
- **Konveyor / desktop-canvas wind** — coordinated movement of multiple windows, including Konveyor's canvas transitions, produces a short gust in the opposite direction. Virtual-desktop gestures and desktop switches are also taken into account. Individual window drags are filtered out.
- **Per-output rendering** — the effect creates a separate scene for each KWin output.
- **Live settings** — bubble speed, pointer response, canvas-wind strength, and wind direction can be adjusted from the Desktop Effects configuration page.
- **Non-intrusive input handling** — pointer events are observed through KWin's `InputEventSpy`; the effect does not grab, filter, or consume pointer or keyboard input.

## Controls

| Action | Default |
| --- | --- |
| Toggle AeroBubbles | `Meta` + `Shift` + `B` |

The shortcut can be changed in **System Settings → Keyboard → Shortcuts → KWin → Toggle AeroBubbles**.

### Settings

Open **System Settings → Workspace Behavior → Desktop Effects**, enable **AeroBubbles** in the *Appearance* category, then open its configuration page.

| Setting | Range | Default | Description |
| --- | ---: | ---: | --- |
| Bubble speed | 25–200% | 100% | Controls the overall animation speed. |
| Pointer strength | 0–200% | 100% | Controls how strongly fast pointer swipes push bubbles. Set to `0%` to disable pointer interaction. |
| Canvas-wind strength | 0–700% | 100% | Controls the gust caused by Konveyor canvas movement and virtual-desktop transitions. Set to `0%` to disable it. |
| Invert canvas-wind direction | On / Off | Off | By default, bubbles are pushed against the canvas movement. Enable this to make the gust follow the canvas direction. |

Settings are stored in the `Effect-aerobubbles` section of `kwinrc`. Changes are watched by the effect and are intended to apply without restarting the compositor.

## Requirements

- KDE Plasma running the **KWin 6.8.x** compositor.
- Qt 6.8 or newer, including Qt Quick and Qt Widgets development files.
- KDE Frameworks 6 components: CoreAddons, GlobalAccel, KCMUtils, and Config.
- CMake 3.21 or newer.
- Extra CMake Modules (ECM) 6.30 or newer.
- A C++23-capable compiler and the KWin development files for the installed KWin version.

The project targets Arch Linux with KWin 6.8.4 and Qt 6.12. KWin effect plugins do **not** provide a stable binary ABI: build AeroBubbles on the machine where it will run, against that machine's installed KWin headers and libraries. Rebuild it after KWin upgrades. Compatibility with other KWin versions is not guaranteed.

## Build and install (Arch Linux)

Install the build dependencies:

```bash
sudo pacman -S --needed \
  base-devel cmake extra-cmake-modules \
  qt6-base qt6-declarative kwin \
  kcoreaddons kglobalaccel kcmutils kconfig
```

Build the effect and its configuration module:

```bash
chmod +x build.sh install.sh uninstall.sh
./build.sh
```

The build script configures a Release build and checks that both the KWin effect plugin metadata and the settings module were generated successfully. The three bubble textures are included in `data/`; if a texture is missing, the script also checks `~/Bubbles/` before stopping with an error.

Install the plugins and QML assets:

```bash
./install.sh
```

The install script uses `sudo` to copy the effect, its settings module, the QML scene, and the textures into the system KDE / Qt plugin and data directories.

After installation:

1. Close System Settings completely and open it again.
2. Go to **Workspace Behavior → Desktop Effects**.
3. Find **AeroBubbles** under *Appearance* and enable it.
4. Open the effect's configuration page to adjust its settings.
5. Press `Meta` + `Shift` + `B` to show the bubbles.

If the effect is not listed after installation, log out and back in so KWin reloads its effect plugins.

## Uninstall

Disable AeroBubbles in Desktop Effects first, then run:

```bash
./uninstall.sh
```

The script removes the effect plugin, settings module, and installed QML/texture assets from the system locations it checks.

## Project structure

```text
AeroBubbles/
├── data/
│   ├── main.qml                  # Bubble simulation and rendering
│   ├── bubble-blue.png
│   ├── bubble-red.png
│   └── bubble-purple.png
├── src/
│   ├── aerobubbles.cpp           # Native KWin effect and input handling
│   ├── aerobubbles.h
│   ├── aerobubbles.json          # KWin plugin metadata
│   ├── aerobubbles_config.cpp    # Desktop Effects settings module
│   ├── aerobubbles_config.h
│   ├── aerobubbles_config.json
│   └── main.cpp
├── CMakeLists.txt
├── build.sh
├── install.sh
└── uninstall.sh
```

## Notes

- AeroBubbles is a visual homage to Windows 7's `Bubbles.scr`, not a bit-for-bit recreation and not Microsoft's original screensaver.
- The pointer interaction uses a fast-swipe threshold (approximately 900 logical pixels per second); slow movements do not create shockwaves.
- Canvas gusts are based on shared on-screen movement and desktop-transition events. A single manually moved window is not intended to trigger a gust.
- The effect uses KWin-specific APIs. Changes in KWin can require source updates as well as a rebuild.

## License and assets

The KWin plugin metadata declares **GPL-2.0-or-later**. Add the corresponding `LICENSE` file to the repository before publishing so the license is explicit on GitHub. The PNG textures are bundled in `data/`; verify their original source, redistribution terms, and any required attribution separately before redistributing them.
