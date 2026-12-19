#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GAME_DIR="${ROOT_DIR}/game"
CSGO_DIR="${GAME_DIR}/csgo"

echo "==> Auditing native arm64 Mach-O client & server binaries..."
for bin in \
  "${GAME_DIR}/csgo_osx64" \
  "${GAME_DIR}/srcds_osx" \
  "${GAME_DIR}/bin/osx64/launcher_client.dylib" \
  "${GAME_DIR}/bin/osx64/engine_client.dylib" \
  "${GAME_DIR}/bin/osx64/libtogl_client.dylib" \
  "${GAME_DIR}/bin/osx64/materialsystem_client.dylib" \
  "${GAME_DIR}/bin/osx64/shaderapidx9_client.dylib" \
  "${GAME_DIR}/bin/osx64/stdshader_dx9_client.dylib" \
  "${GAME_DIR}/bin/osx64/inputsystem_client.dylib" \
  "${GAME_DIR}/bin/osx64/vaudio_miles_client.dylib" \
  "${GAME_DIR}/bin/osx64/vaudio_celt_client.dylib" \
  "${GAME_DIR}/bin/osx64/vgui2_client.dylib" \
  "${GAME_DIR}/bin/osx64/vguimatsurface_client.dylib" \
  "${GAME_DIR}/bin/osx64/serverbrowser_client.dylib" \
  "${GAME_DIR}/bin/osx64/libRmlCore.dylib" \
  "${GAME_DIR}/bin/osx64/libRmlDebugger.dylib" \
  "${GAME_DIR}/bin/osx64/rocketui_client.dylib" \
  "${GAME_DIR}/bin/osx64/bulletvphysics_client.dylib" \
  "${GAME_DIR}/bin/osx64/vscript_client.dylib" \
  "${GAME_DIR}/csgo/bin/osx64/client_client.dylib" \
  "${GAME_DIR}/csgo/bin/osx64/server_client.dylib" \
  "${GAME_DIR}/csgo/bin/osx64/matchmaking_client.dylib"
do
  info="$(file "${bin}")"
  echo "  ${info}"
  echo "${info}" | grep -q "Mach-O 64-bit.*arm64"
done

"${ROOT_DIR}/scripts/generate_minimal_csgo_assets.py"

echo "==> Launching native arm64 csgo_osx64 client (SDL2 + ToGL/Metal + ShaderAPIDX9 + RocketUI + VBSP v21 3D listen-server)..."
python3 - "${GAME_DIR}" <<'PY'
import os, pathlib, pty, select, subprocess, sys, time

game_dir = pathlib.Path(sys.argv[1])
csgo_dir = game_dir / "csgo"
conlog = csgo_dir / "console.log"
conlog.unlink(missing_ok=True)

cfg_dir = csgo_dir / "cfg"
cfg_dir.mkdir(parents=True, exist_ok=True)
valve_rc = cfg_dir / "valve.rc"
listen_cfg = cfg_dir / "listenserver.cfg"

valve_rc.write_text("mat_info\nmap test_arm64\n", encoding="utf-8")
listen_cfg.write_text("status\nquit\n", encoding="utf-8")

master, slave = pty.openpty()
proc = subprocess.Popen(
    [
        "./csgo_osx64",
        "-game", "csgo",
        "-novid",
        "-windowed", "-w", "1280", "-h", "720",
        "-insecure",
        "-nobreakpad",
        "-condebug",
    ],
    cwd=str(game_dir),
    stdin=slave,
    stdout=slave,
    stderr=slave,
    close_fds=True,
)
os.close(slave)

buf = b""
t0 = time.time()
try:
    while time.time() - t0 < 28.0:
        r, _, _ = select.select([master], [], [], 0.2)
        if r:
            try:
                chunk = os.read(master, 4096)
                if not chunk:
                    break
                buf += chunk
            except OSError:
                break
        if proc.poll() is not None:
            break

    if proc.poll() is None:
        proc.terminate()
        proc.wait(timeout=10.0)
finally:
    valve_rc.unlink(missing_ok=True)
    listen_cfg.unlink(missing_ok=True)
    if proc.poll() is None:
        proc.kill()

pty_out = buf.decode("utf-8", errors="replace")
log_out = conlog.read_text(encoding="utf-8", errors="replace") if conlog.exists() else ""

assert "SDL video target is 'cocoa'" in pty_out, "SDL2 Cocoa video backend did not initialize"
assert "[RocketUI]Loaded font face Lato" in pty_out, "RocketUI (RmlUi) font engine did not initialize"
assert "ShaderAPI: shaderapidx9_client.dylib" in log_out, "Modular shaderapidx9_client.dylib did not attach"
assert "[arm64-vscript] Squirrel 64-bit VM executed mapspawn.nut natively on Apple Silicon!" in log_out, "64-bit VScript did not execute in listen-server"
assert "Host_WriteConfiguration: Wrote cfg/config.cfg" in log_out, "Client did not perform clean graceful shutdown"
assert proc.returncode == 0, f"Expected graceful exit code 0, got {proc.returncode}"

print("==> [PASS] Native arm64 csgo_osx64 full 3D + RocketUI + Listen-Server smoke test succeeded (exit 0)!")
PY
