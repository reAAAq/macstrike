#!/bin/bash
# Start in the local Panorama menu, or use --match [map] [quota] [-metal|-gl].
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
game="$(cd "$here/../../../game" && pwd)"
cd "$game"
backend=-metal
if [[ "${1:-}" == "--match" ]]; then
    shift
    map_name="${1:-de_dust2}"
    bot_count="${2:-10}"
    backend="${3:--metal}"
    case "$backend" in
        -metal|-gl) ;;
        *) echo "Expected -metal or -gl after map and bot quota" >&2; exit 2 ;;
    esac
    set -- +cl_crosshairstyle 4 +bot_quota_mode fill +bot_quota "$bot_count" \
        +map "$map_name" +mp_warmup_end "${@:4}"
elif [[ ! -r csgo/rocketui/legacy/index.html || ! -r csgo/rocketui/legacy/modes.js ]]; then
    echo "Missing local menu resources. Run tools/panorama/build_runtime.py first." >&2
    exit 1
fi
export DYLD_LIBRARY_PATH="$game/bin/osx64:$game/csgo/bin/osx64:/opt/homebrew/lib"
# Keep compatibility with the previous ProMotion shortcut.
if [[ "${1:-}" == "--promotion" ]]; then
    shift
fi
windowed=false
set_language=true
set_vsync=true
for arg in "$@"; do
    case "$arg" in
        -windowed|-window|-sw|-startwindowed) windowed=true ;;
        -language) set_language=false ;;
        -mat_vsync) set_vsync=false ;;
    esac
done
if [[ "$set_language" == true ]]; then
    set -- -language schinese "$@"
fi

if [[ "$backend" == "-metal" && "$windowed" == false ]]; then
    # Keep the system display mode. The link defaults to 120 Hz.
    export SDL_VIDEO_MAC_FULLSCREEN_SPACES=0
    if [[ "$set_vsync" == true ]]; then
        set -- -mat_vsync 0 "$@"
    fi
    set -- -metal_display_link -fullscreen -noexclusivefs "$@"
elif [[ "$backend" == "-metal" ]]; then
    set -- -metal_async_present "$@"
elif [[ "$windowed" == false ]]; then
    set -- -windowed "$@"
fi
exec ./csgo_osx64 -game "$game/csgo" "$backend" \
    -insecure -novid -nobreakpad -w 1280 -h 800 \
    +con_enable 1 +sv_lan 1 +bot_join_after_player 0 \
    +rocket_hud_panorama 4 +cl_panorama_source 1 "$@"
