# Mods for OrBeats

Mods for Beat Saber on the PS4 (CUSA12878, version 2.04). [OrBeats](https://github.com/Wkrotik/OrBeats) shows them under **Mods → Browse**, installs them on
the PS4 and starts them with the game. Their options are on the **Mods** page left of the game's main menu.

| Mod | What it does | Based on |
|---|---|---|
| Performance | Resolution, reflections, anti-aliasing, glow and smoke, and the frame rate of every song in the log | – |
| Tweaks | Leaves out debris, burn marks, sparks, explosions, score numbers, saber clashes and beat lines | [Tweaks55](https://github.com/kinsi55/BeatSaber_Tweaks55) by Kinsi (MIT) |
| Jump Distance | How early notes come, by reaction time or distance | [JDFixer for Quest](https://github.com/Metalit/QuestJDFixer) by Metalit (GPL-3.0) |

Mods for PC and Quest don't run on the PS4. Each one here was written again for it.

## Make a mod

A mod is one folder in `mods/` with `mod.c` and `mod.json`, and a picture in `pictures/` (PNG, 512 x 512). `sdk/orbeats_mod.h` is all it needs and has an
example at the top. Build it with clang, lld and the OpenOrbis toolchain; next to an OrBeats checkout that is only:

```
python3 build.py   # builds dist/ and index.json
python3 test.py    # runs the finished mods in the finished OrBeats plugin on this computer
```

- The names of the game's classes, methods and fields are the same as on PC. A hook gets the arguments of the game's method, then `method`.
- Never do anything outside `start()` and hooks. Return false from `start()` when something is missing.
- A mod must not change scores or charts, contain files of the game, or go online.
- Every change needs a new version in `mod.json`: the files of a version never change.
- Use only code whose licence allows it, and name where it comes from in `origin`.

OrBeats checks every download against the SHA-256 in `index.json`. The code here is GPL-3.0-only; `mods/tweaks/LICENSE.tweaks55` has the licence of Tweaks55.
