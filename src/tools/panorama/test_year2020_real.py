"""Seek through the two pinned demoinfocs fixtures in the native client."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import time

from test_year2019 import Scenario, run

# https://gitlab.com/markus-wa/cs-demos-2/-/commit/eed5a000e11b6f0e23224e6ca43c492c76e761e0
FIXTURES = {
    "a811bf69bb794f929b02d535e072e598350ed989c17d648a83b8dc2c1af2ffc5": (64, 13772, 135352),
    "187c315f36f5ed79af913a0e36f17babfc0a4280791822dc9a90a48760a010dc": (128, 13759, 273907),
}


class RecordedMatch(Scenario):
    dedicated = True  # Start at the menu without creating a local server.

    def __init__(self, source, long):
        with source.open("rb") as f:
            digest = hashlib.sha256()
            for chunk in iter(lambda: f.read(1024 * 1024), b""):
                digest.update(chunk)
        if digest.hexdigest() not in FIXTURES:
            raise ValueError("Unexpected demo. Check docs/csgo-history/2020-acceptance.md")
        rate, self.protocol, self.ticks = FIXTURES[digest.hexdigest()]
        super().__init__("recorded", rate)
        self.source, self.long = source, long

    def prepare(self, game):
        shutil.copyfile(self.source, game / "csgo/recorded.dem")

    def play(self, send, ready, game, output):
        self.log = ""
        position = re.compile(r"Currently playing (\d+) of (\d+) ticks")

        def issue(cmd, delay=.5):
            reply = send(cmd, delay)
            problem = re.search(r"Host_Error:|Host_EndGame:|Demo index: mismatch|Update delta not found|"
                                r"Unknown msg type (?:5|29|69)\b|CL_FlushEntityPacket|RecvProp type doesn't match|DataTable_ParseClientTablesFromBuffer failed", reply)
            if problem:
                raise RuntimeError(f"Playback error {problem[0]} after {cmd}")
            self.log += reply
            return reply

        def wait_for(target, paused):
            deadline = time.monotonic() + 150
            recent = []
            while time.monotonic() < deadline:
                hits = position.findall(issue("demo_goto"))
                if not hits:
                    continue
                tick, total = map(int, hits[-1])
                if total != self.ticks:
                    raise RuntimeError(f"Demo length changed to {total}")
                if (abs(tick - target) <= 8 if paused else tick >= target):
                    return tick
                recent = recent[-11:] + [tick]
                if paused and len(recent) == 12 and min(recent) == max(recent):
                    raise RuntimeError(f"Stuck at {tick} while seeking to {target}")
            raise RuntimeError(f"Did not reach tick {target}")

        issue("developer 1", 2)
        issue("demo_index 1; demo_index_max_other 1; playdemo recorded", 1)
        wait_for(7 * self.rate, False)
        if str(self.protocol) not in self.log:
            raise RuntimeError("Missing original demo protocol")
        if self.rate == 128 and "preserving matching signon payloads" not in self.log:
            raise RuntimeError("Missing names-only POV snapshot")
        for seconds in (3, 5):
            target = seconds * self.rate
            self.jump(issue, wait_for, target, True)
        self.verify_next(issue, wait_for, 8 * self.rate)
        if self.long:
            # Exercise sustained forward decoding before reusing checkpoints
            # on both sides of the half, including a backward jump.
            for fraction in (.25, .55, .92):
                self.jump(issue, wait_for, int(self.ticks * fraction), False)
            for fraction in (.52, .12, .81):
                target = int(self.ticks * fraction)
                self.jump(issue, wait_for, target, True)
                self.verify_next(issue, wait_for, target + 64 * self.rate, accelerated=True)
        if self.rate == 128:
            slots = re.findall(r"Demo: omitted baseline at slot (\d+)", self.log)
            if set(slots) != {"31", "32"}:
                raise RuntimeError(f"Unexpected missing baselines {slots}")
        issue("stopdemo", 2)
        print(f"protocol {self.protocol}, {self.log.count('Demo index: generated tick')} checkpoints, "
              f"{self.log.count('Demo index: verified tick')} verified", flush=True)

    def jump(self, issue, wait_for, target, require_restore):
        start = len(self.log)
        issue(f"demo_goto {target} pause", 1)
        reached = wait_for(target, True)
        if require_restore and "Demo index: restored tick" not in self.log[start:]:
            raise RuntimeError(f"Missing restored checkpoint for {target}")
        print(f"target {target}, reached {reached}", flush=True)

    def verify_next(self, issue, wait_for, target, accelerated=False):
        start = len(self.log)
        if accelerated:
            # At 128 Hz the 64 MiB budget can thin checkpoints out to
            # 32 seconds. Stop on the first precise comparison after resuming.
            issue("demo_timescale 8; demo_resume", 1)
            deadline = time.monotonic() + 30
            while "Demo index: verified tick" not in self.log[start:] and time.monotonic() < deadline:
                query = issue("demo_goto", .4)
                positions = re.findall(r"Currently playing (\d+) of ", query)
                if positions and int(positions[-1]) >= target:
                    break
            issue("demo_timescale 1")
        else:
            issue("demo_resume", 1)
            wait_for(target, False)
        if "Demo index: verified tick" not in self.log[start:]:
            raise RuntimeError(f"No exact checkpoint comparison on resuming to {target}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("demo", type=Path)
    parser.add_argument("--long", action="store_true")
    args = parser.parse_args()
    scenario = RecordedMatch(args.demo.resolve(), args.long)
    subprocess.run(["go", "run", "./demo2020", scenario.source], check=True,
                   cwd=Path(__file__).resolve().parent / "practicecheck")
    run(args.game, args.output, scenario=scenario)
