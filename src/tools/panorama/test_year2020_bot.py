"""Exercise the installed classic DM tree and inspect its GOTV recording."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess

from test_year2019 import economy


class Bots:
    deathmatch = True

    def prepare(self, game):
        scripts = game / "csgo/scripts"
        if scripts.is_symlink():
            source = scripts.resolve()
            scripts.unlink()
            shutil.copytree(source, scripts)
        folder = scripts / "ai/deathmatch"
        if game.resolve() not in folder.resolve().parents:
            raise RuntimeError("Need a private tree directory")
        original = (folder / "bt_default.kv3").read_bytes()
        path = b"scripts/ai/modules/bt_attack.kv3"
        if path not in original:
            raise RuntimeError("Missing attack module")
        with (folder / "probe_loop.kv3").open("xb") as f:
            f.write(original.replace(path, b"scripts/ai/deathmatch/probe_cycle.kv3"))
        attack = (scripts / "ai/modules/bt_attack.kv3").read_bytes()
        with (folder / "probe_cycle.kv3").open("xb") as f:
            f.write(attack.replace(b"scripts/ai/modules/bt_flee_area_damage_threats.kv3",
                                   b"scripts/ai/deathmatch/probe_cycle.kv3"))

    def check(self, send, game, output):
        def stats():
            reply = send("mp_bot_ai_bt_stats", 1)
            line = re.search(rb"DM tree: (.+)", reply)
            if not line:
                raise RuntimeError(f"Missing decisions {reply[-250:]}")
            values = {k.decode(): int(v) for k, v in re.findall(rb"(\w+)=(\d+)", line[1])}
            print(values, flush=True)
            return values

        send("sv_cheats 1; bot_join_after_player 0; mp_limitteams 0; mp_autoteambalance 0; "
             "bot_quota_mode normal; bot_quota 12; mp_respawn_immunitytime 0; "
             "mp_freezetime 0; bot_stop 0; bot_dont_shoot 0; mp_warmup_end", 5)
        send("mp_restartgame 1", 4)
        send("mp_bot_ai_bt_clear_cache; tv_record trace", 22)
        result = stats()
        send("tv_stoprecord", 1)
        shutil.copyfile(game / "csgo/trace.dem", output / "trace.dem")
        if result["types"] != 42 or not all(result[k] for k in
                ("enabled", "seen", "heard", "attack", "ready", "hunt", "investigate")):
            raise RuntimeError("Incomplete decision trace")
        send("mp_bot_ai_bt scripts/ai/deathmatch/probe_loop.kv3", 2)
        if stats()["enabled"]:
            raise RuntimeError("Recursive module accepted")
        send("mp_bot_ai_bt scripts/ai/deathmatch/bt_default.kv3", 2)
        if not stats()["ticks"]:
            raise RuntimeError("Tree did not restart after fallback")
        send("quit", 3)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=(64, 128), default=128)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    economy(args.game.resolve(), out, args.rate, False, Bots())
    subprocess.run(["go", "run", "./year2020", "bots", out / "trace.dem"],
                   cwd=Path(__file__).resolve().parent / "practicecheck", check=True)
