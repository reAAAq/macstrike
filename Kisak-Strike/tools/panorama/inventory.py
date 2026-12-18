"""Legacy cash, buy-zone and weapon-selection panels."""
import xml.etree.ElementTree as ET

from panel import binding, box, gradient, rem


def hudmoney(p):
    p.root.set("style", "top: 3.14rem; left: 0.05rem; width: 2.1rem; height: 0.5rem;")
    bg = p.texture("money_bg.tga", gradient(p.rules[".money-text-bg"]["background-color"]))
    box(p.root, 0, 0, 200, p.px(".money-text-bg", "height"), src=bg,
        id="MoneyBG", data_style_opacity="bg_alpha")
    font = rem(p.px(".money-text-label", "font-size"))
    box(p.root, 29, 7, 125, 38, cls="digits ink", style=f"font-size: {font};").text = '${{cash}}'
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
    p.root.set("style", f"right: 0; bottom: 1.02rem; width: {width}; height: auto;")
    p.style.text += f"""
.row {{ display: block; position: relative; width: 100%; height: 0.69rem; opacity: 0.58; }}
.row.selected {{ opacity: 1; }}
.row .highlight {{ visibility: hidden; }}
.row.selected .highlight {{ visibility: visible; }}
.number {{ font-size: {number}; text-align: center; }}
"""
    bg = p.texture("weapon_selection_bg.tga", gradient(
        "gradient(linear, 0% 0%, 100% 0%, from(#00000000), to(#000000d0))"))
    for i, name in enumerate(("primary", "secondary", "knife", "utility", "c4")):
        row = ET.SubElement(p.root, "div", {"class": "row", "data-if": "has_" + name,
                                            "data-class-selected": f"active_slot == {i}"})
        box(row, 206, 0, 294, 68, src=bg, cls="highlight", data_style_opacity="bg_alpha")
        box(row, 470, 25, 20, 25, cls="digits number ink").text = str(i + 1)
        if i < 3:
            box(row, 268, 4, 188, 60, src="equipment_knife.tga",
                data_attr_src=name + "_icon", cls="ink")
        elif i == 3:
            for j, (cond, key) in enumerate((("has_fire", "molotov"), ("has_smoke", "smokegrenade"),
                                             ("has_decoy", "decoy"), ("has_grenade", "hegrenade"),
                                             ("flash_any", "flashbang"), ("has_flash_pair", "flashbang"))):
                box(row, 420 - 35 * j, 12, 34, 44, data_if=cond,
                    src=p.icon(f"file://{{images}}/icons/equipment/{key}.svg"), cls="ink")
        else:
            box(row, 387, 9, 64, 50, src=p.icon("file://{images}/icons/equipment/c4.svg"), cls="ink")
