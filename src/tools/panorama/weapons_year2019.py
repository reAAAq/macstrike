"""Check or export a 2019 or 2020 weapon schema without writing to the mounted game."""
import argparse
import csv
from decimal import Decimal
from pathlib import Path
import re

import vdf


def snapshot(schema, year=2019):
    if year not in (2019, 2020):
        raise ValueError(f"Unsupported weapon year {year}")
    # Parse the published tables with ValvePython. Patch the original text
    # in place in memory so duplicate keys, comments and CRLF all survive.
    raw = schema.read_bytes().decode("utf-8")
    prefabs = vdf.loads(raw.lstrip("\ufeff"), escaped=False)["items_game"]["prefabs"]
    with Path(__file__).with_name("history").joinpath(f"weapons-{year}.csv").open() as stream:
        changes = list(csv.DictReader(stream))
    edits = []
    for row in changes:
        name = row["weapon"] + "_prefab"
        key, target = row["attribute"], row["year_end"]
        current = prefabs[name]["attributes"][key]
        if Decimal(current) == Decimal(target):
            continue
        if Decimal(current) != Decimal(row["assets_1_38_8_1"]):
            raise ValueError(f"Unsupported {name}/{key} value {current}")
        # Limit changes to an unambiguous numeric field in the exact prefab.
        block, = re.finditer(r'^\t\t"' + re.escape(name) + r'"\s*\{.*?^\t\t\}', raw, re.M | re.S)
        field, = re.finditer(r'^\s*"' + re.escape(key) + r'"\s*"(' + re.escape(current) + r')"', block[0], re.M)
        start, end = field.span(1)
        edits.append((block.start() + start, block.start() + end, target))
        print(f'{row["weapon"]} {key} {current} -> {target}')
    for start, end, target in sorted(edits, reverse=True):
        raw = raw[:start] + target + raw[end:]
    check = vdf.loads(raw.lstrip("\ufeff"), escaped=False)["items_game"]["prefabs"]
    for row in changes:
        value = check[row["weapon"] + "_prefab"]["attributes"][row["attribute"]]
        if Decimal(value) != Decimal(row["year_end"]):
            raise ValueError(f'Unresolved field {row["weapon"]} {row["attribute"]}')
    print(f"{len(changes)} checked, {len(edits)} differences")
    return raw.encode("utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("--year", type=int, choices=(2019, 2020), default=2019)
    parser.add_argument("--export", type=Path, help="New items_game.txt outside the mounted scripts")
    args = parser.parse_args()
    data = snapshot(args.game / "csgo/scripts/items/items_game.txt", args.year)
    if args.export:
        if (args.game / "csgo/scripts").resolve() in args.export.resolve().parents:
            parser.error("Keep exports outside the mounted scripts")
        with args.export.open("xb") as dest:
            dest.write(data)
