#!/usr/bin/env python3
"""Generate optional RocketUI overlays from a local CS:GO Legacy install."""
import argparse
import xml.etree.ElementTree as ET
from pathlib import Path

from assets import Images, Panorama
from panel import Panel, box, gradient, rem


def health_armor(panel):
    px = panel.px
    height = px(".hud-HA", "height")
    width = px(".hud-HA-bg-h", "width")
    compact = px(".hud-HA--small .hud-HA-bg-h", "width")
    panel.root.set("style", f"left: {rem(px('.hud-HA', 'margin-left'))}; bottom: 0.08rem; "
                            f"width: {rem(2 * width)}; height: {rem(height)};")
    panel.root.set("data-class-critical", "critical")
    panel.root.set("data-class-compact", "simple_hud")
    panel.style.text += f"""
.group {{ top: 0; width: {rem(width)}; height: 100%; }}
.armor {{ left: {rem(width)}; }}
.compact .group {{ width: {rem(compact)}; }}
.compact .armor {{ left: {rem(compact)}; }}
.back {{ left: 0; top: 0; width: 100%; height: 100%; }}
.critical .group .health-icon {{ image-color: #ff0000; }}
.critical .group .health-fill, .group .damaged {{ background-color: #ff2924; }}
.critical .group .health-value {{ font-effect: shadow(1px 1px #a00000); }}
"""
    for key in ("health", "armor"):
        group = panel.find("hud-HA-" + key)
        # Map stock string substitutions to the existing C++ data model.
        binding = {"{s:health}": "hp", "{s:armor}": "armor"}[group.find(".//Label").attrib["text"]]
        group_out = ET.SubElement(panel.root, "div", {"class": "group " + key})
        bg = panel.find("Hud" + key.title() + "BG")
        backgrounds = [("", "")]
        if key == "health":
            backgrounds = [("", "!critical"), (".hud-HA--critical ", "critical")]
        for prefix, condition in backgrounds:
            rule = prefix + "." + bg.attrib["class"]
            tex = panel.texture(key + ("_critical" if prefix else "_bg") + ".tga",
                                gradient(panel.rules[rule]["background-color"]))
            attrs = {"src": tex, "class": "back", "data-style-opacity": "bg_alpha"}
            if condition:
                attrs["data-if"] = condition
            ET.SubElement(group_out, "img", attrs)

        for icon in group.iter("Image"):
            size = float(icon.attrib["texturewidth"].removesuffix("px"))
            kind = icon.attrib["class"].split("--")[1].split()[0]
            show = {"helmet": "has_helmet", "heavy": "heavy_armor", "armor": "!heavy_armor"}
            attrs = {"data_if": show[kind]} if kind in show else {}
            cx = px(".hud-HA-icon-container", "x") + px(".hud-HA-icon-container", "width") / 2
            box(group_out, cx - size / 2, (height - size) / 2, size, size,
                src=panel.icon(icon), cls="ink " + kind + "-icon",
                style=f"opacity: {panel.rules['.hud-HA-icon']['opacity']};", **attrs)

        size = px(".hud-HA-text Label", "font-size")
        label = box(group_out, px(".hud-HA-text", "x"), px(".hud-HA-text", "y"),
                    px(".hud-HA-text", "width"), height, cls="digits ink " + key + "-value",
                    style=f"text-align: center; font-size: {rem(size)};")
        label.text = "{{" + binding + "}}"
        bar = group.find("ProgressBar")
        x = px(".hud-HA-bar", "x") + px("ProgressBar", "margin-left")
        y = px(".hud-HA-bar", "y") + px("ProgressBar", "margin-top")
        w, h = px("ProgressBar", "width"), px("ProgressBar", "height")
        track = box(group_out, x, y, w, h, id=bar.attrib["id"], data_if="!simple_hud",
                    style="background-color: " + panel.rules[".hud-HA-bar"]["background-color"] + ";")
        fill = box(track, 0, 0, w, h, cls="fill " + key + "-fill",
                   data_style_width=binding + "_pct + '%'")
        if key == "health":
            fill.set("data-class-damaged", "damaged")


PANELS = {"hudhealtharmor": health_armor}


def build(game, output):
    code, images = Panorama(game), Images(game)
    output.mkdir(parents=True, exist_ok=True)
    for name, convert in PANELS.items():
        panel = Panel(name, code, images, output)
        convert(panel)
        panel.save()
        print(f"Built {output / (name + '.rml')}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="CS:GO directory containing pak01_dir.vpk")
    parser.add_argument("--output", type=Path, help="Override the rocketui/panorama cache")
    args = parser.parse_args()
    build(args.game, args.output or args.game / "rocketui/panorama")
