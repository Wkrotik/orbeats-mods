# Mods for maps

This folder plays maps made for **Noodle Extensions**, **Chroma** and **Mapping Extensions**. It is experimental. Each of the three is a mod of its own in `mods/`, and each
contains all of this code: the first one that starts runs it, and the others only tell it what is allowed as well.

## 1.0.1 and crash reports

Update every installed extension together. This version checks failed chart allocations, orders out-of-order Noodle events without quadratic shifts, drops stale Mapping Extensions positions on reused objects, and limits Chroma to 512 scene clone attempts per load or the remaining transform slots, whichever runs out first. Some scenery may be missing. A single copy can include children, so this is not a memory guarantee.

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
