"""Native scoreboard rows bound to the local player resource."""
import xml.etree.ElementTree as ET

from panel import binding, box
from teamcounter import TEAMS


@binding("scoreboard_model", "layout/scoreboard.xml")
def scoreboard(p):
    p.find("id-sb-meta__labels__mode-map")
    p.root.set("style", "left: 50%; top: 14%; width: 10.8rem; margin-left: -5.4rem; "
                      "height: auto; background-color: #10161fea; padding-bottom: 0.12rem;")
    p.style.text += """
playerrow, .section, .player { display: block; position: relative; width: 100%; }
.section { height: 0.64rem; font-size: 0.22rem; }
.player { height: 0.43rem; font-size: 0.21rem; color: #e9edf1; line-height: 1.88; }
playerrow:nth-child(even) .player { background-color: #ffffff0a; }
.dead { opacity: 0.56; }
.player.local { background-color: #ffffff30; }
.stat { text-align: center; }
"""
    header = ET.SubElement(p.root, "div", {"class": "section", "style": "background-color: #060b0ebb;"})
    box(header, 24, 19, 780, 32, cls="digits").text = "{{map_name}}"
    box(header, 760, 19, 244, 32, style="text-align: right;").text = "Spectators"
    box(header, 1015, 19, 43, 32, cls="digits").text = "{{num_specs}}"
    cells = (("Money", "balance", 480, 140), ("K", "kills", 620, 75), ("A", "assists", 695, 75),
             ("D", "deaths", 770, 75), ("Ping", "ping", 845, 95), ("Score", "score", 940, 120))
    for team, color in TEAMS:
        bar = ET.SubElement(p.root, "div", {"class": "section", "style": f"color: {color};"})
        box(bar, 15, 6, 52, 52, src=p.icon(f"file://{{images}}/icons/{team}_logo.svg"))
        box(bar, 80, 11, 50, 52, cls="digits stat", style="font-size: 0.38rem;").text = "{{"+team+"_score}}"
        box(bar, 144, 7, 330, 30).text = "COUNTER-TERRORISTS" if team == "ct" else "TERRORISTS"
        box(bar, 144, 34, 330, 25, cls="digits", style="font-size: 0.17rem;").text = "{{"+team+"_loss_bonus}}"
        for title, _, x, w in cells:
            box(bar, x, 20, w, 32, cls="stat").text = title
        wrap = ET.SubElement(p.root, "playerrow", {"data-for": "person : "+team+"players"})
        row = ET.SubElement(wrap, "div", {"class": "player",
                                            "data-class-dead": "person.dead", "data-class-local": "person.local"})
        box(row, 26, 9, 24, 24, data_if="person.dead", src=p.icon("file://{images}/icons/ui/elimination.svg"))
        box(row, 79, 0, 393, 43, style="white-space: nowrap; overflow: hidden;").text = "{{person.name}}"
        for _, key, x, w in cells:
            style = "color: #a7d98e;" if key == "balance" else ""
            box(row, x, 0, w, 43, cls="stat", style=style).text = "{{person."+key+"}}"


@binding("scoreboard_model", "layout/endofmatch-win.xml")
def endofmatch(p):
    p.find("WinTeamName")
    p.root.set("style", "left: 50%; top: 6%; width: 10.8rem; margin-left: -5.4rem; height: 0.8rem; "
                        "background-color: #0a1420ee;")
    for i, (team, color) in enumerate(TEAMS):
        box(p.root, 22, 11, 58, 58, src=p.icon(f"file://{{images}}/icons/{team}_logo.svg"),
            data_if=f"victor == {i+1}")
    box(p.root, 106, 17, 705, 58, cls="digits", id="WinTeamName",
        style="font-size: 0.4rem;").text = "{{result}}"
    box(p.root, 799, 15, 250, 55, cls="digits",
        style="font-size: 0.43rem; text-align: right;").text = "{{ct_score}}   -   {{t_score}}"
