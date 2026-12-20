#!/usr/bin/env python3
"""Run the 2020 MacStrike checks serially on an existing ARM64 build."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "src/build-client-arm64"
PANO = ROOT / "src/tools/panorama"
PYTHON = BUILD / "pano-tools/bin/python"
PROTOC = BUILD / "thirdparty/protobuf-2.5.0/cmake/protoc"
GAME = ROOT / "game"
GROUPS = ("audit", "servers", "play", "render", "demos", "extended")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--suite", action="append", choices=GROUPS, help="Repeat to combine groups. Default runs all.")
    parser.add_argument("--list", action="store_true", help="List checks without running or creating files")
    parser.add_argument("--repo", type=Path, help="Existing GameTracking-CS2 checkout, otherwise fetch pinned history")
    parser.add_argument("--fixtures", type=Path, default=BUILD / "practice-tests/port20/fixtures",
                        help="Directory with the June POV and December GOTV files (see 2020-acceptance.md)")
    args = parser.parse_args()
    suites = set(args.suite or GROUPS)
    if suites.intersection(("servers", "demos")):
        december = args.fixtures.resolve() / "2020-12-05-operation-broken-fang-matchmaking.dem"
        june = args.fixtures.resolve() / "POV-dust2-faceit-game_6-30.dem"
        for demo in [december] + ([june] if "demos" in suites else []):
            if not args.list and not demo.is_file():
                parser.error(f"missing {demo}, specify --fixtures as described in docs/csgo-history/2020-acceptance.md")

    out = BUILD if args.list else Path(tempfile.mkdtemp(prefix="verify2020.", dir=BUILD))
    if not args.list:
        print(out, flush=True)
    env = dict(os.environ, CSGO_DIR=str(GAME / "csgo"), PYTHONDONTWRITEBYTECODE="1")
    names = set()

    def run(name, *command, cwd=ROOT):
        if name in names:
            raise ValueError(f"Repeated check {name}")
        names.add(name)
        if args.list:
            print(name)
            return
        log = out / (name + ".log")
        print(f"[{len(names)}] {name}", flush=True)
        with log.open("xb") as stream:
            result = subprocess.run(command, cwd=cwd, env=env, stdout=stream, stderr=subprocess.STDOUT)
        if result.returncode:
            raise SystemExit(f"{name} failed ({result.returncode}), see {log}")

    def scenario(name, script, *params):
        run(name, PYTHON, PANO / ("test_" + script + ".py"), GAME, out / name, *params)

    if suites.intersection(("audit", "servers", "extended")):
        repo = ["--repo", args.repo.resolve()] if args.repo else []
        run("archive", PYTHON, "scripts/verify_csgo_2020.py", "--interfaces", "--bot-dir", GAME / "csgo",
            "--protoc", PROTOC, "--cfg-dir", out / "cfg", *repo)

    if "audit" in suites:
        run("tables", PYTHON, "scripts/test_csgo_demo_tables.py")
        run("build-celt", "cmake", "--build", BUILD, "--target", "voice_codec_test")
        run("celt", "ctest", "--test-dir", BUILD, "-R", "^voice_celt$", "--no-tests=error", "--output-on-failure")
        run("hud", PYTHON, PANO / "test_hud.py")
        run("runtime", PYTHON, PANO / "test_runtime.py")
        run("weapons", PYTHON, PANO / "weapons_year2019.py", GAME, "--year", "2020")
        run("vet", "go", "vet", "./...", cwd=PANO / "practicecheck")

    if "servers" in suites:
        scenario("profile", "year2020_profile")
        scenario("bsp", "year2020_bsp")
        for rate in ("64", "128"):
            scenario("bot" + rate, "year2020_bot", "--rate", rate)
            scenario("decisions" + rate, "year2020_decisions", "--rate", rate)
            scenario("restricted" + rate, "year2020_decisions", "--rate", rate, "--restricted")
            for mode in ("competitive", "deathmatch"):
                name = mode + rate
                scenario(name, "year2020", mode, "--rate", rate, "--cfg", out / "cfg")
                run("tables-" + name, PYTHON, "scripts/csgo_demo_tables.py", "--protoc", PROTOC,
                    december, out / name / "trace.dem", "--json", out / (name + ".json"),
                    "--known-gaps", "docs/csgo-history/2020-sendtable-gaps.json")
                if mode == "competitive":
                    scenario("seek" + rate, "year2020", "seek", "--rate", rate, "--demo", out / name / "trace.dem")

    if "play" in suites:
        for rate, mode in (("64", "competitive"), ("128", "deathmatch")):
            label = "menu-" + mode
            scenario(label, "client", "--practice", mode, "--year2020")
            run("verify-" + label, "go", "run", ".", mode, out / label / (mode + ".dem"), cwd=PANO / "practicecheck")
            dm = ["--deathmatch"] if mode == "deathmatch" else []
            scenario("steps" + rate, "year2020_steps", "--rate", rate, *dm)
            scenario(("wheel_dm" if dm else "wheel") + rate, "year2020_extra", "wheel_dm" if dm else "wheel", "--rate", rate)
            for case in ("voice", "entities", "peers"):
                scenario(case + rate, "year2020_" + case, "--rate", rate)
            scenario("turn" + rate, "year2020", "turn", "--rate", rate)
            scenario("lan" + rate, "year2020_lan", "--rate", rate)
        scenario("donation", "year2020", "donation")
        scenario("movie", "year2020", "movie")
        scenario("decoy", "year2020_lan", "--decoy", "--rate", "64")

    if "render" in suites:
        scenario("settings", "settings")
        for rate, extra in (("64", []), ("128", ["--deathmatch"])):
            scenario("render" + rate, "year2020_render", *extra)
            scenario("contrast" + rate, "year2020_contrast", "--rate", rate, *extra)
        scenario("messages", "year2020_messages", out / "contrast128/trace.dem")

    if "demos" in suites:
        for month, demo in (("december", december), ("june", june)):
            scenario(month, "year2020_real", demo, "--long")

    if "extended" in suites:
        for rate in ("64", "128"):
            scenario("http" + rate, "year2019_http", "--rate", rate)
            scenario("plain" + rate, "year2020", "deathmatch", "--rate", rate, "--cfg", out / "cfg", "--plain")
            if "play" not in suites:
                scenario("lan" + rate, "year2020_lan", "--rate", rate)
            for source in ("plain", "lan"):
                scenario("seek-" + source + rate, "year2020", "seek", "--plain", "--rate", rate,
                         "--demo", out / (source + rate) / "trace.dem")
            for case in ("observer", "pings", "wheel", "wheel_dm", "notices" if rate == "64" else "notices_dm"):
                if "play" in suites and case == ("wheel" if rate == "64" else "wheel_dm"):
                    continue
                scenario(case + rate, "year2020_extra", case, "--rate", rate)
        for mode in ("competitive", "deathmatch"):
            name = "legacy-" + mode
            scenario(name, "client", "--practice", mode)
            run("verify-" + name, "go", "run", ".", mode, out / name / (mode + ".dem"), cwd=PANO / "practicecheck")
        for case in ("entities", "feet", "items", "items_dm"):
            scenario("extra-" + case, "year2020_extra", case, "--rate", "64")
        for rate, source in (("64", "extra-items"), ("128", "observer128")):
            scenario("pov" + rate, "year2020", "seek", "--plain", "--rate", rate, "--demo", out / source / "trace.dem")
        for case, rate in (("bot", "128"), ("doors", "64"), ("field", "128"), ("cycle", "64"), ("defuse", "64")):
            scenario(case + "-2019", "year2019", case, "--rate", rate)

    if not args.list:
        print(f"Passed {len(names)} checks. Logs and private recordings in {out}")


if __name__ == "__main__":
    main()
