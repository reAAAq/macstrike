"""Check HE and decoy friendly damage on a dedicated competitive server."""
import argparse
import shutil
import subprocess
from pathlib import Path

from test_year2019 import Scenario, economy, run


class GrenadeLAN(Scenario):
    dedicated = True

    def __init__(self, source, rate, case):
        super().__init__(case, rate)
        self.source = source

    def check(self, server, game, output):
        self.server = server
        server("net_usesocketsforloopback 1; sv_cheats 1; bot_stop 1; bot_join_after_player 0; bot_quota_mode normal; "
               "bot_kick; mp_limitteams 0; mp_autoteambalance 0; mp_autokick 0; "
               "mp_ignore_round_win_conditions 1; mp_freezetime 0; mp_warmup_end", 1)
        server("mp_friendlyfire 1; ff_damage_reduction_grenade 0.25; "
               "mp_ct_default_grenades weapon_hegrenade; mp_death_drop_gun 0; "
               "sv_logecho 1; log on; mp_respawn_immunitytime 0; mp_free_armor 0", 2)
        server("bot_add_ct; bot_add_t", 3)
        server("status; ff_damage_reduction_grenade", .5)
        run(self.source, output, scenario=self)
        server("tv_stoprecord", 1)
        server("quit", 3)
        shutil.copyfile(game / "csgo/trace.dem", output / "trace.dem")

    def play(self, send, ready, game, output):
        # A launch-time +connect can arrive before NET_Init has advanced net_time.
        send("net_usesocketsforloopback 1", 2)
        send("connect 127.0.0.1:28841", 8)
        for _ in range(65):
            status = send("status", .8)
            self.server("", .2)
            if "map     : de_dust2" in status and "1 humans" in status:
                break
        else:
            raise RuntimeError("Did not join the test dedicated server")
        send("rocket_continue; cl_mouseenable 0", 1)
        send("jointeam 3 1", 2)
        self.server("mp_warmup_end; mp_autoteambalance 0; mp_limitteams 0; mp_logdetail 3", 5)
        # The first restart can just start the warmup countdown when the first
        # human joins. Wait for an actual round before taking the control shot.
        self.server("mp_do_warmup_period 0; mp_warmup_end; mp_restartgame 1", 5)
        for _ in range(4):
            log = self.server("mp_warmup_end; mp_restartgame 1", 5)
            if b'World triggered "Round_Start"' in log:
                break
        else:
            raise RuntimeError("No live round following warmup")

        # Slot 1 is GOTV, slot 2 the CT bot, 3 the T and 4 the native client.
        def place(entity, x, delay=.5):
            script = ('script "for(local e=Entities.First(); e!=null; e=Entities.Next(e)) '
                      f'if(e.entindex()=={entity}) e.SetOrigin(Vector({x},2200,-116));"')
            if b"error " in self.server(script, delay):
                raise RuntimeError("VScript failed to place the player")

        self.server("tv_record trace", 1)
        if self.name == "decoy":
            self.server("mp_ct_default_grenades weapon_decoy; ff_damage_reduction_other 1", .5)
            for enabled in (0, 1):
                if enabled:
                    self.server("ff_damage_decoy_explosion 1", .5)
                reply = self.server("ff_damage_decoy_explosion; mp_restartgame 1", 6)
                if f'"ff_damage_decoy_explosion" = "{enabled}"'.encode() not in reply:
                    raise RuntimeError("Unexpected decoy friendly fire setting")
                place(4, 0)
                send("setang 80 0 0; slot9", 1.6)
                send("+attack2", 1)
                send("-attack2", 4)
                # Wait for the firing sequence before moving the CT bot onto
                # the resting decoy. This isolates its blast from direct impact.
                place(4, -75)
                place(2, 24)
                # Bursts have variable length. Keep the human connected until
                # the server emits decoy_detonate, including on the last round.
                log = bytearray()
                for _ in range(30):
                    log.extend(self.server("", 1))
                    if b"threw decoy [" in log:
                        break
                else:
                    raise RuntimeError("No decoy detonation in the server log")
            return

        for action in ("stay", "switch", "disconnect"):
            if action == "disconnect":
                send("jointeam 3 1", 1)
            self.server("mp_warmup_end; mp_restartgame 1", 7)
            place(2, 80)
            place(4, 0)
            send("getpos", .8)
            send("setang 80 0 0; slot6", 1.6)
            send("+attack2", 1)
            send("-attack2", .7)
            # Keep any equipment dropped by the departing player out of
            # the blast sightlines. Move the control thrower identically.
            place(4, -75, .22)
            send({"stay": "status", "switch": "jointeam 2 1", "disconnect": "disconnect"}[action], 1)
            self.server("status", 3.5)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=[64, 128], default=64)
    parser.add_argument("--decoy", action="store_true", help="Check the default and enabled decoy blast setting")
    args = parser.parse_args()
    source, out = args.game.resolve(), args.output.resolve()
    if source == out or source in out.parents:
        parser.error("Keep output outside the game directory")
    out.mkdir(exist_ok=True, parents=True)
    case = "decoy" if args.decoy else "lan"
    economy(source, out, args.rate, False, GrenadeLAN(source, args.rate, case))
    subprocess.run(["go", "run", "./year2020", case, out / "trace.dem"],
                   cwd=Path(__file__).resolve().parent / "practicecheck", check=True)
