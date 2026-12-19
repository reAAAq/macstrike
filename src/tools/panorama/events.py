"""Event-driven Legacy match and spectator documents."""
from panel import binding, box


@binding("roundtimer_model")
def hudwinpanel(p):
    p.find("WinnerPanel")
    p.root.set("style", "left: 50%; margin-left: -3.68rem; top: 1.1rem; width: 7.36rem; height: 1.4rem;")
    for team, number, tint in (("ct", 3, "#b5d4ee"), ("t", 2, "#ead18a")):
        band = box(p.root, 0, 0, 736, 138, data_if=f"winner == {number}",
                   style=f"background-color: #0e161edd; border-top: 2px {tint};")
        box(band, 20, 13, 112, 112, src=p.icon(f"file://{{images}}/hud/winpanel/{team}_patch.png"))
        box(band, 147, 20, 568, 55, cls="digits",
            style=f"color: {tint}; font-size: 0.43rem;").text = "{{win_text}}"
        box(band, 150, 85, 26, 26, src=p.icon("file://{images}/icons/ui/star.svg"), data_if="has_mvp")
        box(band, 188, 82, 528, 38, data_if="has_mvp", cls="digits",
            style="font-size: 0.25rem; overflow: hidden;").text = "MVP   {{mvp}}"


@binding("roundtimer_model")
def hudprogressbar(p):
    p.find("ActionLabel")
    p.root.set("style", "left: 50%; margin-left: -2.6rem; top: 61%; width: 5.2rem; height: 0.8rem; "
                        "background-color: #0b141cdf;")
    box(p.root, 12, 8, 496, 36, style="font-size: 0.27rem; text-align: center;").text = "{{action}}"
    track = box(p.root, 20, 53, 480, 11, style="background-color: #ffffff33;")
    box(track, 0, 0, 0, 11, style="background-color: #a8d5ec;", data_style_width="progress + '%'")


@binding("roundtimer_model")
def hudalerts(p):
    p.find("AlertText")
    p.root.set("style", "left: 50%; margin-left: -2.4rem; top: 70%; width: 4.8rem; height: 0.64rem; "
                        "background-color: #0a1019dc; border-top: 2px #dc6044;")
    box(p.root, 18, 11, 42, 42, src=p.icon("file://{images}/hud/teamcounter/teamcounter_bomb-planted.svg"))
    box(p.root, 80, 16, 386, 40, cls="digits", style="font-size: 0.25rem;").text = "{{alert}}"


@binding("roundtimer_model")
def hudspecplayer(p):
    p.find("Name")
    p.root.set("style", "left: 50%; margin-left: -2.8rem; bottom: 0.95rem; width: 5.6rem; height: 0.93rem; "
                        "background-color: #0a1019dc;")
    for team, number in (("ct", 3), ("t", 2)):
        box(p.root, 15, 12, 68, 68, src=p.icon(f"file://{{images}}/icons/{team}_logo.svg"),
            data_if=f"spec_team == {number}")
    box(p.root, 102, 12, 435, 43, cls="digits", style="font-size: 0.31rem; overflow: hidden;").text = "{{observed}}"
    box(p.root, 102, 57, 435, 31, cls="digits", style="font-size: 0.19rem; color: #b5d4ee;").text = "SPECTATING"
