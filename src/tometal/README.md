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

## Display-linked presentation on macOS 14 and later

With VSync off, `-metal_display_link` runs a dedicated Core Animation display link
on a worker thread and requests 120 Hz. Set `-metal_display_hz N` to choose another
target. Core Animation decides the actual cadence. Older systems or failed link
initialization use drawable prefetch. The ordinary VSync path is unchanged.

The scene queue copies its result into a private BGRA texture before it can reuse
the D3D back buffer. The pool contains five slots. Only successful GPU completions
publish a snapshot. Each display callback takes at most one previously unseen
frame and scales it onto the supplied drawable using a second command queue.
A texture stays reserved through the end of that GPU copy. The renderer skips a
snapshot if every slot is busy. It never waits for a display callback.

Open `Kisak-Strike/tools/panorama/play.command` for the menu or run
`./scripts/play_csgo.sh de_dust2 10` from the workspace root for a local match.
Both default to desktop fullscreen with `-metal_display_link -mat_vsync 0`
and preserve the system display mode. The launcher uses the saved SDL display
selection. Verify the window is on the intended screen. The older
`play_promotion.command` shortcut still works. Pass `-windowed` to the menu
launcher to use windowed drawable prefetch.

### Repeat the Mirage benchmark

Run from the Kisak-Strike repository with the local Panorama prerequisites installed.
Keep the game in the foreground, leave ProMotion on and use `mat_vsync 0`.
The test uses an isolated game copy, a 1280×800 back buffer, nine bots, a
300 FPS engine cap and two 12-second turns by default. Bots are frozen for the
first turn and active for the second. Use `--active-seconds` for a longer
second turn. The test disables audio and closes its own process.

```sh
b=build-client-arm64
py="$b/pano-tools/bin/python"
ninja -C "$b" libtogl_client engine_client tometal_mailbox_test
"$b/togl/tometal_mailbox_test"
"$py" tometal/tests/test_present_trace.py
"$py" tools/panorama/test_client.py ../game "$b/link-full" --present display-link --desktop
"$py" tometal/tests/present_trace.py "$b/link-full/client.log" --samples "$b/link-full/samples.txt" --per-second
"$py" tools/panorama/test_client.py ../game "$b/link-long" --present display-link --desktop --active-seconds 60
```

Omit `--desktop` to measure a window or substitute `--present prefetch` to test
the old path. Use a separate output folder for each run. For manual play,
`-metal_present_trace` enables the same log records. The analyzer accepts lines
of the form `label start end` in host seconds as returned by `CACurrentMediaTime()`.

The render counter records scene submissions. A tick is a display callback,
including callbacks that find no completed snapshot. Presentation attempts are
grouped by submission time, while visible frames use unique positive Metal
`presentedTime` timestamps within the interval. A zero timestamp marks a
dropped submission. Interval endpoints can differ by a frame. For immediate
presentation with sync disabled, per-drawable timestamps can arrive faster than
a physical scanout and should not be read as a panel refresh rate.

### Built-in ProMotion panel on Apple M3 Pro

The internal display reported a 24–120 Hz range. The game covered the
1512×982-point desktop in the fullscreen runs. We sampled the foreground
application roughly four times per second and checked the window bounds.
Each row is a separate sample with the display link enabled.

| Mode | Bots | Seconds | Render FPS | Shown FPS | P99 interval | Longest interval |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Foreground fullscreen | Frozen | 12 | 278.04 | 119.98 | 8.33 ms | 8.34 ms |
| Foreground fullscreen | Active | 12 | 278.05 | 119.98 | 8.33 ms | 8.34 ms |
| Foreground fullscreen | Active | 60 | 276.60 | 117.34 | 16.67 ms | 158.33 ms |
| Unfocused fullscreen | Active | 60 | 276.28 | 94.33 | 16.67 ms | 275.00 ms |
| Foreground window | Active | 12 | 272.97 | 86.46 | 16.67 ms | 150.00 ms |

In the 60-second foreground turn, 36 of 60 one-second windows reached 120
distinct frames. The slowest had 98. There were 7,183 display callbacks,
39 without a fresh image. Of 7,144 submitted drawables, 103 returned zero
presentation times. The other 7,041 had distinct, increasing source frame IDs.
At 46.335 s, scene submissions paused for 158.07 ms. During that gap the
display link still fired 19 times, 17 without a new image. The trace does
not identify the cause of the scene stall.

The median delay from registration just before the display command buffer
commit to Metal's reported presentation time was 41.55 ms in that run.
This excludes input sampling, simulation and scene rendering.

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

With `-metal_async_present` and VSync off, one background request waits for the next drawable. The render thread submits every scene to the GPU. When a drawable is ready, the same command buffer also copies the current back buffer and presents it. Other frames skip the final copy and presentation. No older frames queue up for the display. GPU completion still controls reuse of the three frame slots. VSync-enabled games and direct binary launches without either presentation flag keep blocking presentation.

From the workspace root, run the two benchmarks on the same display, or launch an interactive match with the last command.

```sh
./scripts/benchmark_dust2.py -metal -metal_stats
./scripts/benchmark_dust2.py -metal -metal_stats -metal_async_present
./scripts/play_csgo.sh de_dust2 10 -metal -windowed -mat_vsync 0 +fps_max 0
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
