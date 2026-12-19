"""Native scoreboard rows bound to the local player resource."""
import xml.etree.ElementTree as ET

from panel import binding, box, rem
from teamcounter import TEAMS


def columns(p):
    """Resolve the default statistics set in the same order as the packaged row."""
    row = p.xml.find(".//snippet[@name='snippet_scoreboard-classic__row--casual']/Panel")
    widths = {}
    for frame in row.findall("Frame"):
        if frame.get("data-set", "0") != "0":
            continue
        cell = p.xml.find(f".//snippet[@name='{frame.get('snippet')}']/Panel")
        stat = cell.get("data-stat")
        rule = p.rules.get(".sb-row__cell--" + stat, {})
        width = rule.get("width", p.rules[".sb-row__cell"]["width"])
        if width.startswith("fill-parent-flow"):
            widths[stat] = 0
        elif width.startswith("height-percentage"):
            widths[stat] = float(width.split("(")[1].split("%")[0]) * p.px(".sb-row__cell", "height") / 100
        else:
            widths[stat] = float(width.removesuffix("px"))
    widths["name"] = p.px(".sb-row", "width") - sum(widths.values())
    if widths["name"] <= 0:
        raise ValueError("Missing space for the player name")
    x = 0
    for stat, width in widths.items():
        yield stat, x, width
        x += width


@binding("scoreboard_model", "layout/scoreboard.xml")
def scoreboard(p):
    pad = p.px(".sb-main", "padding-left")
    rail = p.px(".sb-team__info", "width")
    start = rail + p.px(".sb-team__info", "margin-right")
    width = p.px(".sb-row", "width")
    inner = start + width
    full = inner + pad * 2
    h = p.px(".sb-row__cell", "height")
    pitch = h + p.px(".sb-row", "margin-top") + p.px(".sb-row", "margin-bottom")
    cells = list(columns(p))
    p.root.set("style", f"left: 50%; width: {rem(full)}; margin-left: -{rem(full/2)}; "
                       "height: auto; background-color: #000000e0;")
    p.style.text += f"""
#scoreboard {{ font-family: Lato; font-size: {rem(p.px(".sb-row__cell Label", "font-size"))}; color: #eee; }}
.band, playerrow, .player {{ position: relative; display: block; }}
.band {{ margin-left: {rem(pad)}; width: {rem(inner)}; }}
.rows {{ margin-left: {rem(start)}; width: {rem(width)}; min-height: {rem(p.px("#players-table-CT","min-height"))}; }}
playerrow, .player {{ height: {rem(pitch)}; width: 100%; }}
.player {{ background-color: #ffffff08; }}
playerrow:nth-child(even) .player {{ background-color: #ffffff0d; }}
.rows .player.dead {{ opacity: 0.54; }}
.rows .player.local {{ background-color: #00a6ff2e; }}
.rows .player.local.side-t {{ background-color: #ffee002b; }}
.stat {{ text-align: center; white-space: nowrap; overflow: hidden; line-height: {rem(h)}; }}
.key {{ font-size: {rem(p.px(".sb-row--labels .sb-row__cell--label Label", "font-size"))}; color: #aaa; }}
.cash {{ color: #a3d986; }}
.strong {{ font-weight: bold; background-color: #ffffff0a; }}
.history {{ text-align: center; white-space: nowrap; width: {rem(width)}; }}
.history.bonus {{ width: {rem(width-210)}; }}
roundcell {{ display: inline-block; position: relative; width: {rem(float(p.defines["timeline-round-width"].removesuffix("px")))}; height: 0.62rem; }}
.tick.now {{ background-color: #ffffff1b; }}
.tick.half {{ border-right: 1px #ffffff55; }}
"""
    def band(height):
        return ET.SubElement(p.root, "div", {"class": "band", "style": f"height: {rem(height)};"})

    info = band(p.px(".sb-meta", "height")+p.px(".sb-main", "padding-top"))
    icon = p.icon(p.find("id-sb-meta__mode__image").get("src"))
    for key in ("competitive", "scrimcomp2v2", "deathmatch", "gungameprogressive", "gungametrbomb"):
        p.extra_files.add(p.icon(f"file://{{images}}/icons/ui/{key}.svg"))
    box(info, 6, 22, 24, 24, src=icon, data_attr_src="mode_icon", style="image-color: #bcbcbc;")
    box(info, 45, 21, inner-140, 27, id="id-sb-meta__labels__mode-map",
        style="font-size: 0.18rem; font-weight: bold; overflow: hidden;").text = "{{mode}}  |  {{map_name}}"
    box(info, inner-90, 20, 84, 28, cls="digits", style="font-size: 0.22rem; text-align: right;").text = "{{timer}}"
    box(info, 0, 54, inner, 1, style="background-color: #ffffff25;")
    box(info, 6, 61, inner-180, 23, style="color: #aaa; white-space: nowrap; overflow: hidden;").text = "{{server_name}}"
    box(info, inner-163, 61, 126, 25, style="text-align: right; color: #aaa;").text = "Spectators"
    box(info, inner-32, 61, 30, 25, cls="digits", style="text-align: center;").text = "{{num_specs}}"

    labels = band(pitch)
    for stat, x, w in cells:
        if stat == "ping":
            box(labels, start+x+(w-16)/2, 4, 16, 16, src=p.icon("file://{images}/icons/ui/ping_4.svg"))
        elif stat in ("money", "kills", "assists", "deaths", "mvps", "score"):
            title = box(labels, start+x, 0, w, h, cls="key stat localized", token="#Scoreboard_"+stat)
            title.text = {"money":"CASH", "mvps":"MVP", "score":"SCORE"}.get(stat, stat[0].upper())
    for team, color in TEAMS:
        side = "ct" if team == "ct" else "terrorist"
        block = ET.SubElement(p.root, "div", {"class":"band", "style":"height: auto;"})
        box(block, 0, 0, rail, rail, src=p.icon(f"file://{{images}}/icons/scoreboard/teamlogo-large-{side}.png"),
            style="opacity: 0.24;")
        score = p.px(".sb-team__info__score Label", "font-size")
        box(block, 0, 0, rail, rail, cls="digits", style=f"text-align: center; color: {color}; "
            f"font-size: {rem(score)}; line-height: {rem(rail)};").text = "{{"+team+"_score}}"
        box(block, -5, rail+2, rail+10, 17, style=f"text-align: center; color: {color}; font-size: 0.13rem;").text = (
            "COUNTER-TERRORISTS" if team == "ct" else "TERRORISTS")
        box(block, -6, rail+20, rail+12, 19, style="text-align: center; color: #aaa; font-size: 0.12rem;").text = "{{"+team+"_alive}}"
        rows = ET.SubElement(block, "div", {"class":"band rows", "id":"players-table-"+side.upper()})
        wrap = ET.SubElement(rows, "playerrow", {"data-for":"person : "+team+"players"})
        row = ET.SubElement(wrap, "div", {"class":"player"+(" side-t" if team=="t" else ""),
            "data-class-dead":"person.dead", "data-class-local":"person.local", "style":f"color: {color};"})
        for stat, x, w in cells:
            if stat == "status":
                box(row, x+2, 3, 20, 20, data_if="person.dead",
                    src=p.icon("file://{images}/icons/scoreboard/status-dead.png"))
                for n, key in enumerate(("bomb", "defuser"), 1):
                    box(row, x+3, 4, 18, 18, data_if=f"person.equipment == {n}",
                        src=p.icon(f"file://{{images}}/icons/ui/{key}.svg"))
            elif stat == "ping":
                box(row, x, 1, w, h, cls="stat", data_if="!person.bot").text = "{{person.ping}}"
                box(row, x-7, 1, w+14, h, cls="stat localized", token="#SFUI_scoreboard_lbl_bot",
                    data_if="person.bot", style="font-size: 0.11rem; color: #aaa;").text = "BOT"
            elif stat == "avatar":
                box(row, x+2, 3, h-4, h-4, src=p.icon(f"file://{{images}}/icons/scoreboard/avatar-{side}.png"))
            elif stat == "name":
                box(row, x+6, 1, w-10, h, cls="stat", style="text-align: left;").text = "{{person.name}}"
            elif stat == "mvps":
                box(row, x+4, 5, 16, 16, src=p.icon(p.find("star-image").get("src")),
                    data_if="person.mvps > 0", style=f"image-color: {color};")
                box(row, x+20, 1, w-20, h, cls="stat", data_if="person.mvps > 0").text = "{{person.mvps}}"
            elif stat in ("money", "kills", "assists", "deaths", "score"):
                key = "balance" if stat == "money" else stat
                extra = {"money":" cash", "score":" strong"}.get(stat, "")
                box(row, x, 1, w, h, cls="stat"+extra).text = "{{person."+key+"}}"

        if team == "ct":
            timeline = band(72)
            track = ET.SubElement(timeline, "div", {
                "class":"history", "data-class-bonus":"ct_loss_bonus != ''",
                "style":f"left: {rem(start)}; top: 0.05rem; height: 0.62rem;"})
            cell = ET.SubElement(track, "roundcell", {"data-for":"item : rounds"})
            tick = box(cell, 0, 0, 20, 62, cls="tick", data_class_now="item.current", data_class_half="item.half")
            box(tick, 2, 19, 16, 24, cls="stat", style="color: #aaa; font-size: 0.12rem;").text = "{{item.number}}"
            for index, (key, tint) in enumerate(TEAMS):
                box(tick, 3, 3+index*42, 14, 14, data_if="item."+key, src=p.icon(f"file://{{images}}/icons/{key}_logo.svg"),
                    style=f"image-color: {tint};")
                box(timeline, inner-200, 10+index*26, 192, 24, cls="stat", data_if=key+"_loss_bonus != ''",
                    style=f"text-align: right; font-size: 0.14rem; color: {tint};").text = "{{"+key+"_loss_bonus}}"
    band(p.px(".sb-footer-panel", "height"))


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
