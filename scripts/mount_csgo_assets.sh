#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TARGET_CSGO="${ROOT_DIR}/game/csgo"

if [ $# -lt 1 ]; then
  cat << 'EOF'
Usage: ./scripts/mount_csgo_assets.sh <path-to-CSGO-assets-root>

Mounts (symlinks) 2020-2023 CS:GO Legacy (1.38.7.9 / Depot 731) VPK archives,
maps, scripts, resource, sound, and cfg directories into ./game/csgo/ without
duplicating ~17-30 GB on disk, while preserving native arm64 binaries in
./game/csgo/bin/osx64/ and RocketUI layouts in ./game/csgo/rocketui/.

Examples:
  ./scripts/mount_csgo_assets.sh ./assets/csgo-1.38.7.9
  ./scripts/mount_csgo_assets.sh "$HOME/Library/Application Support/Steam/steamapps/common/Counter-Strike Global Offensive"
EOF
  exit 1
fi

SRC_ROOT="$(cd "$1" && pwd)"
if [ -d "${SRC_ROOT}/csgo" ]; then
  SRC_CSGO="${SRC_ROOT}/csgo"
elif [ -f "${SRC_ROOT}/pak01_dir.vpk" ]; then
  SRC_CSGO="${SRC_ROOT}"
else
  echo "ERROR: Could not locate csgo/pak01_dir.vpk under: ${SRC_ROOT}" >&2
  exit 1
fi

mkdir -p "${TARGET_CSGO}"

echo "==> Mounting CS:GO (1.38.7.9) assets from: ${SRC_CSGO}"
shopt -s nullglob
for entry in "${SRC_CSGO}"/*; do
  base="$(basename "${entry}")"
  # Never overwrite our native arm64 GameDLLs (bin/) or open-source RocketUI assets (rocketui/)
  if [ "${base}" = "bin" ] || [ "${base}" = "rocketui" ]; then
    continue
  fi

  dest="${TARGET_CSGO}/${base}"
  # On macOS/BSD, `ln -sfn` into an existing REAL directory places the link inside it.
  # Cleanly replace any non-symlink minimal placeholder directory/file first.
  if [ -e "${dest}" ] && [ ! -L "${dest}" ]; then
    rm -rf "${dest}"
  fi
  ln -sfn "${entry}" "${dest}"
done

# Ensure gameinfo.txt exists (Depot 731 includes gameinfo.txt, but keep a clean fallback if needed)
if [ ! -e "${TARGET_CSGO}/gameinfo.txt" ]; then
  echo "WARNING: gameinfo.txt not found in mounted depot; generating fallback gameinfo.txt..."
  "${ROOT_DIR}/scripts/generate_minimal_csgo_assets.py" >/dev/null
fi

# Also link platform/ and bin/*.cfg (dxsupport.cfg, dxsupport_mac.cfg, vidcfg.bin) if present
SRC_PARENT="$(cd "${SRC_CSGO}/.." && pwd)"
if [ -d "${SRC_PARENT}/platform" ]; then
  DEST_PLATFORM="${ROOT_DIR}/game/platform"
  if [ -e "${DEST_PLATFORM}" ] && [ ! -L "${DEST_PLATFORM}" ]; then
    rm -rf "${DEST_PLATFORM}"
  fi
  ln -sfn "${SRC_PARENT}/platform" "${DEST_PLATFORM}"
  echo "==> Linked platform directory: ${SRC_PARENT}/platform"
fi

if [ -d "${SRC_PARENT}/bin" ]; then
  mkdir -p "${ROOT_DIR}/game/bin"
  for bfile in "${SRC_PARENT}/bin"/dxsupport*.cfg "${SRC_PARENT}/bin"/vidcfg.bin; do
    if [ -e "${bfile}" ]; then
      ln -sfn "${bfile}" "${ROOT_DIR}/game/bin/$(basename "${bfile}")"
    fi
  done
  echo "==> Linked DXSupport hardware configs into ${ROOT_DIR}/game/bin/"
fi

echo "==> Asset mount complete! Native arm64 binaries remain intact in ${TARGET_CSGO}/bin/osx64/."
