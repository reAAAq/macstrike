#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC_DIR="${ROOT_DIR}/src"
BUILD_DIR="${SRC_DIR}/build-client-arm64"

echo "==> Configuring MacStrike Full Native Client (macOS arm64)..."
cmake -S "${SRC_DIR}" -B "${BUILD_DIR}" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DBUILD_SHARED_LIBS=OFF \
  -DDEDICATED=OFF \
  -DUSE_ROCKETUI=ON \
  -DUSE_SCALEFORM=OFF \
  -DUSE_BULLET_PHYSICS=ON \
  -DUSE_KISAK_PHYSICS=OFF \
  -DDISABLE_ASM=ON \
  -DDISABLE_SSSE3=ON \
  -DDISABLE_SSSE4=ON \
  -DDISABLE_AESNI=ON

# Ensure appframework_client.a is rebuilt with SDL2 support if build_kernel.sh (-DDEDICATED=ON) ran previously
if [ -f "${SRC_DIR}/lib/public/osx64/appframework_client.a" ] && ! nm "${SRC_DIR}/lib/public/osx64/appframework_client.a" 2>/dev/null | grep -q "CreateSDLMgr"; then
  rm -f "${SRC_DIR}/lib/public/osx64/appframework_client.a"
fi

if [ $# -gt 0 ]; then
  echo "==> Building requested target(s): $*"
  ninja -C "${BUILD_DIR}" "$@"
else
  echo "==> Building full native macOS arm64 CS:GO client & server stack..."
  ninja -C "${BUILD_DIR}" \
    libtier0_client libvstdlib_client tier1_client interfaces_client appframework_client \
    mathlib_client mathlib_extended_client \
    libprotobuf cryptopp-object bzip2_client jpeglib_client quickhull_client vpklib_client \
    filesystem_stdio_client dmxloader_client dmserializers_client tier2_client tier3_client \
    bitmap_client vtf_client meshutils_client raytrace_client resourcefile_client fgdlib_client \
    steam_api inputsystem_client soundsystem_lowlevel videocfg_client valve_avi_client vaudio_miles_client vaudio_celt_client \
    libtogl_client shaderapiempty_client shaderlib_client materialsystem_client \
    shaderapidx9_client stdshader_dx9_client \
    datacache_client bonesetup_client studiorender_client particles_client \
    soundemittersystem_client scenefilecache_client choreoobjects_client bulletvphysics_client \
    vscript_client responserules_runtime_client kisak_gcsdk_client localize_client \
    vgui_surfacelib_client vgui_controls_client matsys_controls_client vgui2_client \
    vguimatsurface_client serverbrowser_client \
    RmlCore RmlDebugger rocketui_client \
    matchmaking_ds_client matchmaking_client \
    engine_client dedicated_client srcds_osx launcher_client csgo_osx64 \
    server_client client_client
fi
