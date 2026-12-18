"""Small transient panels driven by Source user messages and game events."""
from PIL import Image

from panel import binding, box, rem


@binding(None)
def huddamageindicator(p):
    size = float(p.defines["damageIndicatorSize"][:-2])
    p.root.set("style", f"left: 50%; top: 50%; width: {rem(size)}; height: {rem(size)}; "
                        f"margin-top: -{rem(size/2)}; margin-left: -{rem(size/2)};")
    image = p.images.raster("file://{images}/hud/damageindicator/damage-segment.png")
    square = Image.new("RGBA", (512, 512))
    square.paste(image.resize((512, 90), Image.Resampling.LANCZOS), (0, 0))
    for i, side in enumerate(("Top", "Right", "Bottom", "Left")):
        key = "Damage" + side
        p.find(key)
        box(p.root, 0, 0, size, size, id=key, style="opacity: 0; image-color: #ff3a27;",
            src=p.texture(key + ".tga", square.rotate(-90*i)))


@binding(None)
def hudvoicestatus(p):
    p.find("VoicePanel")
    p.root.set("style", "left: 0.22rem; bottom: 3.16rem; width: 3.4rem; height: 1.8rem;")
    src = p.icon("file://{images}/hud/voicestatus/icon-sound-3.png")
    for i in range(5):
        row = box(p.root, 0, 144 - i*36, 320, 33, id=f"speaker{i}", style="background-color: #000a;")
        box(row, 8, 4, 25, 25, src=src)
        box(row, 42, 5, 270, 26, id=f"name{i}", cls="digits", style="font-size: 0.21rem; overflow: hidden;")


@binding(None)
def hudfreezepanel(p):
    p.find("FreezePanel")
    p.root.set("style", "left: 50%; margin-left: -3.1rem; bottom: 1rem; width: 6.2rem; height: 1.28rem; "
                        "background-color: #0a1019ec; border-top: 2px #cf7467;")
    for side in ("CT", "T"):
        box(p.root, 18, 16, 94, 94, id=side, src=p.icon(p.find("AvatarDefault" + side).get("src")))
    box(p.root, 141, 22, 440, 25, cls="digits", style="font-size: 0.22rem; color: #df8e82;").text = "KILLED BY"
    box(p.root, 141, 58, 446, 48, id="killer", cls="digits", style="font-size: 0.36rem; overflow: hidden;")


@binding(None)
def hudhinttext(p):
    p.find("HintLabel")
    p.root.set("style", "left: 50%; margin-left: -3.5rem; top: 74%; width: 7rem; height: 0.78rem; "
                        "background-color: #080e18e6;")
    box(p.root, 22, 19, 40, 40, src=p.icon("file://{images}/icons/ui/info.svg"))
    box(p.root, 81, 13, 598, 61, id="HintLabel", style="font-size: 0.23rem; overflow: hidden;")


@binding(None)
def hudvote(p):
    p.find("VoteDescLabel")
    p.root.set("style", "left: 0.2rem; top: 4.8rem; width: 4.26rem; height: 1.48rem; "
                        "background-color: #0a1019e6; border-top: 2px #94cbe5;")
    box(p.root, 19, 17, 386, 66, id="VoteDescLabel", style="font-size: 0.23rem; overflow: hidden;")
    for i, name in enumerate(("checkbox", "cancel")):
        box(p.root, 22+i*210, 94, 27, 27, src=p.icon(f"file://{{images}}/icons/ui/{name}.svg"))
        box(p.root, 67+i*210, 95, 140, 38, id=f"option{i}", cls="digits", style="font-size: 0.22rem;")


@binding(None)
def hudradio(p):
    p.find("RadioPanel")
    p.root.set("style", "left: 0.2rem; top: 4.7rem; width: 3.7rem; height: 3.8rem;")
    groups = (
        ("RADIO COMMANDS", ("Cover me", "You take the point", "Hold this position",
                            "Regroup team", "Follow me", "Taking fire")),
        ("GROUP COMMANDS", ("Go, go, go!", "Fall back", "Stick together team",
                            "Get in position", "Storm the front", "Report in team")),
        ("RESPONSES", ("Roger", "Enemy spotted", "Need backup", "Sector clear", "In position",
                       "Reporting in", "Get out of there", "Negative", "Enemy down")))
    for index, (title, choices) in enumerate(groups):
        panel = box(p.root, 0, 0, 370, 88 + 32*len(choices), id=f"group{index+1}",
                    style="background-color: #0b1520db;")
        box(panel, 17, 10, 330, 32, style="color: #a8d4ec; font-size: 0.24rem;").text = title
        for j, choice in enumerate(choices + ("Cancel",)):
            key = j + 1 if j < len(choices) else 0
            box(panel, 18, 48 + j*32, 335, 31, style="font-size: 0.21rem;").text = f"{key}    {choice}"


@binding(None)
def hudautodisconnect(p):
    p.root.set("style", "left: 50%; top: 2.82rem; width: 5.6rem; margin-left: -2.8rem; height: 1.02rem; "
                        "background-color: #211613eb; border-top: 2px #fa7755;")
    box(p.root, 23, 24, 52, 52, src=p.icon(p.find("TimerIcon").get("src")))
    box(p.root, 100, 15, 436, 38, id="TopLabel", cls="digits",
        style="font-size: 0.29rem; color: #ff9580;").text = "CONNECTION PROBLEM"
    box(p.root, 100, 57, 436, 34, id="BottomLabel", cls="digits", style="font-size: 0.23rem;")


@binding(None)
def huddemoplayback(p):
    p.find("demoplayback-timer-row")
    p.root.set("style", "left: 50%; bottom: 0.09rem; margin-left: -2.6rem; width: 5.2rem; height: 0.68rem; "
                        "background-color: #101820de;")
    box(p.root, 14, 12, 490, 30, id="time", cls="digits", style="font-size: 0.24rem; text-align: center;")
    track = box(p.root, 16, 49, 488, 5, style="background-color: #ffffff33;")
    box(track, 0, 0, 0, 5, id="seek", style="background-color: #91c9df;")


@binding(None)
def hudreticle(p):
    p.find("NameBG")
    p.root.set("style", "left: 50%; top: 53%; width: 4.8rem; height: 0.45rem; margin-left: -2.4rem;")
    box(p.root, 0, 0, 480, 40, id="target", cls="digits",
        style="font-size: 0.23rem; text-align: center; overflow: hidden;")
    p.style.text += """
.friend { color: #b5d4ee; }
.enemy { color: #ff6757; }
"""
