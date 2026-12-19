"""Shared, aspect-correct weapon silhouettes for inventory, shop and notices."""
import re
from pathlib import Path

from PIL import Image, ImageOps

from panel import texture


def equipment(images, output):
    files = set()
    for key in sorted(images.index):
        if not re.fullmatch(r"icons/equipment/[a-z0-9_]+\.svg", key):
            continue
        icon = images.raster("file://{images}/" + key, size=320)
        icon = icon.crop(icon.getbbox())
        # The selection XML mirrors icons and aligns the visible silhouette
        # to the right. Keep shop and death notice textures centered.
        aligned = ImageOps.pad(ImageOps.mirror(icon), (300, 96), method=Image.Resampling.LANCZOS,
                               centering=(1, .5))
        texture(output / f"selection_{Path(key).stem}.tga", aligned)
        icon = ImageOps.pad(icon, (300, 96), method=Image.Resampling.LANCZOS)
        name = f"equipment_{Path(key).stem}.tga"
        texture(output / name, icon)
        files.add(name)
    return files
