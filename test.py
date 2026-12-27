#!/usr/bin/env python3
"""Runs the finished mods inside the finished OrBeats plugin on this computer: `python3 test.py`. Needs a built OrBeats checkout next to this folder.

It checks that the index fits the files, that every method and field exists once in the game (when OrBeats' private/game-names.txt is there), and that
each hook can be called with every option.
"""
import collections, itertools, json, os, re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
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
        mods, methods, options, fields = [], set(), {}, set()
        for path in sorted((ROOT / "mods").iterdir()):
            code = re.sub(r"\bQUALITY\b", '"BeatSaber.Settings.QualitySettings"', (path / "mod.c").read_text())
            mods.append(path.name)
            methods |= set(re.findall(r'orb->(?:hook|method)\("([^"]+)", "([^"]+)", (\d+)', code))
            fields |= set(re.findall(r'\{ &f_\w+, "([^"]+)", "([^"]+)" \}', code))
            options[path.name] = [(k, 2 if kind == "SWITCH" else rest.count('"') // 2 - 1) for kind, k, rest in re.findall(r"^ORB_(SWITCH|CHOICE)\((\w+), (.*?)\)$", code, re.M | re.S)]
        if (PLUGIN.parent / "private/game-names.txt").exists():
            have, known = game_names()
            assert not [m for m in methods if have[m] != 1] and not fields - known, ([m for m in methods if have[m] != 1], fields - known)
            print(f"{len(methods)} methods and {len(fields)} fields are in the game")
        root = work / "root"
        (root / "data/orbeats/mods").mkdir(parents=True), (root / "data/orbeats/chosen").mkdir()
        (root / "data/orbeats/mods/any.prx").touch(), (work / "functions").touch()
        (root / "data/orbeats/settings.json").write_text('{"mods_page": false, "custom_models": false, "replays": false, "songs": false}')
        (work / "names").write_text("".join(" ".join(m) + "\n" for m in sorted(methods)))
        rounds = max(count for all_ in options.values() for _, count in all_)
        for n in range(rounds):  # Every option gets each of its values once.
            for mod, all_ in options.items():
                (root / f"data/orbeats/chosen/mod-{mod}.txt").write_text("".join(f"{key} {n % count}\n" for key, count in all_))
            done = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "functions", work / "names", *(work / f"{m}.elf" for m in mods)], capture_output=True, text=True)
            log = (root / "data/orbeats/logs/game.txt").read_text()
            assert done.returncode == 0 and "Turned off" not in done.stderr and "no stand-in" not in done.stderr, done.stderr + log
        print(re.search(r"hooks of mods: \d+", done.stderr)[0], f"in {rounds} rounds:", "all good")


if __name__ == "__main__":
    main()
