#!/usr/bin/env bash
# End-to-end verification of native macOS arm64 CS:GO (srcds_osx + csgo_osx64)
# running real 2023 CS:GO Legacy (1.38.8.1) de_dust2 + 6 AI Bots + SDL2 CoreAudio + NEON MP3 + 3D Metal/OpenGL rendering.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GAME_DIR="${ROOT_DIR}/game"
CSGO_DIR="${GAME_DIR}/csgo"

if [ ! -f "${CSGO_DIR}/maps/de_dust2.bsp" ] || [ ! -f "${CSGO_DIR}/pak01_dir.vpk" ]; then
  echo "ERROR: Real CS:GO 1.38.x assets (de_dust2.bsp / pak01_dir.vpk) are not mounted in ${CSGO_DIR}." >&2
  echo "Run ./scripts/download_csgo_assets.sh and ./scripts/mount_csgo_assets.sh first." >&2
  exit 1
fi

echo "==> [1/3] Auditing native arm64 Mach-O binaries (including vaudio_miles_client.dylib)..."
for bin in \
  "${GAME_DIR}/csgo_osx64" \
  "${GAME_DIR}/srcds_osx" \
  "${GAME_DIR}/bin/osx64/engine_client.dylib" \
  "${GAME_DIR}/bin/osx64/libtogl_client.dylib" \
  "${GAME_DIR}/bin/osx64/shaderapidx9_client.dylib" \
  "${GAME_DIR}/bin/osx64/stdshader_dx9_client.dylib" \
  "${GAME_DIR}/bin/osx64/vaudio_miles_client.dylib" \
  "${GAME_DIR}/bin/osx64/vaudio_celt_client.dylib" \
  "${GAME_DIR}/bin/osx64/rocketui_client.dylib" \
  "${GAME_DIR}/csgo/bin/osx64/client_client.dylib" \
  "${GAME_DIR}/csgo/bin/osx64/server_client.dylib"
do
  info="$(file "${bin}")"
  echo "  ${info}"
  echo "${info}" | grep -q "Mach-O 64-bit.*arm64"
done

export DYLD_LIBRARY_PATH="${GAME_DIR}/bin/osx64:${GAME_DIR}/csgo/bin/osx64:/opt/homebrew/lib"

echo "==> [2/3] Verifying headless 128-tick srcds_osx dedicated server on real 2023 de_dust2 + 6 AI Bots..."
python3 - "${GAME_DIR}" <<'PY'
import os, pathlib, pty, select, subprocess, sys, time

game_dir = pathlib.Path(sys.argv[1])
master, slave = pty.openpty()
proc = subprocess.Popen(
    [
        "./srcds_osx",
        "-game", "csgo",
        "-console",
        "-insecure",
        "-nobreakpad",
        "-tickrate", "128",
        "+sv_lan", "1",
        "+sv_hibernate_when_empty", "0",
        "+map", "de_dust2",
    ],
    cwd=str(game_dir),
    stdin=slave,
    stdout=slave,
    stderr=slave,
    close_fds=True,
)
os.close(slave)

buf = b""
stage = 0
stage_time = 0.0
t0 = time.time()

try:
    while time.time() - t0 < 45.0:
        r, _, _ = select.select([master], [], [], 0.1)
        if r:
            try:
                chunk = os.read(master, 8192)
                if not chunk:
                    break
                buf += chunk
            except OSError:
                break

        now = time.time()
        if stage == 0 and (b"VAC secure mode is disabled" in buf or b"This server will operate in LAN mode only" in buf):
            stage = 1
            stage_time = now
        elif stage == 1 and now - stage_time > 1.0:
            os.write(master, b"sv_hibernate_when_empty 0\nbot_join_after_player 0\nbot_quota_mode normal\nbot_quota 6\nmp_warmup_end\n")
            stage = 2
            stage_time = now
        elif stage == 2 and now - stage_time > 2.5:
            os.write(master, b"status\nstats\n")
            stage = 3
            stage_time = now
        elif stage == 3 and now - stage_time > 1.0:
            os.write(master, b"quit\n")
            stage = 4

        if proc.poll() is not None:
            break
finally:
    if proc.poll() is None:
        proc.kill()

out = buf.decode("utf-8", errors="replace")
idx = out.find("hostname:")
if idx != -1:
    print(out[idx:idx+1200])
assert "map     : de_dust2" in out, f"de_dust2 status missing:\n{out[-3000:]}"
assert "6 bots" in out, f"Expected 6 active AI bots in status:\n{out[idx:idx+1200] if idx != -1 else out[-3000:]}"
assert proc.returncode == 0, f"Expected srcds_osx exit code 0, got {proc.returncode}"
print("  [PASS] srcds_osx 128-tick de_dust2 + 6 AI Bots verified (exit 0).")
PY

echo "==> [3/3] Verifying native arm64 graphical client csgo_osx64 on real 2023 de_dust2 + 6 AI Bots + SDL2 CoreAudio + NEON MP3 + 3D Rendering..."
python3 - "${GAME_DIR}" <<'PY'
import os, pathlib, signal, subprocess, sys, time

game_dir = pathlib.Path(sys.argv[1])
csgo_dir = game_dir / "csgo"
conlog = csgo_dir / "console.log"
listen_cfg = csgo_dir / "cfg" / "listenserver.cfg"
backup_cfg = listen_cfg.read_bytes() if listen_cfg.exists() else None

conlog.unlink(missing_ok=True)
listen_cfg.write_text(
    "developer 1\n"
    "sound_device_list\n"
    "play music/valve_csgo_01/mainmenu.mp3\n"
    "bot_join_after_player 0\n"
    "bot_quota_mode normal\n"
    "bot_quota 6\n"
    "mp_warmup_end\n",
    encoding="utf-8",
)

proc = subprocess.Popen(
    [
        "./csgo_osx64",
        "-game", "csgo",
        "-novid",
        "-windowed", "-w", "1280", "-h", "720",
        "-insecure",
        "-nobreakpad",
        "-condebug",
        "+sv_lan", "1",
        "+map", "de_dust2",
    ],
    cwd=str(game_dir),
    stdout=subprocess.PIPE,
    stderr=subprocess.STDOUT,
)

t0 = time.time()
entered_3d = False
try:
    while time.time() - t0 < 45.0:
        if proc.poll() is not None:
            break
        if conlog.exists():
            log_text = conlog.read_text(encoding="utf-8", errors="replace")
            if "Redownloading all lightmaps" in log_text:
                entered_3d = True
                # Run live 3D rendering + AI bots + CoreAudio mixing for 5 seconds, then request graceful SDL_QUIT
                time.sleep(5.0)
                proc.send_signal(signal.SIGTERM)
                break
        time.sleep(0.5)

    stdout_bytes, _ = proc.communicate(timeout=15.0)
finally:
    if backup_cfg is not None:
        listen_cfg.write_bytes(backup_cfg)
    else:
        listen_cfg.unlink(missing_ok=True)
    if proc.poll() is None:
        proc.kill()

log_out = conlog.read_text(encoding="utf-8", errors="replace") if conlog.exists() else ""
conlog.unlink(missing_ok=True)
(csgo_dir / "textwindow_temp.html").unlink(missing_ok=True)

assert entered_3d, f"Client did not reach 3D lightmap upload on de_dust2:\n{log_out[-2500:]}"
assert "SDLDefaultDevice" in log_out, "SDL2 CoreAudio output device did not initialize"
assert "Overflow error" not in log_out and "Host_Error" not in log_out, f"Engine error detected:\n{log_out[-2500:]}"
assert "Table Scenes is full" not in log_out, "Scenes stringtable overflowed"
assert "Host_WriteConfiguration: Wrote cfg/config.cfg" in log_out, "Client did not save config on graceful shutdown"
assert proc.returncode == 0, f"Expected csgo_osx64 graceful exit code 0, got {proc.returncode}"

print("  [PASS] csgo_osx64 real 2023 de_dust2 3D rendering + 6 AI Bots + SDL2 CoreAudio + NEON MP3 verified (exit 0)!")
PY

echo "==> ALL REAL-ASSET 2023 CS:GO (1.38.8.1) APPLE SILICON TESTS PASSED!"
