#!/usr/bin/env python3
"""Builds the mods and writes index.json, which the OrBeats app reads: `python3 build.py`, or `python3 build.py --check` to only compare.

ORBEATS_SDK is the folder of the OpenOrbis toolchain. Without it, the one of an OrBeats checkout next to this folder is used.
A file in dist/ is never changed once its version is out: raise the version in mod.json for every change.
"""
import hashlib, json, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SDK = Path(os.environ.get("ORBEATS_SDK", ROOT.parent / "Orbeats/.tools/openorbis/OpenOrbis/PS4Toolchain"))
NEEDS = "0.10.0"  # The first OrBeats that understands sdk/orbeats_mod.h.


def build(folder, about, out, work):
    source, obj, elf = folder / "mod.c", f"{folder.name}.o", f"{folder.name}.elf"  # Relative names: some of them end up in the file.
    subprocess.run(["clang", "--target=x86_64-pc-freebsd12-elf", "-mstackrealign", "-fPIC", "-funwind-tables", "-O2", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-fvisibility=hidden",
                    "-isysroot", SDK, "-isystem", SDK / "include", "-I", ROOT / "sdk", "--embed-dir=" + str(folder), "-Wno-missing-braces", "-Wno-missing-field-initializers", "-ffile-prefix-map=" + str(ROOT) + "=.", f'-DMOD_ID="{folder.name}"', f'-DMOD_VERSION="{about["version"]}"', "-c", source, "-o", obj], check=True, cwd=work)
    objects = [obj]
    if folder.name in {'mapping-extensions', 'noodle-extensions', 'chroma'}:
        # Freestanding Quest units: no libc++, exceptions, RTTI or runtime initialization in the PRX.
        for unit in ('legacy', 'gradient', 'mapping'):
            target = f'{folder.name}-{unit}.o'
            subprocess.run(['clang++', '--target=x86_64-pc-freebsd12-elf', '-mstackrealign', '-fPIC', '-O2', '-std=c++17',
                            '-ffreestanding', '-fno-exceptions', '-fno-rtti', '-fvisibility=hidden', '-Wall', '-Wextra', '-Werror',
                            '-Wglobal-constructors', '-Wexit-time-destructors', '-nostdinc++', '-isysroot', SDK,
                            '-ffile-prefix-map=' + str(ROOT) + '=.', '-c', ROOT / f'quest/{unit}.cpp', '-o', target], check=True, cwd=work)
            objects.append(target)
    if folder.name == 'songcore':  # The songs, in C++ as in the plugin they come from.
        subprocess.run(['clang++', '--target=x86_64-pc-freebsd12-elf', '-mstackrealign', '-fPIC', '-funwind-tables', '-O2', '-std=c++17', '-fvisibility=hidden', '-Wall', '-Wextra', '-Werror',
                        '-isysroot', SDK, '-isystem', SDK / 'include/c++/v1', '-isystem', SDK / 'include', '-I', ROOT / 'sdk', '-I', folder / 'songs', '-DORBEATS_PS4',
                        '-ffile-prefix-map=' + str(ROOT) + '=.', '-c', folder / 'songs.cpp', '-o', 'songcore-songs.o'], check=True, cwd=work)
        objects.append('songcore-songs.o')
    subprocess.run(["ld.lld", "-m", "elf_x86_64", "-pie", "-e", "_init", "--script", ROOT / "sdk/link.x", "--eh-frame-hdr", f"-L{SDK}/lib", SDK / "lib/crtprx.o", *objects,
                    *("-l" + name for name in about.get("libraries", [])), "-lSceLibcInternal", "-lkernel", "-o", elf], check=True, cwd=work)
    subprocess.run([SDK / "bin/linux/create-fself", f"-in={elf}", f"-out={folder.name}.oelf", f"--lib={out.name}", "--paid", "0x3800000000000011"], check=True, stdout=subprocess.DEVNULL, cwd=work,
                   env={**os.environ, "OO_PS4_TOOLCHAIN": str(SDK), "DOTNET_SYSTEM_GLOBALIZATION_INVARIANT": "1"})


def validate_dependencies(rows):
    by_id = {m['id']: m for m in rows}
    def version(value):
        assert isinstance(value, str) and re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', value), value
        return tuple(map(int, value.split('.')))
    checked = set()
    def visit(key, path):
        assert key not in path and len(path) < 32, f'bad dependency path: {path + [key]}'
        if key in checked:
            return
        mod = by_id[key]
        for field in ('provides', 'conflicts'):
            names = mod.get(field, [])
            assert isinstance(names, list) and len(names) <= 32, key
            assert all(isinstance(n, str) and len(n) <= 64 and re.fullmatch(r'[a-z0-9-]+(?:\.[a-z0-9-]+)*', n) for n in names), key
            assert len(set(names)) == len(names), key
            if names:
                assert version(mod['orbeats']) >= (0, 18, 0), f'{key}: capabilities need OrBeats 0.18.0'
        deps = mod.get('dependencies', {})
        assert isinstance(deps, dict) and len(deps) <= 32, key
        if deps:
            assert version(mod['orbeats']) >= (0, 16, 0), f'{key}: dependencies need OrBeats 0.16.0'
        for dep, minimum in deps.items():
            assert dep in by_id and version(by_id[dep]['version']) >= version(minimum), f'{key} needs {dep} {minimum}'
            visit(dep, path + [key])
        checked.add(key)
    for key in by_id:
        visit(key, [])


def main(check):
    rows = []
    keep = Path(os.environ["KEEP"]) if "KEEP" in os.environ else None  # Where the .elf files go, for OrBeats' own tests.
    with tempfile.TemporaryDirectory() as temporary:
        work = keep or Path(temporary)
        folders = sorted(p for p in (ROOT / "mods").iterdir() if (p / "mod.json").exists())
        with ThreadPoolExecutor(6) as pool:
            list(pool.map(lambda folder: build(folder, json.loads((folder / "mod.json").read_text()), work / f"{folder.name}.prx", work), folders))
        for folder in folders:
            about = json.loads((folder / "mod.json").read_text())
            assert re.fullmatch(r"[a-z0-9-]{1,32}", folder.name) and re.fullmatch(r"\d+\.\d+\.\d+", about["version"]), folder.name
            assert f'ORB_MOD("{about["name"]}",' in (folder / "mod.c").read_text(), f"{folder.name}: another name in mod.c"
            if folder.name in {"mapping-extensions", "noodle-extensions", "chroma"}:
                about["component"] = "map-engine"
            made = work / f"{folder.name}.prx"
            out, data = ROOT / f"dist/{folder.name}-{about['version']}.prx", made.read_bytes()
            if not out.exists():
                assert not check, f"{out.name} is missing"
                out.write_bytes(data)
            elif out.read_bytes() != data:
                sys.exit(f"{folder.name}: the code has changed since {about['version']}. Raise the version in mod.json.")
            picture = f"pictures/{folder.name}.png"
            assert (ROOT / picture).exists(), f"{picture} is missing"
            rows.append({"id": folder.name, **{k: v for k, v in about.items() if k != "libraries"}, "game": "CUSA12878 2.04", "orbeats": about.get("orbeats", NEEDS), **({"options": True} if re.search(r"^ORB_(SWITCH|CHOICE)\(|bsmod_settings_v3", (folder / "mod.c").read_text() + ((ROOT / "map-mods/mod.h").read_text() if "map-mods" in (folder / "mod.c").read_text() else ""), re.M) else {}), "file": f"dist/{out.name}", "bytes": len(data),
                         "sha256": hashlib.sha256(data).hexdigest(), "picture": picture})
    validate_dependencies(rows)
    text = json.dumps({"schema": 1, "mods": rows}, indent=2, ensure_ascii=False) + "\n"
    index = ROOT / "index.json"
    if check:
        assert index.read_text() == text, "index.json is not up to date"
    index.write_text(text)
    print(f"{len(rows)} mods")


if __name__ == "__main__":
    main("--check" in sys.argv)
