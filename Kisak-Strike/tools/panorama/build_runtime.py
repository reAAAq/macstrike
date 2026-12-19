#!/usr/bin/env python3
"""Stage locally installed Panorama source, UI images and studio data for WebKit."""
import argparse
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path

from assets import Archive, Images, Panorama, relative
from panel import publish
from preview import Preview

HERE = Path(__file__).resolve().parent / "runtime"


def translations(game, language):
    result = {}
    for prefix in ("valve", "gameui", "sfui", "csgo"):
        filename = game / "resource" / f"{prefix}_{language}.txt"
        if not filename.exists():
            continue
        data = filename.read_bytes()
        decoded = data.decode("utf-16" if data.startswith(b"\xff\xfe") else "utf-8-sig", "replace")
        for k, v in re.findall(r'^\s*"([^"]+)"\s*"((?:[^"\\]|\\.)*)"', decoded, re.M):
            result[k.lower()] = v.replace(r'\"', '"').replace(r'\n', '\n')
    return result


def script(out, name, symbol, obj):
    raw = json.dumps(obj, ensure_ascii=False, separators=(",", ":"))
    publish(out / name, ("window." + symbol + "=" + raw + ";\n").encode())


def build(game, out, quick=False):
    out.mkdir(exist_ok=True, parents=True)
    if not quick:
        archive, images = Archive(game), Images(game)
        sources = Panorama(game).files
        for name, text in sources.items():
            if name.endswith(".xml"):
                ET.fromstring(text)
        # The XML, CSS and JS remain source text. The host selects the document
        # and evaluates its own includes in order when a scene is opened.
        script(out, "sources.js", "PanoramaSource", sources)
        for lang in ("english", "schinese"):
            script(out, lang+".js", lang, translations(game, lang))
        maps = sorted(p.stem for p in (game / "maps").glob("*.bsp") if re.fullmatch("[a-z0-9_]+", p.stem))
        assets = {}
        for key in sorted(set(images.index) | set(images.loose)):
            if key.startswith("map_icons/screenshots/") and Path(key).stem not in maps + ["default"]:
                continue
            path = out / "images" / relative(key)
            path.parent.mkdir(parents=True, exist_ok=True)
            publish(path, images.read(key))
            assets[key.lower()] = "images/" + key
        models = Preview(archive, out / "models").build()
        metadata = dict(images=assets, maps=maps, models=models)
        script(out, "assets.js", "PanoramaAssets", metadata)
        print(f"{len(sources)} code entries, {len(assets)} images, {len(models['tracks'])} studio tracks")
    elif not (out / "assets.js").exists():
        raise FileNotFoundError("First build requires local assets")
    for path in HERE.iterdir():
        if path.suffix in (".html", ".js", ".css"):
            publish(out / path.name, path.read_bytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--host-only", action="store_true")
    args = parser.parse_args()
    build(args.game, args.output or args.game / "rocketui/legacy", args.host_only)
