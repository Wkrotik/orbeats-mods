# Mods for maps

This folder plays maps made for **Noodle Extensions**, **Chroma** and **Mapping Extensions**. It is experimental. Each of the three is a mod of its own in `mods/`, and each
contains all of this code: the first one that starts runs it, and the others only tell it what is allowed as well.

**Known problems on the PS4.** The scenery of many maps does not look as on PC. Somewhere Out There (`1e6ff`) crashed once; the cause is not known. Its pause menu opened far away from the player until 1.4.4. Copied track rings stay where the map puts them and do not turn with the others.

## 1.4.6 — whole stages

- **Large stages were cut off.** A map got 512 copies of scenery at most, and only 1024 objects could follow a track; the rest stayed where the map puts them before it needs them, often far away, and the log did not say so. Somewhere Out There (`1e6ff`) copies 2258 objects and moves 2262, `23f6b` 2065 and 1655, `3bbb0` moves 2870. There is room for 8192 of each now, and the log names what still does not fit. The limit of 512 was a guess against crashes; the crash that it was for came from scripts of copies and is fixed since 1.4.2.
- **Scenery is written only when its track changes** or when it gets another parent, as in the mod (`TransformController`). Before, every object was written in every frame. That cost time, and an object with a place in the world did not go along with its parent.

Tested on the PC with stand-ins for the game; not seen on a PS4 yet. A stage with thousands of objects is also more to draw.

## 1.4.5 — rooms with several players

The notes, walls and note movement of the other players in a room belong to the game. The map mods leave them alone (`of_another`, `hk_OtherNotes`) and forget the song when its clock is gone, because a room has no pause menu to end with. BeatTogether plays maps that require these mods since 1.2.0, when they run. Tested on the PC with stand-ins (`test_room`). On a PS4, a Chroma map ("Spells", `35a0b`) was played in a room with another player on 2026-12-30: all 947 notes matched the file, no errors. Maps that require Noodle Extensions or Mapping Extensions have not been tried in a room yet.

## 1.4.4 — what is around the player

For maps that carry the player away (`AssignPlayerToTrack`; Somewhere Out There goes 800 m):

- **The pause menu** comes along, as in Noodle Extensions for PC (`PlayerTrack`, `PauseMenuUseLocal`). It opened where the game starts the player before, too far away to see.
- **Scores, miss signs and bad cuts** appear in front of the player. The game places them with numbers that mean its own stage. On PC they stay behind.
- **The score display** follows once the player is more than 10 m away from it, unless the map moves it or has put it away. On PC it stays behind too.
- Other mods find where the player is by the object `NoodlePlayerTrackRoot`, the name that Camera2 looks for (`sdk/orbeats_player.h`): TV Camera, SongChartVisualizer, Clock, Steady Frame Rate, TrickSaber and Custom Models, whose characters stand on the floor of that place.

Tested on the PC with stand-ins for the game; not seen on a PS4 yet.

## 1.4.3 — fading notes, reflections and moving scenery

- **Notes that did not fade.** Only the first 128 notes of a level could dissolve. A map that makes its notes early has more at once (As The World Caves In: 346), and blocks that should fade while they grow to 17 times their size stood in front of the player. Every note dissolves now.
- **Reflections in the floor**, as in Noodle Extensions for PC (`MirroredObstacleNoodleTracker`, `MirroredNoteNoodleTracker`): a reflection has the size of its wall or note and dissolves with its note, and nothing below the floor is reflected. In a map whose walls are all decoration there are no wall reflections, as on Quest. The white lines around the ghosts of Ghost Choir were reflections of 60 cm for wall pieces of a few centimetres. 1.0.3 meant to hide them, but the game showed them again. Not done: reflections of bombs.
- **Scenery on a moving track** hangs under it first and moves then, as in the mod. With `worldPositionStays` it stayed behind before (the score display of As The World Caves In, 800 m away). There is room for 1024 parent tracks instead of 64; that map has 173.
- 512 coloured bombs at once instead of 64.

Tested on the PC with stand-ins for the game; not seen on a PS4 yet.

## 1.4.2 — copies of scenery

- **As The World Caves In (`210e3`) crashed** in `GraphicSettingsConditionalActivator.Start`: a script of a copied stage object without the settings that the game gives its own objects. Every script of a copy now gets them from the level's container, as in Chroma's `ComponentInitializer`. A script that the container refuses stays off, and without a container no copies are made. The cause is from the crash report of a PS4, and the map no longer crashes there.
- **Lights of copies** had no light manager and stayed dark for the same reason. Now they light up, and get the light ids after those of the group.
- **Light ids stay with their lights.** The game takes hidden lights out of its lists, which moved all ids behind them to the wrong light. The order from before the map changes the scenery is kept now. An id that is taken becomes the next free one, and an id that no light has does nothing, both as in Chroma.

## 1.4.1 — beside other plugins

A function that another plugin has already hooked with the usual 14-byte jump no longer turns all map mods off. The engine puts its own jump there and calls the other plugin's as the original. Found with NoVR, which hooks `PlayerHeadAndObstacleInteraction.Update`: 1.4.0 switched itself off with it. Any other change of the compared code is still refused.

## 1.4.0 — the rest of Tracks, Noodle Extensions and Chroma

What Quest and PC maps could use and this engine ignored. Update all three map mods together. The rules are from Heck (MIT), Tracks 2.5.4 and tracks-rs (behaviour compared, own code). There is no separate Tracks or CustomJSONData mod: both are what the three share here.

- **Points that are calculated while the song plays** (`base_values.h`): `baseHeadPosition`, `baseCombo`, `baseEnergy`, `baseNote0Color` and the other base values, parts of them (`.x`, `.zy`), smoothed ones (`.s0_5`) and modifiers (`opAdd`, `opSub`, `opMul`, `opDiv`, also inside each other).
- **Tracks**: events that repeat, `AssignFogTrack`, `AssignPlayerToTrack` for the head and each hand, `worldPositionStays`, parents in version 3 maps, scenery on tracks and under parents, tracks for materials. An animated property can be cleared with `null`.
- **Notes and walls**: `link` (cut one, cut all), `uninteractable` while the song plays (`interactable`), `time`, `scale`, `disableDebris` and the ignored bad cuts (`disableBadCutDirection`, `disableBadCutSpeed`, `disableBadCutSaberType`).
- **Lights** (`single_lights.h`): every light has its own fade when a group's events name single lights, so a gradient, the boost colours and a later event reach the right ones. Events' own `easing` and `lerpType` work, and a transition ends in the colour of the next event.
- **Scenery**: the old `_environmentRemoval` list.

Limits: an arc's own flight does not follow `time`, left-handed (mirrored) charts get none of a map's data, materials know four of the game's shaders, and `InvokeEvent` is left out because it is switched off in the original. The hooks for links, cuts, debris, pauses and boost colours are optional: if the game does not have one, the log says what is missing and maps still play.

`engine_test.c` runs all of this through the real functions against a small stand-in game. **None of it has been seen on a console yet.**

## 1.3.1 — light gradients follow Quest event rules

Compared with `ChromaLightSwitchEventEffect.cpp` of [Quest Chroma 2.10.3](https://github.com/bsq-ports/Chroma/tree/5133fdbc87998dfa215b494246244a6b3a87e975):

- A plain light event no longer ends a running gradient. It changes the brightness, and the gradient goes on. Only an event with its own colour or gradient ends it, also when that event is for single lights.
- A fade keeps its own start and end brightness while a gradient runs, and is shown at its current position.
- White events (values 9 to 12) stay white even when the map gives a colour.
- Gradients and single-light fades are dropped at every level start. Song time alone did not show a restart right at the start of a song.

What was still missing then is in 1.4.0. `engine_test.c` sends events through the real hook with a stand-in light. This is not a hardware result.

## 1.3.0 — original Quest C++ in the mods

The three mods now compile imported Quest source directly as freestanding C++17 (`../quest/*.cpp`, no C++ runtime in the PRX) instead of C translations:

| Part | Source | Importer |
|---|---|---|
| Easing curves | Tracks 2.5.4 `85885be`, GPLv3 | `quest/import.py` |
| Light gradient add, cancel, update and interpolation | Chroma 2.10.3 `5133fdb`, GPLv3 | `quest/import_gradient.py` |
| Legacy RGB light values | Chroma 2.10.3 `5133fdb`, GPLv3. Compiled, but **off**, as in Quest 2.10.3 | `quest/import_legacy.py` |
| V2 wall decoding, precise lanes, jump height, cut angle, wall size | rcelyte/MappingExtensions 0.25.4 `eafc097`, MIT | `quest/import_mapping.py` |

`quest_animation.h` keeps the curve names, and `quest_mapping.h` is the C side of the Mapping Extensions code. PS4 code still owns chart parsing, the clock and tempo, 32 light slots, restarts, zero-duration gradients and all Unity calls. This is not the complete hook set of any of these mods. `python3 test.py` compiles the same imported light code against the full C++ library (`quest/controller_test.cpp`) and compares every step.

## 1.2.0 — Quest map compatibility

Update all installed map extensions together; they share the same engine. Chroma V2 `_propID` now accepts object values in file order as well as arrays and numbers. Explicit light IDs still win. Animation colour points with `lerpHSV` on the destination interpolate HSV and alpha without clamping, including HDR. `splineCatmullRom` applies to vector points, not colours or scalar dissolves. The colour adapter uses [Heck's MIT Vector4PointDefinition](https://github.com/Aeroluna/Heck/blob/fb27877b40adbda980307603ffce171017d87144/Heck/Animation/PointDefinition/Vector4PointDefinition.cs) and native colour math. No unlicensed Quest Noodle source is needed.

From the mod repository, with Clang, rustc and local Git clones containing the pins:

```sh
python3 quest/parity.py /path/to/MappingExtensions /path/to/tracks-rs
```

The test compiles numeric excerpts from [MappingExtensions 0.25.4](https://github.com/rcelyte/MappingExtensions/tree/eafc097b355a30021d1491c5368187938aafe012) and [tracks-rs](https://github.com/bsq-ports/tracks-rs/tree/edc529171b15aa968af6b0949ef6a6133ca0da7c) (LGPLv3, pinned by Tracks 2.5.4). References are temporary test executables only. It compares V2 wall codes 999–4005001, coordinate/rotation inputs −10000–10000, 81 colour pairs and nine spline neighbourhoods at 513 times each. `engine_test.c` separately checks parser routing, ordering, light-ID precedence and malformed input. Neither test executes a Quest game, PS4 hooks or rendering. Check Ghost Choir, Somewhere Out There and As The World Caves In on console; this is not a confirmed crash or mirror fix.

## 1.1.1 — preserve the last map session

On engine startup the current `map-mods.txt` becomes `map-mods-previous.txt` in `/data/orbeats/logs/`. The new file is created exclusively. If rotation fails other than a missing file, logging stays off rather than overwriting evidence. Archive both logs after a crash; a second restart may replace the previous session.

## 1.1.0 — Quest animation source imports (C translation, replaced in 1.3.0)

`quest_animation.h` replaces the handwritten easing functions and gradient sampler with C translations from [Tracks 2.5.4](https://github.com/bsq-ports/Tracks) (StackDoubleFlow, Fernthedev and contributors) and [Chroma 2.10.3](https://github.com/bsq-ports/Chroma) (Aeroluna and Quest contributors), GPLv3, see `../LICENSE`. The generated header records exact revisions. Tracks now supplies curve names, dispatch and math for point definitions, AnimateTrack, AssignPathAnimation blends and light gradients. Chroma supplies unclamped RGBA interpolation and end timing. PS4 code still owns chart parsing, restart detection, zero-duration handling, light registration and Unity calls. This does not import the entire Quest mod or load `.qmod` binaries.

Normal builds need no network or Quest checkout. To reproduce from `orbeats-mods/`:

```sh
src=$(mktemp -d)
git clone https://github.com/bsq-ports/Tracks.git "$src/bsq-ports-Tracks"
git clone https://github.com/bsq-ports/Chroma.git "$src/bsq-ports-Chroma"
python3 quest/import.py "$src"
```

To update, review upstream source and licenses before changing `PINS` in `quest/import.py`. The importer compiles and executes code from these commits. Run the same command with `--write`, inspect the generated diff and run again without it. It compares the C adapter to the original C++ bodies with stand-in types at 4,099 times per curve, including endpoints and out-of-range times. Review new APIs manually; the translator only handles these source shapes. Bump all three mod versions together, run `python3 build.py`, `python3 test.py` and the OrBeats host suites. Do not mix engine revisions in a console test: start with only Chroma on a chart with legacy light gradients, then add Noodle for animated tracks.

## 1.0.4 — Quest Mapping Extensions port (C translation of 0.25.3, replaced in 1.3.0)

`quest_mapping.h` adapts the value calculations in [bsq-ports/MappingExtensions](https://github.com/bsq-ports/MappingExtensions/blob/HEAD/src/main.cpp) 0.25.3, MIT, Kyle1413 (see `LICENSE.mapping-extensions`). Source `src/main.cpp` SHA-256: `4beebbe13bec698c38c7f4be891dfe4def53433e178148735463502a617394c3`. Covers V2 obstacle decoding, precise lanes, layers, jump heights, obstacle dimensions and cut angles. Integer V2 decoding avoids floating-point truncation. Normal PS4 wall height limits, grid clamping, jump offset application, pooling and native hook signatures stay in `engine.c`. Compared with [Quest catalog 0.25.4](https://github.com/rcelyte/MappingExtensions/blob/eafc097b355a30021d1491c5368187938aafe012/src/main.cpp): only two zero-vector initializers and version metadata changed. This is not a port of Quest's entire hook set; mirrored maps, arcs and chains remain unsupported.

Use small source adapters for math and chart data, not a Quest binary loader. This revision of the Quest source uses generated game classes, beatsaber-hook, Sombrero and loader-specific callbacks. Our PS4 build has a different compiler ABI, class layout, hook sites and game version. Reuse the existing OrBeats SDK for game access and keep platform-specific failures local. Only promote adapters to the SDK once a second port needs them.

## 1.0.1 and crash reports

Update every installed extension together.

This version checks failed chart allocations, orders out-of-order Noodle events without quadratic shifts, drops stale Mapping Extensions positions on reused objects, and limits Chroma to 512 scene clone attempts per load or the remaining transform slots, whichever runs out first. Some scenery may be missing. A single copy can include children, so this is not a memory guarantee.

If a song crashes, keep `/data/orbeats/logs/map-mods.txt` and `/data/orbeats/logs/game.txt` before restarting. Report the map key, difficulty, game/plugin/mod versions, PS4 model and whether the failure was during load or at a particular song time. Try with only required extensions and stock models; add optional mods one by one. Do not post game files or a memory dump. Host tests do not establish PS4 stability.

## Where it comes from

The code is from [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) 2.00 by Mateusz Dera (GPL-3.0), commit
`562ca92f82af80e8925359bd60750634f71688e7` of 2026-12-21, folder `platform/ps4/plugin`. It carries over behaviour and parts of

- [Heck](https://github.com/Aeroluna/Heck) with Chroma and Noodle Extensions by Aeroluna (MIT, `LICENSE.heck`)
- [Mapping Extensions](https://github.com/Kylemc1413/MappingExtensions) by Kyle1413 (MIT, `LICENSE.mapping-extensions`)

| File | Compared with Custom4Saber |
|---|---|
| `customdata_targets.h`, `fields.h`, `lightid_tables.h` | Unchanged |
| `customdata.c` | Reads and applies the charts' mod data. Changed in the places below. |
| `base_values.h`, `single_lights.h`, `quest_more.c` | New in 1.4.0 |
| `mods.c` | The parts of `main.c` that this needs: detours, table of functions, running level, Mapping Extensions |
| `mods.h` | New: what the plugin calls |

## What OrBeats changed (from 2026-12-27 on)

- **Which mods a chart uses** is in the chart: the app writes `"orbeatsMods":"NMC"` right behind its version (N: Noodle Extensions, M: Mapping
  Extensions, C: Chroma). Custom4Saber looks it up in Info.dat. Without that mark, and in every level that is not from OrBeats, each hook passes the
  call on.
- **All or nothing.** All functions are compared with the expected bytes first, and the hooks are written only when every one can be. When the songs
  are loaded, the names of the classes, methods and fields are compared as well. If anything differs, the mods stay off and the songs that need
  them are left out.
- The hooks rest until a song needs them, and the large tables are mapped only then. All hooks can be undone.
- Numbers from charts are limited, because many become integers and too large ones have no defined result.
- Left out: loading songs, reading Info.dat and its colours (the app stores colours in the song), mirrored charts, arcs and chains in Mapping
  Extensions, and test aids that are switched on by files.
- The log is `/data/orbeats/logs/map-mods.txt`.

## Tests

`engine_test.c` reads charts and randomly damaged versions of them, and OrBeats' plugin tests start the finished mods with stand-ins for all hooked functions. None of that
shows how a map looks or runs in the game.
