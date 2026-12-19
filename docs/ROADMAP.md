# Engineering Architecture & 5-Phase Roadmap

## Architectural Principles

1. **`cstrike15` Trunk + Native `arm64-apple-darwin` Platform Layer**: Preserve CS:GO's split-screen, Protobuf netmessages, and entity/weapon hierarchy (`Kisak-Strike` on branch `macos-arm64`), porting low-level platform primitives (`tier0`, ARMv8 `cntvct_el0` hardware timers, atomics, 16-byte memory alignment, `sse2neon` NEON SIMD, and 64-bit Squirrel VScript ARM64 MFP ABI) natively to Apple Silicon.
2. **Unified Modular Subsystems (`bin/osx64`)**: Decouple macOS builds from legacy 32-bit Carbon/ATSUI APIs and static `_OSX` shader conglomeration so `csgo_osx64` and `srcds_osx` share a single clean, modular `game/bin/osx64/*.dylib` architecture matching 64-bit POSIX conventions.
3. **Hardware-Accelerated Graphics Today + Pluggable Modern Backends**: Bring up full SM3.0 (`DXSupportLevel 95`) 3D rendering immediately via 64-bit `ToGL` (`libtogl_client.dylib` -> macOS `AppleMetalOpenGLRenderer`) + modular `shaderapidx9_client.dylib` & `stdshader_dx9_client.dylib` + isolated `RocketUI` (`RmlUi`), keeping `IShaderAPI` modular for future Vulkan/MoltenVK or pure-Metal backends.

---

## Phase Checklist

- **Phase 1: Source Headless Kernel (`arm64` Native)** *(Completed & Runtime-Verified)*
  - [x] **Ring 0**: CMake `arm64-apple-darwin` toolchain & `@loader_path` rpath wiring, `tier0` (`cntvct_el0`/`cntfrq_el0` 24 MHz timer, Apple Silicon CPU topology), `vstdlib`, `tier1` (`bin/osx64` loader), `interfaces`, `appframework`, `mathlib` & `mathlib_extended` (`sse2neon`)
  - [x] **Ring 1**: `protobuf-2.5.0` (`arm64` + native `protoc`), `crypto++-5.61`, `bzip2`, `quickhull`, `vpklib`, `filesystem_stdio`, `dmxloader`, `tier2`, `tier3`, `bitmap`, `vtf`
  - [x] **Ring 2**: `stub_steam` (`libsteam_api.dylib`), `shaderapiempty`, modular `materialsystem` & `shaderlib`, `datacache`, `studiorender`, `bonesetup`, `particles`, `soundemittersystem`, `scenefilecache`, `choreoobjects`, `bulletvphysics` (`bullet3`), `vscript` (`_SQ64` + ARM64 C++ member-function-pointer ABI encoding)
  - [x] **Ring 3**: `engine_ds`, `dedicated`, `srcds_osx`, `matchmaking_ds_client.dylib`, `Server_CSGO` (`server_client.dylib`)

- **Phase 2: 2020–2023 (`1.38.8.1` Legacy) Asset Compatibility & 128-Tick Server Simulation** *(Completed & Runtime-Verified on Real `de_dust2`)*
  - [x] **VBSP v21 & StaticProp v11**: Added `StaticPropLumpV11_t` (`m_flUniformScale`) deserialization in `engine/staticpropmgr.cpp` for 2020+ CS:GO official & community maps
  - [x] **2023 `items_game.txt` Weapon Database Synthesis**: Synthesized all 81 `CCSWeaponInfo` records directly from `CEconItemSchema` (`CCStrike15ItemDefinition` + static attributes) in `cs_weapon_parse.cpp`, replacing legacy removed `scripts/weapon_*.txt` files and supporting 2020+ `BotProfile.db` `'Rank'` attributes
  - [x] **2023 Sound & Choreo Scene Scaling**: Expanded `MAX_SOUND_INDEX_BITS` to `15` (`32,768` sounds) and switched `CGameResponseSystem` to lazy on-playback scene/VO precaching for `1.38.8.1`'s `18,293` custom-agent `.vcd` scenes while keeping `1.38.8.1` `SendTable` CRC & `NET_MAX_PAYLOAD` wire compatibility intact
  - [x] **Asset Tooling & 128-Tick Verification**: Added `scripts/download_csgo_assets.sh` (native `arm64` `DepotDownloader` QR downloader), `scripts/mount_csgo_assets.sh`, `scripts/generate_minimal_csgo_assets.py`, and verified 128-tick `srcds_osx` simulation on real 311 MB `de_dust2.bsp` + 6 AI Bots (`132.8 FPS`, `0.03 ms` Svms) via `scripts/smoke_test_dust2.sh`

- **Phase 3: Full Native `arm64` Client Stack, CoreAudio, 3D Rendering & RocketUI** *(Completed & Runtime-Verified on Real `de_dust2`)*
  - [x] **Peripherals, `SDL2` CoreAudio & ARM64 NEON MP3**: Ported `SDL2` Cocoa `appframework` & `inputsystem`, enabled `SDL2` CoreAudio (`AUDIO_SUBSYSTEM_SDL`) output on macOS, implemented clean-room `vaudio_miles_client.dylib` (`VAudio002` via ARM64 NEON `minimp3`), `valve_avi`, `jpeglib`, and Clang C++14-compliant `datamodel` / `dmserializers`
  - [x] **64-bit `ToGL`, VPK Shader Alignment & On-Demand GLSL Compilation**: Ported `libtogl_client.dylib` atop macOS `AppleMetalOpenGLRenderer`, auto-mounted `platform_pak01_dir.vpk`, fixed `CFileSystem_Stdio::GetOptimalIOConstraints` VPK alignment initialization for `.vcs` shader unpacking, and enabled on-demand OpenGL dynamic shader combo compilation (`shaderapidx9_client.dylib` + `stdshader_dx9_client.dylib`)
  - [x] **VGUI2 & RocketUI (`RmlUi`)**: Ported 64-bit `FreeType2` + `Fontconfig` `vgui_surfacelib`, `vgui2`, `vguimatsurface`, `serverbrowser` (with 64-bit `_client.dylib` `PlatformMenu.vdf` fallback), `RmlCore`, `RmlDebugger`, and `rocketui_client.dylib`
  - [x] **Unified Client & Listen-Server Runtime**: Ported `csgo_osx64`, `launcher_client.dylib`, unified `engine_client.dylib` (with LAN `eServerModeNoAuthentication` challenge/connect support & `recvfrom` address-length reset), clean-room `ISteam*` interfaces, `matchmaking_client.dylib`, and `Client_CSGO` (`client_client.dylib`) — verified end-to-end in real 2023 `de_dust2` 3D rendering + 6 AI Bots + CoreAudio via `scripts/smoke_test_dust2.sh`

- **Phase 4: Next-Gen Physics, Spatial Audio & Modern Shader Backend** *(Planned)*
  - [ ] Integrate `VPhysics-Jolt` (`arm64` NEON multithreaded physics) alongside `bulletvphysics`
  - [ ] Integrate open-source `ValveSoftware/steam-audio` (`phonon` HRTF spatial audio)
  - [ ] Full 2020+ `Character` Uber Shaders, Agent models, and optional Vulkan (`dxvk-native` + `MoltenVK`) or native Metal `IShaderAPI` backend

- **Phase 5: Panorama UI Compatibility Layer & macOS `.app` Bundle** *(Planned)*
  - [ ] `RmlUi` + lightweight JS runtime (`QuickJS`) compatibility bridge for unpacked `1.38.7.9` Panorama HUD/Buy Menu layouts
  - [ ] Self-contained macOS `CSGO.app` bundle packaging (`@executable_path` bundling for Homebrew dylibs, icon, `Info.plist`, and ad-hoc/Developer ID signing)
