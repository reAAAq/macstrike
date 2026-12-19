# Build MacStrike on Apple Silicon

Use an Apple Silicon Mac with Xcode Command Line Tools, Homebrew and Python 3.9 or later. Run these commands from the repository root.

## Build the client and server

~~~sh
brew install cmake ninja pkg-config sdl2 freetype fontconfig opus openal-soft openssl@3
./scripts/build_client.sh
~~~

The build writes executables and libraries to the local `game/` directory. Keep this separate from [src/game/](../src/game/), which contains the client, server and shared gameplay code.

The [engine](../src/engine/), [Metal renderer](../src/tometal/) and [interface tools](../src/tools/panorama/) live under [src/](../src/). Client and dedicated server builds use separate CMake caches under `src/build-client-arm64/` and `src/build-kernel-arm64/`. Run the build scripts again after moving the source tree so CMake records the new paths.

## Prepare game files

Use your own CS:GO Legacy installation. The mount script creates links to your files, including the configuration directory. Use a separate copy if you want to keep your Steam settings isolated. Start with a fresh checkout because mounting replaces matching entries under game/csgo.

~~~sh
git clone https://github.com/SwagSoftware/Kisak-Strike-Files.git
mkdir -p game
git -C Kisak-Strike-Files archive 42f8836afa9cc5df5f9efcf558dff106220765bd csgo/rocketui | tar -xf - -C game
./scripts/mount_csgo_assets.sh "/path/to/Counter-Strike Global Offensive/csgo"
~~~

The optional download helper expects a separately installed [DepotDownloader](https://github.com/SteamRE/DepotDownloader) executable at tools/depotdownloader/DepotDownloader.

## Generate the interface and play

~~~sh
cd src
python3 -m venv build-client-arm64/pano-tools
py=build-client-arm64/pano-tools/bin/python
"$py" -m pip install -r tools/panorama/requirements.txt
"$py" tools/panorama/build_hud.py ../game/csgo --verify-all
"$py" tools/panorama/build_runtime.py ../game/csgo
tools/panorama/play.command
~~~

The menu defaults to Simplified Chinese. See the [interface notes](../src/tools/panorama/README.md) and [practice tests](../src/tools/panorama/PRACTICE.md) for launch options and local testing.

## Source and notices

The port starts from [Kisak-Strike at 4c2fdc31](https://github.com/SwagSoftware/Kisak-Strike/tree/4c2fdc31432b4f5b911546c8c0d499a9cff68a85). The import omits precompiled libraries, tools and build caches. The [upstream README](upstream/Kisak-Strike.md#licenses) includes the inherited terms. The [SDK license](../LICENSE) and [third-party notices](../thirdpartylegalnotices.txt) are from the [corresponding Source SDK revision](https://github.com/ValveSoftware/source-sdk-2013/tree/0d8dceea4310fde5706b3ce1c70609d72a38efdf). Individual dependencies retain their own notices.
