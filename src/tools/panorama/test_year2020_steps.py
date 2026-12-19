"""Verify both sides of the replicated footstep policy on a private listen server."""
import argparse
from pathlib import Path
import re

from test_year2019 import Scenario, run


class Steps(Scenario):
    movie_audio = True

    def launch_args(self):
        return super().launch_args() + ["-macstrike2020", "+voice_enable", "0"]

    def play(self, send, ready, game, output):
        ready(10)
        send("sv_cheats 1; developer 1; bot_stop 1; bot_dont_shoot 1; bot_quota_mode normal; "
             "bot_kick; mp_autoteambalance 0; mp_limitteams 0; mp_ignore_round_win_conditions 1; "
             "mp_freezetime 0; mp_warmup_end; mp_respawn_immunitytime 0; mp_give_player_c4 0", 1)
        send("rocket_continue; snd_mute_losefocus 0; unbindall; cl_mouseenable 0", .5)
        results = []
        for team, name in [(2, "T"), (3, "CT")]:
            send(f"jointeam {team} 1", 2)
            send("mp_restartgame 1", 4)
            for enabled in (1, 0):
                send(f"mp_footsteps_serverside {enabled}; setpos 0 2200 -116; setang 0 0 0", 1)
                send("sv_soundemitter_trace 1; snd_report_start_sound 1", .3)
                trace = send("+forward", 1.5) + send("-forward", .7)
                send("sv_soundemitter_trace -1; snd_report_start_sound 0")
                (output / f"{name}{enabled}.log").write_text(trace)
                results.append((name, enabled, trace))
        for team, enabled, trace in results:
            check_steps(team, enabled, trace)


def check_steps(team, enabled, trace):
    events = [line.lower() for line in trace.splitlines() if "footsteps/" in line.lower()]
    server = sum("(sv)" in line for line in events)
    client = sum("(cl)" in line for line in events)
    mixed = [line for line in events if "s_startsound(" in line]
    suits = re.findall(r"/suit_(ct|t)_", "\n".join(mixed))
    print(f"{team} server mode {enabled}, server {server}, client {client}, mixed {len(mixed)}", flush=True)
    if not server or (enabled and client) or (not enabled and not client):
        raise RuntimeError(f"Unexpected step routing for {team}, server mode {enabled}")
    # The server still simulates steps with prediction enabled, but its
    # copy must not reach the listener a second time.
    if len(mixed) != (server if enabled else client):
        raise RuntimeError("Missing or duplicate footsteps in the audio mixer")
    if len(suits) < 2 or set(suits) != {team.lower()}:
        raise RuntimeError(f"Incorrect suit sounds for {team}: {suits}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=(64, 128), default=64)
    parser.add_argument("--deathmatch", action="store_true")
    args = parser.parse_args()
    scenario = Steps("steps", args.rate)
    scenario.deathmatch = args.deathmatch
    run(args.game, args.output, scenario=scenario)
