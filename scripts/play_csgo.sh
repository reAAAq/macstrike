#!/usr/bin/env bash
# Launch a local bot match with the same display settings as the Panorama menu.
# Usage: ./scripts/play_csgo.sh [map_name] [bot_quota] [-metal|-gl] [extra game arguments...]
# Examples: ./scripts/play_csgo.sh de_dust2 10
#           ./scripts/play_csgo.sh de_mirage 10 -metal -windowed
#           ./scripts/play_csgo.sh de_dust2 10 -gl
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
exec "$ROOT_DIR/Kisak-Strike/tools/panorama/play.command" --match "$@"
