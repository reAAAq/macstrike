#!/usr/bin/env python3
"""Check the 2020 CS:GO update ledger against pinned public Git objects."""
import argparse
import csv
import io
import tempfile
from pathlib import Path

from csgo_update_history import ENGINE, INF, REPO, SNAPSHOT, git, objects

BASE = "942e03baa4b5df98b36e63c885b1a4207fd3a09e"
TIP = "3c430e7b530cfea774fd4ca21cefbadb02737ed7"
LEDGER = SNAPSHOT.with_name("revisions-2020.csv")
GROUPS = {
    "engine": ENGINE,
    "server": ("csgo/bin/linux64/server_client_strings.txt",),
    "client": ("csgo/bin/linux64/client_panorama_client_strings.txt", "csgo/bin/linux64/client_client_strings.txt"),
    "competitive": ("csgo/cfg/gamemode_competitive.cfg",),
    "deathmatch": ("csgo/cfg/gamemode_deathmatch.cfg",),
    "events": ("csgo/pak01_dir/resource/modevents.res",),
    "messages": ("Protobufs/cstrike15_usermessages.proto",),
    "items": ("csgo/scripts/items/items_game.txt",),
    "warmup": ("csgo/scripts/vscripts/warmup/warmup_teleport.nut", "csgo/scripts/vscripts/warmup/warmup_arena.nut"),
}


def revisions(repo):
    with SNAPSHOT.open(encoding="utf-8-sig") as f:
        expected = [r for r in csv.DictReader(f) if r["VersionDate"].startswith("2020-")]
    paths = {path: key for key, names in GROUPS.items() for path in names}
    log = git(repo, "log", "--raw", "--no-renames", "--no-abbrev", "--format=%H %s",
              "--first-parent", "--reverse", BASE + ".." + TIP, "--", INF, *paths)
    commits = []
    for line in log.decode("utf-8", "replace").splitlines():
        if not line:
            continue
        if line.startswith(":"):
            _, _, _, after, action, path = line.split()
            files[path] = (after, action)
        else:
            sha, title = line.split(" ", 1)
            files = {}
            commits.append((sha, title, files))
    ids = {files[INF][0] for _, _, files in commits if INF in files}
    metadata = {oid: dict(line.split("=", 1) for line in data.decode().splitlines() if "=" in line)
                for oid, data in objects(repo, ids)}
    rows = []
    for sha, title, files in commits:
        url = REPO + "/commit/" + sha
        if INF in files:
            info = metadata[files[INF][0]]
            ref = expected[len(rows)]
            fields = ("PatchVersion", "ClientVersion", "ServerVersion", "SourceRevision")
            if url != ref["Commit"] or info["appID"] != "730" or any(info[k] != ref[k] for k in fields):
                raise ValueError(f"steam.inf mismatch at {sha}")
            row = dict(date=ref["VersionDate"], patch=info["PatchVersion"], client_version=info["ClientVersion"],
                       revision=info["SourceRevision"], **dict.fromkeys(GROUPS, 0), commit=url, split="")
            rows.append(row)
        elif not rows or not title.startswith(row["client_version"] + " |"):
            continue
        else:
            row["split"] = (row["split"] + " " + url).strip()
        for path, (_, action) in files.items():
            if path != INF and (action == "M" or paths[path] not in ("engine", "client", "server")):
                row[paths[path]] = 1
    if len(rows) != len(expected) or any(r["engine"] != int(e["EngineTextChanged"]) for r, e in zip(rows, expected)):
        raise ValueError("Revision count or engine history mismatch")
    return rows


def export_cfg(repo, dest):
    paths = [GROUPS[mode][0] for mode in ("competitive", "deathmatch")]
    entries = git(repo, "ls-tree", TIP, *paths).decode().splitlines()
    names = {line.split()[2]: Path(line.split()[3]).name for line in entries}
    if len(names) != 2:
        raise ValueError("Missing year-end mode configurations")
    configs = {names[oid]: data for oid, data in objects(repo, names)}
    dest.mkdir(parents=True, exist_ok=False)
    for name, data in configs.items():
        (dest / name).write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, help="Existing GameTracking-CS2 repository with the pinned commits")
    parser.add_argument("--write", action="store_true", help="Regenerate the tracked ledger after validation")
    parser.add_argument("--cfg-dir", type=Path, help="Export the two year-end configs to a new test directory")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        repo = args.repo or Path(tmp)
        if not args.repo:
            git(repo, "init", "--bare", "-q")
            git(repo, "remote", "add", "origin", REPO + ".git")
            git(repo, "fetch", "-q", "--no-tags", "--filter=blob:none", "origin", TIP)
        rows = revisions(repo)
        if args.cfg_dir:
            export_cfg(repo, args.cfg_dir)
    stream = io.StringIO()
    writer = csv.DictWriter(stream, rows[0].keys(), lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    data = stream.getvalue().encode("utf-8-sig")
    if args.write:
        LEDGER.write_bytes(data)
    elif data != LEDGER.read_bytes():
        raise ValueError("Tracked 2020 ledger differs from the Git archive")
    counts = {name: sum(row[name] for row in rows) for name in GROUPS}
    print(len(rows), "revisions,", len({row["patch"] for row in rows}), "patches,", counts)


if __name__ == "__main__":
    main()
