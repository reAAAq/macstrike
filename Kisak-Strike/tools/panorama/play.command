#!/bin/bash
# Start in the local Panorama main menu. Do not auto-connect to a map.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
game="$(cd "$here/../../../game" && pwd)"
cd "$game"
if [[ ! -r csgo/rocketui/legacy/index.html || ! -r csgo/rocketui/legacy/modes.js ]]; then
    echo "Missing local menu resources. Run tools/panorama/build_runtime.py first." >&2
    exit 1
fi
export DYLD_LIBRARY_PATH="$game/bin/osx64:$game/csgo/bin/osx64:/opt/homebrew/lib"
presentation=(-metal_async_present -windowed)
if [[ "${1:-}" == "--promotion" ]]; then
    shift
    # Keep the system display mode. Let SDL cover the internal panel without
    # a separate fullscreen Space and let the display worker pace its copies.
    export SDL_VIDEO_MAC_FULLSCREEN_SPACES=0
    presentation=(-metal_display_link -fullscreen -noexclusivefs)
fi
exec ./csgo_osx64 -game "$game/csgo" -metal "${presentation[@]}" \
    -insecure -novid -nobreakpad -w 1280 -h 800 -language schinese \
    +con_enable 1 +sv_lan 1 +bot_join_after_player 0 \
    +rocket_hud_panorama 4 +cl_panorama_source 1 "$@"
