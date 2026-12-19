"""Exercise MacStrike's 2020 server and client changes in private LAN copies."""
import argparse
import re
import shutil
import subprocess
import time
import wave
from pathlib import Path

from test_year2019 import Scenario, economy, run


class ServerProbe(Scenario):
    def __init__(self, rate, cfg, deathmatch, plain):
        super().__init__("probe", rate)
        self.cfg, self.deathmatch, self.plain = cfg, deathmatch, plain

    def prepare(self, game):
        if self.cfg:
            name = "gamemode_" + ("deathmatch" if self.deathmatch else "competitive") + ".cfg"
            shutil.copyfile(self.cfg / name, game / "csgo/cfg" / name)

    def check(self, send, game, output):
        common = dict(tv_broadcast_server_info_message_size_kb=512, net_warningthrottle=5,
                      mp_suicide_penalty=1, weapon_accuracy_reset_on_deploy=0, mp_taser_recharge_time=-1,
                      sv_pure_allow_missing_files=1, sv_pure_allow_loose_file_loads=1,
                      ff_damage_decoy_explosion=0, ff_damage_grenade_hit=1, sv_closecaption=1,
                      player_ping_token_cooldown=20, sv_radio_throttle_window=10)
        # Dust II's warmup_teleport.nut selects mode 2 for competitive.
        common["sv_disable_radar"] = 0 if self.deathmatch else 2
        expected = dict(common, game_type=1 if self.deathmatch else 0,
                        game_mode=2 if self.deathmatch else 1, mp_weapons_allow_zeus=1 if self.deathmatch else 5,
                        mp_respawn_immunitytime=10 if self.deathmatch else -1)
        send("status", .5)
        for key, value in expected.items():
            reply = send(key, .3).decode(errors="replace")
            for _ in range(12):
                match = re.search(rf'"{key}"\s*=\s*"([-\d.]+)"', reply)
                if match:
                    break
                reply += send("", .25).decode(errors="replace")
            if not match or float(match[1]) != value:
                raise RuntimeError(f"Expected {key}={value}, received {reply[-400:]}")
        print(f"Server settings verified ({len(expected)})")
        send("sv_cheats 1; bot_stop 1; mp_bot_ai_bt_clear_cache; bot_join_after_player 0; mp_limitteams 0; mp_autoteambalance 0; bot_quota_mode normal; bot_quota 4", 4)
        status = send("status", 1).decode(errors="replace")
        bots = re.findall(r'^#\s+\d+ "([^"]+)" BOT active', status, re.MULTILINE)
        if len([name for name in bots if name != "GOTV"]) != 4:
            raise RuntimeError(f"Expected four playing bots, got {bots}")
        print(f"Four bots joined at {self.rate} tick")
        send("tv_record trace" if self.plain else "tv_record_full_frame_interval 2; tv_record trace", 2)
        send("mp_warmup_end; mp_freezetime 1; mp_restartgame 1", 9)
        send("tv_stoprecord", 1)
        send("quit", 3)
        shutil.copyfile(game / "csgo/trace.dem", output / "trace.dem")
        mode = "deathmatch" if self.deathmatch else "competitive"
        subprocess.run(["go", "run", "./year2020", mode + ("-plain" if self.plain else ""), output / "trace.dem"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)


class Donation(Scenario):
    def launch_args(self):
        return super().launch_args() + ["-macstrike2020"]

    def donation(self, send):
        send("developer 1; setang 45 0 0; mp_weapons_allow_typecount 2", .5)
        # MIT fixture from akiver/csgo-sharecode's legacy test vectors.
        code = "CSGO-Cn37R-YE7vo-pLCAL-aURmZ-z6zkG"
        send(f"apply_crosshair_code {code}")
        invalid = send(f"apply_crosshair_code {code[:-1]}A")
        if "Invalid CS:GO crosshair code" not in invalid or code not in send("macstrike_crosshair_code"):
            raise RuntimeError("Share code did not round-trip or invalid input changed the crosshair")
        send("buy awp", 1.6)
        send("buy awp donate", 1)
        send("buy famas donate", 1)
        # Buying another AWP exceeds the per-type cap. Equipment cannot be donated.
        send("buy awp donate; buy vest donate", 1)
        reply = send("player_ping; player_ping", .9)
        if re.findall(r"Team ping from slot [0-9]+, urgent ([01])", reply) != ["0", "1"]:
            raise RuntimeError(f"Expected normal and urgent pings: {reply[-500:]}")


class Turn(Scenario):
    def defuse(self, send):
        def turn(command, delay=.5):
            if command == "+use":
                send(command, 2)
                return send("setang 89 150 0", delay - 2)
            return send(command, delay)
        super().defuse(turn)


class Movie(Scenario):
    movie_audio = True

    def play(self, send, ready, game, output):
        ready(10)
        send("rocket_continue; sv_cheats 1; developer 1; snd_mute_losefocus 0", 1)
        send("jointeam 3; bot_stop 1", 2)
        for layout, channels in [(2, 2), (5, 6)]:
            name = f"audio{channels}"
            send(f"snd_surround_speakers {layout}; host_framerate 60", 2)
            send(f"startmovie {name} wav; play buttons/blip1.wav", 1.25)
            reply = send("endmovie", 1)
            match = re.search(r"Movie WAV: (\d+) frames, (\d+) samples per channel, (\d+) channels", reply)
            if not match:
                raise RuntimeError(f"Missing WAV summary: {reply[-300:]}")
            frames, samples, actual = map(int, match.groups())
            path, = game.rglob(name + ".WAV")
            with wave.open(str(path)) as wav:
                audio = wav.readframes(wav.getnframes())
                print(f"{frames} frames, {wav.getnframes()} samples, {wav.getnchannels()} channels")
                if not (frames > 0 and wav.getframerate() == 44100 and wav.getsampwidth() == 2
                        and samples == wav.getnframes() == frames * 735 and wav.getnchannels() == actual == channels
                        and any(audio)):
                    raise RuntimeError("WAV clock, channel layout or PCM mismatch")


class Seek(Scenario):
    def __init__(self, rate, demo, plain):
        super().__init__("seek", rate)
        self.demo, self.plain = demo, plain

    def play(self, send, ready, game, output):
        ready(10)
        shutil.copyfile(self.demo, game / "csgo/indexed.dem")
        send("developer 1; demo_index 1; demo_index_max_other 1; playdemo indexed", 1)
        deadline = time.monotonic() + 55
        while time.monotonic() < deadline:
            hits = re.findall(r"Currently playing (\d+) of (\d+) ticks", send("demo_goto", .25))
            if hits and int(hits[-1][0]) > 7 * self.rate:
                break
        else:
            raise RuntimeError("Demo clock failed to reach seven seconds")
        for seconds in (3, 5):
            target = seconds * self.rate
            reply = send(f"demo_goto {target} pause", 2) + send("demo_goto", .6)
            start = re.search(r"Demo index: replay entities from tick (\d+)", reply)
            if not start or not (target - 2 * self.rate < int(start[1]) < target):
                raise RuntimeError(f"No nearby indexed frame for {target}: {reply[-400:]}")
            if self.plain and f"Demo index: restored tick {start[1]}," not in reply:
                raise RuntimeError(f"Did not restore generated frame {start[1]}")
            positions = re.findall(r"Currently playing (\d+) of (\d+) ticks", reply)
            if not positions or abs(int(positions[-1][0]) - target) > 8:
                raise RuntimeError(f"Seek landed outside the target frame: {positions}")
            print(f"Verified seek from checkpoint {start[1]} to {positions[-1][0]}")
        reply = send("demo_resume", 2) + send("demo_goto", .5)
        resumed = re.findall(r"Currently playing (\d+) of (\d+) ticks", reply)
        if not resumed or int(resumed[-1][0]) < 6 * self.rate:
            raise RuntimeError("Playback did not resume through the next checkpoint")
        if self.plain and "Demo index: verified tick" not in reply:
            raise RuntimeError(f"Missing bitwise comparison after seek: {reply[-400:]}")
        send("stopdemo")
        log = (output / "console.log").read_text(errors="replace")
        if any(s in log for s in ("Demo index: mismatch", "Update delta not found", "CL_FlushEntityPacket", "Host_Error")):
            raise RuntimeError("Demo packet failure, see console.log")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("case", choices=["competitive", "deathmatch", "seek", "donation", "turn", "movie"])
    parser.add_argument("--rate", type=int, choices=[64, 128], default=64)
    parser.add_argument("--cfg", type=Path, help="Optional 2020 cfg directory")
    parser.add_argument("--plain", action="store_true", help="Record or seek without periodic server full updates")
    parser.add_argument("--demo", type=Path)
    args = parser.parse_args()
    source, out = args.game.resolve(), args.output.resolve()
    if source == out or source in out.parents:
        parser.error("Keep output outside the game directory")
    out.mkdir(exist_ok=True, parents=True)
    if args.case == "movie":
        run(source, out, scenario=Movie("movie", args.rate))
    elif args.case == "seek":
        if not args.demo:
            parser.error("Pass a local GOTV or POV demo")
        run(source, out, scenario=Seek(args.rate, args.demo, args.plain))
    elif args.case in ("turn", "donation"):
        scenario = Turn("defuse", args.rate) if args.case == "turn" else Donation("donation", args.rate)
        run(source, out, scenario=scenario)
        subprocess.run(["go", "run", "./year2019", args.case, out / "trace.dem"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)
    else:
        economy(source, out, args.rate, False, ServerProbe(args.rate, args.cfg, args.case == "deathmatch", args.plain))
