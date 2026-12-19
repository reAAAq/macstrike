"""Start the native dedicated server without substituting the historical cfg."""
import argparse
from pathlib import Path
import re

from test_year2019 import economy


class Profile:
    def __init__(self, case):
        self.case = case
        self.deathmatch = case == "deathmatch"
        self.server_args = [] if case == "legacy" else ["-macstrike2020"]

    def prepare(self, game):
        cfg = game / "csgo/cfg"
        if game.resolve() not in cfg.resolve().parents:
            raise RuntimeError("Need private configs")
        self.mode = "deathmatch" if self.deathmatch else "competitive"
        base = cfg / f"gamemode_{self.mode}.cfg"
        self.original = base.read_bytes()
        override = cfg / f"gamemode_{self.mode}_server.cfg"
        override.unlink(missing_ok=True)
        if self.case == "override":
            override.write_text("bot_quota 6\nbot_quota_mode normal\nspec_freeze_time 4\n")

    def check(self, send, game, output):
        quota, mode, freeze = {
            "competitive": (10, "fill", 3),
            "override": (6, "normal", 4),
            "legacy": (1, "competitive", 2),
            "deathmatch": (10, "fill", 2),
        }[self.case]
        expected = dict(bot_quota=quota, bot_quota_mode=mode, spec_freeze_time=freeze,
                        mp_free_armor=2 if self.deathmatch else 0,
                        mp_respawn_immunitytime=10 if self.deathmatch else -1,
                        mp_weapons_allow_zeus=1 if self.deathmatch else 5)
        for name, value in expected.items():
            reply = send(name, .5)
            for _ in range(6):
                match = re.search(rf'"{name}"\s*=\s*"([^"]*)"', reply.decode(errors="replace"))
                if match:
                    break
                reply.extend(send("", .25))
            if not match or (match[1] != value if isinstance(value, str) else float(match[1]) != value):
                raise RuntimeError(f"Expected {name}={value}: {reply[-200:]}")
        send("bot_join_after_player 0", 3)
        for _ in range(12):
            active = re.findall(rb'^#[ \t]*\d+ "([^"]+)" BOT active', send("status", 1), re.M)
            players = [b for b in active if b != b"GOTV"]
            if len(players) == quota:
                break
        if len(players) != quota:
            raise RuntimeError(f"Quota {quota}, active bots {players}")
        send("quit", 3)
        if self.original != (game / f"csgo/cfg/gamemode_{self.mode}.cfg").read_bytes():
            raise RuntimeError("Modified the mounted configuration")
        log = (output / "server.log").read_bytes()
        missing = re.findall(rb"PrecacheScriptSound '([^']+)' failed", log)
        if missing:
            raise RuntimeError(f"Missing precached sound scripts: {missing}")
        tuning = b"Using MacStrike 2020 weapon tuning" in log
        if tuning != bool(self.server_args):
            raise RuntimeError("Weapon and mode profiles disagree")
        print(self.case, len(players), "bots", expected, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--case", choices=("competitive", "deathmatch", "override", "legacy"))
    args = parser.parse_args()
    for case in ([args.case] if args.case else ["competitive", "legacy", "override", "deathmatch"]):
        out = args.output.resolve() / case
        out.mkdir(parents=True, exist_ok=True)
        economy(args.game.resolve(), out, 128 if case == "deathmatch" else 64, False, Profile(case))
