"""Small, explicit Panorama-to-RmlUi adapter for Legacy panels."""
import io
import re
import xml.etree.ElementTree as ET
from pathlib import Path
from tempfile import NamedTemporaryFile

import tinycss2
from PIL import Image, ImageColor


def publish(path, data):
    """Commit complete files only. Leave unchanged cached textures alone."""
    if path.is_file() and path.read_bytes() == data:
        return
    with NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        tmp.write(data)
    Path(tmp.name).replace(path)


def texture(path, image):
    out = io.BytesIO()
    image.save(out, format="TGA")
    publish(path, out.getvalue())


def gradient(value):
    """Bake the horizontal linear gradients used in the two stock panels."""
    stops = []
    for token in tinycss2.parse_component_value_list(value)[0].arguments:
        if token.type != "function":
            continue
        args = tinycss2.serialize(token.arguments).split(",")
        color = ImageColor.getcolor(args[-1].strip(), "RGBA")
        t = float(args[0]) if token.name == "color-stop" else float(token.name == "to")
        stops.append((round(255 * t), color))
    if not stops or stops[0][0] != 0 or stops[-1][0] != 255:
        raise ValueError(f"Expected horizontal gradient: {value}")

    strip = Image.new("RGBA", (256, 1))
    for (a, left), (b, right) in zip(stops, stops[1:]):
        for x in range(a, b + 1):
            rgba = tuple(round(l + (r - l) * (x - a) / (b - a)) for l, r in zip(left, right))
            strip.putpixel((x, 0), rgba)
    if re.search(r"linear,\s*100% 0%,\s*0% 0%", value):
        strip = strip.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    return strip


def rem(px):
    # The client sets the document font size to 100 scaled design pixels.
    return f"{px / 100:g}rem"


# Use the language already selected by the engine. Missing tokens keep the
# readable inline label, including on stripped-down language installations.
TOKENS = {
    "RESUME GAME": "SFUI_PauseMenu_ResumeGameButton",
    "CHOOSE TEAM": "SFUI_PauseMenu_SwitchTeamsButton",
    "SELECT A TEAM": "SFUI_Choose_Team",
    "TERRORISTS": "SFUI_T_Label",
    "COUNTER-TERRORISTS": "SFUI_CT_Label",
    "SPECTATE": "SFUI_TeamButtonSpectate",
    "AUTO SELECT": "SFUI_TeamButtonAuto",
    "SETTINGS": "SFUI_LobbyGameSettings_OKButton",
    "CONTINUE": "SFUI_Continue",
    "DISCONNECT": "SFUI_PauseMenu_ExitGameButton",
    "BACK": "SFUI_Back",
    "CLOSE": "GameUI_Close",
    "QUIT": "UI_Quit",
    "PRACTICE WITH BOTS": "play_setting_offline",
    "PISTOL": "SFUI_WPNHUD_Pistol",
    "HEAVY": "SFUI_WPNHUD_Heavy",
    "RIFLE": "SFUI_WPNHUD_Rifle",
    "GRENADE": "SFUI_WPNHUD_Grenade",
    "SMG": "SFUI_WPNHUD_SMG",
    "EQUIPMENT": "LoadoutSlot_Equipment",
    "GAME": "settings_game",
    "SELECT A MAP": "SFUI_MapSelect",
    "SAVE VIDEO SETTINGS": "settings_apply_video",
    "BUY MENU": "SFUI_BuyMenu_Header",
    "Buy time": "BuyMenu_TimerText",
    "Spectators": "SFUI_Scoreboard_Title_Spectators",
    "Money": "SFUI_CT_Money_Text",
    "K": "SFUI_Kills_Text",
    "A": "SFUI_Assists_Text",
    "D": "SFUI_Death_Text",
    "Ping": "SFUI_Ping_Text",
    "Score": "SFUI_CT_Score_Text",
}


class Panel:
    def __init__(self, name, code, images, output, model="infobar_model", layout=None):
        self.name, self.images, self.output = name, images, output
        self.xml = ET.fromstring(code.files[layout or f"layout/hud/{name}.xml"])
        self.extra_files = set()
        self.defines, self.rules, self.textures = {}, {}, {}
        for include in self.xml.findall("styles/include"):
            path = include.attrib["src"].removeprefix("file://{resources}/")
            self.read_css(code.files[path])

        self.doc = ET.Element("rml")
        self.style = ET.SubElement(ET.SubElement(self.doc, "head"), "style")
        self.style.text = """
body { width: 100%; height: 100%; font-family: HudDigits; pointer-events: none; }
div, img { position: absolute; }
.digits { white-space: nowrap; line-height: 1.1; font-effect: shadow(1px 1px #0009); }
"""
        body = ET.SubElement(self.doc, "body")
        if name in {"hudradar", "hudmoney", "hudgameicons", "hudteamcounter", "hudweaponselection",
                    "hudhealtharmor", "hudweaponpanel", "huddeathnotice", "hudvoicestatus"}:
            body = ET.SubElement(body, "div", id="hud-safe-zone", style="width: 100%; height: 100%;")
        self.root = ET.SubElement(body, "div", {"id": name})
        if model:
            self.root.set("data-model", model)
        if model != "infobar_model":
            return
        for i in range(12):
            self.root.set(f"data-class-tint{i}", f"hud_color == {i}")
            color = self.defines[f"color-hud-{i}"]
            self.style.text += f"""
.tint{i} .ink {{ color: {color}; image-color: {color}; }}
.tint{i} .fill {{ background-color: {color}; }}
"""

    def read_css(self, css):
        for rule in tinycss2.parse_stylesheet(css, skip_comments=True, skip_whitespace=True):
            if rule.type == "at-rule" and rule.at_keyword == "define":
                key, value = tinycss2.serialize(rule.prelude).split(":", 1)
                self.defines[key.strip()] = value.strip()
            elif rule.type == "qualified-rule":
                props = {p.name: tinycss2.serialize(p.value).strip()
                         for p in tinycss2.parse_declaration_list(rule.content)
                         if p.type == "declaration"}
                for selector in tinycss2.serialize(rule.prelude).split(","):
                    key = " ".join(selector.split())
                    self.rules.setdefault(key, {}).update(props)

    def px(self, selector, prop):
        value = self.rules[selector][prop]
        value = self.defines.get(value, value)
        if not value.endswith("px"):
            raise ValueError(f"{selector} {prop} needs a pixel dimension, got {value}")
        return float(value[:-2])

    def find(self, key):
        for node in self.xml.iter():
            if node.get("id") == key or key in node.get("class", "").split():
                return node
        raise ValueError(f"Missing {key} in {self.name}")

    def texture(self, name, image):
        texture(self.output / name, image)
        return name

    def icon(self, url):
        if url not in self.textures:
            stem = Path(url).stem
            self.textures[url] = self.texture(stem + ".tga", self.images.raster(url))
        return self.textures[url]

    def save(self):
        for label in self.doc.iter("div"):
            if label.text in TOKENS and not len(label) and not label.get("token"):
                label.set("class", (label.get("class", "") + " localized").strip())
                label.set("token", "#" + TOKENS[label.text])
        ET.indent(self.doc)
        # RmlUi 4 reads quoted attributes verbatim, including comparison operators.
        rml = ET.tostring(self.doc, encoding="utf-8").replace(b"&gt;", b">")
        document = self.name + ".rml"
        publish(self.output / document, rml)
        # RmlUi caches failed texture loads for the process lifetime. Publish
        # the dependency list last so the client can preflight before parsing.
        files = {node.attrib["src"] for node in self.doc.iter("img")}
        files.update(self.extra_files)
        files.add(document)
        entries = [f'  "{name}" "{(self.output / name).stat().st_size}"' for name in sorted(files)]
        manifest = '"HudAssets"\n{\n' + "\n".join(entries) + "\n}\n"
        publish(self.output / (self.name + ".vdf"), manifest.encode())


def box(parent, x, y, width, height, *, src=None, cls="", style="", **attrs):
    attrs = {key.replace("_", "-"): value for key, value in attrs.items()}
    if src:
        attrs["src"] = src
    if cls:
        attrs["class"] = cls
    attrs["style"] = (f"left: {rem(x)}; top: {rem(y)}; width: {rem(width)}; "
                      f"height: {rem(height)}; {style}").rstrip()
    return ET.SubElement(parent, "img" if src else "div", attrs)


def binding(model, layout=None, equipment=False):
    def register(convert):
        convert.options = dict(model=model, layout=layout)
        convert.equipment = equipment
        return convert
    return register
