#!/usr/bin/env python3
"""Builds the mods and writes index.json, which the OrBeats app reads: `python3 build.py`, or `python3 build.py --check` to only compare.

ORBEATS is a checkout of OrBeats, whose code for maps is used by Song Downloader. Without it, the one next to this folder is taken.
ORBEATS_SDK is the folder of the OpenOrbis toolchain. Without it, the one in that checkout is used.
A file in dist/ is never changed once its version is out: raise the version in mod.json for every change.
"""
import hashlib, json, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent
ORBEATS = Path(os.environ.get("ORBEATS", ROOT.parent / "Orbeats")).resolve()
SDK = Path(os.environ.get("ORBEATS_SDK", ORBEATS / ".tools/openorbis/OpenOrbis/PS4Toolchain"))
NEEDS = "0.10.0"  # The first OrBeats that understands sdk/orbeats_mod.h.


# From OrBeats Manager, so that a map becomes the same files as there.
CONVERTER = """adapt audio beatsaver bundle charts check clock home http image importer json library map_mods mods parallel plugin_list rules settings song_details util""".split()
# The number functions of the toolkit's C library, which the Manager uses as well. The rest of that library must not run inside a game: it has its own idea of threads.
NUMBERS = """snprintf vsnprintf vfprintf fwrite __towrite sscanf vsscanf vfscanf __toread __uflow shgetc floatscan intscan strtod strtol atoi isdigit islower isspace isxdigit tolower strchrnul strcspn
    strpbrk qsort __fpclassifyl __signbitl copysignl fabs fabsl floor fmod fmodl frexpl ldexp scalbn scalbnl roundf lroundf sin cos __sin __cos __rem_pio2 __rem_pio2_large exp exp_data log log_data pow pow_data
    __math_divzero __math_invalid __math_oflow __math_uflow __math_xflow""".split()


def number_objects(work):
    """The files in lib/libc.a, which is a Unix archive: a header of 60 bytes before each, and long names in a table."""
    data, at, names, found = (SDK / "lib/libc.a").read_bytes(), 8, b"", {}
    while at + 60 <= len(data):
        name, size = data[at:at + 16].strip().decode(), int(data[at + 48:at + 58])
        body = data[at + 60:at + 60 + size]
        if name == "//":
            names = body
        elif name[1:].isdigit():
            name = names[int(name[1:]):].split(b"/\n")[0].decode()
        found[name.rstrip("/").rsplit(".", 1)[0]] = body
        at += 60 + size + size % 2
    for name in NUMBERS:
        (work / f"musl-{name}.o").write_bytes(found[name])
    return [f"musl-{name}.o" for name in NUMBERS]


def build_downloader(folder, work):
    mbed = ORBEATS / ".tools/mbedtls-3.6.8"
    common = ["--target=x86_64-pc-freebsd12-elf", "-mstackrealign", "-fPIC", "-funwind-tables", "-mno-red-zone", "-ffunction-sections", "-fdata-sections", "-O2",
        "-march=btver2", "-ffp-contract=off", "-fvisibility=hidden", "-isysroot", SDK, "-D__PS4__", "-D_BSD_SOURCE", "-DORBEATS_PS4", "-I", folder, "-I", ORBEATS / "app/core", "-isystem", ORBEATS / "app/third_party",
        "-isystem", ORBEATS / "plugin", "-isystem", mbed / "include", '-DMBEDTLS_CONFIG_FILE="tls_config.h"', "-DMBEDTLS_TEST_SW_INET_PTON", '-DAPP_VERSION="game"', "-DMINIZ_NO_STDIO", "-DMINIZ_NO_TIME",
        "-DMINIZ_NO_ZLIB_COMPATIBLE_NAMES", f"-ffile-prefix-map={ROOT}=.", f"-ffile-prefix-map={ORBEATS}=OrBeats"]
    own = [folder / "engine.cpp", folder / "find.cpp", folder / "platform.cpp", folder / "runtime.c"]
    theirs = [ORBEATS / f"app/core/{name}.cpp" for name in CONVERTER] + [ORBEATS / "app/third_party" / name for name in ("build.c", "miniz.c")] + sorted((mbed / "library").glob("*.c"))

    def compile(source):
        out = f"{folder.name}-{source.name}.o"
        strict = ["-Wall", "-Wextra", "-Werror"] if source in own else ["-w"]
        language = ["clang++", "-std=c++17", "-nostdinc++", "-isystem", SDK / "include/c++/v1", "-fno-threadsafe-statics"] if source.suffix == ".cpp" else ["clang", "-std=gnu11", "--embed-dir=" + str(ORBEATS / "app/assets")]
        subprocess.run([*language, *common, "-isystem", SDK / "include", *strict, "-c", source, "-o", out], check=True, cwd=work)
        return out
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        return [*pool.map(compile, own + theirs), "--start-lib", *number_objects(work), "--end-lib", "--gc-sections", "-u", "orbeats_mod_v1", "-u", "orbeats_maps_v1", "--version-script", ROOT / "sdk/link-cpp.map", "--exclude-libs", "ALL", "-lc++", "-lclang_rt.builtins-x86_64"]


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
    script = "link.x"
    if folder.name == "song-downloader":
        objects += build_downloader(folder, work)
        script = "link-cpp.x"
    subprocess.run(["ld.lld", "-m", "elf_x86_64", "-pie", "-e", "_init", "--script", ROOT / "sdk" / script, "--eh-frame-hdr", f"-L{SDK}/lib", SDK / "lib/crtprx.o", *objects,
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
