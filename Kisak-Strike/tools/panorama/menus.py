"""Local play screens. Menu actions are registered by the native client."""
import re
import xml.etree.ElementTree as ET
from pathlib import Path

from panel import binding, box, rem


def screen(p):
    p.doc.find("body").set("class", "legacy-menu")
    p.root.set("style", "left: 0; top: 0; width: 100%; height: 100%;")
    p.style.text += """
body { pointer-events: auto; }
button { position: absolute; display: block; background-color: #14212ddd; cursor: pointer; }
button:hover { background-color: #486477ee; }
button:active { background-color: #5b8898; }
button div, button img { pointer-events: none; }
.label { font-size: 0.24rem; text-align: center; }
.title { font-size: 0.38rem; }
.accent { color: #a2d9ec; }
"""
    return p.root


def button(parent, key, text, x, y, w, h=60):
    node = box(parent, x, y, w, h, id=key)
    node.tag = "button"
    box(node, 0, (h-28)/2, w, 28, cls="label").text = text
    return node


def center(p, width, height, color="#111b25d9"):
    return ET.SubElement(p.root, "div", style=f"left: 50%; top: 50%; width: {rem(width)}; "
                         f"height: {rem(height)}; margin-left: {rem(-width/2)}; "
                         f"margin-top: {rem(-height/2)}; background-color: {color};")


def maps(p):
    return sorted(path.stem for path in (p.images.game / "maps").glob("*.bsp")
                  if re.fullmatch("[a-z0-9_]+", path.stem)
                  and f"map_icons/screenshots/1080p/{path.stem}.png" in p.images.index)


def photo(p, level, size="1080p"):
    key = f"map_icons/screenshots/{size}/{level}.png"
    return p.texture(f"{size}_{level}.tga", p.images.raster("file://{images}/" + key))


def backdrop(p, alpha):
    pool = maps(p)
    if not pool:
        return
    if not hasattr(p.images, "levels"):
        p.images.levels = {level: photo(p, level) for level in pool}
    fallback = "de_dust2" if "de_dust2" in pool else pool[0]
    ET.SubElement(p.root, "img", id="BackgroundMapImage", src=p.images.levels[fallback],
                  style="left: 0; top: 0; width: 100%; height: 100%;")
    ET.SubElement(p.root, "div", style=f"left: 0; top: 0; width: 100%; height: 100%; background-color: {alpha};")


@binding(None, "layout/loadingscreen.xml")
def loadingscreen(p):
    screen(p)
    p.find("LoadingScreenContents")
    backdrop(p, "#07111e55")
    band = ET.SubElement(p.root, "div", style="left: 0; bottom: 0; height: 2.35rem; width: 100%; background-color: #07111eef;")
    box(band, 76, 52, 490, 45, cls="label accent", style="text-align: left;").text = "PRACTICE WITH BOTS"
    box(band, 76, 94, 740, 86, id="LoadingScreenMapName", style="font-size: 0.62rem;")
    action = button(band, "continue", "CONTINUE", 0, 84, 280, 72)
    action.set("style", action.get("style").replace("left: 0rem", "right: 0.76rem") + " background-color: #508732;")


@binding(None, "layout/teamselectmenu.xml")
def teamselectmenu(p):
    screen(p)
    backdrop(p, "#08172899")
    group = center(p, 1100, 640, "#06121b00")
    box(group, 0, 5, 1100, 68, cls="title", style="text-align: center;").text = "SELECT A TEAM"
    for index, (key, title, tint) in enumerate((("t", "TERRORISTS", "#ead18a"),
                                                ("ct", "COUNTER-TERRORISTS", "#b5d4ee"))):
        p.find("BtnSelectTeam-" + ("CT" if index else "TERRORIST"))
        node = button(group, "team_" + key, "", 18 + 545*index, 90, 520, 393)
        node.remove(node[0])
        box(node, 150, 56, 220, 220, src=p.icon(f"file://{{images}}/icons/{key}_logo.svg"))
        box(node, 0, 311, 520, 45, cls="title", style=f"color: {tint}; text-align: center;").text = title
    button(group, "team_spec", "SPECTATE", 275, 538, 260)
    button(group, "team_auto", "AUTO SELECT", 565, 538, 260)


@binding(None, "layout/mainmenu.xml")
def pausemenu(p):
    screen(p)
    p.find("MainMenuCore")
    ET.SubElement(p.root, "div", style="width: 100%; height: 100%; background-color: #040d1888;")
    side = ET.SubElement(p.root, "div", style="left: 0; top: 0; width: 4.7rem; height: 100%; background-color: #081521e8;")
    box(side, 55, 110, 350, 96, src=p.icon("file://{images}/icons/ui/csgologo.svg"))
    for i, (key, title, icon) in enumerate((("resume", "RESUME GAME", "resumegame"),
                                           ("choose", "CHOOSE TEAM", "voteteamswitch"),
                                           ("options", "SETTINGS", "settings"),
                                           ("disconnect", "DISCONNECT", "leave"))):
        node = button(side, "pm_" + key, title, 37, 315 + 95*i, 395, 76)
        box(node, 22, 20, 36, 36, src=p.icon("file://{images}/icons/ui/" + icon + ".svg"))


@binding(None, "layout/mainmenu.xml")
def mainmenu(p):
    screen(p)
    p.find("MainMenuNavBarPlay")
    p.find("MainMenuNavBarSettings")
    backdrop(p, "#071523b9")
    group = center(p, 1220, 840, "#09131ee0")
    box(group, 46, 38, 246, 105, src=p.icon("file://{images}/icons/ui/csgologo.svg"))
    box(group, 325, 70, 535, 58, cls="title").text = "PRACTICE WITH BOTS"
    button(group, "options-menu-btn", "SETTINGS", 940, 55, 224)
    levels = maps(p)
    for i, level in enumerate(levels[:8]):
        x, y = 46 + 285*(i % 4), 184 + 275*(i // 4)
        node = button(group, "map-" + level, "", x, y, 268, 251)
        node.remove(node[0])
        box(node, 0, 0, 268, 151, src=photo(p, level, "360p"))
        badge = f"map_icons/map_icon_{level}.png"
        if badge in p.images.index:
            box(node, 14, 119, 76, 76, src=p.icon("file://{images}/" + badge))
        label = box(node, 14, 201, 241, 38, cls="localized", style="font-size: 0.29rem; overflow: hidden;")
        label.set("token", "#SFUI_Map_" + level)
        label.text = level.split("_", 1)[-1].upper()
    box(group, 46, 760, 850, 46, cls="accent", style="font-size: 0.23rem;").text = "SELECT A MAP"
    button(group, "quit-menu-btn", "QUIT", 940, 740, 224)


def setting_text(control):
    """Keep English fallbacks and look up actual labels in the engine language."""
    key = control.get("convar")
    names = {
        "csm_quality_level": "CSM", "gpu_mem_level": "Model_Texture_Detail",
        "cpu_level": "Effect_Detail", "gpu_level": "Shader_Detail",
        "mat_queue_mode": "Multicore", "mat_forceaniso": "Filtering_Mode",
        "mat_antialias": "Antialiasing_Mode", "cl_radar_rotate": "Radar_Rotate",
        "cl_radar_always_centered": "Radar_Centered",
        "cl_hud_playercount_showcount": "HUD_PCount_Style",
        "cl_hud_healthammo_style": "HUD_HealthAmmo_Style", "cl_hud_color": "HUD_Color",
    }
    if key in names:
        control.set("desc-token", "#SFUI_Settings_" + names[key])
    elif key == "mat_monitorgamma":
        control.set("desc-token", "#GameUI_Brightness")
        control.set("slider-max", "2.6")
    elif key == "mat_picmip":
        control.set("desc-schinese", "跳过纹理层级")
        control.set("enum-name-0", "0")
    elif key == "cl_showfps":
        control.set("desc-schinese", "显示帧率")
    if key in ("gpu_mem_level", "cpu_level"):
        # The Mac renderer also uses 3 for High. Leave shader detail alone.
        control.set("enum-alias-3", "2")
    for i in range(int(control.get("enum-values-count", "0"))):
        attr = f"enum-name-{i}"
        name = control.get(attr, "")
        token = None
        if name == "VERY LOW":
            token = "SFUI_CSM_Low"
        elif name in ("LOW", "MEDIUM", "HIGH", "VERY HIGH", "ENABLED", "DISABLED"):
            token = "SFUI_Settings_" + name.title().replace(" ", "_")
        elif key == "mat_forceaniso":
            token = "SFUI_Settings_" + name.replace("-", "").replace(" ", "_")
        elif key in ("cl_radar_rotate", "cl_radar_always_centered", "cl_showfps"):
            token = "GameUI_Yes" if i else "GameUI_No"
        elif key == "cl_hud_playercount_showcount":
            token = "SFUI_Settings_HUD_PCount_Style_" + ("B" if i else "A")
        elif key in ("cl_hud_healthammo_style", "cl_hud_color"):
            token = f"SFUI_Settings_{names[key]}_{i}"
        if token:
            control.set(attr + "-token", "#" + token)


@binding(None, "layout/settings/settings.xml")
def settings(p):
    screen(p)
    p.find("VideoRadio")
    p.find("GameRadio")
    p.root.set("style", p.root.get("style") + " background-color: #04090fcc;")
    group = center(p, 1190, 936, "#0c1621f5")
    box(group, 48, 34, 710, 60, cls="title").text = "SETTINGS"
    p.style.text += """
.setting { font-size: 0.21rem; color: #becdd7; }
select, option, selectvalue { width: 2.96rem; height: 0.36rem; font-size: 0.2rem; color: white; }
select, option { background-color: #2b4257; }
option:hover { background-color: #507591; }
selectarrow { width: 0.2rem; background-color: #91aab7; }
input { width: 2.96rem; height: 0.3rem; }
slidertrack { height: 0.06rem; background-color: #69797d; }
sliderbar { width: 0.15rem; height: 0.27rem; background-color: white; }
"""
    # Preserve the client's full set of working video controls.
    original = ET.parse(p.images.game / "rocketui/panel_options.rml")
    for i, control in enumerate(original.findall("./body/*[@convar]")):
        holder = box(group, 48 + (i % 3)*374, 130 + (i // 3)*127, 350, 104, cls="setting")
        setting_text(control)
        holder.append(control)
    box(group, 48, 509, 720, 48, cls="title").text = "GAME"
    for i, (name, title, options) in enumerate((
            ("cl_radar_rotate", "Rotate radar", ["Fixed", "Rotate"]),
            ("cl_hud_playercount_showcount", "Team display", ["Icons", "Count"]),
            ("cl_hud_healthammo_style", "Health and ammo", ["Standard", "Compact"]),
            ("cl_radar_always_centered", "Center radar", ["Map", "Player"]),
            ("cl_hud_color", "HUD color", ["Default", "White", "Light blue", "Blue", "Purple", "Red",
                                           "Orange", "Yellow", "Green", "Aqua", "Pink", "Team"]),
            ("cl_showfps", "Show FPS", ["Off", "On"]))):
        holder = box(group, 48 + (i % 3)*374, 578 + (i // 3)*112, 350, 102, cls="setting")
        control = ET.SubElement(holder, "KisakConvarSettingEnum", convar=name, desc=title)
        control.set("enum-values-count", str(len(options)))
        for idx, option in enumerate(options):
            control.set("enum-value-" + str(idx), str(idx))
            control.set("enum-name-" + str(idx), option)
        setting_text(control)
    button(group, "save", "SAVE VIDEO SETTINGS", 592, 830, 315)
    button(group, "close", "CLOSE", 936, 830, 202)
