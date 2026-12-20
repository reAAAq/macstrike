"""Drive the classic deathmatch fire and buy branches on a private Dust II."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess

from test_year2019 import add_test_brush, economy


class Decisions:
    deathmatch = True
    server_args = ("-macstrike2020",)

    def __init__(self, restricted):
        self.restricted = restricted

    def prepare(self, game):
        # Use existing map inputs. DamageType 8 is DMG_BURN.
        add_test_brush(game, b'''
{
"classname" "point_hurt"
"targetname" "probe_fire"
"DamageTarget" "probe_bot"
"Damage" "5"
"DamageType" "8"
"StartDisabled" "1"
}
{
"classname" "player_weaponstrip"
"targetname" "probe_strip"
}
''')

    def check(self, send, game, output):
        def stats():
            line = re.search(rb"DM tree: (.+)", send("mp_bot_ai_bt_stats", 1))
            if not line:
                raise RuntimeError("No decision counters")
            return {k.decode(): int(v) for k, v in re.findall(rb"(\w+)=(\d+)", line[1])}

        send("sv_cheats 1; bot_join_after_player 0; mp_limitteams 0; mp_autoteambalance 0; "
             "bot_quota_mode normal; bot_quota 8; mp_respawn_immunitytime 0", 2)
        # Keep money and the buy clock identical. Only vary whether the
        # normal deathmatch immunity window restricts this mid-life buy.
        send("mp_maxmoney 16000; mp_startmoney 16000; bot_eco_limit 0; "
             f"mp_buy_during_immunity {int(self.restricted)}", .7)
        send("mp_freezetime 0; bot_stop 0; bot_dont_shoot 1; mp_warmup_end; "
             "mp_buy_anywhere 1; mp_buytime 600; mp_restartgame 1", 6)
        send("mp_bot_ai_bt_clear_cache; tv_record branch", 2)
        before = stats()
        send("script ::probe_bots <- []", .4)
        send("script ::ms_bot <- null", .4)
        send('script while((ms_bot=Entities.FindByClassname(ms_bot,"cs_bot"))!=null){probe_bots.append(ms_bot)}', .5)
        send('script foreach(b in probe_bots){EntFireByHandle(b,"AddOutput","targetname probe_bot",0,b,b)}', 1)
        # The flee subtree requires a current combat target and a safe route.
        for _ in range(4):
            send('script EntFireByHandle(Entities.FindByName(null,"probe_fire"),"Hurt","",0,'
                 'Entities.FindByName(null,"probe_fire"),null)', 2)
            after = stats()
            if after["flee"] > before["flee"]:
                break
        else:
            raise RuntimeError("No flee movement after burn damage")

        send('script foreach(b in probe_bots){EntFireByHandle(Entities.FindByName(null,"probe_strip"),'
             '"Strip","",0,b,b)}', 6)
        final = stats()
        print("Flee moves", after["flee"] - before["flee"], "buy attempts", final["buy"] - after["buy"])
        if final["buy"] - after["buy"] != 8:
            raise RuntimeError("Expected one purchase action per unarmed bot")
        send("tv_stoprecord", 1)
        shutil.copyfile(game / "csgo/branch.dem", output / "branch.dem")
        send("quit", 3)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=(64, 128), default=64)
    parser.add_argument("--restricted", action="store_true", help="Keep immunity-only buying")
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    economy(args.game.resolve(), out, args.rate, False, Decisions(args.restricted))
    mode = "restricted" if args.restricted else "decisions"
    subprocess.run(["go", "run", "./year2020", mode, out / "branch.dem"],
                   cwd=Path(__file__).resolve().parent / "practicecheck", check=True)
