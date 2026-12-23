#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
ASSET_SOURCE="${HOME}/Bubbles"

for asset in bubble-blue.png bubble-red.png bubble-purple.png pop-1.wav pop-2.wav pop-3.wav pop-4.wav pop-5.wav; do
    if [[ ! -s "${ROOT}/data/${asset}" ]]; then
        if [[ "$asset" == bubble-*.png && -s "${ASSET_SOURCE}/${asset}" ]]; then
            cp -- "${ASSET_SOURCE}/${asset}" "${ROOT}/data/${asset}"
        else
            printf 'Missing required project asset: %s\n' "${ROOT}/data/${asset}" >&2
            exit 1
        fi
    fi
done

# CMake caches absolute source/build paths. If this project folder was moved
# (for example, restored from the Trash), discard only the stale build tree.
if [[ -f "$ROOT/build/CMakeCache.txt" ]]; then
    CACHED_SOURCE="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$ROOT/build/CMakeCache.txt" | tail -n 1)"
    if [[ -n "$CACHED_SOURCE" && "$CACHED_SOURCE" != "$ROOT" ]]; then
        printf 'Removing stale CMake cache from %s (current source: %s)\n' \
            "$CACHED_SOURCE" "$ROOT"
        rm -rf -- "$ROOT/build"
    fi
fi

configure_and_build() {
    cmake -S "$ROOT" -B "$ROOT/build" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DBUILD_SHARED_LIBS=ON
    cmake --build "$ROOT/build" --parallel "$(nproc)"
}

plugin_has_metadata() {
    # This string is only emitted by moc inside Q_PLUGIN_METADATA. The effect
    # class mentions "AeroBubbles" in normal C++ strings, so that is not a
    # valid check.
    grep -a -q 'org.kde.kwin.EffectPluginFactory' -- "$1"
}

configure_and_build

PLUGIN="$(find "$ROOT/build" -type f -name 'aerobubbles.so' -print -quit)"
if [[ -z "$PLUGIN" ]]; then
    echo "Build completed but aerobubbles.so was not found." >&2
    exit 1
fi

if ! plugin_has_metadata "$PLUGIN"; then
    printf 'aerobubbles.so has no KWin plugin metadata; wiping the build tree and retrying once.\n' >&2
    rm -rf -- "$ROOT/build"
    configure_and_build
    PLUGIN="$(find "$ROOT/build" -type f -name 'aerobubbles.so' -print -quit)"
fi

if [[ -z "$PLUGIN" ]] || ! plugin_has_metadata "$PLUGIN"; then
    echo "Build finished but Qt did not embed the effect metadata." >&2
    echo "Desktop Effects will not list this plugin. Check that extra-cmake-modules is installed." >&2
    exit 1
fi

CONFIG_PLUGIN="$(find "$ROOT/build" -type f -name 'kwin_aerobubbles_config.so' -print -quit)"
if [[ -z "$CONFIG_PLUGIN" ]] || ! grep -a -q 'ServiceTypes' -- "$CONFIG_PLUGIN" \
    || ! grep -a -q 'KCModule' -- "$CONFIG_PLUGIN"; then
    echo "Build finished but the AeroBubbles settings module was not created." >&2
    echo "Check that KF6 KCMUtils and Config development packages are installed." >&2
    exit 1
fi

printf '\nBuild successful: %s\n' "$PLUGIN"
printf 'Embedded KWin effect metadata: yes\n'
printf 'Configuration module: %s\n' "$CONFIG_PLUGIN"
