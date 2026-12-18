# Native Metal on macOS arm64

The macOS client uses Metal by default. Pass `-gl` to run the existing OpenGL path. Both use `libtogl_client.dylib`. The Metal path translates D3D9 bytecode at runtime, caches graphics pipelines, and renders RocketUI on the active render pass.

## Local checks

Run these commands from the parent workspace with the client configured and the local game assets mounted.

```sh
ninja -C Kisak-Strike/build-client-arm64 -j8 libtogl_client shaderapidx9_client rocketui_client engine_client client_client launcher_client csgo_osx64 tometal_shader_test
Kisak-Strike/build-client-arm64/togl/tometal_shader_test
./scripts/smoke_test_dust2.sh
./scripts/benchmark_dust2.py -metal --capture
./scripts/benchmark_dust2.py -gl --capture
```

The standalone test checks matrix register indices for relative addressing and all six comparisons for `ifc` and `breakc`. Incorrect indices or conditions can compile successfully and still deform animated models or disable shadows.

The benchmark enters a local match, waits for nine bots, checks each camera position and samples three views for four seconds each. Bot spawn positions can vary between launches. Screenshots are taken before the timed section.

## Dust II measurements

One 1280×800 windowed run per backend on an Apple M3 Pro with `fps_max 0` and `mat_vsync 0` gave the following results.

| Renderer | Frames | Average FPS | 1% low FPS | 99th percentile frame time |
| --- | ---: | ---: | ---: | ---: |
| Metal | 1,440 | 119.38 | 62.70 | 15.17 ms |
| OpenGL | 2,781 | 230.77 | 98.32 | 8.87 ms |

The initial Metal result included about 5–7 ms per frame waiting for a drawable in a separate profiling run. The results depend on the display and window configuration.

## Why Metal ran near 120 FPS

On this M3 Pro, the saved SDL display was the built-in ProMotion panel. The render thread waited inside `CAMetalLayer.nextDrawable` for a reusable presentation buffer. With `displaySyncEnabled` off, a separate SDL/Metal clear-only test on that panel still averaged 120.6 submissions/s and spent 7.91 ms per frame in `nextDrawable`.

For the following runs, the same client binary ran `./scripts/benchmark_dust2.py -metal -metal_stats` with its 1280×800 window centered entirely on each display. The benchmark sets `fps_max 0` and `mat_vsync 0`. The 120 FPS menu limit only applies when disconnected. Each row represents a single run. The engine counts frames even when the compositor replaces one before scanout.

| SDL index on test Mac | Display | Maximum Hz | Engine FPS | 1% low FPS | Mean frame time |
| ---: | --- | ---: | ---: | ---: | ---: |
| 0 | Built-in Retina | 120 | 120.00 | 64.77 | 8.33 ms |
| 1 | VG258QM | 240 | 314.08 | 103.35 | 3.18 ms |
| 2 | ZOWIE XL LCD | 144 | 222.80 | 71.28 | 4.49 ms |

To repeat, close the client and save the desired `sdl_displayindex` in `game/csgo/cfg/config.cfg` before launching. The engine reads this setting during startup. Check where the window opens, as display numbering varies by setup. Restore the original value after testing.

## Visual checks

The Dust II T-spawn capture shows the railing and pole shadows on the road. Mirage and Inferno both entered a local match with nine bots and exited with status 0 under `MTL_DEBUG_LAYER=1`. An earlier Mirage run showed black geometry at CT spawn. This did not recur in the follow-up captures, including the one with the shader comparison fix. To recheck it, join CT on a local server and use `sv_cheats 1`, `setpos -1830 -1896 -201` and `setang 0 0 0`.

## Profiling

Use `./scripts/benchmark_dust2.py -metal -metal_stats` and read the lines starting with `[ToMetal]` in `/tmp/bench_csgo_metal.log`. Each line covers 300 frames. The drawable and slot times measure CPU waits. The GPU durations of the scene and presentation commands can overlap with those waits.

The renderer reads the previous run's pipeline archive from `game/csgo/shader_cache_metal.bin`. It builds a separate archive for eligible color pipelines used in this run and replaces the file on clean shutdown. A failed serialization leaves the previous file intact. Depth-only pipelines use the in-memory cache.

On macOS, static prop color data loads synchronously to protect the shared vertex buffer pool. Large maps may take longer to load.

Both renderers still report shader references and open VPK files during shutdown. The radar panel displays player markers but lacks the background map in the tested UI.
