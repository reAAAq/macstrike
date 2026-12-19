"""Verify that fov_tv_debug changes a paused GOTV roaming view and resets."""
import argparse
from pathlib import Path
import re
import shutil
import time

from PIL import Image, ImageChops, ImageStat
from test_client import run
from test_year2019 import Scenario


class Camera(Scenario):
    def __init__(self, demo):
        super().__init__("camera", 64)
        self.demo = demo

    def play(self, send, ready, game, output):
        ready(10)
        if "no cvar or command named snd_debug_sleep" not in send("help snd_debug_sleep"):
            raise RuntimeError("Expected the December 2019 sound command removal")
        send("cl_playback_screenshots 1; cl_mouseenable 0; unbindall")
        shutil.copyfile(self.demo, game / "csgo/camera.dem")
        send("playdemo camera", 2)
        deadline = time.monotonic() + 60
        while time.monotonic() < deadline:
            ticks = re.findall(r"Currently playing (\d+) of (\d+) ticks", send("demo_goto"))
            if ticks and int(ticks[-1][0]) > 100:
                break
        else:
            raise RuntimeError("No active demo clock")
        send("spec_autodirector 0; spec_mode 6; net_graph 0")
        send("spec_goto -1450 2750 120 10 0", 1)
        send("demo_pause", 1)
        send("getpos; fov_tv_debug")
        for name, fov in (("normal", 0), ("zoom", 45), ("wide", 110), ("reset", 0)):
            send(f"fov_tv_debug {fov}")
            send(f"jpeg {name} 95", .8)
            shutil.copyfile(game / f"csgo/screenshots/{name}.jpg", output / f"{name}.jpg")
        send("getpos; demo_goto")
        send("stopdemo; cl_playback_screenshots 0")


def difference(a, b):
    with Image.open(a) as first, Image.open(b) as second:
        delta = ImageChops.difference(first, second)
        return sum(ImageStat.Stat(delta).mean) / 3


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("demo", type=Path, help="GOTV demo recorded by the economy scenario")
    args = parser.parse_args()
    if not args.demo.is_file():
        parser.error("Missing GOTV demo")
    out = args.output.resolve()
    run(args.game.resolve(), out, scenario=Camera(args.demo.resolve()))
    zoom, wide, reset = [difference(out / "normal.jpg", out / f"{name}.jpg") for name in ("zoom", "wide", "reset")]
    print(f"Mean channel differences at 45, 110 and reset: {zoom:.2f}, {wide:.2f}, {reset:.2f}")
    if min(zoom, wide) < 5 or reset > min(zoom, wide) / 4:
        raise RuntimeError("Expected different views and a return to the starting frame")
