"""Unit tests and optional conversion checks against a locally mounted game."""
import os
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import unittest
import xml.etree.ElementTree as ET
import zlib

from PIL import Image

from assets import Images, lookup, relative
from build_hud import build
from panel import gradient


class ResourceTests(unittest.TestCase):
    def test_resource_paths(self):
        self.assertEqual(relative(r"icons\ui\health.svg"), "icons/ui/health.svg")
        for path in ("", "../bad", "/root", "icons/../bad", "file:x", "a//b"):
            with self.assertRaises(ValueError):
                relative(path)
        index = {"A": 1, "a": 2, "Test": 3, "test": 4}
        self.assertEqual(lookup(index, "A"), 1)
        with self.assertRaises(ValueError):
            lookup(index, "TEST")

    def test_vpk_preload_and_crc(self):
        with TemporaryDirectory() as tmp:
            game = Path(tmp)
            entry = Images.entry.pack(zlib.crc32(b"icon"), 1, 5, 2, 3, 0xFFFF)
            tree = b"svg\0materials/panorama/images/icons\0test\0" + entry + b"i\0\0\0"
            header = struct.pack("<III", 0x55AA1234, 1, len(tree))
            (game / "pak01_dir.vpk").write_bytes(header + tree)
            chunk = game / "pak01_005.vpk"
            chunk.write_bytes(b"__con")
            images = Images(game)
            self.assertEqual(images.read("icons/Test.svg"), b"icon")
            chunk.write_bytes(b"__bad")
            with self.assertRaisesRegex(ValueError, "CRC mismatch"):
                images.read("icons/test.svg")

    def test_gradient_direction(self):
        strip = gradient("gradient(linear, 100% 0%, 0% 0%, from(#00000000), "
                         "color-stop(0.5, #00000080), to(#000000ff))")
        self.assertEqual(strip.getpixel((0, 0))[3], 255)
        self.assertEqual(strip.getpixel((127, 0))[3], 128)
        self.assertEqual(strip.getpixel((255, 0))[3], 0)


@unittest.skipUnless(os.getenv("CSGO_DIR"), "set CSGO_DIR to test local Legacy resources")
class InstalledGameTests(unittest.TestCase):
    def test_compile(self):
        with TemporaryDirectory() as tmp:
            game, out = Path(os.environ["CSGO_DIR"]), Path(tmp)
            build(game, out)
            for name, ids in (("hudhealtharmor", ["HealthBar", "ArmorBar"]),
                              ("hudweaponpanel", ["AmmoTextClip", "AmmoTextTotal", "DefuseIcon"])):
                doc = ET.parse(out / (name + ".rml"))
                self.assertEqual(doc.find(f".//*[@id='{name}']").get("data-model"), "infobar_model")
                for key in ids:
                    self.assertIsNotNone(doc.find(f".//*[@id='{key}']"))
                images = {img.attrib["src"] for img in doc.iter("img")}
                self.assertTrue(images)
                manifest = (out / (name + ".vdf")).read_text()
                for file in images | {name + ".rml"}:
                    self.assertIn(f'"{file}" "{(out / file).stat().st_size}"', manifest)
                for file in images:
                    path = out / relative(file)
                    with Image.open(path) as img:
                        self.assertEqual((img.format, img.mode), ("TGA", "RGBA"))
                        self.assertIsNotNone(img.getbbox(), file)
                    self.assertEqual(path.read_bytes()[2], 2, "Expected uncompressed TGA")
            before = {p.name: p.stat().st_mtime_ns for p in out.iterdir()}
            build(game, out)
            self.assertEqual(before, {p.name: p.stat().st_mtime_ns for p in out.iterdir()})


if __name__ == "__main__":
    unittest.main()
