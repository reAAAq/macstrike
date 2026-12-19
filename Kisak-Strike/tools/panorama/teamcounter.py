"""Two-sided Legacy team counter, round clock and planted bomb indicator."""
from panel import binding, box, rem

TEAMS = (("ct", "#b5d4ee"), ("t", "#ead18a"))


@binding("roundtimer_model")
def hudteamcounter(p):
    w = float(p.defines["GameScoreWidth"][:-2])
    h = p.px("#GameTime", "height")
    tile_w = p.px(".AvatarL", "width")
    tile_h = p.px("#AvatarL__ImageBG", "height")
    gap = p.px(".AvatarL", "margin-left") + p.px(".AvatarL", "margin-right")
    bar_h = p.px(".AvatarL__HealthBar", "height")
    p.root.set("style", f"left: 50%; width: {rem(w*2)}; margin-left: -{rem(w)}; height: {rem(tile_h)};")
    p.root.set("data-class-bottom", "counter_bottom")
    p.style.text += f"""
#hudteamcounter {{ top: 0.04rem; }}
#hudteamcounter.bottom {{ top: auto; bottom: 0.04rem; }}
.self {{ border: 2px #ffffff; box-sizing: border-box; }}
.life {{ background-color: {p.rules[".Avatar__HealthBar--Normal"]["background-color"]}; }}
.life.low {{ background-color: {p.rules[".Avatar__HealthBar--Red"]["background-color"]}; }}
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
        start = 2*w+gap if i else -tile_w-gap
        box(p.root, start, 0, tile_w, 2*h, cls="digits tile", data_if="counts",
            style=f"color: {color}; line-height: 1.5; font-size: 0.36rem;").text = "{{" + team + "_alive}}"
        bg = p.rules[f".AvatarImage{team.upper()}__Color"]["background-color"]
        url = p.rules[f".AvatarL__Default--{team.upper()}"]["background-image"].split('"')[1]
        for j in range(5):
            slot = i*5+j
            who, hp = f"avatar{slot}", f"life{slot}"
            tile = box(p.root, start + j*(tile_w+gap)*direction, 0, tile_w, tile_h,
                       data_if=f"!counts && {who} > 0", style="background-color: #000000aa;")
            box(tile, 1, 1, tile_w-2, tile_h-2, data_if=f"{who} > 1", style=f"background-color: {bg};")
            box(tile, 3, 3, tile_w-6, tile_w-6, data_if=f"{who} >= 3", src=p.icon(url))
            for key, value in (("Bot", 2), ("Skull", 1)):
                rule = ".AvatarL__" + key
                size = p.px(rule, "width")
                box(tile, (tile_w-size)/2, p.px(rule, "y"), size, size, src=p.icon(p.find(key).get("src")),
                    data_if=f"{who} == {value}", style=f"image-color: {color};")
            track = box(tile, 1, tile_h-bar_h, tile_w-2, bar_h, data_if=f"{hp} > 0",
                        style="background-color: #151515;")
            box(track, 0, 0, tile_w-2, bar_h, cls="life", data_class_low=f"{hp} <= 20",
                data_style_width=hp + " + '%'")
            box(tile, 0, 0, tile_w, tile_h, cls="self", data_if=f"{who} == 4")
