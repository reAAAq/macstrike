"""Unit tests and optional conversion checks against a locally mounted game."""
import json
import os
import re
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import unittest
import xml.etree.ElementTree as ET
from zipfile import ZipFile
import zlib

from PIL import Image

from assets import Images, Panorama, lookup, relative
from build_hud import PANELS, build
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

    def test_code_archive(self):
        with TemporaryDirectory() as tmp:
            game = Path(tmp)
            (game / "panorama").mkdir()
            with ZipFile(game / "panorama/code.pbin", "w") as archive:
                archive.writestr(r"panorama\layout\test.xml", "\ufeff<root/>")
                archive.writestr("panorama/scripts/keep.js", "throw Error('not executed')")
                archive.writestr("panorama/test.cfg", "test")
            code = Panorama(game)
            self.assertEqual(code.files["layout/test.xml"], "<root/>")
            self.assertEqual(set(code.entries), {"layout/test.xml", "scripts/keep.js", "test.cfg"})
            self.assertEqual(code.entries["test.cfg"], (4, zlib.crc32(b"test")))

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
            build(game, out, verify=True)
            for file in out.glob("*.rml"):
                # RmlUi reads data expressions literally, without XML entity decoding.
                self.assertNotRegex(file.read_bytes(), rb'data-[\w-]+="[^"]*&(?:lt|gt|amp);', file.name)
            counter = (out / "hudteamcounter.rml").read_text()
            for slot in range(10):
                self.assertIn(f"avatar{slot} == 0", counter)
                self.assertIn(f"life{slot} + '%'", counter)
            self.assertFalse((out / "settings.rml").exists())
            board = ET.parse(out / "scoreboard.rml")
            self.assertEqual([el.get("data-for") for el in board.iter("playerrow")],
                             ["person : ctplayers", "person : tplayers"])
            self.assertEqual(len(board.findall(".//roundcell")), 1)
            for node in board.findall(".//*[@data-for]"):
                # RmlUi evaluates attributes on the template before it binds
                # the loop variable, so conditionals belong on descendants.
                self.assertFalse(any(k.startswith("data-class-") for k in node.attrib))
            index = json.loads((out / "catalog.json").read_text())
            self.assertEqual(set(index["native"]), set(PANELS))
            english = (game / "resource/csgo_english.txt").read_text(encoding="utf-16")
            labels = {key.casefold() for key in re.findall(r'^\s*"([^"]+)"\s*"', english, re.M)}
            calls = index["script_apis"]
            self.assertTrue(calls["UiToolkitAPI"])
            for methods in calls.values():
                for scripts in methods.values():
                    self.assertEqual(scripts, sorted(set(scripts)))
                    for script in scripts:
                        self.assertTrue(script.endswith(".js"))
                        self.assertIn(script, index["resources"])
            for name, panel in index["native"].items():
                with self.subTest(panel=name):
                    self.assertIn("resources/" + panel["source"], index["resources"])
                    doc = ET.parse(out / panel["document"])
                    root = doc.find(f".//*[@id='{name}']")
                    self.assertIsNotNone(root)
                    self.assertEqual(root.get("data-model"), panel["model"])
                    ids = [el.get("id") for el in doc.iter() if el.get("id")]
                    self.assertEqual(len(ids), len(set(ids)))
                    manifest = (out / panel["manifest"]).read_text()
                    files = dict(re.findall(r'"([^"\n]+)" "(\d+)"', manifest))
                    self.assertIn(panel["document"], files)
                    for path, size in files.items():
                        self.assertEqual((out / relative(path)).stat().st_size, int(size))
                    for img in doc.iter("img"):
                        self.assertIn(img.get("src"), files)
                    for node in doc.iter():
                        for attribute, token in node.attrib.items():
                            if attribute == "token" or attribute.endswith("-token"):
                                self.assertTrue(token.startswith("#"), token)
                                self.assertIn(token[1:].casefold(), labels, f"No English label for {token}")
                        if "data-for" in node.attrib:
                            self.assertNotIn("class", node.attrib,
                                             "RmlUi 4 drops classes on data-for templates")
                    if name in ("buymenu", "huddeathnotice", "hudweaponselection"):
                        for icon in ("ak47", "knife", "glock", "awp", "m4a1"):
                            self.assertIn(f"equipment_{icon}.tga", files)
                            self.assertTrue((out / f"selection_{icon}.tga").is_file())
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
            for level in (game / "maps").glob("*.bsp"):
                dds = game / "resource/overviews" / (level.stem + "_radar.dds")
                if dds.is_file():
                    with Image.open(out / ("map_" + level.stem + ".tga")) as image:
                        self.assertEqual((image.size, image.mode), ((1024, 1024), "RGBA"))
            for name in ("radar_icons.tga", "wedge_0.tga", "DamageTop.tga"):
                with Image.open(out / name) as image:
                    self.assertIsNotNone(image.getbbox())
            before = {p.name: p.stat().st_mtime_ns for p in out.iterdir()}
            build(game, out)
            self.assertEqual(before, {p.name: p.stat().st_mtime_ns for p in out.iterdir()})


if __name__ == "__main__":
    unittest.main()
