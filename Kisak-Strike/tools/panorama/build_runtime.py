#!/usr/bin/env python3
"""Stage locally installed Panorama source, UI images and studio data for WebKit."""
import argparse
import json
import io
from PIL import Image
import re
import xml.etree.ElementTree as ET
from pathlib import Path

from assets import Archive, Images, Panorama, relative
from panel import publish
from preview import Preview

HERE = Path(__file__).resolve().parent / "runtime"


def key_values(raw):
    # The stock files mix single-line and multi-line KeyValues blocks.
    tokens = iter(re.findall(r'"(?:\\.|[^"\\])*"|[{}]', re.sub(r'//[^\n]*', '', raw)))

    def block():
        result = {}
        for token in tokens:
            if token == "}":
                return result
            value = next(tokens)
            if not token.startswith('"') or value == "}":
                raise ValueError("Malformed game mode near " + token)
            result[token[1:-1]] = block() if value == "{" else value[1:-1]
        return result

    return block()


def game_modes(game):
    raw = (game / "gamemodes.txt").read_text(encoding="utf-8-sig")
    return key_values(raw)["GameModes.txt"]


def tournament_results(game):
    """Read the historical placings and only the player fields used on the tiles."""
    path = game / "scripts/items/items_game.txt"
    if not path.exists():
        return {}
    raw = path.read_text(encoding="utf-8-sig")
    # Read the three top-level tables, excluding similarly named live overrides.
    tables = {}
    for name in ("pro_event_results", "pro_players", "pro_teams"):
        match = re.search(r'^\t"' + name + r'"\s*\{.*?^\t\}', raw, re.M | re.S)
        if not match:
            return {}
        tables[name] = key_values(match[0])[name]
    results = {}
    for event, data in tables["pro_event_results"].items():
        places = sorted(data["team_places"].items(), key=lambda pair: int(pair[1]))
        teams = []
        for team, place in places[:8]:
            team = str(int(team))
            info = tables["pro_teams"][team]
            teams.append(dict(team_id=team, tag=info["tag"], geo=info.get("geo", ""),
                              place_token=data["place_names"][place], players={}))
        results[event] = teams
    for account, player in tables["pro_players"].items():
        for event, stats in player.get("events", {}).items():
            teams = results.get(event)
            if teams and int(stats.get("team", 0)) == int(teams[0]["team_id"]):
                teams[0]["players"][account] = dict(name=player["name"],
                                                    accountid64=str(76561197960265728 + int(account)))
    return results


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


def overviews(game, out, maps, assets):
    root = game / "resource/overviews"
    metadata = {}
    (out / "overviews").mkdir(exist_ok=True)
    for level in maps:
        dds = root / (level + "_radar.dds")
        config = root / (level + ".txt")
        if not dds.is_file() or not config.is_file():
            continue
        raw = config.read_text("utf-8-sig", errors="replace")
        metadata[level] = dict(re.findall(r'"(\w+_[xy])"\s+"([0-9.]+)"', raw))
        with Image.open(dds) as radar:
            encoded = io.BytesIO()
            radar.save(encoded, "PNG")
        path = "overviews/" + level + ".png"
        publish(out / path, encoded.getvalue())
        assets["file://{images_overviews}/" + dds.name] = path
    return metadata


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
        metadata = dict(images=assets, maps=maps, models=models,
                        overviews=overviews(game, out, maps, assets))
        script(out, "assets.js", "PanoramaAssets", metadata)
        print(f"{len(sources)} code entries, {len(assets)} images, {len(models['tracks'])} studio tracks")
    elif not (out / "assets.js").exists():
        raise FileNotFoundError("First build requires local assets")
    script(out, "tournaments.js", "PanoramaTournaments", tournament_results(game))
    script(out, "modes.js", "GameModes", game_modes(game))
    if not (out / "news.js").exists():
        script(out, "news.js", "PanoramaNews", {"items": []})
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
