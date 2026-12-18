"""Six Legacy category wedges and the game-provided list of eligible items."""
import math
import xml.etree.ElementTree as ET

from PIL import Image

from menus import button, center, screen
from panel import binding, box, rem


@binding("buymenu_model", "layout/buymenu.xml", equipment=True)
def buymenu(p):
    screen(p)
    p.find("BuyWheelContainer")
    p.root.set("style", p.root.get("style") + " background-color: #0d1622bb;")
    group = center(p, 1240, 860, "#00000000")
    d = int(p.defines["buywheel-height"][:-2])
    font = rem(p.px(".buywheel-category__title", "font-size"))
    p.style.text += f"""
.wedge {{ image-color: #111b26; opacity: 0.95; }}
.selected {{ image-color: #7397a8; }}
.choice {{ font-size: {font}; text-align: center; pointer-events: none; }}
buyrow, .item {{ position: relative; display: block; width: 100%; height: 0.64rem; }}
.item {{ background-color: #17212de0; font-size: 0.21rem; cursor: pointer; }}
.item:hover {{ background-color: #547687; }}
.item div, .item img {{ pointer-events: none; }}
.price {{ color: #98dc90; text-align: right; }}
.expensive .price {{ color: #ef776e; }}
"""
    box(group, 40, 20, 360, 68, style="font-size: 0.52rem; color: #a8db86;").text = '${{player_cash}}'
    box(group, 294, 36, 276, 48, cls="label", style="text-align: right;").text = "Buy time"
    box(group, 582, 36, 95, 48, cls="label", style="text-align: left;").text = "{{buy_time_left}}s"
    wheel = box(group, 36, 130, d, d, id="BuyWheelContainer")
    url = next(n.get("src") for n in p.xml.iter("Image") if n.get("src", "").endswith("/wedge_select.svg"))
    mask = p.images.raster(url, size=d)
    disc = Image.new("RGBA", (d*2, d*2))
    disc.paste(mask, (d, 0))
    categories = (("pistol", "PISTOL"), ("heavy", "HEAVY"), ("smg", "SMG"),
                  ("rifle", "RIFLE"), ("gear", "EQUIPMENT"), ("grenade", "GRENADE"))
    for i, (key, title) in enumerate(categories):
        rot = 60 - i*60
        shape = disc.rotate(rot, resample=Image.Resampling.BICUBIC).resize((d, d), Image.Resampling.LANCZOS)
        box(wheel, 0, 0, d, d, src=p.texture(f"wedge_{i}.tga", shape), cls="wedge",
            data_class_selected=f"category == {i}")
        a = math.radians(30 - rot)
        x, y = d/2 + 191*math.sin(a), d/2 - 191*math.cos(a)
        box(wheel, x-90, y-12, 180, 30, cls="choice").text = title
        box(wheel, x-28, y-42, 56, 25, cls="choice", style="color: #a8cfdb; font-size: 0.2rem;").text = str(i+1)
        group_list = box(group, 694, 120, 520, 630, data_if=f"category == {i}")
        box(group_list, 12, -62, 480, 52, cls="title").text = title
        rows = ET.SubElement(group_list, "buyrow", {"data-for": f"item, idx : {key}_list"})
        row = ET.SubElement(rows, "div", {"class": "item", "data-attr-slot": "idx + 1",
                                          "data-class-expensive": "item.item_price > player_cash"})
        box(row, 15, 21, 24, 32, cls="accent").text = "{{idx + 1}}"
        box(row, 46, 14, 110, 36, src="equipment_knife.tga", data_attr_src="item.icon", data_if="item.known")
        box(row, 174, 21, 228, 32, style="overflow: hidden; white-space: nowrap;").text = "{{item.title}}"
        box(row, 385, 21, 110, 32, cls="price").text = '${{item.item_price}}'
    for team, number in (("ct", 3), ("t", 2)):
        box(wheel, d/2-66, d/2-66, 132, 132, src=p.icon(f"file://{{images}}/icons/{team}_logo.svg"),
            data_if=f"player_teamnum == {number}")
    box(group, 694, 293, 520, 66, cls="label", data_if="category == -1").text = "BUY MENU"
    button(group, "buy_back", "BACK", 694, 780, 222)
    button(group, "buy_close", "CLOSE", 950, 780, 261)
