"""Stock death-notice assets with native event bindings."""
import xml.etree.ElementTree as ET

from panel import binding, rem


@binding("killfeed_model", equipment=True)
def huddeathnotice(p):
    size = rem(p.px(".DeathNoticeIcon", "height"))
    p.root.set("style", "right: 0.12rem; top: 0.72rem; width: 70%; text-align: right;")
    p.style.text += f"""
entryrow, .notice, img {{ position: relative; }}
entryrow {{ display: block; height: 0.38rem; white-space: nowrap; }}
.notice {{ display: inline-block; background-color: #000b; padding: 0.03rem 0.08rem;
          font-size: {rem(p.px('.DeathNoticeContent Label', 'font-size'))}; color: white; }}
.local {{ border: 2px #dd4633; }}
span, img {{ vertical-align: middle; margin: 0 0.03rem; }}
img {{ width: {size}; height: {size}; }}
.weapon {{ width: 0.75rem; }}
.name {{ color: #ead18a; }}
.ct {{ color: #b5d4ee; }}
"""
    row = ET.SubElement(p.root, "entryrow", {"data-for": "entry : killfeed_entries"})
    item = ET.SubElement(row, "div", {"class": "notice digits", "data-class-local": "entry.local"})

    def player(role):
        label = ET.SubElement(item, "span", {"class": "name", "data-class-ct": f"entry.{role}_ct"})
        if role == "attacker":
            label.set("data-if", "!entry.suicide")
        label.text = "{{entry." + role + "_name}}"

    player("attacker")
    ET.SubElement(item, "span", {"data-if": "entry.assisted"}).text = "+"
    ET.SubElement(item, "img", {"src": "equipment_flashbang.tga", "data-if": "entry.assisted_flash"})
    ET.SubElement(item, "span", {"data-if": "entry.assisted", "class": "name",
                                  "data-class-ct": "entry.assister_ct"}).text = "{{entry.assister_name}}"
    ET.SubElement(item, "img", {"class": "weapon", "src": "equipment_knife.tga",
                                "data-if": "entry.known", "data-attr-src": "entry.icon"})
    ET.SubElement(item, "span", {"data-if": "!(entry.known || entry.suicide)"}).text = "{{entry.gun_name}}"
    for name, member in (("HeadShot", "headshot"), ("Penetrate", "wallbang"), ("NoScopeIcon", "noscope"),
                         ("ThroughSmokeIcon", "smoke"), ("AttackerBlindIcon", "blind"), ("Suicide", "suicide")):
        ET.SubElement(item, "img", {"src": p.icon(p.find(name).get("src")), "data-if": "entry." + member})
    player("victim")
