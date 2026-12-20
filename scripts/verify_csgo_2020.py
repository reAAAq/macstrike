#!/usr/bin/env python3
"""Check the 2020 CS:GO update ledger against pinned public Git objects."""
import argparse
import csv
import io
import re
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


def check_release_deltas(repo):
    """Check the introducing change against its parent, including field types."""
    may = "ac8fe1bf563372c6ca03693576e601856639bcbb"
    october = "dd18f235b2b20bf35e6ae44d3c77ef32d9a6f079"
    december = "039ae1c628747258dfde7b7db4486f13f1d6cd48"
    events = GROUPS["events"][0]
    engine = "bin/linux64/engine_client_strings.txt"
    changes = {
        (may, events): {"attackerblind": "bool", "noscope": "bool", "thrusmoke": "bool"},
        (october, engine): {"demo_index", "demo_index_max_other", "CL_Demo_RestoreIndex",
                            "CL_DemoIndex_StoreFullUpdate entity_data_buf"},
        (december, events): {"distance": "float"},
    }
    ids = {(rev, path): git(repo, "rev-parse", f"{rev}:{path}").decode().strip()
           for commit, path in changes for rev in (commit + "^", commit)}
    blobs = dict(objects(repo, set(ids.values())))

    def names(rev, path):
        text = blobs[ids[rev, path]].decode(errors="replace")
        if path == engine:
            return set(text.splitlines())
        death = re.search(r'^\s*"player_death"[^{]*\{([^}]*)}', text, re.M)
        if not death:
            raise ValueError(f"{rev} missing player_death")
        return dict(re.findall(r'^\s*"(\w+)"\s+"(\w+)"', death[1], re.M))

    for (commit, path), expected in changes.items():
        before, after = names(commit + "^", path), names(commit, path)
        if set(expected).intersection(before) or not set(expected).issubset(after):
            raise ValueError(f"{commit} unexpected change in {path}")
        if path == events and not expected.items() <= after.items():
            raise ValueError(f"{commit} incorrect player_death field types")
    print("Checked May kill flags, October demo index and December distance against parent commits")


def check_messages(repo):
    """Compare complete nested layouts and enum values with the December public schemas."""
    release = "edc31b9b2f888ba13b50890b3a2208ad054a96c3"
    root = Path(__file__).resolve().parents[1] / "src/game/shared/cstrike15"
    user = GROUPS["messages"][0]
    gc = "Protobufs/cstrike15_gcmessages.proto"
    ids = {(rev, path): git(repo, "rev-parse", f"{rev}:{path}").decode().strip()
           for rev in (release + "^", release, TIP) for path in (user, gc)}
    blobs = {oid: data.decode() for oid, data in objects(repo, set(ids.values()))}
    messages = ("RetakeUpdatePlayerCardList", "RetakeUpdatePlayerCardSelection",
                "RoundImpactScoreData", "CurrentRoundOdds", "DeepStats")
    types = {user: ["CCSUsrMsg_" + name for name in messages],
             gc: ["DeepPlayerStatsEntry", "DeepPlayerMatchEvent", "CMsgGCCStrike15_ClientDeepStats",
                  "CMsgGCCstrike15_v2_ClientRedeemMissionReward"]}
    codes = {user: {"CS_UM_" + name: i for i, name in enumerate(messages, 77)},
             gc: {"k_EMsgGCCStrike15_v2_ClientRedeemMissionReward": 9209, "k_EMsgGCCStrike15_ClientDeepStats": 9210}}

    for path, names in types.items():
        before, shipped, end = (blobs[ids[rev, path]] for rev in (release + "^", release, TIP))
        local = (root / Path(path).name).read_text()
        for name, value in codes[path].items():
            pattern = rf"^\s*{name}\s*=\s*(\d+);"
            if re.search(pattern, before, re.M) or any(
                    re.findall(pattern, data, re.M) != [str(value)] for data in (shipped, end, local)):
                raise ValueError(f"Unexpected December ID for {name}")
        for name in names:
            # Top-level closing braces start in column zero in both schema sets.
            pattern = rf"^message {name} \{{.*?^\}}"
            bodies = [re.search(pattern, data, re.M | re.S) for data in (before, shipped, end, local)]
            if bodies[0] or not all(bodies[1:]) or len({tuple(b[0].split()) for b in bodies[1:]}) != 1:
                raise ValueError(f"Unexpected December definition for {name}")
    print("Checked user messages 77-81 and GC 9209-9210 against 1204, its parent and 1216")


def check_interfaces(repo):
    """Cross-check the local bindings against the shipped names, not private implementation details."""
    april = "64e06346f92f59087188f16cf01640b1318cfba5"
    may = "e40a2255597c41a65e8cbcc7796afff66cd5d4b8"
    june = "425cc090f7e6e95734f06578aba884560b0ec782"
    december = "edc31b9b2f888ba13b50890b3a2208ad054a96c3"
    october = "dd18f235b2b20bf35e6ae44d3c77ef32d9a6f079"
    ping_fix = "8149528fc2e42b971c3e3e5b9369aa82fc4e56e8"
    client = GROUPS["client"][-1]
    files = {
        april + ":" + GROUPS["server"][0]: "crosshair",
        may + ":bin/linux64/materialsystem_client_strings.txt": "streaming",
        may + ":" + GROUPS["client"][0]: "streaming_ui",
        june + "^:csgo/pak01_dir.txt": "before",
        june + ":csgo/pak01_dir.txt": "after",
        june + ":" + client: "contrast",
        october + ":" + client: "uber",
        TIP + ":csgo/pak01_dir.txt": "year_end",
        december + ":" + client: "wheel",
        december + ":" + GROUPS["server"][0]: "wheel_server",
        ping_fix + ":csgo/pak01_dir.txt": "ping_assets",
        TIP + ":" + client: "hud",
        TIP + ":" + GROUPS["events"][0]: "events",
        TIP + ":csgo/scripts/mod_lessons.txt": "lessons",
    }
    names = {git(repo, "rev-parse", ref).decode().strip(): name for ref, name in files.items()}
    source = Path(__file__).resolve().parents[1] / "src/game"
    table = (source / "shared/cstrike15/chatwheel.h").read_text()
    pairs = re.findall(r'\{ "(CW\.\w+)", "(#Chatwheel_\w+)" \}', table)
    tokens = {token for _, token in pairs}
    if len(pairs) != 45 or len(dict(pairs)) != 45 or len(tokens) != 45:
        raise ValueError("Expected 45 distinct wheel choices")
    radio = (source / "client/cstrike15/radio_status.cpp").read_bytes()
    slots = re.findall(rb'"(cl_radial_radio_tab_\d_text_\d)", "(#Chatwheel_\w+)"', radio)
    keys = {f"cl_radial_radio_tab_{tab}_text_{slot}" for tab in range(3) for slot in range(1, 9)}
    if len(slots) != 24 or {name.decode() for name, _ in slots} != keys or any(token.decode() not in tokens for _, token in slots):
        raise ValueError("Invalid wheel bindings")
    wheel = {key for pair in pairs for key in pair} | keys
    expected = {
        "crosshair": {"CrosshairCode", "m_szCrosshairCodes"},
        "streaming": {"mat_texturestreaming"},
        "uber": {"UberShader", "mat_enable_uber_shaders", "mat_enable_uber_shaders_optionsui",
                 "mat_enable_uber_shaders_restart", "setting.mat_enable_uber_shaders"},
        "streaming_ui": {"TextureStreaming", "setting.mat_texturestreaming"},
        "contrast": {"r_player_visibility_mode", "PlayerContrast", "dev/player_visibility",
                     "dev/player_visibility_datacolor"},
        "wheel": wheel | {"chatwheel_ping %s"},
        "wheel_server": {"chatwheel_ping", "#Chatwheel_enemyspotted", "#Chatwheel_followme",
                         "#Chatwheel_onmyway", "#Chatwheel_rotatetome", "player_ping_token_cooldown"},
        "hud": wheel | {"cl_ping_fade_distance", "cl_ping_fade_deadzone", "DT_PointWorldText",
                        "editor/worldtext", "cl_observed_bot_crosshair", "cl_show_observer_crosshair"},
        "events": {'"player_ping"', '"player_ping_stop"'},
    }
    for oid, data in objects(repo, names):
        name = names[oid]
        if name == "lessons":
            if not re.search(rb'"bomb_planted"\s*\{[^{}]*"entity1 set"\s*"entity entindex"', data):
                raise ValueError("Unexpected instructor planted C4 target")
            continue
        if name == "events":
            plant = re.search(rb'"bomb_planted"\s*\{([^{}]*)\}', data)
            if not plant or re.findall(rb'"(\w+)"\s+"(\w+)"', plant[1]) != [(b"userid", b"short"), (b"site", b"short")]:
                raise ValueError("Unexpected bomb_planted wire fields")
        if name in expected:
            missing = expected[name] - {line.strip() for line in data.decode(errors="replace").splitlines()}
            if missing:
                raise ValueError(f"{name} missing {sorted(missing)}")
        elif name == "ping_assets":
            prefix = b"materials/panorama/images/icons/equipment/"
            icons = {line.split()[0] for line in data.splitlines() if line.startswith(prefix)}
            for key in (b"ak47", b"c4", b"planted_c4"):
                if prefix + key + b".svg" not in icons:
                    raise ValueError(f"Missing ping icon in client 1210: {key!r}")
        else:
            if name == "after":
                materials = {b"materials/dev/player_visibility.vmt CRC:004e032c6e size:517",
                             b"materials/dev/player_visibility_datacolor.vmt CRC:0067c52bd9 size:174"}
                if not materials.issubset(data.splitlines()):
                    raise ValueError("Unexpected June player contrast materials")
            model = b"models/weapons/w_ied_dropped.phy "
            line = next(line for line in data.splitlines() if line.startswith(model))
            fields = b"CRC:0033df3b91 size:2121" if name == "before" else b"CRC:00f25de3e8 size:1069"
            if not line.endswith(fields):
                raise ValueError(f"Unexpected {name} C4 entry: {line!r}")
    print("Checked crosshair, texture streaming, player contrast, Uber Shaders, 45 radio concepts and tokens, 24 slots, wheel marker commands, ping events and icons, world text, C4 history and planted bomb lesson")


def check_bots(repo, csgo):
    """Compare the installed tree, its config and transitive modules after EOL normalization."""
    pending = ["scripts/ai/deathmatch/bt_default.kv3"]
    checked = set()
    kinds = set()
    while pending:
        name = pending.pop()
        if name in checked:
            continue
        data = git(repo, "show", TIP + ":csgo/" + name)
        if (csgo / name).read_bytes().splitlines() != data.splitlines():
            raise ValueError(f"Installed {name} differs from the 2020 script")
        checked.add(name)
        text = data.decode("utf-8")
        kinds.update(re.findall(r'\btype\s*=\s*"(\w+)"', text))
        pending.extend(re.findall(r'\b(?:config|file)\s*=\s*"(scripts/ai/[\w/]+\.kv3)"', text))
    with LEDGER.with_name("dm-bot-nodes.csv").open(encoding="utf-8-sig") as f:
        expected = {row["type"] for row in csv.DictReader(f)}
    header = Path(__file__).resolve().parents[1] / "src/game/server/cstrike15/bot/cs_bot_dm_tree.h"
    supported = set(re.findall(r'X\( (\w+) \)', header.read_text()))
    if len(checked) != 9 or kinds != expected or kinds != supported:
        raise ValueError(f"Unexpected scripts or types: {checked}, {kinds ^ expected}, {kinds ^ supported}")
    print(f"Checked {len(checked)} deathmatch scripts and {len(kinds)} node and sensor types")


def wire_records(schema):
    """Compare named messages, fields, defaults, cardinalities, packed flags and enum IDs."""
    fields = {}

    def visit(parent, prefix):
        for enum in parent.enum_type:
            path = prefix + enum.name + "."
            fields[path] = ("enum", enum.value[0].name)
            for value in enum.value:
                fields[path + value.name] = (value.number,)
        for msg in (parent.message_type if hasattr(parent, "message_type") else parent.nested_type):
            name = prefix + msg.name + "."
            fields[name] = ("message",)
            for field in msg.field:
                default = field.default_value
                # Proto2 enums default to the first value. The archived schema
                # spells it out for CSVCMsg_SplitScreen, the local copy omits it.
                if field.type == field.TYPE_ENUM and not default:
                    default = fields.get(field.type_name.lstrip(".") + ".", ("", ""))[1]
                fields[name + field.name] = (field.number, field.label, field.type, field.type_name,
                                             default, field.options.packed)
            visit(msg, name)
    visit(schema, "")
    return fields


def check_wire(repo, protoc):
    """Use the same compiler as the engine to avoid differences in schema formatting."""
    from google.protobuf.descriptor_pb2 import FileDescriptorSet
    import subprocess

    src = Path(__file__).resolve().parents[1] / "src"
    paths = ("common/netmessages.proto", "common/network_connection.proto", "common/engine_gcmessages.proto",
             "game/shared/cstrike15/cstrike15_usermessages.proto", "game/shared/cstrike15/cstrike15_gcmessages.proto",
             "gcsdk/steammessages.proto")
    names = [Path(path).name for path in paths]

    def compile_set(workdir, release):
        for path, name in zip(paths, names):
            data = git(repo, "show", f"{TIP}:Protobufs/{name}") if release else (src / path).read_bytes()
            (workdir / name).write_bytes(data)
        subprocess.run([protoc.resolve(), "-I.", "-I" + str(src / "thirdparty/protobuf-2.5.0/src"),
                        "--descriptor_set_out=compiled.bin", *names], cwd=workdir, check=True)
        compiled = FileDescriptorSet.FromString((workdir / "compiled.bin").read_bytes())
        return {f.name: wire_records(f) for f in compiled.file}

    with tempfile.TemporaryDirectory() as tmp:
        shipped = compile_set(Path(tmp), True)
        local = compile_set(Path(tmp), False)
    # Preserve the local connection diagnostic. It is only an extra value,
    # never a reason to accept renumbering an archived wire ID.
    extra = "ENetworkDisconnectionReason.NETWORK_DISCONNECT_SERVER_DOS"
    if local["network_connection.proto"].pop(extra, None) != (61,):
        raise ValueError(f"Local disconnect reason changed: {extra}")
    for name in names:
        left, right = shipped[name], local[name]
        changed = [k for k in sorted(left.keys() | right.keys()) if left.get(k) != right.get(k)]
        if changed:
            key = changed[0]
            raise ValueError(f"{name} {key}: expected {left.get(key)}, found {right.get(key)}")
        print(f"{name}: {len(left)} matching schema entries")


def check_patch_index(rows):
    import subprocess
    import sys

    runner = Path(__file__).with_name("test_csgo_2020.py")
    names = set(subprocess.check_output([sys.executable, runner, "--list"], text=True).splitlines())
    index = LEDGER.with_name("patch-index-2020.md").read_text(encoding="utf-8")
    listed = set()
    for line in index.splitlines():
        match = re.match(r"\| \[(1\.37\.\d+\.\d+)\]", line)
        if not match:
            continue
        if line.count("|") != 6 or match[1] in listed:
            raise ValueError(f"Malformed or duplicate row for {match[1]}")
        listed.add(match[1])
        for key in re.findall(r'`([^`]+)`', line.split("|")[-2]):
            if not any(key + suffix in names for suffix in ("", "64", "128")):
                raise ValueError(f"Unknown check {key} in {match[1]}")
    if listed != {row["patch"] for row in rows}:
        raise ValueError("Patch index differs from the revision ledger")
    print(f"Checked {len(listed)} patch rows against {len(names)} scheduled checks")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, help="Existing GameTracking-CS2 repository with the pinned commits")
    parser.add_argument("--write", action="store_true", help="Regenerate the tracked ledger after validation")
    parser.add_argument("--cfg-dir", type=Path, help="Export the two year-end configs to a new test directory")
    parser.add_argument("--bot-dir", type=Path, help="Compare installed csgo/scripts/ai via the csgo directory")
    parser.add_argument("--interfaces", action="store_true", help="Verify shipped interfaces, message schemas and material/model manifests")
    parser.add_argument("--protoc", type=Path, help="Check all six network and GC descriptors with the built protoc")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        repo = args.repo or Path(tmp)
        if not args.repo:
            git(repo, "init", "--bare", "-q")
            git(repo, "remote", "add", "origin", REPO + ".git")
            git(repo, "fetch", "-q", "--no-tags", "--filter=blob:none", "origin", TIP)
        rows = revisions(repo)
        if args.interfaces:
            check_patch_index(rows)
            check_release_deltas(repo)
            check_interfaces(repo)
            check_messages(repo)
        if args.protoc:
            check_wire(repo, args.protoc)
        if args.bot_dir:
            check_bots(repo, args.bot_dir)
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
