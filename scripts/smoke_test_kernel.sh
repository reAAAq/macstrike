#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GAME_DIR="${ROOT_DIR}/game"
CSGO_DIR="${GAME_DIR}/csgo"

echo "==> [1/2] Verifying Mach-O arm64 architecture on all kernel & server binaries..."
EXPECTED_BINS=(
  "${GAME_DIR}/srcds_osx"
  "${GAME_DIR}/bin/osx64/libtier0_client.dylib"
  "${GAME_DIR}/bin/osx64/libvstdlib_client.dylib"
  "${GAME_DIR}/bin/osx64/libsteam_api.dylib"
  "${GAME_DIR}/bin/osx64/dedicated_client.dylib"
  "${GAME_DIR}/bin/osx64/filesystem_stdio_client.dylib"
  "${GAME_DIR}/bin/osx64/materialsystem_client.dylib"
  "${GAME_DIR}/bin/osx64/shaderapiempty_client.dylib"
  "${GAME_DIR}/bin/osx64/studiorender_client.dylib"
  "${GAME_DIR}/bin/osx64/datacache_client.dylib"
  "${GAME_DIR}/bin/osx64/bulletvphysics_client.dylib"
  "${GAME_DIR}/bin/osx64/soundemittersystem_client.dylib"
  "${GAME_DIR}/bin/osx64/scenefilecache_client.dylib"
  "${GAME_DIR}/bin/osx64/localize_client.dylib"
  "${GAME_DIR}/bin/osx64/vscript_client.dylib"
  "${GAME_DIR}/bin/osx64/engine_client.dylib"
  "${CSGO_DIR}/bin/osx64/matchmaking_ds_client.dylib"
  "${CSGO_DIR}/bin/osx64/server_client.dylib"
)

for bin in "${EXPECTED_BINS[@]}"; do
  if [ ! -f "${bin}" ]; then
    echo "ERROR: Missing expected binary: ${bin}" >&2
    exit 1
  fi
  arch_info="$(file "${bin}")"
  if [[ "${arch_info}" != *"Mach-O 64-bit"* ]] || [[ "${arch_info}" != *"arm64"* ]]; then
    echo "ERROR: Non-arm64 binary detected: ${arch_info}" >&2
    exit 1
  fi
done
echo "    Verified ${#EXPECTED_BINS[@]} native arm64 Mach-O binaries."

echo "==> [2/2] Running headless srcds_osx dynamic load & GameDLL smoke test..."
CREATED_GAMEINFO=0
CREATED_STEAMINF=0
cleanup() {
  if [ "${CREATED_GAMEINFO}" -eq 1 ]; then rm -f "${CSGO_DIR}/gameinfo.txt"; fi
  if [ "${CREATED_STEAMINF}" -eq 1 ]; then rm -f "${CSGO_DIR}/steam.inf"; fi
}
trap cleanup EXIT

if [ ! -f "${CSGO_DIR}/gameinfo.txt" ]; then
  CREATED_GAMEINFO=1
  cat << 'EOF' > "${CSGO_DIR}/gameinfo.txt"
"GameInfo"
{
	game	"Counter-Strike: Global Offensive"
	title	"COUNTER-STRIKE'"
	title2	"GO"
	type	multiplayer_only
	FileSystem
	{
		SteamAppId	730
		SearchPaths
		{
			game+mod	csgo
			gamebin		|gameinfo_path|bin
			Game		|gameinfo_path|.
		}
	}
}
EOF
fi

if [ ! -f "${CSGO_DIR}/steam.inf" ]; then
  CREATED_STEAMINF=1
  cat << 'EOF' > "${CSGO_DIR}/steam.inf"
ClientVersion=2000500
ServerVersion=2000500
PatchVersion=1.38.7.9
ProductName=csgo
appID=730
EOF
fi

python3 - "${GAME_DIR}" << 'PY'
import os, pty, select, subprocess, sys, time

game_dir = sys.argv[1]
master, slave = pty.openpty()
p = subprocess.Popen(
    ["./srcds_osx", "-game", "csgo", "-console", "-insecure", "-nobreakpad"],
    cwd=game_dir, stdin=slave, stdout=slave, stderr=slave, close_fds=True
)
os.close(slave)

out = bytearray()
t0 = time.time()
sent_quit = False
while time.time() - t0 < 20.0:
    r, _, _ = select.select([master], [], [], 0.1)
    if r:
        try:
            chunk = os.read(master, 4096)
            if not chunk:
                break
            out.extend(chunk)
        except OSError:
            break
    if not sent_quit and b"valve.rc" in out:
        sent_quit = True
        try:
            os.write(master, b"quit\n")
        except OSError:
            pass
    if p.poll() is not None:
        while True:
            r, _, _ = select.select([master], [], [], 0.05)
            if not r:
                break
            try:
                chunk = os.read(master, 4096)
                if not chunk:
                    break
                out.extend(chunk)
            except OSError:
                break
        break

if p.poll() is None:
    if not sent_quit:
        try:
            os.write(master, b"quit\n")
        except OSError:
            pass
    t_quit = time.time()
    while time.time() - t_quit < 5.0 and p.poll() is None:
        r, _, _ = select.select([master], [], [], 0.1)
        if r:
            try:
                chunk = os.read(master, 4096)
                if chunk:
                    out.extend(chunk)
            except OSError:
                break
    if p.poll() is None:
        p.kill()
p.wait()
os.close(master)

log = out.decode("utf-8", "replace")
print(log)
if p.returncode is not None and p.returncode < 0:
    print(f"ERROR: srcds_osx crashed with signal {-p.returncode}", file=sys.stderr)
    sys.exit(1)
if "#Console initialized." not in log or '#Game.dll loaded for "Counter-Strike: Global Offensive"' not in log:
    print("ERROR: Expected engine + CS:GO server GameDLL initialization banner not found!", file=sys.stderr)
    sys.exit(1)
print("==> Smoke test PASSED: native arm64 Source kernel + matchmaking_ds + CS:GO Server GameDLL initialized cleanly.")
PY
