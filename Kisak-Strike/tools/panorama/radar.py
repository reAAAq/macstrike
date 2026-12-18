"""Use installed level overviews and batch the stock radar symbols in one atlas."""
from PIL import Image, ImageDraw, ImageOps

from panel import binding, box, rem


@binding(None)
def hudradar(p):
    d = int(p.defines["Radar_VisSize_Round"][:-2])
    outer = int(p.defines["Radar_WithBorderSize_Round"][:-2])
    margin = (outer - d) / 2
    p.root.set("style", f"left: 0.2rem; top: 0.18rem; width: {rem(outer)}; height: {rem(outer)};")
    ring = Image.new("RGBA", (outer*3, outer*3))
    ImageDraw.Draw(ring).ellipse((0, 0, outer*3-1, outer*3-1), fill="#00000060",
                                 outline="#ffffff66", width=3)
    box(p.root, 0, 0, outer, outer, src=p.texture("radar_ring.tga", ring))
    box(p.root, margin, margin, d, d, id="overview")
    box(p.root, 0, outer+3, outer, 30, id="location", cls="digits",
        style="text-align: center; font-size: 0.23rem; color: #e3e8aa;")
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
