#!/usr/bin/env python3
"""Runs the finished mods inside the finished OrBeats plugin on this computer: `python3 test.py`. Needs a built OrBeats checkout next to this folder.

It checks that the index fits the files, that every method and field exists once in the game (when OrBeats' private/game-names.txt is there), and that
each hook can be called with every option.
"""
import collections, itertools, json, os, re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
NEEDS_GAME = {"developer-tools", "replays", "tv-camera", "leaderboards", "saber-offset", "intro-skip", "bail-out", "counters", "trick-saber"}  # Their hooks read the game's objects. Their own tests are in tests/ or in OrBeats' simulated game; here they are only started and stopped.
MAP_MODS = {"noodle-extensions", "chroma", "mapping-extensions"}  # These find the game's functions themselves, so they are started on their own.
PLUGIN = Path(os.environ.get("ORBEATS", ROOT.parent / "Orbeats")) / "plugin"


def game_names():
    have, fields, c = collections.Counter(), set(), None
    for line in (PLUGIN.parent / "private/game-names.txt").read_text(errors="replace").splitlines():
        if line.startswith("class "):
            c = line.split()[1]
        elif m := re.match(r"  M (0x\w+) .*?([\w.<>|]+)\((.*)\)", line):
            depth, n = 0, 1 if m[3] else 0
            for x in m[3]:
                depth += (x in "<[") - (x in ">]")
                n += x == "," and not depth
            if not re.search(r"\bT\b", line):
                have[c, m[2], str(n)] += 1
        elif m := re.match(r"  F \w+ .* (\S+?)( static)?$", line):
            fields.add((c, m[1]))
    return have, fields


def main():
    subprocess.run([sys.executable, ROOT / "build.py", "--check"], check=True)
    assert (ROOT / "sdk/orbeats_mod.h").read_bytes() == (PLUGIN / "include/orbeats_mod.h").read_bytes(), "sdk/orbeats_mod.h is not the one of OrBeats"
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        subprocess.run([sys.executable, ROOT / "build.py", "--check"], check=True, env={**os.environ, "KEEP": folder}, stdout=subprocess.DEVNULL)
        subprocess.run(["clang++", "-std=c++17", "-O1", "-g", "-mstackrealign", f"-I{PLUGIN}/include", f"-I{PLUGIN}/tests/native/sdk", PLUGIN / "tests/run_plugin.cpp", "-o", work / "run", "-lpthread",
                        "-ldl"], check=True)
        for source in sorted((ROOT / "tests").glob("*.c")):  # What can be tested without a game.
            subprocess.run(["clang", "-std=gnu11", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-Wno-missing-braces",
                            "-I", ROOT / "tests", "-I", ROOT / "sdk", source, "-lm", "-lpthread", "-o", work / "part"], check=True)
            result = subprocess.run([work / "part"], cwd=work, check=True, stdout=subprocess.PIPE, text=True)
            print(f"{source.stem}: {result.stdout.strip()}")
        mods, methods, options, fields = [], set(), {}, set()
        for path in sorted((ROOT / "mods").iterdir()):
            code = (path / "mod.c").read_text()
            for name, value in re.findall(r'^#define (\w+) ("[\w./]+")$', code, re.M):
                code = re.sub(rf'(?<!")\b{name}\b(?!")', value, code)
            mods.append(path.name)
            methods |= set(re.findall(r'(?:orb->(?:hook|method)\(|bs_(?:hook|method)\(|X\(\w+, )"([^"]+)", "([^"]+)", (\d+)', code))
            fields |= set(re.findall(r'(?:\{ &f_\w+, |X\(\w+, |bs_field\(|orb->field\()"([^"]+)", "([^"]+)"(?: \}|\))', code))
            if path.name in NEEDS_GAME | MAP_MODS:
                continue
            options[path.name] = [(k, 2 if kind == "SWITCH" else rest.count('"') // 2 - 1) for kind, k, rest in re.findall(r"^ORB_(SWITCH|CHOICE)\((\w+), (.*?)\)$", code, re.M | re.S)]
        if (PLUGIN.parent / "private/game-names.txt").exists():
            have, known = game_names()
            assert not [m for m in methods if have[m] != 1] and not fields - known, ([m for m in methods if have[m] != 1], fields - known)
            print(f"{len(methods)} methods and {len(fields)} fields are in the game")
        root = work / "root"
        (root / "data/orbeats/mods").mkdir(parents=True), (root / "data/orbeats/chosen").mkdir()
        (root / "data/orbeats/mods/any.prx").touch(), (work / "functions").touch()
        (root / "data/orbeats/settings.json").write_text('{"mods_page": false, "custom_models": false, "replays": false, "songs": false}')
        nested = {(c, "Nothing", "0") for c, _ in fields if "/" in c}  # The runner knows a nested class from any line that names it.
        (work / "names").write_text("".join(" ".join(m) + "\n" for m in sorted(methods | nested)))
        rounds = max(count for all_ in options.values() for _, count in all_)
        for n in range(rounds):  # Every option gets each of its values once.
            for mod, all_ in options.items():
                (root / f"data/orbeats/chosen/mod-{mod}.txt").write_text("".join(f"{key} {n % count}\n" for key, count in all_))
            done = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "functions", work / "names", *(work / f"{m}.elf" for m in mods if m not in NEEDS_GAME | MAP_MODS)], capture_output=True, text=True)
            log = (root / "data/orbeats/logs/game.txt").read_text()
            assert done.returncode == 0 and "Turned off" not in done.stderr and "no stand-in" not in done.stderr, done.stderr + log
        everything = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "functions", work / "names", *(work / f"{m}.elf" for m in mods if m not in MAP_MODS)], capture_output=True, text=True,
                                    env={**os.environ, "ONLY_START": "1"})
        log = (root / "data/orbeats/logs/game.txt").read_text()
        assert everything.returncode == 0 and "Turned off" not in everything.stderr and "no stand-in" not in everything.stderr, everything.stderr + log
        assert all(re.search(rf"\[{m}\] on, \d+ functions hooked", log) for m in mods if m not in MAP_MODS), log
        sys.path.insert(0, str(ROOT / "map-mods"))
        from known import stand_in
        names, functions = stand_in()
        (work / "map-names").write_text(names), (work / "map-functions").write_text(functions)
        maps = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "map-functions", work / "map-names", *(work / f"{m}.elf" for m in sorted(MAP_MODS))], capture_output=True, text=True)
        log = (root / "data/orbeats/logs/game.txt").read_text()
        assert maps.returncode == 0 and "41 functions, 41 of them reached" in maps.stderr and "Turned off" not in maps.stderr and log.count("41 functions hooked") == 1, maps.stderr + log
        print(f"all {len(mods)} mods start and stop")
        print(re.search(r"hooks of mods: \d+", done.stderr)[0], f"in {rounds} rounds:", "all good")


if __name__ == "__main__":
    main()
