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

## Experimental asynchronous presentation

With `-metal_async_present` and VSync off, one background request waits for the next drawable. The render thread submits every scene to the GPU. When a drawable is ready, the same command buffer also copies the current back buffer and presents it. Other frames skip the final copy and presentation. No older frames queue up for the display. GPU completion still controls reuse of the three frame slots. The default path and VSync-enabled games keep blocking presentation.

From the workspace root, run the two benchmarks on the same display, or launch an interactive match with the last command.

```sh
./scripts/benchmark_dust2.py -metal -metal_stats
./scripts/benchmark_dust2.py -metal -metal_stats -metal_async_present
./scripts/play_csgo.sh de_dust2 10 -metal -metal_async_present -mat_vsync 0 +fps_max 0
```

With `-metal_stats`, each 300-frame report includes elapsed seconds, drawables submitted to Metal, and presented callbacks with positive (`shown`) or zero (`replaced`) presentation times. Callbacks can cross a report boundary. Divide the sum of `shown` by the sum of `elapsed` across complete intervals during play to estimate displayed frames per second. Rendering extra frames costs GPU time and power even when the display cannot show them all.

On the M3 Pro built-in display with ProMotion enabled, the same build gave the following Dust II results at 1280×800. The fixed views used the three-camera benchmark with nine stationary bots. Desktop fullscreen used `-fullscreen -noexclusivefs` in place of `-windowed`, with the original 1280×800 back buffer. For the active-bot run, the local player stayed at CT spawn for 15 seconds with `net_graph 1`.

| Mode | Async | Engine FPS | 1% low FPS | Shown/s (approx.) |
| --- | --- | ---: | ---: | ---: |
| Window, fixed views | Off | 119.70 | 70.11 | 119.4 |
| Window, fixed views | On | 352.58 | 112.10 | 118.2 |
| Window, nine active bots | On | 308.26 | 92.76 | 117.4 |
| Desktop fullscreen, fixed views, run 1 | On | 256.54 | 44.17 | 109.3 |
| Desktop fullscreen, fixed views, run 2 | On | 351.61 | 103.66 | 117.8 |

In the windowed fixed views, render-thread time to obtain or poll for a drawable dropped from 6.25 ms to about 0.002 ms per frame. The displayed rates use complete 300-frame intervals within each timed sample. These short runs measure throughput and frame pacing. They do not measure input latency.

## Visual checks

### Lightmap updates during play

In a local Dust II match, join CT, enable `sv_cheats 1`, stop the bots with `bot_stop 1`, and run `give weapon_ak47`. Once equipped, use `setpos -410 180 60` and `setang 2 85 0`. Capture a reference, fire a burst, then repeat both camera commands after the muzzle flash fades. Walk toward the double doors. Repeat with and without `-metal_async_present`.

The roadway should retain the stone texture and shadows across its full width. Previously the first burst left solid black polygons even after the camera returned to its starting position. A lightmap update can lock an entire page and edit only a few surfaces. On the first non-discard rewrite, Metal recovers the previous contents of that page and retains them for later edits. Subsequent uploads go through the render queue so earlier draws finish reading the old contents first.

### Other maps and shadows

The Dust II T-spawn capture shows the railing and pole shadows on the road. Mirage and Inferno both entered a local match with nine bots and exited with status 0 under `MTL_DEBUG_LAYER=1`. An earlier Mirage run showed black geometry at CT spawn. This did not recur in the follow-up captures, including the one with the shader comparison fix. To recheck it, join CT on a local server and use `sv_cheats 1`, `setpos -1830 -1896 -201` and `setang 0 0 0`.

## Profiling

Use `./scripts/benchmark_dust2.py -metal -metal_stats` and read the lines starting with `[ToMetal]` in `/tmp/bench_csgo_metal.log`. Each line covers 300 frames. The drawable and slot times measure CPU time on the render thread. With asynchronous presentation, `drawable` includes only the poll and request scheduling. The GPU durations of the scene and presentation commands can overlap with CPU waits.

The renderer reads the previous run's pipeline archive from `game/csgo/shader_cache_metal.bin`. It builds a separate archive for eligible color pipelines used in this run and replaces the file on clean shutdown. A failed serialization leaves the previous file intact. Depth-only pipelines use the in-memory cache.

On macOS, static prop color data loads synchronously to protect the shared vertex buffer pool. Large maps may take longer to load.

Both renderers still report shader references and open VPK files during shutdown. The radar panel displays player markers but lacks the background map in the tested UI.
