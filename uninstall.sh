#!/usr/bin/env bash
set -Eeuo pipefail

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
    printf '%s\n' /usr/lib/qt6/plugins /usr/lib64/qt6/plugins
}

seen=""
while IFS= read -r plugin_root; do
    [[ -n "$plugin_root" ]] || continue
    case " $seen " in
        *" $plugin_root "*) continue ;;
    esac
    seen+=" $plugin_root"
    sudo rm -f \
        "${plugin_root}/kwin/effects/plugins/aerobubbles.so" \
        "${plugin_root}/kwin/effects/plugins/libaerobubbles.so" \
        "${plugin_root}/kwin/effects/configs/kwin_aerobubbles_config.so"
done < <(plugin_dirs)

sudo rm -rf /usr/share/kwin/effects/aerobubbles

echo "AeroBubbles files removed. Disable it in Desktop Effects if it is still listed, then log out and back in."
