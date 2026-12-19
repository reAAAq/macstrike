"""Probe material reuse and spatial isolation of the character fog adjustment."""
import argparse
from pathlib import Path
import re

from test_year2019 import Scenario, run
from test_year2020_contrast import check_frames


class Render(Scenario):
    def __init__(self, deathmatch):
        super().__init__("doors", 128 if deathmatch else 64)
        self.deathmatch = deathmatch
        self.level = "de_dust2" if deathmatch else "de_nuke"

    def launch_args(self):
        return super().launch_args() + ["+mat_texturestreaming", "1"]

    def doors(self, send):
        send("developer 0; cl_drawhud 0; r_drawviewmodel 0; sv_pausable 1; net_graph 0")
        send("r_player_visibility_mode 0; fog_override 1; fog_enable 1; fog_start 0; fog_end 420; "
             "fog_color 180 180 180; fog_maxdensity 0.85")
        send("mat_streaming_stats")
        send("mat_paramcache_stats")
        check = send("mat_paramcache_check")
        if "ok=1 hits=1 reads=1" not in check:
            raise RuntimeError(f"Unexpected material reuse: {check[-350:]}")

        def compare(name):
            # Allow the camera and any time-dependent draw state to settle
            # before requiring byte-identical baseline frames.
            send("setpause", 1.5)
            for suffix, value in (("off", 1), ("on", .75), ("again", 1)):
                send(f"mat_player_fog_scale {value}", .35)
                send(f"jpeg contrast_{name}_{suffix} 100", .4)
            send("unpause", .3)

        if self.deathmatch:
            send("setpos 0 2200 -116", .8)
            send("setang 0 0 0")
            send("bot_place t")
            send("setpos -202 2140 -122", .8)
            send("setang 5 12 0")
        else:
            send("setpos 1021 -1011 -765", .7)
            send("setang 0 180 0")
            send("bot_place t")
            send("setpos 1091 -1011 -765", .7)
            send("setang 10 180 0")
            compare("blocked")
            send("ent_fire door_01 open", 1.6)
        compare("fog")
        send("fog_enable 0", .6)
        compare("clear")

        # Hold the scene constant. Specialized and shared alpha tests must
        # agree pixel for pixel, and both must build real Metal pipelines.
        send("setpause", 1.5)
        for suffix, mode in (("off", 0), ("on", 1), ("again", 0), ("auto", -1)):
            send(f"mat_enable_uber_shaders {mode}", 1.5)
            for _ in range(20):
                report = send("mat_uber_shader_stats", .5)
                state = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", report)}
                if state.get("enabled") == int(mode != 0) and state.get("shared") and state.get("specialized"):
                    break
            else:
                raise RuntimeError(f"Missing Metal variants in mode {mode}: {state}")
            print("Metal shader mode", mode, state)
            send(f"jpeg contrast_uber_{suffix} 100", .6)
        send("unpause", .3)

        def stats():
            line = send("mat_streaming_stats", .5)
            values = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
            if values["failed"] or values["changed_handles"] or values["active"] > 4:
                raise RuntimeError(f"Mip transfer failed: {line}")
            return values

        streaming = stats()
        for key in ("enabled", "deferred", "pending", "promoted", "protected", "deferred_bytes"):
            if not streaming[key] or streaming["forced"]:
                raise RuntimeError(f"No evidence for demand loading: {streaming}")
        print("Visible textures", streaming)
        send("mat_texturestreaming 0")
        for _ in range(80):
            drained = stats()
            if not drained["pending"]:
                break
        if (drained["pending"] or drained["active"] or drained["enabled"]
                or drained["promoted"] != streaming["deferred"] or not drained["forced"]):
            raise RuntimeError(f"Failed to restore remaining mip chains: {drained}")
        print("After disabling streaming", drained)

    def play(self, send, ready, game, output):
        def progress(bots):
            ready(bots)
            send("mat_streaming_stats")
        super().play(send, progress, game, output)
        if not self.deathmatch:
            check_frames(output, "blocked")
        check_frames(output, "fog", (560, 310, 735, 560) if self.deathmatch else (630, 235, 810, 560))
        check_frames(output, "clear")
        check_frames(output, "uber")
        if (output / "contrast_uber_on.jpg").read_bytes() != (output / "contrast_uber_auto.jpg").read_bytes():
            raise RuntimeError("Automatic Metal mode differs from explicit sharing on Apple silicon")
        logs = (output / "console.log").read_text(errors="replace") + (output / "client.log").read_text(errors="replace")
        if re.search(r"\[ToMetal\].*(?:failed|missing|error)", logs, re.I):
            raise RuntimeError("Metal shader or pipeline diagnostic during render test")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--deathmatch", action="store_true")
    args = parser.parse_args()
    source, out = args.game.resolve(), args.output.resolve()
    if source == out or source in out.parents:
        parser.error("Keep output outside the game directory")
    out.mkdir(exist_ok=True, parents=True)
    run(source, out, scenario=Render(args.deathmatch))
