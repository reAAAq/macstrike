#!/usr/bin/env python3
"""Compare the local Metal and OpenGL clients on three fixed Dust II views.

Run with -gl or -metal and optionally --capture for pre-run screenshots.
Use a 5v5 listen server with the nine bots held at spawn during measurement.
"""
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import time

GAME_DIR = Path(__file__).resolve().parents[1] / "game"
VIEWS = [
    ("t_spawn", -620, -700, 135, 4, -148),
    ("mid", -410, 180, 60, 2, 85),
    ("ct_spawn", 310, 2070, -60, 3, -120),
]


def record(proc, port, backend, duration, capture):
    deadline = time.monotonic() + 60
    while True:
        if proc.poll() is not None:
            raise RuntimeError(f"Client exited before console startup ({proc.returncode})")
        try:
            sock = socket.create_connection(("127.0.0.1", port), timeout=1)
            break
        except OSError:
            if time.monotonic() >= deadline:
                raise RuntimeError("Client console did not start")
            time.sleep(0.3)

    with sock:
        def send(command, seconds=0.4):
            sock.sendall((command + "\r\n").encode())
            end = time.monotonic() + seconds
            data = bytearray()
            while time.monotonic() < end:
                sock.settimeout(max(0.001, end - time.monotonic()))
                try:
                    chunk = sock.recv(65536)
                except socket.timeout:
                    break
                if not chunk:
                    raise RuntimeError("Client console closed during benchmark")
                data.extend(chunk)
            return data.decode("utf-8", errors="replace")

        def wait_for_players(bots):
            deadline = time.monotonic() + 60
            while time.monotonic() < deadline:
                status = send("status", 1.0)
                if ("map     : de_dust2" in status and
                        f"1 humans, {bots} bots" in status and "loopback" in status):
                    return
            raise RuntimeError(f"Expected {bots} bots and a local player. Last status was {status[-1000:]}")

        wait_for_players(10)
        send("sv_cheats 1; bot_stop 1; mp_freezetime 0; mp_warmup_end")
        send("fps_max 0; mat_vsync 0; net_graph 0")
        if backend == "gl":
            send("gl_swap_limit 0")
        # Match the normal loading-screen and team selection flow. Skipping
        # joingame can leave a spectator camera that ignores setpos.
        response = send("rocket_continue", 0.8)
        if "Unknown command" in response:
            raise RuntimeError("Rebuild client_client to enable rocket_continue")
        send("jointeam 3", 1.5)
        send("mp_restartgame 1", 3.0)
        send("bot_stop 1; god")
        wait_for_players(9)

        def view_command(view):
            _, x, y, z, pitch, yaw = view
            return f"setpos {x} {y} {z}; setang {pitch} {yaw} 0"

        for view in VIEWS:
            name, x, y, *_ = view
            send(view_command(view), 1.3)
            # The first draw of a cold shader can delay the console response.
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                pos = send("getpos", 0.5)
                match = re.search(r"setpos ([-.\d]+) ([-.\d]+)", pos)
                if match and abs(float(match[1]) - x) <= 8 and abs(float(match[2]) - y) <= 8:
                    break
                if match:
                    send(view_command(view))
            else:
                raise RuntimeError(f"Camera did not reach {name}: {pos[-300:]}")
            if capture:
                send(f"jpeg bench_{backend}_{name} 95", 0.8)

        send("bench_fps_start", 0.05)
        for view in VIEWS:
            send(view_command(view), duration)
        result = send("bench_fps_report", 1.0)
        lines = [line.strip() for line in result.splitlines() if "[BENCH_FPS] frames=" in line]
        if not lines:
            raise RuntimeError(f"Missing frame statistics: {result[-500:]}")
        sock.sendall(b"quit\r\n")
        return lines


def run_benchmark(backend_flag="-gl", extra_args=None, duration_per_scene=4.0):
    if backend_flag not in ("-gl", "-metal"):
        raise ValueError("Expected -gl or -metal")
    args = list(extra_args or [])
    capture = "--capture" in args
    if capture:
        args.remove("--capture")
    if any(flag in args for flag in ("-gl", "-metal", "-netconport")):
        raise ValueError("Pass the renderer once and let the benchmark select its console port")
    backend = backend_flag[1:]
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]

    env = os.environ.copy()
    env["DYLD_LIBRARY_PATH"] = f"{GAME_DIR}/bin/osx64:{GAME_DIR}/csgo/bin/osx64:/opt/homebrew/lib"
    cmd = [
        "./csgo_osx64", "-game", "csgo", "-insecure", "-novid", "-nojoy", "-nobreakpad",
        "-windowed", "-w", "1280", "-h", "800", backend_flag, "-netconport", str(port),
        "+con_enable", "1", "+sv_lan", "1", "+bot_join_after_player", "0",
        "+bot_quota_mode", "fill", "+bot_quota", "10", "+map", "de_dust2", *args,
    ]
    log_path = f"/tmp/bench_csgo_{backend}.log"
    print(f"Benchmarking {backend_flag} at 1280x800, 1 player + 9 stationary bots. Log {log_path}", flush=True)
    config = GAME_DIR / "csgo" / "cfg" / "config.cfg"
    saved_config = config.read_bytes() if config.is_file() else None
    with open(log_path, "wb") as log:
        proc = subprocess.Popen(cmd, cwd=GAME_DIR, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            lines = record(proc, port, backend, duration_per_scene, capture)
            if proc.wait(timeout=20):
                raise RuntimeError(f"Client exited with {proc.returncode}")
        finally:
            # Never terminate other clients or the user's interactive session.
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
            # Host_WriteConfiguration persists benchmark options such as net_graph.
            if saved_config is not None and config.is_file() and config.read_bytes() != saved_config:
                config.write_bytes(saved_config)

    for line in lines:
        print(backend_flag, line, flush=True)
    return lines


if __name__ == "__main__":
    run_benchmark(sys.argv[1] if len(sys.argv) > 1 else "-gl", sys.argv[2:])
