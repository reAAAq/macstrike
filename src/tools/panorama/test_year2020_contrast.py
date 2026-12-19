"""Compare identical Metal frames with player contrast off, on and off again."""
import argparse
from pathlib import Path

from PIL import Image, ImageChops

from test_year2019 import Scenario, run


def check_frames(out, name, bounds=None):
    def read(mode):
        with Image.open(out / f"contrast_{name}_{mode}.jpg") as frame:
            if frame.size != (1280, 800):
                raise RuntimeError("Contrast fixture needs the test client's 1280x800 viewport")
            return frame.convert("RGB")

    off, on, again = (read(mode) for mode in ("off", "on", "again"))
    if ImageChops.difference(off, again).getbbox():
        raise RuntimeError(f"{name} moved during the control frames")
    diff = ImageChops.difference(off, on)
    if bounds is None:
        if diff.getbbox():
            raise RuntimeError(f"Contrast exposed a hidden player in {name}")
        print(f"{name}: identical with contrast on and off")
        return
    # Ignore minor JPEG quantization, require a detailed, localized change.
    mask = diff.convert("L").point(lambda i: 255 if i >= 4 else 0)
    area, box = mask.histogram()[-1], mask.getbbox()
    print(f"{name}: {area} changed pixels at {box}")
    if not box or area < 100 or box[3] - box[1] < 60:
        raise RuntimeError(f"Missing contrast on visible player in {name}")
    x, y, right, bottom = bounds
    if box[0] < x or box[1] < y or box[2] > right or box[3] > bottom:
        raise RuntimeError("Effect escaped the stationary player region")


class Contrast(Scenario):
    def __init__(self, deathmatch, rate):
        # Reuse the door fixture's single T bot, input isolation and CT spawn.
        super().__init__("doors", rate)
        self.deathmatch = deathmatch
        self.level = "de_dust2" if deathmatch else "de_nuke"

    def doors(self, send):
        send("developer 0; cl_drawhud 0; r_drawviewmodel 0; sv_pausable 1; net_graph 0")
        if '"r_player_visibility_mode" = "1"' not in send("r_player_visibility_mode"):
            raise RuntimeError("Expected the default player contrast setting")

        def compare(name):
            send("setpause; r_player_visibility_mode 0", .4)
            for suffix, value in (("off", 0), ("on", 1), ("again", 0)):
                send(f"r_player_visibility_mode {value}", .3)
                send(f"jpeg contrast_{name}_{suffix} 100", .4)
            send("unpause; r_player_visibility_mode 1", .4)

        def smoke(pitch, yaw):
            send("give weapon_smokegrenade", 1)
            send("slot8", 1.2)
            send(f"setang {pitch} {yaw} 0")
            send("+attack2", .65)
            send("-attack2", 4.2)

        if self.deathmatch:
            send("setpos 0 2200 -116", .8)
            send("setang 0 0 0")
            send("bot_place t")
            send("setpos -202 2140 -122", .8)
            send("setang 5 12 0")
            compare("dust2")
            # Look into the cloud from outside it. A full-screen smoke
            # overlay would obscure an erroneous outline even in a bad build.
            send("setpos 0 2200 -116", .7)
            smoke(89, 90)
            send("setpos -202 2140 -122", .8)
            send("setang 5 12 0")
        else:
            send("setpos 1021 -1011 -765", .7)
            send("setang 0 180 0")
            send("bot_place t")
            send("setpos 1091 -1011 -765", .7)
            send("setang 10 180 0")
            compare("closed")
            send("ent_fire door_01 open", 1.6)
            compare("open")
            smoke(70, 180)
            send("setang 10 180 0")
        compare("smoke")

    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        if "setpos into world" in (output / "console.log").read_text(errors="replace"):
            raise RuntimeError("Test camera clipped into map geometry")
        if self.deathmatch:
            check_frames(output, "dust2", (560, 310, 735, 560))
        else:
            check_frames(output, "closed")
            check_frames(output, "open", (630, 235, 810, 560))
        check_frames(output, "smoke")
        visible = "dust2" if self.deathmatch else "open"
        with Image.open(output / f"contrast_{visible}_off.jpg") as clear, Image.open(output / "contrast_smoke_off.jpg") as cloud:
            # The smoke itself must actually obscure the target in the control.
            area = (610, 360, 670, 490) if self.deathmatch else (680, 290, 750, 480)
            delta = ImageChops.difference(clear.crop(area), cloud.crop(area)).convert("L")
            if sum(delta.histogram()[12:]) < 1500:
                raise RuntimeError("Smoke did not cover the player's position")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=[64, 128], default=64)
    parser.add_argument("--deathmatch", action="store_true")
    args = parser.parse_args()
    source, out = args.game.resolve(), args.output.resolve()
    if source == out or source in out.parents:
        parser.error("Keep output outside the game directory")
    out.mkdir(exist_ok=True, parents=True)
    run(source, out, scenario=Contrast(args.deathmatch, args.rate))
