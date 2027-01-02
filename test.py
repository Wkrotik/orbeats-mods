#!/usr/bin/env python3
"""Runs the finished mods inside the finished OrBeats plugin on this computer: `python3 test.py`. Needs a built OrBeats checkout next to this folder.

It checks that the index fits the files, that every method and field exists once in the game (when OrBeats' private/game-names.txt is there), and that
each hook can be called with every option.
"""
import collections, itertools, json, os, re, struct, subprocess, sys, tempfile, zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent
NEEDS_GAME = {"beat-together", "steady-frame-rate", "cover-expander", "custom-sounds", "slice-details", "song-chart-visualizer", "anti-vertigo", "clock", "quick-restart", "nightcore", "hide-packs", "score-percentage", "playlist-manager", "better-song-list", "smoothed-controller", "hit-score-visualizer", "recently-played", "songcore", "mod-settings", "custom-models", "hitsound-tweaqs", "practice-tweaqs", "bomb-qolorer", "developer-tools", "replays", "tv-camera", "leaderboards", "saber-offset", "intro-skip", "counters", "trick-saber", "unicode", "song-downloader", "play-without-vr"}  # Their hooks read the game's objects. Their own tests are in tests/ or in OrBeats' simulated game; here they are only started and stopped.
MAP_MODS = {"noodle-extensions", "chroma", "mapping-extensions"}  # These find the game's functions themselves, so they are started on their own.
PLUGIN = Path(os.environ.get("ORBEATS", ROOT.parent / "Orbeats")) / "plugin"


def values_of(kind, rest):
    """What can be saved for an option: `rest` is what follows its key in the source."""
    if kind == "COLOR":
        return [0, 0xFFFFFF, 0x336699]
    if kind == "NUMBER":
        _, first, last, step, _ = map(int, re.findall(r", (-?\d+)(?=,)", rest))
        return range((last - first) // step + 1)
    return range(2 if kind == "SWITCH" else rest.count('"') // 2 - 1)


def game_names():
    have, fields, classes, c, code, at = collections.Counter(), set(), set(), None, collections.defaultdict(set), {}
    for line in (PLUGIN.parent / "private/game-names.txt").read_text(errors="replace").splitlines():
        if line.startswith("class "):
            c = line.split()[1]
            classes.add(c)
        elif m := re.match(r"  M (0x\w+) .*?([\w.<>|]+)\((.*)\)", line):
            depth, n = 0, 1 if m[3] else 0
            for x in m[3]:
                depth += (x in "<[") - (x in ">]")
                n += x == "," and not depth
            if not re.search(r"\bT\b", line):
                have[c, m[2], str(n)] += 1
            code[int(m[1], 16)].add((c, m[2].split(".")[-1] or m[2])), at.setdefault((c, m[2], str(n)), int(m[1], 16))
        elif m := re.match(r"  F \w+ .* (\S+?)( static)?$", line):
            fields.add((c, m[1]))
    # Then: other methods with the same code, and all methods at an address.
    return have, fields, classes, lambda method: code[at[method]] - {(method[0], method[1].split('.')[-1] or method[1])}, lambda address: code[int(address, 16)]


def clear_pixels(path):
    """The colours of a picture's invisible pixels, or nothing for a picture without any. The game mixes them into the edges when it draws it smaller."""
    data, at, parts = path.read_bytes(), 8, b""
    wide, high, bits, kind = struct.unpack(">IIBB", data[16:26])
    while at < len(data):
        size, name = struct.unpack(">I4s", data[at:at + 8])
        parts += data[at + 8:at + 8 + size] if name == b"IDAT" else b""
        at += size + 12
    if (bits, kind) != (8, 6):
        return set()
    raw, row, out = zlib.decompress(parts), bytes(4 * wide), set()
    for y in range(high):
        how, line = raw[y * (4 * wide + 1)], bytearray(raw[y * (4 * wide + 1) + 1:(y + 1) * (4 * wide + 1)])
        for i in range(4 * wide):
            a, b, c = line[i - 4] if i > 3 else 0, row[i], row[i - 4] if i > 3 else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            line[i] = line[i] + (0, a, b, (a + b) // 2, near)[how] & 255
        row = bytes(line)
        out |= {row[i:i + 3] for i in range(0, 4 * wide, 4) if not row[i + 3]}
    return out


# Variables that may hold an object of the game without BS_KEEP(), and why that is no danger.
UNKEPT = {
    "custom-models": {"nodes": "used at once", "g_last_lights": "only compared", "shader": "a handle of its own", "g_model": "a handle for each object", "g_lights": "a handle of its own", "g_menu_lights": "a handle of its own"},
    "beat-together": {"g_stock": "keep()", "g_other": "a handle of its own", "cover": "keep()", "no_notes": "keep()", "playing": "keep()", "away": "keep()", "wants": "keep()"},
    "better-song-list": {"g_key": "used at once", "g_spare": "used at once"},
    "clock": {"g_menu": "by its parts", "g_song": "by its parts"},
    "custom-sounds": {"g_sound": "a handle for each clip"},
    "counters": {"k_map": "a class"},
    "developer-tools": {"g_hand": "a handle for each"},
    "intro-skip": {"k_map": "a class", "k_note": "a class", "first": "only compared", "second": "only compared"},
    "leaderboards": {"g_view": "a handle of its own", "made": "a handle for each"},
    "play-without-vr": {"driver": "only compared"},
    "playlist-manager": {"g_list": "a handle for each pack", "before": "only compared"},
    "quick-restart": {"k_helper": "a class"},
    "recently-played": {"g_hidden": "only compared", "wide": "only compared"},
    "saber-offset": {"g_seen": "only compared"},
    "smoothed-controller": {"g_seen": "only compared"},
    "songcore": {"g_entry": "pictures that stay", "spare": "pictures that stay", "g_extra_mode": "hold()"},
    "unicode": {"g_font": "kept as g_asset"},
    "tv-camera": {"g_camera": "only compared", "g_self": "only compared", "g_root": "only compared", "g_song": "a handle of its own", "g_menu": "a handle of its own"},
    "song-downloader": {"g_shown": "only compared"},
}


def remembered(folder):
    """The names of all static variables of a mod that can hold an object of the game and are not kept with BS_KEEP(), keep() or hold()."""
    code, found = "".join(path.read_text() for path in sorted(folder.glob("*.[ch]"))), set()
    for match in re.finditer(r"^[ \t]*static ((?:struct\s*\w*\s*\{(?:[^{}]|\{[^{}]*\})*\}|struct \w+|void \*)[^;=()]*)(?:=[^;]*)?;", code, re.M):
        kind, holds = re.match(r"struct (\w+)(?! *\{)", match[1]), re.search(r"void \*(?!\()", match[1])
        if kind and not holds:
            body = re.search(r"struct " + kind[1] + r"\s*\{((?:[^{}]|\{[^{}]*\})*)\}", code)
            holds = kind[1] == "screen" or body and re.search(r"void \*(?!\()", body[1])
        names = re.findall(r"(\w+)\s*(?:\[[^\]]*\])*\s*(?=,|$)", re.sub(r"\{.*\}", "", match[1], flags=re.S)) if holds else []
        found |= {name for name in names if not re.search(r"(?:BS_KEEP|keep|hold)\((?:&|\(void \*\)&)?" + name + r"\b", code)}
    return found


def wrong_methods(code):
    """Hooks that use their last argument, the method, for more than handing it on to the original. Only calls through an interface set it."""
    found = set()
    for hook in re.finditer(r"^static [^\n;]*?\b(hk_\w+)\(([^)]*)\)\s*\{", code, re.M):
        name, depth, end = re.findall(r"\w+", hook[2])[-1], 1, hook.end()
        if name != "method":
            continue
        while depth and end < len(code):
            depth += (code[end] == "{") - (code[end] == "}")
            end += 1
        body = re.sub(r"//[^\n]*", "", code[hook.end():end]).replace("(void)method", "")
        if re.search(r"\bmethod\b", re.sub(r"\bo_\w+\([^;]*?\bmethod\)", "", body)):
            found.add(hook[1])
    return found


def main():
    subprocess.run([sys.executable, ROOT / "build.py", "--check"], check=True)
    assert (ROOT / "sdk/orbeats_mod.h").read_bytes() == (PLUGIN / "include/orbeats_mod.h").read_bytes(), "sdk/orbeats_mod.h is not the one of OrBeats"
    assert (ROOT / "mods/custom-models/bsm.h").read_bytes() == (PLUGIN.parent / "app/core/bsm.h").read_bytes(), "OrBeats writes other model files than Custom Models reads"
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        subprocess.run([sys.executable, ROOT / "build.py", "--check"], check=True, env={**os.environ, "KEEP": folder}, stdout=subprocess.DEVNULL)
        subprocess.run(["clang++", "-std=c++17", "-O1", "-g", "-mstackrealign", f"-I{PLUGIN}/include", f"-I{ROOT}/mods/songcore/songs", f"-I{PLUGIN}/tests/native/sdk", PLUGIN / "tests/run_plugin.cpp", "-o", work / "run", "-lpthread",
                        "-ldl"], check=True)
        subprocess.run(["clang++", "-std=c++20", "-O2", "-Wall", "-Werror", ROOT / "quest/controller_test.cpp", ROOT / "quest/legacy.cpp", ROOT / "quest/gradient.cpp", "-o", work / "controller"], check=True)
        subprocess.run([work / "controller"], check=True)  # The imported Quest code in the mods against the same code with the full C++ library.
        def part(source):  # What can be tested without a game. Each one has a folder of its own.
            own = work / f"part-{source.stem}"
            own.mkdir()
            subprocess.run(["clang", "-std=gnu11", "-g", "-fsanitize=address,undefined", "-fno-sanitize=function", "-fno-sanitize-recover=all", "-Wno-missing-braces",
                            "-I", ROOT / "tests", "-I", ROOT / "sdk", "--embed-dir=" + str(ROOT / "mods" / source.stem.removesuffix("-list")), source, "-lm", "-lpthread", "-o", own / "part"], check=True)
            result = subprocess.run([own / "part"], cwd=own, check=True, stdout=subprocess.PIPE, text=True)
            return f"{source.stem}: {result.stdout.strip()}"
        with ThreadPoolExecutor(4) as pool:
            print(*pool.map(part, sorted((ROOT / "tests").glob("*.c"))), sep="\n")
        sys.path.insert(0, str(ROOT / "tests"))
        import song_downloader
        print("song-downloader:", song_downloader.check(work / "song-downloader.elf", PLUGIN.parent, work / "downloader"))
        icons = {(path.parent / name).resolve() for path in (ROOT / "mods").glob("*/*.[ch]") for name in re.findall(r'#embed "([^"]+\.png)"', path.read_text())}
        dark = [str(p) for p in icons if p.parent.name != "icons" and clear_pixels(p) == {b"\0\0\0"}]  # icons/ is from Quest's SongCore.
        assert len(icons) > 20 and not dark, f"white icons get dark edges when the game draws them smaller: {dark}"
        lost = {path.name: names for path in sorted((ROOT / "mods").iterdir()) if (names := remembered(path) ^ set(UNKEPT.get(path.name, {})))}
        assert not lost, f"BS_KEEP() is missing, or UNKEPT in test.py names what is no longer there: {lost}"
        assert wrong_methods("static void hk_a(void *self, BsMethod *method) { o_a(self, method); done(method, 1); }") == {"hk_a"}
        assert not wrong_methods("static void hk_a(void *self, BsMethod *method) { if (x) { o_a(f(self), method); } }")
        wrong = {path.parent.name: names for path in sorted((ROOT / "mods").glob("*/mod.c")) if (names := wrong_methods(path.read_text()))}
        assert wrong == {"better-song-list": {"hk_set"}}, f"a hook relies on the method it is given: {wrong}"  # That one keeps it for the original.
        mods, methods, hooks, options, fields, classes = [], set(), set(), {}, set(), set()
        for path in sorted((ROOT / "mods").iterdir()):
            code = (path / "mod.c").read_text()
            for header in sorted(path.glob("*.h")):  # Its own ones, and the pages of the SDK.
                code += header.read_text()
            if "orbeats_screen.h" in code:
                code += (ROOT / "sdk/orbeats_screen.h").read_text()  # It includes the next one.
            if "orbeats_field.h" in code:
                code += (ROOT / "sdk/orbeats_field.h").read_text()
            if "orbeats_ui.h" in code:
                code += (ROOT / "sdk/orbeats_ui.h").read_text()
            if "orbeats_player.h" in code:
                code += (ROOT / "sdk/orbeats_player.h").read_text()
            if "orbeats_room.h" in code:
                code += (ROOT / "sdk/orbeats_room.h").read_text()
            if path.name in MAP_MODS:
                code += (ROOT / "map-mods/mod.h").read_text()
            for name, value in re.findall(r'^#define (\w+) ("[\w./<>`]+")$', code, re.M):
                code = re.sub(rf'(?<!")\b{name}\b(?!")', value, code)
            mods.append(path.name)
            methods |= set(re.findall(r'(?:orb->(?:hook|method)\(|bs_(?:hook|method)\(|X\(\w+, )"([^"]+)", "([^"]+)", (\d+)', code))
            hooks |= set(re.findall(r'(?:orb->|bs_)hook\("([^"]+)", "([^"]+)", (\d+)', code))
            fields |= set(re.findall(r'(?:\{ &f_\w+, |X\(\w+, |bs_field\(|orb->field\()"([^"]+)", "([^"]+)"(?: \}|\))', code))
            classes |= set(re.findall(r'(?:bs_class\(|orb->class_named\(|\bX\(\w+, )"([A-Z][\w./<>`]+)"\)', code))
            if path.name in NEEDS_GAME | MAP_MODS:
                continue
            options[path.name] = [(k, values_of(kind, rest)) for kind, k, rest in re.findall(r"^ORB_(SWITCH|CHOICE|NUMBER|COLOR)\((\w+), (.*?)\)$", code, re.M | re.S)]
        if (PLUGIN.parent / "private/game-names.txt").exists():
            have, known, all_classes, twins, code_at = game_names()
            methods, hooks = ({m for m in some if not m[0].startswith("System.Net.")} for some in (methods, hooks))  # The list of names leaves the libraries out.
            assert not [m for m in methods if have[m] != 1] and not fields - known, ([m for m in methods if have[m] != 1], fields - known)
            assert not (gone := {c for c in classes if c not in all_classes and not c.startswith(("System.", "UnityEngine."))}), gone
            # Methods with the same code are one in the game, so a hook for one of them is called for all, with other objects.
            assert not (shared := {" ".join(m): twins(m) for m in hooks if twins(m)}), shared
            engine = (ROOT / "map-mods/engine.c").read_text()
            targets = dict(re.findall(r'\[(T_\w+)\]\s*=\s*\{\s*"[^"]+",\s*(0x\w+)', engine + (ROOT / "map-mods/customdata_targets.h").read_text()))
            detours = set(re.findall(r"\bT_\w+", engine[engine.index("} HOOKS[] = {"):].split("};")[0]))
            assert not (unknown := detours - set(targets)), unknown
            assert not (shared := {t: code_at(targets[t]) for t in detours if len(code_at(targets[t])) > 1}), shared
            print(f"{len(hooks) + len(detours)} hooked functions are used by nothing else in the game")
            print(f"{len(methods)} methods, {len(fields)} fields and {len(classes)} classes are in the game")
        root = work / "root"
        (root / "data/orbeats/mods").mkdir(parents=True), (root / "data/orbeats/chosen").mkdir()
        (root / "data/orbeats/mods/any.prx").touch(), (work / "functions").touch()
        nested = {(c, "Nothing", "0") for c in {c for c, _ in fields} | classes if "/" in c}  # The runner knows a nested class from any line that names it.
        (work / "names").write_text("".join(" ".join(m) + "\n" for m in sorted(methods | nested)))
        rounds = max(len(values) for all_ in options.values() for _, values in all_)
        for n in range(rounds):  # Every option gets each of its values once.
            for mod, all_ in options.items():
                (root / f"data/orbeats/chosen/mod-{mod}.txt").write_text("".join(f"{key} {values[n % len(values)]}\n" for key, values in all_))
            done = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "functions", work / "names", *(work / f"{m}.elf" for m in mods if m not in NEEDS_GAME | MAP_MODS)], capture_output=True, text=True)
            log = (root / "data/orbeats/logs/game.txt").read_text()
            assert done.returncode == 0 and "Turned off" not in done.stderr and "no stand-in" not in done.stderr, done.stderr + log
        everything = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "functions", work / "names", *(work / f"{m}.elf" for m in mods if m not in MAP_MODS)], capture_output=True, text=True,
                                    env={**os.environ, "ONLY_START": "1"})
        log = (root / "data/orbeats/logs/game.txt").read_text()
        assert everything.returncode == 0 and "Turned off" not in everything.stderr and "no stand-in" not in everything.stderr, everything.stderr + log
        assert all(re.search(rf"\[{m}\] on, \d+ functions hooked", log) for m in mods if m not in MAP_MODS), log
        assert not re.search("too many (?:mods|hooks)|is left out|no room for", log), log
        sys.path.insert(0, str(ROOT / "map-mods"))
        from known import stand_in
        names, functions = stand_in()
        names += "".join(line for line in {f"{cls} {method} {count}\n" for cls, method, count in re.findall(r'orb->(?:hook|method)\("(\w+)", "([\w.]+)", (\d+)', (ROOT / "map-mods/mod.h").read_text())} if line not in names)
        (work / "map-names").write_text(names), (work / "map-functions").write_text(functions)
        maps = subprocess.run([work / "run", PLUGIN / "build/orbeats.elf", root, "shifted", work / "map-functions", work / "map-names", *(work / f"{m}.elf" for m in sorted(MAP_MODS))], capture_output=True, text=True)
        log = (root / "data/orbeats/logs/game.txt").read_text()
        assert maps.returncode == 0 and "41 functions, 41 of them reached" in maps.stderr and "Turned off" not in maps.stderr and log.count("41 functions hooked") == 1, maps.stderr + log
        by_name = len(re.findall(r'orb->hook\("', (ROOT / "map-mods/mod.h").read_text()))
        assert f"add-ons: {by_name} functions" in maps.stderr, maps.stderr
        assert "unavailable" not in log and "not seen" not in log, log
        print(f"all {len(mods)} mods start and stop")
        print(re.search(r"hooks of mods: \d+", done.stderr)[0], f"in {rounds} rounds:", "all good")


if __name__ == "__main__":
    main()
