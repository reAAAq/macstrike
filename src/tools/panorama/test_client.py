#!/usr/bin/env python3
"""Run the native Mac client in an isolated copy, capture live panels, and quit."""
import argparse
from contextlib import contextmanager
import json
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


def exercise_practice(mode, send, ready, wait_for, snapshot, game, output, year2020):
    """Enter the installed play menu with no quota override and retain a POV demo."""
    send("pano_activate MainMenuNavBarPlay", 1)
    wait_for("layout layout/mainmenu_play.xml")
    send(f"pano_activate {mode}", 1)
    send(f"pano_activate gameModeButtonContainer_{mode}_listenmg_de_dust2", .8)
    send("pano_activate StartMatchBtn")
    ready(10)
    wait_for("ready loadingscreen")
    send("sv_cheats 1; bot_stop 1; mp_warmup_end", 1)
    send("pano_key key_enter")
    wait_for("model TeamCharCT ct-idle")
    send("pano_activate BtnSelectTeam-CT", 1)
    ready(9)

    expected = dict(game_online=0, custom_bot_difficulty=3, bot_difficulty=1, bot_dont_shoot=0,
                    bot_quota_mode="fill", bot_quota=10, mp_max_armor=2, mp_weapons_allow_heavyassaultsuit=0)
    if mode == "competitive":
        expected.update(game_type=0, game_mode=1, mp_free_armor=0, mp_maxrounds=30, mp_freezetime=15,
                        mp_respawn_on_death_t=0, mp_respawn_on_death_ct=0)
    else:
        expected.update(game_type=1, game_mode=2, mp_free_armor=2, mp_maxrounds=0, mp_freezetime=0,
                        mp_respawn_on_death_t=1, mp_respawn_on_death_ct=1)
    reply = send("; ".join(expected), 1)
    for key, value in expected.items():
        if f'"{key}" = "{value}"' not in reply:
            raise RuntimeError(f"Expected {key} = {value} in {mode}, see console.log")

    # Legacy offline practice also fills to ten. Its competitive freeze
    # camera only lasts two seconds, so the bot count alone is ambiguous.
    freeze = 3 if year2020 and mode == "competitive" else 2
    match = re.search(r'"spec_freeze_time"\s*=\s*"([^"]+)"', send("spec_freeze_time", 1))
    if not match or float(match[1]) != freeze:
        raise RuntimeError(f"Expected {freeze}s freeze camera for {mode}, year2020={year2020}")
    print(f"Practice {mode} year2020={year2020} freeze={freeze}s bots=9", flush=True)
    send("record practice", 1)
    if mode == "competitive":
        send("cl_buywheel_nomousecentering 1; cl_buywheel_nonumberpurchasing 0")
        send("mp_startmoney 16000; mp_buytime 90; mp_autoteambalance 0; mp_weapons_allow_zeus 0")
        for free, cap in [(0, 2), (1, 2), (2, 2), (0, 0), (0, 1), (1, 1), (2, 0)]:
            send(f"mp_free_armor {free}; mp_max_armor {cap}; mp_restartgame 1", 3.5)
            if (free, cap) == (1, 2):
                # With the Zeus disabled and kevlar supplied, slot 1 is the helmet upgrade.
                send("buymenu")
                wait_for("model id-buymenu-agent ct-buy-")
                send("pano_key key_5")
                snapshot("buymenu", "helmet")
                send("pano_key key_1", 1)
                send("buymenu 0")
            else:
                send("buy vesthelm")
            send("buy vest")

        # Keep one wheel open for the vest and helmet. The vest disappears and the
        # helmet moves into its slot. Test the exact remaining budget and a full buy.
        for opening, cash, zeus, key in [(2, 1000, 0, 1), (3, 16000, 5, 2)]:
            send(f"mp_startmoney {cash}; mp_weapons_allow_zeus {zeus}; "
                 "mp_free_armor 0; mp_max_armor 2; mp_restartgame 1", 3.5)
            send("buymenu", 1)
            wait_for("[Panorama] ready buymenu", opening)
            send("pano_key key_5")
            send(f"pano_key key_{key}", 1)
            send("pano_key key_5")
            snapshot("buymenu", f"upgrade_{cash}")
            send(f"pano_key key_{key}", 1)
            send("buymenu 0")

        send("mp_free_armor 1; mp_restartgame 1", 3.5)
        send("cl_autobuy vesthelm; autobuy", 1)
        send("mp_free_armor 0; mp_weapons_allow_zeus 0")
        for enabled, cap in [(0, 2), (1, 0), (1, 1), (1, 2)]:
            send(f"mp_weapons_allow_heavyassaultsuit {enabled}; mp_max_armor {cap}; mp_restartgame 1", 3.5)
            if enabled and cap == 2:
                send("buymenu", 1)
                wait_for("[Panorama] ready buymenu", 4)
                send("pano_key key_5")
                send("pano_key key_3", 1)
                send("buymenu 0")
            else:
                send("buy heavyassaultsuit -1")
    else:
        send("kill", 5)
        ready(9)
    send("stop", 1)
    if mode == "deathmatch":
        # Exercise fill after the 20-second competitive join cutoff.
        send("echo waiting_for_late_join", 23)
        send("bot_quota 6")
        ready(5)
        send("jointeam 1 1")
        ready(6)
        send("jointeam 3 1")
        ready(5)
        send("bot_quota 10")
        ready(9)
    demo = game / "csgo/practice.dem"
    if not demo.is_file() or demo.stat().st_size <= 1072:
        raise RuntimeError("Missing practice demo or no recorded frames")
    shutil.copyfile(demo, output / f"{mode}.dem")


def exercise(sock, game, output, log, demo, source_ui=False, benchmark=False, active_seconds=12, practice=None, scenario=None, year2020=False):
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
            level = "de_mirage" if source_ui and not practice else getattr(scenario, "level", "de_dust2")
            if (f"map     : {level}" in reply and f"1 humans, {bots} bots" in reply
                    and "loopback" in reply):
                return
        raise RuntimeError("Listen server did not finish loading")

    if scenario:
        scenario.play(send, ready, game, output)
        sock.sendall(b"quit\r\n")
        return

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
        def wait_for(marker, occurrences=1):
            deadline = time.monotonic() + 60
            while time.monotonic() < deadline:
                messages = (output / "client.log").read_text(errors="replace")
                if "[Panorama] log ERROR" in messages or "[Panorama] input failed" in messages:
                    raise RuntimeError("A source menu failed, see client.log")
                if messages.count(marker) >= occurrences:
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

        def snapshot(page, name=None, retries=3):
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
                lo, hi = image.convert("L").getextrema()
                if hi-lo >= 60:
                    image.save(target)
                elif not retries:
                    raise RuntimeError(f"Blank snapshot for {page}")
            # WebKit can signal document readiness during the menu fade.
            # Capture a new frame, still failing persistent blank screens.
            if hi-lo < 60:
                send("echo waiting_for_paint", .5)
                return snapshot(page, name, retries-1)
            path.unlink()
            print(target.name, flush=True)

        wait_for("model JsMainmenu_Vanity")
        send("echo waiting_for_fade", 2)
        if not practice:
            snapshot("mainmenu", "welcome")
        send("pano_activate Button1", .6)
        if practice:
            exercise_practice(practice, send, ready, wait_for, snapshot, game, output, year2020)
            sock.sendall(b"quit\r\n")
            return
        snapshot("mainmenu")
        feed = (game / "csgo/rocketui/legacy/news.js").read_text()
        if json.loads(feed.split("=", 1)[1].strip().removesuffix(";")).get("items"):
            send("pano_activate NewEntry0", .7)
            snapshot("mainmenu", "news")
            send("pano_key key_escape", .6)
        send("pano_activate MainMenuNavBarQuit")
        snapshot("mainmenu", "quit")
        send("pano_activate Button1")
        send("pano_activate MainMenuNavBarWatch", 1)
        send("pano_activate WatchNavBarButtonTournaments", 1)
        wait_for("layout layout/matchtiles/tournament_page.xml")
        snapshot("mainmenu", "watch")
        send("pano_key key_escape", .8)
        send("pano_activate MainMenuNavBarSettings", 1)
        wait_for("layout layout/settings/settings.xml")
        wait_for("[Panorama] log keyboard ")
        snapshot("mainmenu", "settings")
        for button, name in [("VideoRadio", "video"), ("AudioRadio", "audio"),
                             ("ControllerRadio", "controller"), ("KBMouseRadio", "keyboard")]:
            send("pano_activate " + button, .8)
            snapshot("mainmenu", name)
        send("pano_key key_escape", .8)
        send("pano_activate MainMenuNavBarPlay", 1)
        wait_for("layout layout/mainmenu_play.xml")
        send("pano_activate scrimcomp2v2", .8)
        snapshot("mainmenu", "wingman")
        send("pano_activate casual", .8)
        send("pano_activate gameModeButtonContainer_casual_listenmg_de_mirage", .8)
        snapshot("mainmenu", "play")
        send("pano_activate StartMatchBtn")
        wait_for("opening loadingscreen")
        ready(10)
        wait_for("ready loadingscreen")
        send("net_graph 0; cl_showfps 0; gameinstructor_enable 0; sv_cheats 1; "
             "bot_stop 1; mp_freezetime 0; mp_warmup_end")
        snapshot("loadingscreen")
        send("pano_key key_enter")
        wait_for("model TeamCharT t-idle")
        wait_for("model TeamCharCT ct-idle")
        send("echo waiting_for_players", .8)
        snapshot("teamselectmenu")
        send("pano_activate BtnSelectTeam-CT", 1)
        ready(9)
        send("mp_maxmoney 16000; mp_startmoney 800; mp_restartgame 1", 3)
        send("buymenu")
        wait_for("model id-buymenu-agent ct-buy-")
        send("pano_key key_4")
        send("pano_key key_1", .9)
        wait_for("model id-buymenu-agent ct-buy-aug")
        snapshot("buymenu", "budget")
        if "[Panorama] buy " in (output / "console.log").read_text(errors="replace"):
            raise RuntimeError("Over-budget rifle click reached the engine")
        send("buymenu 0")
        send("mp_maxmoney 16000; mp_startmoney 16000; mp_restartgame 1", 3)
        send("buymenu")
        wait_for("[Panorama] ready buymenu", 2)
        wait_for("model id-buymenu-agent ct-buy-", 3)
        snapshot("buymenu")
        send("pano_key key_4")
        snapshot("buymenu", "rifles")
        send("pano_key key_down", .9)
        wait_for("model id-buymenu-agent ct-buy-aug", 2)
        snapshot("buymenu", "details")
        send("pano_key key_enter")
        send("buymenu 0; slot1", 1)
        capture("purchase")
        # Paused settings replace the pause menu and restore it on close.
        # Loading an enum must not write back a different renderer default.
        keys = [
            "csm_quality_level", "gpu_mem_level", "cpu_level", "gpu_level", "mat_queue_mode",
            "mat_picmip", "mat_forceaniso", "mat_antialias", "mat_monitorgamma", "cl_showfps", "r_player_visibility_mode", "mat_texturestreaming",
            "mat_enable_uber_shaders",
            "cl_radar_rotate", "cl_hud_playercount_showcount", "cl_hud_healthammo_style",
            "cl_radar_always_centered", "cl_hud_color", "cl_radar_square_with_scoreboard",
            "cl_sanitize_player_names", "hud_scaling",
        ]

        def read_options():
            values = {}
            for i in range(0, len(keys), 6):
                reply = send("; ".join(keys[i:i+6]))
                values.update(re.findall(r'"(\w+)" = "([^"]*)"', reply))
            return {k: values[k] for k in keys}

        def toggle(command, owner):
            reply = send(command, .8)
            states = re.findall(r"input Consumers\[(\d+)\]: *([^\r\n]*)", reply)
            expected = ("1", "(" + owner + ")") if owner else ("0", "")
            if not states or (states[-1][0], states[-1][1].strip()) != expected:
                raise RuntimeError(f"Unexpected input owner after {command}: {states}")

        initial = read_options()
        send("rocket_verbose 1; safezonex .92; safezoney .88")
        toggle("gameui_activate", "PauseMenu")
        wait_for("ready pausemenu")
        snapshot("pausemenu", "pause")
        send("pano_activate MainMenuNavBarSettings", 1)
        wait_for("[Panorama] log keyboard ", 2)
        snapshot("pausemenu", "controls")
        if read_options() != initial:
            raise RuntimeError("Opening settings changed an engine option")
        for button, name in [("VideoRadio","video"), ("KBMouseRadio","keyboard"),
                             ("ControllerRadio","controller"), ("AudioRadio","audio")]:
            send("pano_activate " + button, .6)
            snapshot("pausemenu", "ingame_" + name)
            if name == "video":
                send("pano_activate ShowHudEdge", .6)
                wait_for("layout layout/popups/popup_hud_edge_positions.xml")
                snapshot("pausemenu", "hud_edges")
                send("pano_activate HudEdgeDone", .5)
        send("rocket_settings", .6)
        snapshot("pausemenu", "pause_return")
        toggle("pano_activate MainMenuNavBarResumeGame", None)
        send("gameui_hide")
        send("rocket_verbose 0")
        capture("safearea")
        send("safezonex 1; safezoney 1")
        send("showconsole", .8)
        capture("console")
        send("hideconsole")
        send("cl_radar_square_with_scoreboard 1; +showscores", .7)
        capture("scoreboard")
        send("cl_radar_square_with_scoreboard 0")
        capture("score_round")
        send("cl_radar_square_with_scoreboard 1; hud_scaling .6")
        capture("score_small")
        send("-showscores; hud_scaling 0.95; cl_hud_radar_scale 1.3; cl_hud_color 2")
        capture("large")
        send("cl_hud_radar_scale 1; cl_hud_color 0; cl_hud_healthammo_style 1; "
             "cl_hud_playercount_pos 1; cl_hud_playercount_showcount 1; hud_scaling 0.7")
        capture("compact")
        send("disconnect")
        wait_for("model JsMainmenu_Vanity", 2)
        send("echo waiting_for_fade", 2)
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


@contextmanager
def isolated_game(source, output):
    if source == output or source in output.parents:
        raise ValueError("Choose an output directory outside the game tree")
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
        yield game


def run(source, output, demo=False, source_ui=False, present=None, desktop=False, active_seconds=12, practice=None, scenario=None, year2020=False):
    source_ui = source_ui or bool(present) or bool(practice)
    source, output = source.resolve(), output.resolve()
    if not (source / "csgo/rocketui/panorama/catalog.json").is_file():
        raise RuntimeError("Generate the Legacy cache first")
    if source_ui and not (source / "csgo/rocketui/legacy/index.html").is_file():
        raise RuntimeError("Run build_runtime.py before testing the source menus")
    output.mkdir(parents=True, exist_ok=True)
    with isolated_game(source, output) as game:
        if scenario and hasattr(scenario, "prepare"):
            scenario.prepare(game)
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        env = dict(os.environ, DYLD_LIBRARY_PATH=f"{game}/bin/osx64:{game}/csgo/bin/osx64:/opt/homebrew/lib")
        password = secrets.token_hex(16)
        game_port = getattr(scenario, "game_port", 27851)
        cmd = ["./csgo_osx64", "-game", str(game / "csgo"), "-metal", "-metal_async_present",
               "-insecure", "-novid", "-nojoy", "-nobreakpad", "-nosound", "-windowed",
               "-w", "1280", "-h", "800", "-netconport", str(port),
               "-netconpassword", password, "-language", "schinese", "-port", str(game_port),
               "-clientport", str(game_port + 1), "+con_enable", "1", "+sv_lan", "1",
               "+bot_join_after_player", "0", "+cl_panorama_source", "1" if source_ui else "0"]
        if year2020:
            cmd.append("-macstrike2020")
        if getattr(scenario, "movie_audio", False):
            # Exercise real mixing without playing test sounds on the user's device.
            cmd.remove("-nosound")
            env["SDL_AUDIODRIVER"] = "dummy"
        if scenario:
            cmd.extend(scenario.launch_args())
        if practice:
            # The normal smoke test forces 10/fill. Start with different values to catch skipped cfg files.
            cmd.extend(["+bot_quota_mode", "normal", "+bot_quota", "2"])
        else:
            cmd.extend(["+bot_quota_mode", "fill", "+bot_quota", "10"])
        if present:
            if desktop:
                cmd[cmd.index("-windowed")] = "-fullscreen"
                cmd.append("-noexclusivefs")
                env["SDL_VIDEO_MAC_FULLSCREEN_SPACES"] = "0"
            if present == "display-link":
                cmd.append("-metal_display_link")
            cmd.extend(["-metal_present_trace", "+map", "de_mirage"])
        elif not source_ui and not getattr(scenario, "dedicated", False):
            cmd.extend(["+map", getattr(scenario, "level", "de_dust2")])
        with (output / "client.log").open("wb") as client_log, (output / "console.log").open("w") as log:
            process = subprocess.Popen(cmd, cwd=game, env=env, stdout=client_log, stderr=subprocess.STDOUT)
            try:
                with connect(process, port) as sock:
                    sock.sendall(f"PASS {password}\r\n".encode())
                    if present:
                        print(f"Isolated PID {process.pid}", flush=True)
                    exercise(sock, game, output, log, demo, source_ui, bool(present), active_seconds, practice, scenario, year2020)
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
    if scenario:
        return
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
        if any("[RocketUI]" + error in messages for error in (
                "Error in data expression", "Syntax error parsing property", " Incomplete")):
            raise RuntimeError("Invalid HUD bindings, styles or missing resources, see client.log")
        console = (output / "console.log").read_text(errors="replace")
        if practice:
            events = ["map de_dust2", "close loadingscreen", "join 3"]
            if practice == "competitive":
                events.extend(["buy kevlar", "buy assaultsuit", "buy heavyassaultsuit"])
        else:
            events = ["map de_mirage", "close loadingscreen", "join 3", "buy aug"]
        for event in events:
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
    mode.add_argument("--practice", choices=["competitive", "deathmatch"],
                      help="Verify Dust II practice settings and bot counts, then record armor behavior")
    mode.add_argument("--demo", action="store_true", help="Also record, pause and resume a local demo")
    mode.add_argument("--present", choices=["prefetch", "display-link"],
                      help="Measure two Mirage turn samples with the selected Metal presentation mode")
    parser.add_argument("--year2020", action="store_true", help="Use the year-end profile with --practice")
    parser.add_argument("--desktop", action="store_true", help="Use desktop fullscreen with --present")
    parser.add_argument("--active-seconds", type=int, default=12,
                        help="Duration of the active-bot sample with --present (default 12)")
    args = parser.parse_args()
    if args.active_seconds < 1 or (args.active_seconds != 12 and not args.present):
        parser.error("--active-seconds requires --present and a positive duration")
    if args.year2020 and not args.practice:
        parser.error("--year2020 requires --practice")
    if args.desktop and not args.present:
        parser.error("--desktop requires --present")
    run(args.game, args.output, args.demo, args.source, args.present, args.desktop, args.active_seconds, args.practice,
        year2020=args.year2020)
