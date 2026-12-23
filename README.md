# AeroBubbles 0.5.5

## Changes in 0.5.5

- Fixed the particle colour picker parent widget. `AeroBubblesConfig` is a `KCModule`/`QObject`, not a `QWidget`; the colour dialog is now parented to its row widget, avoiding the Qt 6 compile error when passing `this` to `QColorDialog::getColor()`.

- Restored passive mouse click and movement observation using a separate `InputEventSpy` helper. This avoids KWin's effect input-window interception path and does not consume pointer events.
- Kept touchscreen taps on `Effect::touchDown()`, returning `false` so KWin forwards the touch to the application.
- Added adjustable particle opacity (0–100%).
- Added independent particle color pickers for blue, pink, and purple bubbles; each color is saved in `kwinrc` and applied live.

KWin desktop effect that animates floating bubbles and supports click/touch popping.

## Changes in 0.5.2

- Bubble disintegration now collapses **inside the original bubble silhouette**. Particles start across the disk, drift toward its centre with a slight swirl, shrink and fade; they are not blasted outward.
- Reduced animation cost: the particle Canvas is bounded to the popped bubble region instead of covering the full output, particle arrays are compacted in place, and the effect simulation updates at 50 FPS rather than repainting a full-screen Canvas at 60 FPS.
- Removed custom sound file upload. Five short built-in WAV sounds can be enabled or disabled independently. On each successful pop, AeroBubbles randomly plays one of the selected sounds.
- Added touch-screen support through KWin's `Effect::touchDown`; taps run the same hit test as a left mouse click and do not consume the touch event.
- Existing settings for particle amount, particle size, particle type, bubble colours, global pop enable/disable, and fast cursor crossing remain.

## Build on Arch Linux

Install the development dependencies used by the project, including `extra-cmake-modules`, Qt 6 Quick / Multimedia, and the KDE Frameworks / KWin development packages. Then:

```bash
bash build.sh
bash install.sh
```

Restart KWin or log out and back in if the effect is not immediately reloaded. In System Settings, open **Workspace Behavior → Desktop Effects → AeroBubbles** and configure the effect.

## Built-in sound choices

1. Soft Plop
2. Bright Drop
3. Water Bubble
4. Deep Bloop
5. Crisp Pop

The five WAV files are installed beside `main.qml` in `/usr/share/kwin/effects/aerobubbles/`.


