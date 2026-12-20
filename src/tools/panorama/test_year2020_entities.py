"""Record real weapon, physics and bombsite changes in isolated Dust II rounds."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess

from test_year2019 import Scenario, run


class EntityRounds(Scenario):
    def launch_args(self):
        return super().launch_args() + ["-macstrike2020"]

    def play(self, send, ready, game, output):
        ready(10)
        send("sv_cheats 1; bot_stop 1; bot_dont_shoot 1; bot_quota_mode normal; bot_kick; mp_autoteambalance 0; mp_limitteams 0; "
             "mp_ignore_round_win_conditions 1; mp_freezetime 0; mp_warmup_end; "
             "mp_startmoney 16000; mp_buy_anywhere 1; mp_buytime 240; "
             "mp_respawn_immunitytime 0; mp_give_player_c4 0; sv_spawn_afk_bomb_drop_time 120", 1)
        send("rocket_continue; jointeam 2", 2)
        send("bot_add_ct", 1)
        send("mp_restartgame 1", 4)
        ready(1)
        send("unbindall; cl_mouseenable 0; -forward; -back; -moveleft; -moveright; -attack")
        for stage, site in enumerate(("A", "B")):
            if stage:
                send("mp_restartgame 1", 4)
            send(f"mp_death_drop_taser {stage}; mp_death_drop_gun 2; sv_falldamage_scale {stage}", .5)
            send("record stage" + site, 1)
            if "into world" in send("setpos -1450 2750 340", 2):
                raise RuntimeError("Fall test entered a solid brush")
            send("setpos 0 2200 -116; setang 12 0 0", .7)
            send('rocket_test_popup "<test>&" 0.2', .5)
            send("buy vesthelm; buy ak47; buy taser; buy hegrenade; buy molotov", 1)
            send(f"mp_weapons_allow_heavyassaultsuit {stage}; buy heavyassaultsuit", .5)
            if not stage:
                for slot in (6, 10):
                    send(f"slot{slot}", 1.4)
                    send("+attack", .7)
                    send("-attack", 3)
                send("slot11", 1.3)
                send("+attack", .3)
                send("-attack", 1)
                send("slot2", .6)
                send("buy taser", 1)
            else:
                send("mp_taser_recharge_time 1; slot11", 1.3)
                send("+attack", .3)
                send("-attack; slot2", 2)
            # Plant at a different site in each round, then die with the
            # pistol selected and a rifle in reserve.
            xy = "1240 2610" if site == "A" else "-1450 2750"
            send(f"setpos {xy} 340", 1)
            send(f"setpos {xy} 150; mp_give_player_c4 1; give weapon_c4", 1)
            send("developer 1; slot5", 1.4)
            lesson = send("+attack", 4.5)
            lesson += send("-attack; slot2; setang 89 0 0", 1.3)
            if 'Invalid event field name "entindex"' in lesson:
                raise RuntimeError("Instructor expected a non-existent bomb_planted field")
            reply = send("player_ping", 1)
            if "icon panorama/equipment_planted_c4.tga" not in reply:
                raise RuntimeError(f"Missing planted C4 ping at {site}")
            marker = re.search(r"equipment_planted_c4\.tga, target (\d+)", reply)
            if not marker or re.findall(r"Instructor planted C4 target (\d+)", lesson) != [marker[1]]:
                raise RuntimeError(f"Expected one instructor target matching the C4 at {site}")
            print("Planted C4 marker", site, flush=True)
            send("kill", 2)
            send("stop", 1)
            path = output / f"stage{site}.dem"
            shutil.copyfile(game / "csgo" / path.name, path)
            send("mp_give_player_c4 0")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=[64, 128], default=64)
    args = parser.parse_args()
    run(args.game, args.output, scenario=EntityRounds("entities", args.rate))
    for site in ("A", "B"):
        subprocess.run(["go", "run", "./entities2020", site, str(args.rate),
                        (args.output / f"stage{site}.dem").resolve()],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)
