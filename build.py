#!/usr/bin/env python3
"""Builds the mods and writes index.json, which the OrBeats app reads: `python3 build.py`, or `python3 build.py --check` to only compare.

ORBEATS_SDK is the folder of the OpenOrbis toolchain. Without it, the one of an OrBeats checkout next to this folder is used.
A file in dist/ is never changed once its version is out: raise the version in mod.json for every change.
"""
import hashlib, json, os, re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SDK = Path(os.environ.get("ORBEATS_SDK", ROOT.parent / "Orbeats/.tools/openorbis/OpenOrbis/PS4Toolchain"))
NEEDS = "0.10.0"  # The first OrBeats that understands sdk/orbeats_mod.h.


def build(folder, about, out, work):
    source, obj, elf = folder / "mod.c", f"{folder.name}.o", f"{folder.name}.elf"  # Relative names: some of them end up in the file.
    subprocess.run(["clang", "--target=x86_64-pc-freebsd12-elf", "-mstackrealign", "-fPIC", "-funwind-tables", "-O2", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-fvisibility=hidden",
                    "-isysroot", SDK, "-isystem", SDK / "include", "-I", ROOT / "sdk", "-Wno-missing-braces", "-Wno-missing-field-initializers", "-ffile-prefix-map=" + str(ROOT) + "=.", f'-DMOD_ID="{folder.name}"', f'-DMOD_VERSION="{about["version"]}"', "-c", source, "-o", obj], check=True, cwd=work)
    subprocess.run(["ld.lld", "-m", "elf_x86_64", "-pie", "-e", "_init", "--script", ROOT / "sdk/link.x", "--eh-frame-hdr", f"-L{SDK}/lib", SDK / "lib/crtprx.o", obj,
                    *("-l" + name for name in about.get("libraries", [])), "-lSceLibcInternal", "-lkernel", "-o", elf], check=True, cwd=work)
    subprocess.run([SDK / "bin/linux/create-fself", f"-in={elf}", f"-out={folder.name}.oelf", f"--lib={out.name}", "--paid", "0x3800000000000011"], check=True, stdout=subprocess.DEVNULL, cwd=work,
                   env={**os.environ, "OO_PS4_TOOLCHAIN": str(SDK), "DOTNET_SYSTEM_GLOBALIZATION_INVARIANT": "1"})


def main(check):
    rows = []
    keep = Path(os.environ["KEEP"]) if "KEEP" in os.environ else None  # Where the .elf files go, for OrBeats' own tests.
    with tempfile.TemporaryDirectory() as temporary:
        work = keep or Path(temporary)
        for folder in sorted(p for p in (ROOT / "mods").iterdir() if (p / "mod.json").exists()):
            about = json.loads((folder / "mod.json").read_text())
            assert re.fullmatch(r"[a-z0-9-]{1,32}", folder.name) and re.fullmatch(r"\d+\.\d+\.\d+", about["version"]), folder.name
            assert f'ORB_MOD("{about["name"]}",' in (folder / "mod.c").read_text(), f"{folder.name}: another name in mod.c"
            made = work / f"{folder.name}.prx"
            build(folder, about, made, work)
            out, data = ROOT / f"dist/{folder.name}-{about['version']}.prx", made.read_bytes()
            if not out.exists():
                assert not check, f"{out.name} is missing"
                out.write_bytes(data)
            elif out.read_bytes() != data:
                sys.exit(f"{folder.name}: the code has changed since {about['version']}. Raise the version in mod.json.")
            picture = f"pictures/{folder.name}.png"
            assert (ROOT / picture).exists(), f"{picture} is missing"
            rows.append({"id": folder.name, **{k: v for k, v in about.items() if k != "libraries"}, "game": "CUSA12878 2.04", "orbeats": about.get("orbeats", NEEDS), "file": f"dist/{out.name}", "bytes": len(data),
                         "sha256": hashlib.sha256(data).hexdigest(), "picture": picture})
    text = json.dumps({"schema": 1, "mods": rows}, indent=2, ensure_ascii=False) + "\n"
    index = ROOT / "index.json"
    if check:
        assert index.read_text() == text, "index.json is not up to date"
    index.write_text(text)
    print(f"{len(rows)} mods")


if __name__ == "__main__":
    main("--check" in sys.argv)
