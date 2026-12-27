"""What the mods for maps look for in the game, as text for OrBeats' plugin/tests/run_plugin.cpp: every address and offset is compared with the game's own names."""
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent


def full(name):  # The first part is a namespace for a few of them; what follows the class is nested in it.
    parts = name.split(".")
    n = 2 if re.match("Beatmap(DataLoader|SaveData)Version", name) else 1
    return "/".join([".".join(parts[:n]), *parts[n:]])


def stand_in(change_last=False):
    """The names, and the first bytes of the functions. change_last: one function begins differently, as in another version of the game."""
    source = "".join((HERE / name).read_text() for name in ("engine.c", "customdata_targets.h"))
    fields = re.findall(r'^FIELD\(\w+, "([^"]+)", "([^"]+)", (\w+), (\w+)\)', (HERE / "fields.h").read_text(), re.M)
    methods = re.findall(r'\[T_\w+\]\s*=\s*\{\s*"[^"]*",\s*0x([0-9A-F]+),[\s\\]*"[^"]*",\s*\d+,[\s\\]*"([^"$]+)\$\$([^"]+)",\s*(\d+)', source)
    code = re.findall(r'\[T_\w+\] = \{ "[^"]*", 0x([0-9A-F]+),[\s\\]*"((?:\\x[0-9a-f]{2})+)"', source)
    assert len(fields) > 200 and len(methods) == 47 and len(code) == 43
    if change_last:
        code[-1] = (code[-1][0], code[-1][1].replace("\\x55", "\\x54", 1))
    lines = ["Nothing Nothing 0"] + [f"@field {full(c)} {name} {int(offset, 16) + 16 * (flag == 'FLD_INSIDE')}" for c, name, offset, flag in fields]
    for rva, c, name, order in methods:
        lines += [f"@code {full(c)} {name} 0 0"] * int(order) + [f"@code {full(c)} {name} 0 {rva}"]
    return "\n".join(lines) + "\n", "".join(f"{rva} {text.replace(chr(92) + 'x', '')}\n" for rva, text in code)
