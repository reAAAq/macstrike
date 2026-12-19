#!/usr/bin/env python3
"""Run the native Mac client in an isolated copy, capture live panels, and quit."""
import argparse
import os
import re
from pathlib import Path
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import time

from PIL import Image


def connect(process, port):
    deadline = time.monotonic() + 90
    while process.poll() is None and time.monotonic() < deadline:
        try:
            return socket.create_connection(("127.0.0.1", port), timeout=1)
        except OSError:
            time.sleep(.3)
    raise RuntimeError(f"Could not connect to the test client (exit={process.poll()})")


def exercise(sock, game, output, log, demo, source_ui=False, benchmark=False, active_seconds=12):
    def send(command, delay=.5):
        sock.sendall((command + "\r\n").encode())
        end = time.monotonic() + delay
        reply = bytearray()
        while time.monotonic() < end:
            sock.settimeout(max(.001, end - time.monotonic()))
            try:
                part = sock.recv(65536)
            except socket.timeout:
                break
            if not part:
                raise RuntimeError("Test client closed its console during " + command)
            reply += part
        text = reply.decode("utf-8", "replace")
        print(command, text, file=log, flush=True)
        for item in command.split(";"):
            key = item.split()[0]
            if f'Unknown command "{key}"' in text:
                raise RuntimeError(f"Client does not support {key}")
        return text

    def ready(bots):
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            reply = send("status", 1)
            level = "de_mirage" if source_ui else "de_dust2"
            if (f"map     : {level}" in reply and f"1 humans, {bots} bots" in reply
                    and "loopback" in reply):
                return
        raise RuntimeError("Listen server did not finish loading")

    def capture(panel):
        name = "legacy_" + panel
        path = game / "csgo/screenshots" / (name + ".jpg")
        reply = send(f"jpeg {name} 97", .8)
        deadline = time.monotonic() + 15
        while f"screenshots/{name}.jpg" not in reply:
            if time.monotonic() >= deadline:
                raise RuntimeError(f"No screenshot confirmation for {panel}")
            reply += send("echo waiting_for_capture", .5)
        with Image.open(path) as shot:
            if shot.size != (1280, 800) or not shot.getbbox():
                raise RuntimeError(f"Invalid capture {panel}")
        shutil.copy2(path, output / (name + ".jpg"))
        print(panel, flush=True)

    if source_ui:
        def wait_for(marker):
            deadline = time.monotonic() + 60
            while time.monotonic() < deadline:
                messages = (output / "client.log").read_text(errors="replace")
                if marker in messages:
                    return
                send("echo waiting_for_source", .25)
            raise RuntimeError(f"No source menu event for {marker}")

        if benchmark:
            import ctypes
            quartz = ctypes.CDLL("/System/Library/Frameworks/QuartzCore.framework/QuartzCore")
            now = quartz.CACurrentMediaTime
            now.restype = ctypes.c_double

            def measure(label, seconds=12):
                print(f"Timing {label}", flush=True)
                start = now()
                time.sleep(seconds)
                return f"{label} {start:.9f} {now():.9f}\n"

            ready(10)
            send("sv_cheats 1; mp_freezetime 0; mp_warmup_end; bot_stop 1")
            wait_for("ready loadingscreen")
            send("pano_key key_enter", 1)
            wait_for("model TeamCharCT ct-idle")
            send("pano_activate BtnSelectTeam-CT", 1)
            ready(9)
            send("mp_restartgame 1", 3)
            send("god; fps_max 300; mat_vsync; cl_showfps 1; getpos", 1)
            send("cl_yawspeed 130; +right", 2.5)
            periods = measure("turn_stopped_bots")
            send("-right; getpos", 1)
            send("bot_stop 0; +left", 5)
            periods += measure("turn_active_bots", active_seconds)
            send("-left; getpos", .6)
            (output / "samples.txt").write_text(periods)
            sock.sendall(b"quit\r\n")
            return

        def snapshot(page, name=None):
            # Metal's jpeg command does not include the native WebKit subview.
            path = game / "csgo/screenshots" / ("source_" + page + ".tiff")
            path.unlink(missing_ok=True)
            send("pano_snapshot", .35)
            limit = time.monotonic() + 10
            while not path.is_file():
                if time.monotonic() >= limit:
                    raise RuntimeError(f"Missing WebKit snapshot for {page}")
                send("echo waiting_for_source", .25)
            target = output / ("source_" + (name or page) + ".png")
            with Image.open(path) as image:
                if image.width < 1280 or image.width * 5 != image.height * 8:
                    raise RuntimeError(f"Unexpected snapshot size {image.size}")
                if image.convert("L").getextrema()[1] - image.convert("L").getextrema()[0] < 60:
                    raise RuntimeError(f"Blank snapshot for {page}")
                image.save(target)
            path.unlink()
            print(target.name, flush=True)

        wait_for("model JsMainmenu_Vanity")
        send("echo waiting_for_fade", 2)
        snapshot("mainmenu")
        send("pano_activate MainMenuNavBarQuit")
        snapshot("mainmenu", "quit")
        send("pano_activate Button1")
        send("pano_activate MainMenuNavBarSettings", 1)
        wait_for("layout layout/settings/settings.xml")
        snapshot("mainmenu", "settings")
        send("pano_key key_escape", .8)
        send("pano_activate MainMenuNavBarPlay", 1)
        wait_for("layout layout/mainmenu_play.xml")
        send("pano_activate gameModeButtonContainer_casual_listenmg_de_mirage", .8)
        snapshot("mainmenu", "play")
        send("pano_activate StartMatchBtn")
        ready(10)
        wait_for("ready loadingscreen")
        send("net_graph 0; cl_showfps 0; sv_cheats 1; bot_stop 1; mp_freezetime 0; mp_warmup_end")
        snapshot("loadingscreen")
        send("pano_key key_enter")
        wait_for("model TeamCharT t-idle")
        wait_for("model TeamCharCT ct-idle")
        send("echo waiting_for_players", .8)
        snapshot("teamselectmenu")
        send("pano_activate BtnSelectTeam-CT", 1)
        ready(9)
        send("mp_maxmoney 16000; mp_startmoney 16000; mp_restartgame 1", 3)
        send("buymenu")
        wait_for("model id-buymenu-agent ct-buy-")
        snapshot("buymenu")
        send("pano_key key_4")
        snapshot("buymenu", "rifles")
        send("pano_key key_1")
        send("buymenu 0; slot1", 1)
        capture("purchase")
        send("disconnect", 3)
        snapshot("mainmenu", "return")
        sock.sendall(b"quit\r\n")
        return

    ready(10)
    send("net_graph 0; cl_showfps 0; sv_cheats 1; bot_stop 1; mp_freezetime 0; mp_warmup_end; gameinstructor_enable 0")
    capture("loading")
    send("rocket_continue", .8)
    capture("teams")
    send("jointeam 3", 1.5)
    send("mp_maxmoney 16000; mp_startmoney 16000; mp_maxrounds 1; mp_halftime 0; mp_restartgame 1", 3)
    ready(9)
    send("buymenu")
    send("rocket_buy_slot 4")
    capture("rifles")
    send("rocket_buy_slot 1")
    send("buymenu 0; slot1")
    capture("purchase")
    send("+showscores")
    capture("scoreboard")
    send("-showscores")
    send("radio3")
    capture("radio")
    send("slot3")
    send("rocket_settings")
    capture("settings")
    send("rocket_settings")
    send("setpos -410 180 60; setang 2 85 0", 1.4)
    capture("hud")
    send("hurtme 43", .15)
    capture("damage")
    send("rocket_hud_panorama 0")
    send("rocket_hud_panorama 4; rocket_reload")
    send("rocket_reload")
    capture("reload")
    send("gameui_activate")
    capture("pause")
    send("gameui_hide")
    if demo:
        send("record verify_legacy", 2)
        send("setang 7 100 0", 6)
        send("setang 1 86 0", 6)
        send("stop")
    send("bot_kill", 3)
    capture("results")
    send("disconnect", 2)
    capture("maps")
    if demo:
        # Record outside the UI reload and intermission so playback exercises
        # the regular match HUD. The first level load can block the console.
        send("cl_playback_screenshots 1")
        send("playdemo verify_legacy", 2)
        deadline = time.monotonic() + 60
        while "Demo contents for" not in send("demo_info", .5):
            if time.monotonic() >= deadline:
                raise RuntimeError("Local demo did not enter playback")

        def tick():
            # The demo header is available before the map has finished loading.
            # The console may buffer the next commands until the first frame.
            reply = send("demo_goto")
            deadline = time.monotonic() + 20
            while time.monotonic() < deadline:
                position = re.search(r"Currently playing (\d+) of (\d+) ticks", reply)
                if position:
                    return int(position[1])
                reply += send("echo waiting_for_playback", .5)
            raise RuntimeError("Lost demo playback")

        # Wait until at least one second of gameplay is available for capture.
        deadline = time.monotonic() + 30
        while tick() < 64:
            if time.monotonic() >= deadline:
                raise RuntimeError("Demo did not reach the first second")
        send("demo_pause", .5)
        paused = tick()
        capture("demopause")
        if tick() != paused:
            raise RuntimeError("Demo clock advanced during pause")
        send("demo_timescale 0.5; demo_resume", 1.5)
        if tick() <= paused:
            raise RuntimeError("Demo clock did not resume")
        capture("demoplay")
        send("cl_playback_screenshots 0; stopdemo")
    sock.sendall(b"quit\r\n")


def run(source, output, demo=False, source_ui=False, present=None, desktop=False, active_seconds=12):
    source_ui = source_ui or bool(present)
    source, output = source.resolve(), output.resolve()
    if source == output or source in output.parents:
        raise ValueError("Choose an output directory outside the game tree")
    if not (source / "csgo/rocketui/panorama/catalog.json").is_file():
        raise RuntimeError("Generate the Legacy cache first")
    if source_ui and not (source / "csgo/rocketui/legacy/index.html").is_file():
        raise RuntimeError("Run build_runtime.py before testing the source menus")
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        game = Path(tmp) / "game"
        subprocess.run(["cp", "-Rc", str(source), str(game)], check=True)
        # The mounted installation normally symlinks cfg into the source assets.
        # Never let Host_WriteConfiguration follow that link during testing.
        if (game / "csgo").is_symlink():
            raise RuntimeError("Test requires a local csgo directory")
        for name in ("cfg", "screenshots"):
            path = game / "csgo" / name
            if path.is_symlink():
                path.unlink()
            elif path.is_dir():
                shutil.rmtree(path)
        shutil.copytree(source / "csgo/cfg", game / "csgo/cfg")
        (game / "csgo/screenshots").mkdir()
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        env = dict(os.environ, DYLD_LIBRARY_PATH=f"{game}/bin/osx64:{game}/csgo/bin/osx64:/opt/homebrew/lib")
        password = secrets.token_hex(16)
        cmd = ["./csgo_osx64", "-game", str(game / "csgo"), "-metal", "-metal_async_present",
               "-insecure", "-novid", "-nojoy", "-nobreakpad", "-nosound", "-windowed",
               "-w", "1280", "-h", "800", "-netconport", str(port),
               "-netconpassword", password, "-language", "schinese", "-port", "27851",
               "-clientport", "27852", "+con_enable", "1", "+sv_lan", "1",
               "+bot_join_after_player", "0", "+bot_quota_mode", "fill", "+bot_quota", "10",
               "+cl_panorama_source", "1" if source_ui else "0"]
        if present:
            if desktop:
                cmd[cmd.index("-windowed")] = "-fullscreen"
                cmd.append("-noexclusivefs")
                env["SDL_VIDEO_MAC_FULLSCREEN_SPACES"] = "0"
            if present == "display-link":
                cmd.append("-metal_display_link")
            cmd.extend(["-metal_present_trace", "+map", "de_mirage"])
        elif not source_ui:
            cmd.extend(["+map", "de_dust2"])
        with (output / "client.log").open("wb") as client_log, (output / "console.log").open("w") as log:
            process = subprocess.Popen(cmd, cwd=game, env=env, stdout=client_log, stderr=subprocess.STDOUT)
            try:
                with connect(process, port) as sock:
                    sock.sendall(f"PASS {password}\r\n".encode())
                    if present:
                        print(f"Isolated PID {process.pid}", flush=True)
                    exercise(sock, game, output, log, demo, source_ui, bool(present), active_seconds)
                if process.wait(timeout=30):
                    raise RuntimeError(f"Client exited with {process.returncode}")
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
    if present:
        messages = (output / "client.log").read_text(errors="replace")
        if ("[MetalTrace] tick " in messages) != (present == "display-link"):
            raise RuntimeError("Unexpected presentation mode. Check OS support and mat_vsync.")
        if ("[MetalTrace] present " not in messages or "Display copy failed" in messages
                or "GPU submission failed" in messages):
            raise RuntimeError("No drawable results or the display queue failed")
        if present == "prefetch" and "Async presentation enabled" not in messages:
            raise RuntimeError("Drawable prefetch disabled. Check mat_vsync.")
        trace = Path(__file__).resolve().parents[2] / "tometal/tests/present_trace.py"
        subprocess.run([sys.executable, str(trace), str(output / "client.log"),
                        "--samples", str(output / "samples.txt")], check=True)
        return
    if source_ui:
        messages = (output / "client.log").read_text(errors="replace")
        if "[Panorama] log ERROR" in messages or "[Panorama] input failed" in messages:
            raise RuntimeError("A stock script or native hit test failed, see client.log")
        console = (output / "console.log").read_text(errors="replace")
        for event in ("map de_mirage", "close loadingscreen", "join 3", "buy 30"):
            if "[Panorama] " + event not in console:
                raise RuntimeError(f"Missing game action {event}")
        return
    if (output / "console.log").read_text().count("[RocketUI]Documents Reloaded.") < 2:
        raise RuntimeError("Failed to reload the UI twice")
    if any("[RocketUI] Incomplete" in (output / name).read_text(errors="replace")
           for name in ("client.log", "console.log")):
        raise RuntimeError("At least one panel fell back to the old HUD")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="Path containing csgo_osx64")
    parser.add_argument("output", type=Path, help="Directory for screenshots and logs")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--source", action="store_true", help="Exercise stock XML/JS menus in the native window")
    mode.add_argument("--demo", action="store_true", help="Also record, pause and resume a local demo")
    mode.add_argument("--present", choices=["prefetch", "display-link"],
                      help="Measure two Mirage turn samples with the selected Metal presentation mode")
    parser.add_argument("--desktop", action="store_true", help="Use desktop fullscreen with --present")
    parser.add_argument("--active-seconds", type=int, default=12,
                        help="Duration of the active-bot sample with --present (default 12)")
    args = parser.parse_args()
    if args.active_seconds < 1 or (args.active_seconds != 12 and not args.present):
        parser.error("--active-seconds requires --present and a positive duration")
    if args.desktop and not args.present:
        parser.error("--desktop requires --present")
    run(args.game, args.output, args.demo, args.source, args.present, args.desktop, args.active_seconds)
