"""Open a long local GOTV demo, exercise anonymous Tab and check its playback clock."""
import argparse
from pathlib import Path
import re
import shutil
import time

from test_client import run
from test_year2019 import Scenario


class Playback(Scenario):
    def __init__(self, demo):
        super().__init__("playback", 64)
        self.demo = demo

    def play(self, send, ready, game, output):
        ready(10)
        shutil.copyfile(self.demo, game / "csgo/go test.dem")
        send("cl_playback_screenshots 1")
        # Use a fixture with bots only. No network account is needed to
        # verify that an absent subject does not consume the entire demo.
        send('playdemo "go test.dem" 76561197985066751 nofastforward anonsuspect', 2)

        def tick():
            end = time.monotonic() + 60
            while time.monotonic() < end:
                reply = send("demo_goto", .5)
                found = re.findall(r"Currently playing (\d+) of (\d+) ticks", reply)
                if found and int(found[-1][0]) > 1:
                    return int(found[-1][0])
            raise RuntimeError("No anonymous playback clock")

        start = tick()
        for _ in range(8):
            send("+showscores", .18)
            send("-showscores", .18)
        send("+showscores", .5)
        send("jpeg anon 90", .8)
        send("-showscores", .5)
        send("demo_pause", .5)
        paused = tick()
        if paused <= start or tick() != paused:
            raise RuntimeError("Playback did not advance then pause")
        send("demo_resume", 1)
        resumed = tick()
        if resumed <= paused:
            raise RuntimeError("Playback failed to resume")
        print(f"9 Tab openings, ticks {start} -> {paused} -> {resumed}")
        shutil.copyfile(game / "csgo/screenshots/anon.jpg", output / "anon.jpg")
        send("cl_playback_screenshots 0; stopdemo", .5)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("demo", type=Path, help="Use the trace.dem produced by the economy test")
    args = parser.parse_args()
    if not args.demo.is_file():
        parser.error("Missing economy demo")
    run(args.game, args.output, scenario=Playback(args.demo.resolve()))
