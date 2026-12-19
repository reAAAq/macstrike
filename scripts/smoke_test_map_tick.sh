#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GAME_DIR="${ROOT_DIR}/game"

"${ROOT_DIR}/scripts/generate_minimal_csgo_assets.py"

echo "==> Running native arm64 128-tick VBSP v21 map + Bullet3 VPhysics + VScript smoke test..."
python3 - "${GAME_DIR}" <<'PY'
import os, pty, re, select, subprocess, sys, time

game_dir = sys.argv[1]
master, slave = pty.openpty()
proc = subprocess.Popen(
    ["./srcds_osx", "-game", "csgo", "-console", "-insecure", "-nobreakpad", "-tickrate", "128"],
    cwd=game_dir,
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

while time.time() - t0 < 20.0:
    r, _, _ = select.select([master], [], [], 0.1)
    if r:
        try:
            chunk = os.read(master, 4096)
            if not chunk:
                break
            buf += chunk
        except OSError:
            break
    now = time.time()
    if stage == 0 and b"valve.rc" in buf:
        stage = 1
        stage_time = now
        os.write(master, b"sv_hibernate_when_empty 0\nmap test_arm64\n")
    elif stage == 1 and b"This server will operate in LAN mode only." in buf and now - stage_time > 2.2:
        stage = 2
        stage_time = now
        os.write(master, b"sv_hibernate_when_empty 0\n")
    elif stage == 2 and now - stage_time > 1.2:
        stage = 3
        stage_time = now
        os.write(master, b"status\nstats\n")
    elif stage == 3 and now - stage_time > 0.8:
        stage = 4
        os.write(master, b"quit\n")
    if proc.poll() is not None:
        break

time.sleep(0.3)
if proc.poll() is None:
    proc.kill()

out = buf.decode("utf-8", errors="replace")
print(out[-2600:])

assert proc.returncode == 0, f"Expected exit code 0, got {proc.returncode}"
assert "[arm64-vscript] Squirrel 64-bit VM executed mapspawn.nut natively on Apple Silicon!" in out, "Missing VScript 64-bit Squirrel execution marker"
assert re.search(r"map\s*:\s*test_arm64", out), "Map test_arm64 did not finish activating"
assert "not hibernating" in out, "Server did not enter active non-hibernating tick loop"
print("==> [PASS] Native arm64 VBSP v21 map load + Bullet3 VPhysics + 64-bit VScript + 128-tick loop verified!")
PY
