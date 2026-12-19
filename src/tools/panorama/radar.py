"""Use installed level overviews and batch the stock radar symbols in one atlas."""
import xml.etree.ElementTree as ET

from PIL import Image, ImageDraw, ImageOps

from panel import binding, box, rem


@binding(None)
def hudradar(p):
    d = int(p.defines["Radar_VisSize_Round"][:-2])
    outer = int(p.defines["Radar_WithBorderSize_Round"][:-2])
    margin = (outer - d) / 2
    # DashboardLabel precedes the radar. Center the round mask inside the
    # square map panel, reserving its full footprint even in round mode.
    p.find("DashboardLabel")
    panel = p.px("#Radar", "width")
    inset = (panel - outer) / 2
    y = p.px(".hud-radar", "margin-top") + p.px("#Radar", "y")
    p.root.set("style", f"left: 0; top: 0; width: {rem(panel)}; height: {rem(y+panel)};")
    box(p.root, 25, y-34, panel-12, 32, id="location", cls="digits",
        style=f"font-size: {rem(p.px('CSGOHudRadar Label', 'font-size'))}; color: #f6f6f6; overflow: hidden;")
    top = y + inset
    ring = Image.new("RGBA", (outer*3, outer*3))
    stroke = int(p.px(".Radar__Round--BorderClass", "border-width"))
    ImageDraw.Draw(ring).ellipse((0, 0, outer*3-1, outer*3-1), fill="#000000a0",
                                 outline="#ffffff70", width=3*stroke)
    box(p.root, inset, top, outer, outer, id="ring", src=p.texture("radar_ring.tga", ring))
    square = int(p.defines["Radar_VisSize_Square"][:-2])
    edge = (panel - square) / 2
    p.style.text += f"""
#overview {{ left: {rem(inset+margin)}; top: {rem(top+margin)}; width: {rem(d)}; height: {rem(d)}; }}
.square #overview {{ left: {rem(edge)}; top: {rem(y+edge)}; width: {rem(square)}; height: {rem(square)}; background-color: black; }}
.square #ring {{ display: none; }}
"""
    ET.SubElement(p.root, "div", {"id":"overview"})
    atlas = Image.new("RGBA", (8*128, 128))
    for index, key in enumerate(("CTOnMap", "EnemyOnMap", "Selected", "ViewFrustrum",
                                 "BombZoneA", "BombZoneB", "CTOffMap", "EnemyOffMap")):
        bitmap = p.images.raster(p.find(key).get("src"))
        atlas.paste(ImageOps.pad(bitmap, (124, 124)), (128*index+2, 2))
    p.extra_files.add(p.texture("radar_icons.tga", atlas))

    overviews = p.images.game / "resource/overviews"
    for level in (p.images.game / "maps").glob("*.bsp"):
        for suffix in ("", "_lower"):
            name = level.stem + suffix
            path = overviews / (name + "_radar.dds")
            if path.is_file() and (overviews / (level.stem + ".txt")).is_file():
                with Image.open(path) as image:
                    p.texture("map_" + name + ".tga", image.convert("RGBA"))
