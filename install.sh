#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PLUGIN="$(find "$ROOT/build" -type f -name 'aerobubbles.so' -print -quit)"

if [[ -z "$PLUGIN" ]]; then
    echo "Plugin not found. Run ./build.sh first." >&2
    exit 1
fi

if ! grep -a -q 'org.kde.kwin.EffectPluginFactory' -- "$PLUGIN"; then
    echo "Refusing to install: $PLUGIN has no KWin effect metadata." >&2
    echo "Desktop Effects only lists Qt plugins. Rebuild with ./build.sh." >&2
    exit 1
fi

CONFIG_PLUGIN="$(find "$ROOT/build" -type f -name 'kwin_aerobubbles_config.so' -print -quit)"
if [[ -z "$CONFIG_PLUGIN" ]] || ! grep -a -q 'ServiceTypes' -- "$CONFIG_PLUGIN" \
    || ! grep -a -q 'KCModule' -- "$CONFIG_PLUGIN"; then
    echo "Settings module not found. Run ./build.sh and install KF6 KCMUtils first." >&2
    exit 1
fi

for asset in bubble-blue.png bubble-red.png bubble-purple.png pop-1.wav pop-2.wav pop-3.wav pop-4.wav pop-5.wav; do
    if [[ ! -s "$ROOT/data/$asset" ]]; then
        echo "Missing asset: $ROOT/data/$asset. Run ./build.sh first." >&2
        exit 1
    fi
done

# Installs the .so via KDE_INSTALL_PLUGINDIR and the QML/textures/sound via
# KDE_INSTALL_DATADIR. Both were recorded when ./build.sh configured cmake.
sudo cmake --install "$ROOT/build"

plugin_dirs() {
    local dir=""
    if command -v qtpaths6 >/dev/null 2>&1; then
        dir="$(qtpaths6 --plugin-dir 2>/dev/null || true)"
    fi
    if [[ -z "$dir" ]] && command -v qmake6 >/dev/null 2>&1; then
        dir="$(qmake6 -query QT_INSTALL_PLUGINS 2>/dev/null || true)"
    fi
    if [[ -n "$dir" ]]; then
        printf '%s\n' "$dir"
    fi
    # Arch/Omarchy default. lib64 only if that Qt layout is already present.
    printf '%s\n' /usr/lib/qt6/plugins
    if [[ -d /usr/lib64/qt6/plugins ]]; then
        printf '%s\n' /usr/lib64/qt6/plugins
    fi
}

installed_any=0
seen=""
while IFS= read -r plugin_root; do
    [[ -n "$plugin_root" ]] || continue
    case " $seen " in
        *" $plugin_root "*) continue ;;
    esac
    seen+=" $plugin_root"
    dest="${plugin_root}/kwin/effects/plugins/aerobubbles.so"
    sudo install -Dm755 "$PLUGIN" "$dest"
    if grep -a -q 'org.kde.kwin.EffectPluginFactory' -- "$dest"; then
        printf 'Installed effect: %s\n' "$dest"
        installed_any=1
    else
        printf 'Installed file lost its metadata: %s\n' "$dest" >&2
        exit 1
    fi

    config_dest="${plugin_root}/kwin/effects/configs/kwin_aerobubbles_config.so"
    sudo install -Dm755 "$CONFIG_PLUGIN" "$config_dest"
    if grep -a -q 'ServiceTypes' -- "$config_dest" \
        && grep -a -q 'KCModule' -- "$config_dest"; then
        printf 'Installed settings module: %s\n' "$config_dest"
    else
        printf 'Installed settings module lost its metadata: %s\n' "$config_dest" >&2
        exit 1
    fi
done < <(plugin_dirs)

if [[ "$installed_any" -eq 0 ]]; then
    echo "Could not determine Qt's plugin directory." >&2
    exit 1
fi

# QStandardPaths::GenericDataLocation always searches /usr/share.
sudo install -Dm644 "$ROOT/data/main.qml" \
    /usr/share/kwin/effects/aerobubbles/main.qml
for asset in bubble-blue.png bubble-red.png bubble-purple.png pop-1.wav pop-2.wav pop-3.wav pop-4.wav pop-5.wav; do
    sudo install -Dm644 "$ROOT/data/$asset" \
        "/usr/share/kwin/effects/aerobubbles/$asset"
done

cat <<'MSG'

AeroBubbles is installed.
Quit System Settings completely and open it again:
  System Settings -> Workspace Behavior -> Desktop Effects
AeroBubbles is under Appearance. Enable it there, then open its configure button
(the sliders icon) to adjust bubble motion, enabled colours, particle count/size/type,
pop sound, particle opacity, and separate particle colors for blue, pink, and purple bubbles.
Choose any combination of five built-in pop sounds; mouse clicks, fast cursor crossings,
and touch taps on bubbles are supported. Values are saved in kwinrc and applied immediately.
Shortcut: Meta+Shift+B.
MSG
