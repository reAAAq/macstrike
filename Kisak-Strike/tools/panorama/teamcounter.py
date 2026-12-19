"""Two-sided Legacy team counter, round clock and planted bomb indicator."""
from panel import binding, box, rem

TEAMS = (("ct", "#b5d4ee"), ("t", "#ead18a"))


@binding("roundtimer_model")
def hudteamcounter(p):
    w = float(p.defines["GameScoreWidth"][:-2])
    h = p.px("#GameTime", "height")
    p.root.set("style", f"left: 50%; width: {rem(w*2)}; margin-left: -{rem(w)}; height: {rem(h*2)};")
    p.root.set("data-class-bottom", "counter_bottom")
    p.style.text += f"""
#hudteamcounter {{ top: 0; }}
#hudteamcounter.bottom {{ top: auto; bottom: 0; }}
.digits {{ text-align: center; font-size: {rem(p.px('.TeamScore', 'font-size'))}; }}
.tile {{ background-color: #000000bb; }}
.urgent {{ color: #ff5544; }}
"""
    clock = box(p.root, 0, 0, 2*w, h, id="GameTime", cls="tile")
    box(clock, 0, 0, 2*w, h, id="TimerText", cls="digits", data_if="!bomb_planted",
        data_class_urgent="urgent", style=f"font-size: {rem(p.px('.teamcounter_timer', 'font-size'))};").text = "{{clock}}"
    box(clock, w-12, 1, 24, h-2, src=p.icon(p.find("BombPlanted").get("src")),
        data_if="bomb_planted", style="image-color: #ff4931;")
    for i, (team, color) in enumerate(TEAMS):
        p.find("Score" + team.upper())
        box(p.root, w*i, h+1, w-1, p.px("#GameScore", "height"), cls="digits tile",
            style=f"color: {color};").text = "{{" + team + "_score}}"
        direction = 2*i - 1
        start = (2*w+3 if i else -51)
        box(p.root, start, 0, 48, 48, cls="digits tile", data_if="counts",
            style=f"color: {color}; line-height: 1.45; font-size: 0.32rem;").text = "{{" + team + "_alive}}"
        for j in range(5):
            tile = box(p.root, start + j*51*direction, 0, 48, 48, cls="tile",
                       data_if=f"!(counts || !({team}_total > {j}))",
                       style=f"border-bottom: 2px {color};")
            box(tile, 4, 4, 40, 40, src=p.icon(p.find("Bot").get("src")),
                data_if=f"{team}_alive > {j}", style=f"image-color: {color};")
            box(tile, 11, 11, 26, 26, src=p.icon(p.find("Skull").get("src")),
                data_if=f"!({team}_alive > {j})", style="opacity: 0.6;")
