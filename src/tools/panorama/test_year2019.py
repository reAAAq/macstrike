"""Record a local 2019 rules scenario and verify its demo with demoinfocs."""
import argparse
import io
import os
from pathlib import Path
import pty
import re
import select
import shutil
import struct
import subprocess
import tempfile
import time
import wave

from test_client import isolated_game, run


def add_test_brush(game, entity):
    # Submodel *22 is a thin horizontal slab in this Legacy Dust II revision.
    # Only replace the BSP in the isolated_game copy, even with symlinked maps.
    maps = game / "csgo/maps"
    if maps.is_symlink():
        source = maps.resolve()
        maps.unlink()
        maps.mkdir()
        for path in source.glob("de_dust2*"):
            if path.suffix != ".lmp":
                (maps / path.name).symlink_to(path)
    if game.resolve() not in maps.resolve().parents:
        raise RuntimeError("Brush test requires a private maps directory")
    bsp = maps / "de_dust2.bsp"
    with bsp.open("rb") as f:
        magic, version, offset, length = struct.unpack("<4siii", f.read(16))
        f.seek(1032)
        revision, = struct.unpack("<i", f.read(4))
        if (magic, version, revision) != (b"VBSP", 21, 10535):
            raise RuntimeError("Brush test requires Dust II BSP v21 revision 10535")
        f.seek(offset)
        entities = f.read(length).rstrip(b"\0") + entity + b"\0"
    # Keep the original lumps intact. Redirect only the entity lump.
    with tempfile.NamedTemporaryFile(dir=maps, delete=False) as copy:
        with bsp.open("rb") as f:
            shutil.copyfileobj(f, copy)
        offset = copy.tell()
        copy.write(entities)
        copy.seek(8)
        copy.write(struct.pack("<ii", offset, len(entities)))
    os.replace(copy.name, bsp)


class Scenario:
    def __init__(self, name, rate):
        self.name = name
        self.rate = rate
        self.level = "de_nuke" if name == "doors" else "de_dust2"
        self.deathmatch = name in ("healthshot", "bot", "spectator", "cycle", "pane")

    def launch_args(self):
        extra = ["-maxplayers_override", "22"] if self.name == "spectator" else []
        # Keep physical mouse deltas out of scripted aim and placement.
        return extra + ["-nomouse", "-ip", "127.0.0.1", "-tickrate", str(self.rate),
                "+game_type", "1" if self.deathmatch else "0",
                "+game_mode", "2" if self.deathmatch else "1",
                "+custom_bot_difficulty", "3", "+game_online", "0"]

    def prepare(self, game):
        if self.name == "hull":
            add_test_brush(game, b"""
{
"classname" "func_brush"
"model" "*22"
"targetname" "test_roof"
"origin" "0 2200 -64"
"StartDisabled" "1"
"Solidity" "0"
"solidbsp" "1"
}
""")
        if self.name == "pane":
            add_test_brush(game, b"""
{
"classname" "func_breakable"
"model" "*22"
"targetname" "test_pane"
"origin" "102 2200 -80"
"angles" "90 0 0"
"health" "3"
"material" "1"
}
""")
        if self.name != "weapons":
            return
        from weapons_year2019 import snapshot
        scripts = game / "csgo/scripts"
        # A cloned installation can still point at the shared Legacy assets.
        if scripts.is_symlink():
            source = scripts.resolve()
            scripts.unlink()
            shutil.copytree(source, scripts)
        schema = scripts / "items/items_game.txt"
        if scripts.resolve() not in schema.resolve().parents or schema.is_symlink():
            raise RuntimeError("Weapon test requires a private scripts directory")
        schema.write_bytes(snapshot(schema))

    def play(self, send, ready, game, output):
        ready(10)
        setup = ("mp_respawn_immunitytime 0; bot_dont_shoot 1; mp_friendlyfire 0"
                 if self.deathmatch else "mp_startmoney 16000")
        send("sv_cheats 1; bot_stop 1; mp_ignore_round_win_conditions 1; mp_warmup_end; "
             "mp_buy_anywhere 1; mp_freezetime 0; mp_buytime 90; " + setup, .75)
        if self.name in ("doors", "defuse", "sky", "hull", "pane"):
            # Only the private test installation receives these binds.
            send("unbindall; cl_mouseenable 0; -forward; -back; -moveleft; -moveright; -attack")
        # Penetrating shots in the notice test also need exactly one
        # target. A replacement or a second bot can turn five shots into
        # five kills on four different ticks and mask a missed shot.
        single_target = self.name in ("doors", "notices")
        if single_target:
            # A quota replacement can join dead after restart. bot_place
            # picks the first matching bot regardless of whether it is alive.
            send("mp_give_player_c4 0; mp_limitteams 0; mp_autoteambalance 0; "
                 "sv_spawn_afk_bomb_drop_time 100; bot_quota_mode normal; bot_kick", 1)
        if self.name == "defuse":
            send("mp_autoteambalance 0; mp_limitteams 0; mp_give_player_c4 0; "
                 "mp_respawn_on_death_ct 1; mp_respawn_on_death_t 1; mp_respawn_immunitytime 0; "
                 "mp_round_restart_delay 8; sv_spawn_afk_bomb_drop_time 100")
        send("rocket_continue", .8)
        send("jointeam 2" if self.name in ("defuse", "sky", "hull", "pane") else "jointeam 3", 1.5)
        if single_target:
            send("bot_add_t", 2)
        send("mp_restartgame 1", 3)
        ready(1 if single_target else 9)
        send("record trace", .7)
        getattr(self, self.name)(send)
        send("stop", 1)
        shutil.copyfile(game / "csgo/trace.dem", output / "trace.dem")
        for jpg in (game / "csgo/screenshots").glob("*.jpg"):
            shutil.copyfile(jpg, output / jpg.name)
        if self.name == "rethrow":
            reply = send("disconnect", 2)
            if not all(key in reply for key in ("NetChannel", "count #1", "bytes #1", "time #1")):
                raise RuntimeError("Missing server channel summary")

    def pane(self, send):
        # Leave a single friendly bot with a default pistol. The local
        # player never fires. Mark the nav area on the far side of the slab.
        send("mp_limitteams 0; mp_autoteambalance 0; bot_pistols_only; bot_ignore_players 1; "
             "bot_quota_mode normal; bot_kick; bot_dont_shoot 0", .7)
        send("bot_add_t", 1.5)
        send("setpos 0 2200 -116", .75)
        send("setang 0 0 0")
        send("bot_place t", .7)
        send("ent_dump test_pane")
        send("setpos 322 2200 -100")
        send("setang 89 0 0; nav_edit 1", .6)
        send("nav_mark", .6)
        send("setang 0 180 0")
        # Let the bot reacquire its nav area after teleporting.
        send("bot_stop 0", .4)
        send("bot_goto_mark", .4)
        send("bot_goto_mark")
        send("bot_goto_mark; nav_edit 0", 7)
        send("ent_dump test_pane")
        send("bot_stop 1")

    def cycle(self, send):
        for grenade in ("hegrenade", "smokegrenade", "tagrenade"):
            send("give weapon_" + grenade, .75)
        send("slot3", .8)
        for _ in range(7):
            send("slot4", 1)

    def hull(self, send):
        send("mp_solid_teammates 1; net_graph 0")
        send("setpos 0 2200 -116", .7)
        send("setang 0 0 0")
        send("bot_place ct")
        send("setpos 80 2200 -46", 1)
        send("+jump", .1)
        send("-jump; +duck", .25)
        send("-duck", 1.6)
        send("setpos 0 2200 -116", .7)
        send("setang 0 180 0")
        send("+duck", .8)
        send("ent_fire test_roof enable", 1)
        send("-duck", 1)
        send("+duck", .7)
        send("+jump", .1)
        send("-jump", .1)
        send("-duck", 1.2)
        send("+forward", 1.3)
        send("-forward")
        send("ent_fire test_roof disable", 1.2)

    def sky(self, send):
        send("developer 2; sv_infinite_ammo 1; net_graph 0")
        for high in (False, True):
            if high:
                # Only the second throw changes gravity to reach the sky brush.
                send("sv_gravity 200; molotov_throw_detonate_time 3")
            send("setpos -1450 2750 100", .8)
            send("setang -89 0 0")
            if not high:
                send("give weapon_molotov", 1)
            send("slot10", 1.3)
            send("+attack", .7)
            send("cl_sim_grenade_trajectory 3")
            send("-attack", 5)

    def doors(self, send):
        send("developer 1; net_graph 0; sv_infinite_ammo 1; log on; sv_logecho 1")
        # Place the T and bomb inside Nuke B before moving outside the door.
        send("setpos 1021 -1011 -765", .7)
        send("setang 0 180 0")
        send("bot_place t")
        # ent_create uses the current aim trace, which now hits the bot.
        send("ent_create weapon_c4", 1)
        send("setpos 1091 -1011 -765", .7)
        send("setang 0 180 0")
        send("jpeg closed 90")
        send("give weapon_taser", 1.4)
        send("use weapon_taser", 1.2)
        send("+attack", .15)
        send("-attack")
        send("ent_fire door_01 open", 1.5)
        send("jpeg opened 90")
        send("setpos 1080 -1011 -765")
        send("setang 3 180 0")
        send("+attack", .4)
        send("-attack")
        send("ent_fire door_01 close", 1.3)
        send("jpeg reclosed 90")
        send("give weapon_smokegrenade", 1.2)
        send("slot8", 1.1)
        send("+attack2", .7)
        send("cl_sim_grenade_trajectory 3")
        send("-attack2", 4)
        send("jpeg smoke 90")

    def spectator(self, send):
        send("mp_forcecamera 0; bot_quota_mode normal; bot_quota 16; "
             "mp_spectators_max 4; spec_usenumberkeys_nobinds 1")
        send("jointeam 1", 5)
        send('bind 2 "echo unexpected_weapon_bind"')
        for key in ("2", "3", "+LALT", "1", "4", "-LALT", "0"):
            send("Test_SendKey " + key, .8)
        send("bind p slot5; spec_usenumberkeys_nobinds 0")
        for key in ("p", "+RALT", "p", "-RALT"):
            send("Test_SendKey " + key, .8)

    def defuse(self, send):
        send("developer 1; log on; sv_logecho 1; sv_soundemitter_trace 0")
        send("setang 0 0 0")
        send("setpos -1450 2750 340", 2)
        send("setpos -1450 2750 150", 1)
        send("mp_give_player_c4 1; give weapon_c4")
        send("slot5", 1.3)
        send("jpeg before 90")
        send("+attack", 5)
        send("-attack")
        send("jpeg planted 90")
        send("jointeam 3", 3.5)
        send("setpos -1450 2750 150", 1)
        send("setang 89 0 0; give item_defuser")
        send("jpeg ct 90")
        send("mp_ignore_round_win_conditions 0")
        send("+use", 9)
        send("-use; sv_soundemitter_trace -1")

    def grenades(self, send):
        for item in ("vest", "smokegrenade", "smokegrenade", "flashbang",
                     "flashbang", "flashbang", "hegrenade", "decoy"):
            send("buy " + item)
        for slot in (8, 6, 7, 7):
            send(f"slot{slot}", 1.1)
            button = "attack2" if slot == 8 else "attack"
            send("+" + button, .7)
            send("-" + button, 2)
        send("status", 12)

    def rethrow(self, send):
        send("net_chan_stats_dump 1; net_chan_limit_msec 200; net_chan_stats_dump_top_msgs 2; net_chan_stats_lru 3")
        send("net_graph 0; developer 1")
        send("sv_rethrow_last_grenade")
        send("buy smokegrenade")
        send("cl_grenadepreview 1")
        send("setpos 0 2200 -116")
        send("setang 20 0 0")
        send("slot8", 1.35)
        send("+attack2", .8)
        send("cl_sim_grenade_trajectory 3")
        send("jpeg preview 90")
        send("-attack2", 5)
        send("setang 15 100 0")
        send("sv_rethrow_last_grenade")
        send("status", 6)

    def field(self, send):
        send("net_graph 0; setpos 0 2200 -116", .5)
        send("setang 0 0 0", .3)
        for delay in (.20, .43):
            send("+jump", .1)
            send("-jump; +duck", delay)
            send("-duck", 1.2)
        send("buy hegrenade; buy incgrenade; buy smokegrenade", .6)
        for slot, angle, name, wait in [(6, 0, "he", 1.9), (10, 0, "fire", 1.2), (8, 90, "smoke", 3.5)]:
            send(f"setang 12 {angle} 0; slot{slot}", 1.3)
            send("+attack2", .6)
            send("-attack2", wait)
            send(f"jpeg {name} 90", .5)
        send("status", 1)

    def weapons(self, send):
        send("give weapon_m4a1_silencer", 2)
        send("slot1", 1)
        send("+attack", .15)
        send("-attack", .9)
        send("drop", .7)
        send("buy aug", 1.5)
        send("+attack", 1.1)
        send("-attack", .8)
        send("buy awp", 2)
        send("+attack2", .15)
        send("-attack2", .8)
        send("+attack", .15)
        send("-attack", 2.6)

    def nova(self, send):
        send("buy nova", 1.6)
        for _ in range(3):
            send("+attack", .15)
            send("-attack", 1.1)
        send("+reload", .15)
        send("-reload", .86)
        send("slot2", 1.4)
        send("slot1", 3.5)
        send("+reload", .2)
        send("-reload", 3)

    def healthshot(self, send):
        send("mp_tdm_healthshot_killcount")
        send("setpos 0 2200 -116")
        send("setang 0 0 0")
        send("weapon_accuracy_nospread 1; give weapon_awp")
        send("use weapon_awp", 1.3)
        send("hurtme 64")
        for _ in range(10):
            send("setang 0 0 0", .3)
            send("bot_place t", .65)
            send("+attack", .2)
            send("-attack", 1.7)
        for _ in range(2):
            send("use weapon_healthshot", 1.4)
            send("+attack", 1.4)
            send("-attack", 4)

    def bot(self, send):
        send("mp_bot_ai_bt; sv_health_approach_enabled; sv_health_approach_speed; healthshot_healthboost_time")
        send("bot_loadout healthshot; mp_respawn_immunitytime 0; mp_restartgame 1", 1)
        send("bot_stop 0", 6)
        send("ent_fire cs_bot sethealth 40")
        send("status", 12)
        send("bot_stop 1", 2)


def economy(source, output, rate, restore, probe=None):
    with isolated_game(source, output) as game, (output / "server.log").open("wb") as log:
        if probe:
            probe.prepare(game)
        env = dict(os.environ, DYLD_LIBRARY_PATH=f"{game}/bin/osx64:{game}/csgo/bin/osx64:/opt/homebrew/lib")
        args = ["./srcds_osx", "-game", "csgo", "-console", "-insecure", "-nobreakpad", "-ip", "127.0.0.1",
                "-tickrate", str(rate), "-port", "28841", "+sv_lan", "1", "+game_type", "0", "+game_mode", "1",
                "+sv_hibernate_when_empty", "0", "+tv_enable", "1", "+map", "de_dust2"]
        if probe:
            args[1:1] = getattr(probe, "server_args", ())
        if probe and probe.deathmatch:
            args[args.index("+game_type") + 1] = "1"
            args[args.index("+game_mode") + 1] = "2"
        master, slave = pty.openpty()
        proc = subprocess.Popen(args, cwd=game, env=env, stdin=slave, stdout=slave, stderr=slave)

        def send(command, delay):
            if command:
                os.write(master, (command + "\n").encode())
            end = time.monotonic() + delay
            reply = bytearray()
            while time.monotonic() < end and proc.poll() is None:
                if select.select([master], [], [], .1)[0]:
                    data = os.read(master, 16384)
                    reply.extend(data)
                    log.write(data)
                    log.flush()
            return reply

        try:
            ready = bytearray()
            for _ in range(120):
                ready.extend(send("", .5))
                if b"LAN mode only" in ready:
                    break
                if proc.poll() is not None:
                    raise RuntimeError("Server exited while loading")
            else:
                raise TimeoutError("Server did not enter LAN mode")
            send("", 1.2)
            if probe:
                probe.check(send, game, output)
                return
            if restore:
                (game / "csgo/test_restore.txt").write_text(
                    '"RoundBackup" { "timestamp" "test" "round" "2" '
                    '"FirstHalfScore" { "team1" "2" "team2" "0" } '
                    '"History" { "NumConsecutiveTerroristLoses" "3" "NumConsecutiveCTLoses" "0" } }')
                send("sv_logecho 1; log on; mp_teamname_1 ALPHA; mp_teamname_2 BRAVO", 1)
            send("sv_cheats 1;bot_stop 1;mp_autoteambalance 0;bot_join_after_player 0;"
                 "bot_quota_mode normal;bot_quota 4;mp_startmoney 800;mp_buytime 0;"
                 "mp_playercashawards 0;mp_freezetime 1;mp_round_restart_delay 1;mp_maxmoney 60000;mp_autokick 0", 5)
            send("mp_starting_losses;mp_consecutive_loss_max;mp_consecutive_loss_aversion;status", .5)
            send("tv_record trace", 2)
            send("mp_warmup_end", 4.5)
            send("mp_restartgame 1", 6)
            if restore:
                send("mp_pause_match;mp_pause_match", .65)
                send("mp_unpause_match;mp_unpause_match", .65)
                send("mp_backup_restore_load_file test_restore.txt", 4)
                send("mp_unpause_match", 2)
            for result in ("L" if restore else "LLWLLLLLLWL"):
                send("bot_kill all " + ("t" if result == "L" else "ct"), 6.75)
            send("tv_stoprecord", 1)
            send("quit", 4)
            shutil.copyfile(game / "csgo/trace.dem", output / "trace.dem")
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
            os.close(master)
            os.close(slave)


def verify_defuse(source, out):
    from assets import Archive
    log = (out / "console.log").read_text(errors="replace")
    for event in ("'Player.FallDamage'", '"Planted_The_Bomb"', '"Begin_Bomb_Defuse_With_Kit"', '"Defused_The_Bomb"'):
        if log.count(event) != 1:
            raise RuntimeError(f"Missing or duplicate {event}")
    calls = re.findall(r"\(cl\) ([\d.]+) EmitSound:  'Event\.(BombDefused\w*|CTWin)' emitted as '\+([^']+)'", log)
    if len(calls) != 2 or not calls[0][1].startswith("BombDefused") or calls[1][1] != "CTWin":
        raise RuntimeError(f"Unexpected announcement order {calls}")
    start, cue, filename = calls[0]
    data = Archive(source / "csgo").read("sound/" + filename.replace("\\", "/").lower())
    with wave.open(io.BytesIO(data)) as wav:
        duration = wav.getnframes() / wav.getframerate()
    pause = float(calls[1][0]) - float(start) - duration
    print(f"{filename} {duration:.3f}s, pause before CTWin {pause:.3f}s")
    expected = .3 if cue == "BombDefused" else .7
    if not expected - .02 <= pause <= expected + .25:
        raise RuntimeError("Unexpected pause before CTWin")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("case", choices=["pane", "cycle", "hull", "sky", "doors", "spectator", "defuse", "grenades", "rethrow", "nova", "field", "weapons", "healthshot", "bot", "economy", "restore"])
    parser.add_argument("--rate", type=int, choices=[64, 128], default=64)
    args = parser.parse_args()
    out = args.output.resolve()
    source = args.game.resolve()
    if source == out or source in out.parents:
        parser.error("Keep test output outside the installed game")
    out.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        checker = Path(tmp) / "check"
        subprocess.run(["go", "build", "-o", checker, "./year2019"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)
        if args.case in ("economy", "restore"):
            economy(source, out, args.rate, args.case == "restore")
        else:
            run(source, out, scenario=Scenario(args.case, args.rate))
        if args.case == "defuse":
            verify_defuse(source, out)
        subprocess.run([checker, args.case, out / "trace.dem"], check=True)
