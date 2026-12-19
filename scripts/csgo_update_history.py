#!/usr/bin/env python3
"""Rebuild the CS:GO (Source 1) annual history from GameTracking metadata."""
import argparse
import csv
import datetime as dt
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "docs" / "csgo-history" / "versions.csv"
REPO = "https://github.com/SteamTracking/GameTracking-CS2"
# Last tracked Source 1 csgo/steam.inf before the tracker removed that path.
TIP = "d80b24ab88ef01717b28d93a0a5b2f03c6a98a62"
INF = "csgo/steam.inf"
ENGINE = ("Strings/engine.txt", "Strings/engine_client.txt",
          "bin/engine_strings.txt", "bin/engine_client_strings.txt",
          "bin/linux64/engine_client_strings.txt")
NAME = re.compile(rb"^(?:cl|sv|net|r|mat|snd|voice|tv|demo|host|vprof|fps)_[a-z][a-z0-9_]+(?=\r?$)", re.M)
# Manually checked examples. A patch may span several builds and hotfixes.
STEAMDB_EXAMPLES = {
    "1.35.9.9": 2048436, "1.36.0.8": 2210227, "1.36.1.0": 2226849,
    "1.36.1.2": 2246965, "1.36.1.3": 2269084, "1.36.1.4": 2281443,
    "1.36.1.5": 2302407, "1.36.1.6": 2323593, "1.36.2.5": 2510352,
    "1.36.3.2": 2708684, "1.36.3.8": 2856178, "1.36.4.0": 2925636,
    "1.36.4.1": 2938054, "1.36.4.2": 2957473, "1.36.4.5": 3001459,
    "1.36.4.6": 3010936, "1.36.4.7": 3017529, "1.36.4.8": 3036133,
    "1.36.4.9": 3039481, "1.36.5.1": 3076101, "1.36.5.2": 3083486,
    "1.36.5.4": 3177267, "1.36.5.6": 3197461, "1.36.6.2": 3373687,
    "1.36.7.2": 3422056,
}


def git(repo, *args, data=None):
    return subprocess.check_output(["git", "-C", str(repo), *args], input=data)


def objects(repo, ids):
    """Request only the historical version files and engine text lists, in one batch."""
    lines = "".join(oid + "\n" for oid in sorted(ids)).encode("ascii")
    git(repo, "-c", "fetch.negotiationAlgorithm=noop", "fetch", "-q", "--no-tags",
        "--no-write-fetch-head", "--filter=blob:none", "origin", "--stdin", data=lines)
    # Stream the expanded objects so memory usage doesn't scale with the archive.
    with tempfile.TemporaryFile() as src:
        src.write(lines)
        src.seek(0)
        with subprocess.Popen(["git", "-C", str(repo), "cat-file", "--batch"],
                              stdin=src, stdout=subprocess.PIPE) as proc:
            for expected in sorted(ids):
                oid, kind, size = proc.stdout.readline().decode().split()
                if oid != expected or kind != "blob":
                    raise ValueError("Missing archive object " + expected)
                blob = proc.stdout.read(int(size))
                if proc.stdout.read(1) != b"\n":
                    raise ValueError("Incomplete archive object " + oid)
                yield oid, blob
            if proc.wait():
                raise RuntimeError("git cat-file failed")


def collect(repo):
    git(repo, "init", "--bare", "-q")
    git(repo, "remote", "add", "origin", REPO + ".git")
    git(repo, "fetch", "-q", "--no-tags", "--filter=blob:none", "origin", TIP)
    log = git(repo, "log", "--first-parent", "--reverse", "--raw", "--no-renames",
              "--no-abbrev", "--format=%H %ct %s", TIP, "--", INF, *ENGINE)
    changes, versions, ids = [], set(), set()
    for line in log.decode("utf-8", "replace").splitlines():
        if not line:
            continue
        if not line.startswith(":"):
            sha, timestamp, title = line.split(" ", 2)
            files = {}
            changes.append((sha, int(timestamp), title, files))
            continue
        _, _, before, after, status, path = line.split()
        if path == INF and status in ("A", "M"):
            versions.add(after)
            ids.add(after)
        elif path in ENGINE and status == "M":
            ids.update([before, after])
        else:
            continue  # Exclude tracker path additions/removals, including June 2017.
        files[path] = (before, after)

    metadata, names = {}, {}
    for oid, data in objects(repo, ids):
        if oid in versions:
            metadata[oid] = dict(line.split("=", 1) for line in
                                 data.decode("utf-8-sig").splitlines() if "=" in line)
        else:
            names[oid] = set(s.decode("ascii") for s in NAME.findall(data))

    rows = []
    for sha, timestamp, title, files in changes:
        if INF in files:
            info = metadata[files[INF][1]]
            if info["appID"] != "730" or info["ProductName"] != "csgo":
                raise ValueError("Unexpected product at " + sha)
            day = dt.datetime.strptime(info["VersionDate"], "%b %d %Y").date()
            example = STEAMDB_EXAMPLES.get(info["PatchVersion"]) if day.year <= 2018 else None
            row = dict(VersionDate=day.isoformat(),
                       TrackedUTC=dt.datetime.fromtimestamp(timestamp, dt.timezone.utc).date().isoformat(),
                       PatchVersion=info["PatchVersion"], ClientVersion=info["ClientVersion"],
                       ServerVersion=info["ServerVersion"], SourceRevision=info["SourceRevision"],
                       EngineTextChanged="0", AddedNames=set(), RemovedNames=set(),
                       PatchExample=("https://steamdb.info/patchnotes/%d/" % example if example else ""),
                       Commit=REPO + "/commit/" + sha, EngineCommits=[])
            rows.append(row)
        elif not rows or not title.startswith(rows[-1]["ClientVersion"] + " |"):
            continue  # Ignore maintenance commits, keep split updates of the same client.
        row = rows[-1]
        for path in files.keys() - {INF}:
            before, after = files[path]
            row["EngineTextChanged"] = "1"
            row["AddedNames"].update(names[after] - names[before])
            row["RemovedNames"].update(names[before] - names[after])
        if files.keys() - {INF}:
            row["EngineCommits"].append(REPO + "/commit/" + sha)
    for row in rows:
        for key in ("AddedNames", "RemovedNames", "EngineCommits"):
            row[key] = " ".join(sorted(row[key]))
    return [row for row in rows if row["VersionDate"] >= "2017-01-01"]


def validate(rows):
    # Pinned history. Fail on partial transfers instead of publishing smaller totals.
    if len(rows) != 494 or len({r["ClientVersion"] for r in rows}) != len(rows):
        raise ValueError("Unexpected number of tracked client versions")
    checkpoints = {"500": "1.35.8.0", "633": "1.36.1.8", "847": "1.36.7.2", "1569": "1.38.7.9"}
    by_client = {r["ClientVersion"]: r["PatchVersion"] for r in rows}
    if any(by_client.get(k) != v for k, v in checkpoints.items()):
        raise ValueError("Invalid CS:GO version history")


def totals(rows):
    return (len({r["PatchVersion"] for r in rows}), len(rows),
            sum(int(r["EngineTextChanged"]) for r in rows),
            sum(bool(r["AddedNames"] or r["RemovedNames"]) for r in rows))


def main():
    parser = argparse.ArgumentParser(description="按年统计 CS:GO 的版本和引擎变化线索")
    parser.add_argument("--refresh", action="store_true", help="从 GameTracking 重新提取历史并更新 CSV")
    parser.add_argument("--after", type=int, default=500, help="排除此 ClientVersion 及之前的版本，0 表示从 2017 年初开始")
    parser.add_argument("--through", type=int, default=2018, choices=range(2017, 2024), help="截止年份（含）")
    args = parser.parse_args()
    if args.refresh or not SNAPSHOT.exists():
        print("正在读取 GameTracking 的 CS:GO 历史记录…", flush=True)
        with tempfile.TemporaryDirectory() as repo:
            rows = collect(Path(repo))
        validate(rows)
        SNAPSHOT.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(mode="w", newline="", encoding="utf-8-sig",
                                         dir=SNAPSHOT.parent, delete=False) as out:
            writer = csv.DictWriter(out, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
        Path(out.name).replace(SNAPSHOT)
    else:
        with SNAPSHOT.open(encoding="utf-8-sig", newline="") as src:
            rows = list(csv.DictReader(src))
        validate(rows)
    selected = [r for r in rows if int(r["ClientVersion"]) > args.after
                and int(r["VersionDate"][:4]) <= args.through]
    if not selected:
        parser.error("所选范围内没有记录")
    print("按 VersionDate 归年，排除 ClientVersion ≤", args.after)
    print("年份       补丁版本   客户端修订   引擎文本变化   选定名称变化   版本范围")
    for year in sorted({r["VersionDate"][:4] for r in selected}):
        group = [r for r in selected if r["VersionDate"].startswith(year)]
        print("%s %12d %12d %14d %14d    %s → %s" %
              (year, *totals(group), group[0]["PatchVersion"], group[-1]["PatchVersion"]))
    print("合计 %12d %12d %14d %14d" % totals(selected))
    print("补丁版本按范围去重。后两列仅反映引擎字符串记录，不能当作源码更新次数。")
    if args.through == 2023:
        print("2023 年仅统计到 6 月 5 日的 1.38.7.9，未混入 CS2。")
    print(SNAPSHOT)


if __name__ == "__main__":
    main()
