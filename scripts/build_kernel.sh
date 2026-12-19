#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC_DIR="${ROOT_DIR}/Kisak-Strike"
BUILD_DIR="${SRC_DIR}/build-kernel-arm64"

echo "==> Configuring Kisak-Strike Dedicated Kernel (macOS arm64)..."
cmake -S "${SRC_DIR}" -B "${BUILD_DIR}" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DDEDICATED=ON \
  -DUSE_ROCKETUI=OFF \
  -DUSE_BULLET_PHYSICS=ON \
  -DDISABLE_ASM=ON \
  -DDISABLE_SSSE3=ON \
  -DDISABLE_SSSE4=ON \
  -DDISABLE_AESNI=ON

if [ $# -gt 0 ]; then
  echo "==> Building requested target(s): $*"
  ninja -C "${BUILD_DIR}" "$@"
else
  echo "==> Building Dedicated Source Kernel ring targets..."
  ninja -C "${BUILD_DIR}" \
    libtier0_client libvstdlib_client tier1_client interfaces_client appframework_client \
    mathlib_client mathlib_extended_client \
    libprotobuf cryptopp-object bzip2_client quickhull_client vpklib_client \
    filesystem_stdio_client dmxloader_client tier2_client tier3_client bitmap_client vtf_client \
    steam_api shaderapiempty_client shaderlib_client materialsystem_client \
    datacache_client bonesetup_client studiorender_client particles_client \
    soundemittersystem_client scenefilecache_client choreoobjects_client bulletvphysics_client \
    vscript_client responserules_runtime_client kisak_gcsdk_client vgui_controls_client localize_client \
    matchmaking_ds_client engine_client dedicated_client srcds_osx server_client
fi
