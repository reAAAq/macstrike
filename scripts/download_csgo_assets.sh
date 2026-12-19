#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DD_BIN="${ROOT_DIR}/tools/depotdownloader/DepotDownloader"
CORE_FILELIST="${ROOT_DIR}/scripts/csgo_core_filelist.txt"
ASSET_DIR="${ROOT_DIR}/assets/csgo-1.38.7.9"

MODE="core"
EXTRA_MAP=""
STEAM_USER="${STEAM_USER:-}"
USE_STANDALONE_APP=0

usage() {
  cat << 'EOF'
Usage: ./scripts/download_csgo_assets.sh [options]

Downloads CS:GO 1.38.7.9 shared assets (Depot 731) natively on Apple Silicon via
SteamRE/DepotDownloader using Steam Mobile QR login, then auto-mounts into ./game/csgo/.

Options:
  (default)             Mode A (~16-18 GB): Full VPKs/sounds/scripts + 8 classic maps
                        (de_dust2, de_mirage, de_inferno, de_nuke, de_overpass, de_train, de_cache, cs_office),
                        skipping ~12 GB of Danger Zone maps & WebM background videos.
  --map <mapname>       Download a single additional map on demand (e.g. --map de_ancient)
  --full                Mode B (~30 GB): Download entire Depot 731 without filtering
  --dir <path>          Custom download directory (default: ./assets/csgo-1.38.7.9; supports external SSD)
  --user <username>     Optional Steam account name so -remember-password caches token for future runs
  --app4465480          Use standalone AppID 4465480 directly instead of AppID 730 (-branch csgo_legacy)
  -h, --help            Show this help
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --full)
      MODE="full"
      shift
      ;;
    --map)
      MODE="map"
      EXTRA_MAP="${2:?ERROR: --map requires a map name (e.g. de_ancient)}"
      shift 2
      ;;
    --dir)
      ASSET_DIR="${2:?ERROR: --dir requires a target directory path}"
      shift 2
      ;;
    --user)
      STEAM_USER="${2:?ERROR: --user requires your Steam login username}"
      shift 2
      ;;
    --app4465480)
      USE_STANDALONE_APP=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "ERROR: Unknown option: $1" >&2
      usage
      exit 1
      ;;
  esac
done

if [ ! -x "${DD_BIN}" ]; then
  echo "ERROR: DepotDownloader binary not found at ${DD_BIN}" >&2
  exit 1
fi

mkdir -p "${ASSET_DIR}"

TMP_MAP_LIST=""
cleanup() {
  if [ -n "${TMP_MAP_LIST}" ] && [ -f "${TMP_MAP_LIST}" ]; then
    rm -f "${TMP_MAP_LIST}"
  fi
}
trap cleanup EXIT

FILTER_ARGS=()
if [ "${MODE}" = "core" ]; then
  echo "==> [Mode A] Slim Core CS:GO 1.38.7.9 Asset Pack (~16-18 GB)"
  echo "    Included : pak01_*.vpk, scripts, sounds, cfg, resource, platform + 8 classic maps"
  echo "    Excluded : Danger Zone / Coop maps & Panorama WebM videos (~12+ GB saved)"
  FILTER_ARGS=(-filelist "${CORE_FILELIST}")
elif [ "${MODE}" = "map" ]; then
  TMP_MAP_LIST="$(mktemp)"
  printf 'regex:^csgo[/\\\\]maps[/\\\\]%s\\.(bsp|nav|kv|txt)$\n' "${EXTRA_MAP}" > "${TMP_MAP_LIST}"
  echo "==> [Single Map Add-on] Downloading map '${EXTRA_MAP}' into ${ASSET_DIR}..."
  FILTER_ARGS=(-filelist "${TMP_MAP_LIST}")
else
  echo "==> [Mode B] Full CS:GO 1.38.7.9 Depot 731 Asset Pack (~30 GB)"
fi

AUTH_ARGS=(-qr -remember-password)
if [ -n "${STEAM_USER}" ]; then
  AUTH_ARGS=(-username "${STEAM_USER}" -qr -remember-password)
fi

run_download() {
  local app_mode="$1"
  if [ "${app_mode}" = "730" ]; then
    echo "==> Connecting to Steam Content Servers (AppID 730 / branch: csgo_legacy / Depot 731)..."
    "${DD_BIN}" \
      -app 730 \
      -depot 731 \
      -branch csgo_legacy \
      -os windows \
      -max-downloads 16 \
      -dir "${ASSET_DIR}" \
      "${AUTH_ARGS[@]}" \
      "${FILTER_ARGS[@]}"
  else
    echo "==> Connecting to Steam Content Servers (Standalone AppID 4465480 / Depot 731)..."
    "${DD_BIN}" \
      -app 4465480 \
      -depot 731 \
      -os windows \
      -max-downloads 16 \
      -dir "${ASSET_DIR}" \
      "${AUTH_ARGS[@]}" \
      "${FILTER_ARGS[@]}"
  fi
}

echo "==> Target directory: ${ASSET_DIR}"
echo "==> Scan the QR code below using the Steam Mobile App when prompted:"
echo ""

if [ "${USE_STANDALONE_APP}" -eq 1 ]; then
  run_download "4465480"
else
  if ! run_download "730"; then
    echo ""
    echo "==> AppID 730 (csgo_legacy) did not complete; retrying via standalone AppID 4465480..."
    run_download "4465480"
  fi
fi

if [ -f "${ASSET_DIR}/csgo/pak01_dir.vpk" ]; then
  echo ""
  echo "==> Download complete! Auto-mounting CS:GO 1.38.7.9 assets into ${ROOT_DIR}/game/csgo/..."
  "${ROOT_DIR}/scripts/mount_csgo_assets.sh" "${ASSET_DIR}"
  echo ""
  echo "==> Ready! You can now test launching de_dust2:"
  echo "    cd \"${ROOT_DIR}/game\" && ./csgo_osx64 -game csgo -novid -windowed -w 1280 -h 720 -insecure -nobreakpad +map de_dust2"
else
  echo "==> Map/partial download finished into: ${ASSET_DIR}"
fi
