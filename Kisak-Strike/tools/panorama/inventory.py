"""Legacy cash, buy-zone and weapon-selection panels."""
import xml.etree.ElementTree as ET

from panel import binding, box, gradient, rem


def hudmoney(p):
    p.root.set("style", "top: 3.54rem; left: 0; width: 2.1rem; height: 0.5rem;")
    bg = p.texture("money_bg.tga", gradient(p.rules[".money-text-bg"]["background-color"]))
    box(p.root, p.px(".money-text-bg", "margin-left"), 0, 200, p.px(".money-text-bg", "height"), src=bg,
        id="MoneyBG", data_style_opacity="bg_alpha")
    font = rem(p.px(".money-text-label", "font-size"))
    box(p.root, p.px(".money-text-label", "margin-left"), 7, 125, 38, cls="digits ink", style=f"font-size: {font};").text = '${{cash}}'
    buy = p.find("money-text-buy-icon")
    size = p.px(".money-text-buy-icon", "width")
    box(p.root, 147, 9, size, size, src=p.icon(buy.get("src")), data_if="in_buy_zone", cls="ink")
    for op, key in (("gain", "Add"), ("loss", "Remove")):
        box(p.root, 29, 50, 160, 36, cls="digits", id="Money-" + key, data_if=op,
            style=f"font-size: {font}; color: {p.defines[key + 'MoneyColor']};").text = "{{cash_change}}"


@binding("infobar_model", equipment=True)
def hudweaponselection(p):
    width = rem(p.px(".weapon-row", "width"))
    number = rem(p.px(".weapon-row-number", "font-size"))
    caption = rem(p.px(".weapon-selection-item-name-text", "font-size"))
    p.root.set("style", f"right: 0; bottom: 1.02rem; width: {width}; height: auto;")
    p.style.text += f"""
.row {{ display: block; position: relative; width: 100%; height: 0.62rem; opacity: 0.63; }}
.row.selected {{ opacity: 1; height: 0.83rem; }}
.row .highlight {{ visibility: hidden; }}
.row.selected .highlight {{ visibility: visible; }}
.number {{ font-size: {number}; text-align: center; }}
"""
    bg = p.texture("weapon_selection_bg.tga", gradient(
        "gradient(linear, 0% 0%, 100% 0%, from(#00000000), to(#000000d0))"))
    for i, name in enumerate(("primary", "secondary", "knife", "utility", "c4")):
        row = ET.SubElement(p.root, "div", {"class": "row", "data-if": "has_" + name,
                                            "data-class-selected": f"active_slot == {i}"})
        box(row, 206, 0, 294, 81, src=bg, cls="highlight", data_style_opacity="bg_alpha")
        box(row, 470, 25, 20, 25, cls="digits number ink").text = str(i + 1)
        box(row, 12, 56, 476, 24, cls="digits ink", data_if=f"active_slot == {i}",
            style=f"text-align: right; font-size: {caption};").text = "{{active_title}}"
        if i < 3:
            box(row, 280, 4, 175, 56, src="selection_knife.tga",
                data_attr_src=name + "_icon", cls="ink")
        elif i == 3:
            for j, (cond, key) in enumerate((("has_fire", "molotov"), ("has_smoke", "smokegrenade"),
                                             ("has_decoy", "decoy"), ("has_grenade", "hegrenade"),
                                             ("flash_any", "flashbang"), ("has_flash_pair", "flashbang"))):
                box(row, 420 - 35 * j, 12, 34, 44, data_if=cond,
                    src=p.icon(f"file://{{images}}/icons/equipment/{key}.svg"), cls="ink")
        else:
            box(row, 387, 9, 64, 50, src=p.icon("file://{images}/icons/equipment/c4.svg"), cls="ink")


def hudgameicons(p):
    p.root.set("style", "left: 1.99rem; top: 3.54rem; width: 1.6rem; height: 0.48rem;")
    images = {node.get("src").split("/")[-1].split(".")[0]: node.get("src")
              for node in p.xml.iter("Image") if node.get("src")}
    box(p.root, 0, 2, 46, 44, src=p.icon(images["c4"]), data_if="carry_bomb", cls="ink")
    for index in range(4):
        for code, state in ((1, "alive"), (2, "transit")):
            box(p.root, index*35, 4, 33, 39, src=p.icon(images["hostage_"+state]),
                data_if=f"hostage{index} == {code}", cls="ink")


def kill_count(p):
    size = p.px(".Kills__Icon", "width")
    normal = p.icon(p.rules[".Kills__Icon"]["background-image"].split('"')[1])
    head = p.icon(p.rules[".Kills__Icon--Headshot"]["background-image"].split('"')[1])
    for j, _ in enumerate(p.find("KillCountIcons")):
        cell = box(p.root, -38 - j*(size+1), 17, size, size, data_if=f"round_kills > {j}")
        box(cell, 0, 0, size, size, src=normal, data_if=f"!(headshots > {j})", cls="ink")
        box(cell, 0, 0, size, size, src=head, data_if=f"headshots > {j}", cls="ink")
    box(p.root, -230, 11, 58, 48, data_if="round_kills > 5",
        style="font-size: 0.31rem; text-align: right;", cls="digits ink").text = "{{round_kills}}"
