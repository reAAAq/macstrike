"""Resolve installed Legacy code, graphics and fonts without modifying the game archives."""
import io
import struct
import xml.etree.ElementTree as ET
import zlib
from zipfile import ZipFile

from PIL import Image
from resvg_py import svg_to_bytes


def relative(name):
    name = name.replace("\\", "/")
    if ":" in name or any(part in ("", ".", "..") for part in name.split("/")):
        raise ValueError(f"Invalid resource path: {name}")
    return name


def lookup(index, name):
    if name in index:
        return index[name]
    matches = [key for key in index if key.casefold() == name.casefold()]
    if len(matches) != 1:
        raise ValueError(f"Missing or ambiguous resource: {name}")
    return index[matches[0]]


class Panorama:
    """Read the layouts and their CSS from the ZIP inside code.pbin."""

    def __init__(self, game):
        with ZipFile(game / "panorama/code.pbin") as z:
            index = {relative(entry.filename): entry for entry in z.infolist()
                     if not entry.is_dir()}
            self.files = {}
            self.entries = {}
            for name, entry in index.items():
                if not name.startswith("panorama/"):
                    continue
                key = name[9:]
                self.entries[key] = (entry.file_size, entry.CRC)
                self.files[key] = z.read(entry).decode("utf-8-sig")


class Archive:
    """Index pak01 including inline payloads. Validate CRC on each read."""

    prefix = ""
    extensions = None
    entry = struct.Struct("<IHHIIH")

    def __init__(self, game):
        self.game = game
        self.index = {}
        self.loose = {}
        with (game / "pak01_dir.vpk").open("rb") as directory:
            magic, version, length = struct.unpack("<III", directory.read(12))
            if magic != 0x55AA1234 or version not in (1, 2):
                raise ValueError("Unsupported VPK header")
            if version == 2:
                directory.seek(28)
            self.inline = directory.tell() + length
            tree = directory.read(length)

        pos = 0

        def field():
            nonlocal pos
            end = tree.index(0, pos)
            raw = tree[pos:end]
            pos = end + 1
            return raw

        while ext := field():
            while folder := field():
                keep = folder.startswith(self.prefix.encode()) and (not self.extensions or ext in self.extensions)
                while stem := field():
                    crc, size, archive, offset, count, end = self.entry.unpack_from(tree, pos)
                    pos += self.entry.size
                    if end != 0xFFFF or pos + size > len(tree):
                        raise ValueError("Invalid VPK directory entry")
                    if keep:
                        key = (folder + b"/" + stem + b"." + ext).decode()[len(self.prefix):]
                        self.index[key] = (crc, tree[pos:pos + size], archive, offset, count)
                    pos += size

    def read(self, key):
        key = relative(key)
        if key in self.loose:
            return self.loose[key].read_bytes()
        crc, data, archive, offset, count = lookup(self.index, key)
        if count:
            if archive == 0x7FFF:
                path = self.game / "pak01_dir.vpk"
                offset += self.inline
            else:
                path = self.game / f"pak01_{archive:03d}.vpk"
            with path.open("rb") as chunk:
                chunk.seek(offset)
                block = chunk.read(count)
                if len(block) != count:
                    raise ValueError(f"Incomplete VPK entry: {key}")
                data += block
        if zlib.crc32(data) != crc:
            raise ValueError(f"VPK CRC mismatch: {key}")
        return data


class Images(Archive):
    prefix = "materials/panorama/images/"
    extensions = (b"svg", b"png", b"jpg")

    def __init__(self, game):
        super().__init__(game)
        root = game / self.prefix
        self.loose = {p.relative_to(root).as_posix(): p for p in root.rglob("*")
                      if p.is_file() and p.suffix.lower() in (".jpg", ".png", ".svg", ".jpeg")}

    def raster(self, url, size=128):
        prefix = "file://{images}/"
        if not url.startswith(prefix):
            raise ValueError(f"Unsupported image URL: {url}")
        key = relative(url[len(prefix):])
        data = self.read(key)
        if key.lower().endswith(".svg"):
            # Resize the viewport, not just the drawing transform. resvg-py
            # 0.2 otherwise clips the scaled drawing to the original canvas.
            root = ET.fromstring(data)
            if "viewBox" not in root.attrib:
                dims = [float(root.attrib[k].removesuffix("px")) for k in ("width", "height")]
                root.set("viewBox", f"0 0 {dims[0]} {dims[1]}")
            _, _, w, h = map(float, root.attrib["viewBox"].replace(",", " ").split())
            scale = size / max(w, h)
            root.set("width", str(round(w * scale)))
            root.set("height", str(round(h * scale)))
            data = svg_to_bytes(svg_string=ET.tostring(root, encoding="unicode"),
                                skip_system_fonts=True)
        image = Image.open(io.BytesIO(data)).convert("RGBA")
        if not image.getbbox():
            raise ValueError(f"Empty HUD image: {key}")
        return image
