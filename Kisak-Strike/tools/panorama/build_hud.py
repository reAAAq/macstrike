#!/usr/bin/env python3
"""Generate optional RocketUI overlays from a local CS:GO Legacy install."""
import argparse
import xml.etree.ElementTree as ET
from pathlib import Path

from assets import Images, Panorama
from catalog import catalog
from chat import hudchat
from equipment import equipment
from events import hudalerts, hudprogressbar, hudspecplayer, hudwinpanel
from inventory import hudgameicons, hudmoney, hudweaponselection, kill_count
from menus import loadingscreen, mainmenu, pausemenu, teamselectmenu
from notices import huddeathnotice
from radar import hudradar
from scoreboard import endofmatch, scoreboard
from shop import buymenu
from status_panels import (hudautodisconnect, huddamageindicator, huddemoplayback, hudfreezepanel, hudhinttext, hudradio, hudreticle,
                           hudvoicestatus, hudvote)
from teamcounter import hudteamcounter
from panel import Panel, box, gradient, rem


def health_armor(panel):
    px = panel.px
    height = px(".hud-HA", "height")
    width = px(".hud-HA-bg-h", "width")
    compact = px(".hud-HA--small .hud-HA-bg-h", "width")
    panel.root.set("style", f"left: {rem(px('.hud-HA', 'margin-left'))}; bottom: 0; "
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
                src=panel.icon(icon.attrib["src"]), cls="ink " + kind + "-icon",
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


def weapon_panel(panel):
    kill_count(panel)
    px = panel.px
    height = px("#WeaponPanelBottom", "height")
    text_w = px(".Ammo", "width")
    bullets_w = px(".AmmoAnim", "width")
    width = text_w + bullets_w
    panel.root.set("style", f"right: 0.08rem; bottom: 0; width: {rem(width)}; height: {rem(height)};")
    panel.root.set("data-class-compact", "simple_hud")
    panel.style.text += f"""
.ammo {{ top: 0; left: 0; width: {rem(width)}; height: {rem(height)}; }}
.compact .ammo {{ left: {rem(-px('.WeaponPanel--Simple .AmmoAnim', 'margin-right'))}; }}
.ammo .low .ink {{ image-color: #ff2924; }}
"""
    kit = panel.find("DefuseIcon")
    kit_h = px(".WeaponPanelTop__Icon--Defuse", "height")
    box(panel.root, width - px(".WeaponPanelTop", "width") + px(".WeaponPanelTop__Icon--Defuse", "x"),
        -kit_h + px(".WeaponPanelTop__Icon--Defuse", "y"), kit_h * 1.12, kit_h,
        id=kit.attrib["id"], src=panel.icon(kit.attrib["src"]), data_if="defuser")

    # Restrict the background to the portion of WeaponPanelBottom ported here.
    hud = ET.SubElement(panel.root, "div", {"class": "ammo", "data-if": "show_ammo"})
    bg = gradient(panel.rules["#WeaponPanelBottomBG"]["background-color"])
    box(hud, -42, 0, width + 42, height, src=panel.texture("ammo_bg.tga", bg),
        data_style_opacity="bg_alpha")
    for key in ("AmmoTextClip", "AmmoTextTotal"):
        node = panel.find(key)
        selector = "." + node.attrib["class"].split()[0]
        clip = key == "AmmoTextClip"
        x = px(selector, "x")
        if not clip:
            # Keep three-digit reserves clear of the right-aligned clip.
            x = max(x, px(".Ammo__Clip", "x") + px(".Ammo__Clip", "width") + 4)
        align = "right" if clip else "left"
        label = box(hud, x, px(selector, "y"), px(selector, "width"), height, id=key,
                    cls="ink digits",
                    style=f"font-size: {rem(px(selector, 'font-size'))}; text-align: {align};")
        label.text = "{{ammo}}" if clip else "/ {{ammo_reserve}}"
        if not clip:
            label.set("data-if", "has_clip")
            label.set("style", label.get("style") + " opacity: 0.75;")

    details = box(hud, 0, 0, width, height, data_if="!simple_hud")
    bullets = box(details, text_w, 0, bullets_w, height, data_if="has_clip",
                  data_class_low="low_ammo", id="AmmoAnimBullets")
    for index, bullet in enumerate(panel.find("AmmoAnimBullets")):
        pos = "." + bullet.attrib["class"].split()[-1]
        size = px(".AmmoAnim__BulletIcon", "width")
        box(bullets, px(pos, "x"), px(".AmmoAnim__BulletIcon", "y"), size, size,
            src=panel.icon(bullet.attrib["src"]), cls="ink", data_if=f"ammo > {index}")
    shell = panel.find("AmmoAnim__ShellIcon")
    size = px(".AmmoAnim__ShellIcon", "width")
    for index in range(6):
        box(bullets, px(".AmmoAnim__ShellIcon", "x"), px(".AmmoAnim__ShellIcon", "y"),
            size, size, src=panel.icon(shell.attrib["src"]), cls="ink",
            id=f"shell{index}", style="opacity: 0;")

    for mode, selector in ((1, ".Ammo__Burst--Single .Ammo__BurstIcon"), (2, ".Ammo__BurstIcon")):
        url = panel.rules[selector]["background-image"].split('"')[1]
        size = px(".Ammo__BurstIcon", "width")
        for j, _ in enumerate(panel.find("AmmoBurstIcons")):
            box(details, px(".Ammo__Burst", "x") + px(".Ammo__Burst", "margin-left") + j * size,
                px(".Ammo__Burst", "y") + size, size, size, src=panel.icon(url),
                cls="ink", data_if=f"burst_mode == {mode}")

    grenade_url = panel.find("AmmoAnim_GrenadeIcon").attrib["src"]
    for kind in ("hegrenade", "flashbang", "smokegrenade", "molotov", "incgrenade", "decoy"):
        src = panel.icon(grenade_url.replace("hegrenade.svg", kind + ".svg"))
        grenades = box(details, text_w, 0, bullets_w, height, data_if=f"grenade_type == '{kind}'")
        for j, _ in enumerate(panel.find("AmmoAnimGrenades")):
            box(grenades, 10 + j * 22, 9, px(".AmmoAnim_GrenadeIcon", "width"), 32,
                src=src, cls="ink", data_if=f"ammo > {j}")


PANELS = {
    "hudhealtharmor": health_armor,
    "hudweaponpanel": weapon_panel,
    **{fn.__name__: fn for fn in (
        hudgameicons, hudmoney, hudweaponselection, hudradar, hudchat, hudteamcounter, huddeathnotice,
        hudalerts, hudprogressbar, hudspecplayer, hudwinpanel, huddamageindicator,
        hudautodisconnect, huddemoplayback, hudfreezepanel, hudhinttext, hudradio, hudreticle, hudvoicestatus, hudvote, scoreboard, endofmatch,
        loadingscreen, teamselectmenu, buymenu, pausemenu, mainmenu,
    )},
}


def build(game, output, verify=False):
    code, images = Panorama(game), Images(game)
    output.mkdir(parents=True, exist_ok=True)
    icons = equipment(images, output)
    for name, convert in PANELS.items():
        panel = Panel(name, code, images, output, **getattr(convert, "options", {}))
        if getattr(convert, "equipment", False):
            panel.extra_files.update(icons)
        if name == "hudweaponselection":
            panel.extra_files.update(icon.replace("equipment_", "selection_", 1) for icon in icons)
        convert(panel)
        panel.save()
        print(f"Built {output / (name + '.rml')}")
    catalog(code, images, output, PANELS, verify)
    # Retire only the old generated settings form. settings.tga is still
    # the gear icon in the fallback pause menu.
    form = output / "settings.rml"
    manifest = form.with_suffix(".vdf")
    if form.is_file() and manifest.is_file() and b'<div id="settings"' in form.read_bytes():
        expected = f'"settings.rml" "{form.stat().st_size}"'
        if expected in manifest.read_text():
            form.unlink()
            manifest.unlink()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="CS:GO directory containing pak01_dir.vpk")
    parser.add_argument("--output", type=Path, help="Override the rocketui/panorama cache")
    parser.add_argument("--verify-all", action="store_true", help="Read and verify every packed image CRC")
    args = parser.parse_args()
    build(args.game, args.output or args.game / "rocketui/panorama", args.verify_all)
