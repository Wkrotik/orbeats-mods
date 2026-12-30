# Porting a mod to OrBeats

Anyone can submit a pull request. Manager installs native code into the game process. A checksum detects a corrupt download, not a malicious publisher. Keep the default catalog reviewed: maintainers should read the source, rebuild it independently and compare the resulting bytes before merging. Do not run untrusted builds on a console or on a runner with credentials.

## 1. Define the port

- Describe the player-visible behavior and unsupported features. A PC DLL or Quest binary cannot run here. Start with one feature and a way to turn it off. Note trigger conflicts and whether it works with custom models, restarts and replays.
- Check redistribution rights before copying code. Include required notices and licenses, link the source and revision in `origin`, and distinguish an independent implementation from a source port. No game files, songs, dumps, credentials or private symbols.
- Target CUSA12878 2.04. Verify types, method signatures, overloads and object lifetimes against your own permitted development inputs. Do not rely on offsets from another platform. If the supported SDK cannot provide a capability, propose a plugin change separately.

## 2. Make the smallest working mod

Create `mods/<id>/mod.c`, `mods/<id>/mod.json` and `pictures/<id>.png` (512 x 512). Use 1–32 lowercase letters, digits or hyphens for the permanent ID. See [the SDK example](sdk/orbeats_mod.h) and [Performance](mods/performance/mod.c). Larger mods can use `sdk/orbeats_helpers.h` (names, objects, files), `orbeats_files.h` (options), `orbeats_json.h`, `orbeats_ui.h` (buttons, texts and pictures in the menus), `orbeats_screen.h` (texts and pictures that float in the room) and `orbeats_songs.h` (the installed songs and what BeatSaver says about them). Example metadata:

```json
{
  "name": "Example",
  "author": "Your name",
  "version": "1.0.0",
  "description": "What it changes, how to use it and any network access.",
  "license": "GPL-3.0-only",
  "origin": "",
  "orbeats": "0.10.0"
}
```

`orbeats` is the minimum compatible **plugin**, not Manager. Use `ORB_MOD`, register hooks in `start()` only, and return false if any requirement is missing. Preserve the original call chain. Keep gameplay callbacks bounded, keep Unity work on its owning thread and restore state on disable or scene change. Never alter stock content or entitlement checks. Replays and gameplay assists must not submit scores.

With Manager **0.16.0+**, add e.g. `"dependencies": {"my-library": "1.2.0"}` for a required catalog mod. Set `orbeats` to at least `0.16.0` as well. Use minimum versions, not ranges. The builder checks that every target exists, satisfies the minimum and forms no cycles. Manager installs prerequisites first, checks their files and registration before publishing the dependent and blocks their removal while required. This does **not** guarantee GoldHEN module or `start()` order: verify the required interface and version at runtime and fail safely even with older Managers or manual installs. Do not assume the entire batch rolls back on failure.

`component` groups mods embedding the same source (currently `map-engine`). Updating one proposes compatible updates to installed peers, not installation of optional siblings. This is distinct from a dependency. Updates require matching hashes from the trusted catalog; they are not signatures.

Use at most seven options in `ORB_MOD`. With plugin **0.25.0+**, `ORB_MORE` takes further ones, up to 32 together, and there are `ORB_NUMBER` with a slider and `ORB_COLOR` with the game's color picker. `ORB_CHOICE` with more than eight values has a slider, too. Settings persist per profile by key and numeric index. Append values rather than reordering them. Do not add telemetry. This catalog serves static files; downloads, retries and updates are not successful installs. There is no install counter.

With Manager **0.18.0+**, a catalog mod can declare `"provides": ["models.sabers"]` and `"conflicts": ["models.sabers"]` to exclude a second provider. Set `orbeats` to at least `0.18.0`. Both fields are optional arrays of up to 32 distinct names, at most 64 characters each, made of lowercase letters, digits and hyphens in dot-separated segments. Manager checks both directions against other installed catalog mods and earlier steps in the plan, not against the mod's own previous version. These are install-time declarations, not runtime detection or a substitute for hook checks. A capability alone does not install dependencies. OrBeats itself has no built-in features: SongCore provides `songs`, Custom Models `models.*` and Mod Settings `settings`, and Manager offers whichever mod provides what is missing. A replacement for one of them declares the same names under `provides` and `conflicts`.

With plugin **0.23.0+**, a mod can read and change the options of all mods (`rows`, `option_read`, `option_write`, `defaults`, `preset`, `choose_preset`). Ask `ORB_HAS(rows)` first. `ORB_DEFAULTS(function)` puts back rows of your own, and `ORB_ORDER(-1)` starts a mod before the others. Use the order only when a hook has to be in place first.

## 3. Verify and submit

Use sibling checkouts named `Orbeats` and `orbeats-mods` on Linux. Follow [OrBeats setup](https://github.com/Wkrotik/OrBeats/blob/main/docs/development.md) first. From this repository:

```sh
make -C ../Orbeats/plugin -j2
make -C ../Orbeats/app -j2 host
python3 build.py
python3 build.py --check
python3 test.py
make -C ../Orbeats/plugin check
```

- Add a focused `tests/<id>.c` regression with stand-ins, including invalid inputs, missing dependencies, repeated loads and restoration. For game-specific hooks, check `NEEDS_GAME` in `test.py`. Startup alone does not test gameplay.
- Write `BS_KEEP(variable)` after storing an object of the game in a variable of your own. The garbage collector does not look there, and a mod without it crashes the game sooner or later. `test.py` refuses a mod that forgets it.
- Songs can arrive while the game runs. A mod that keeps a list of songs asks `songs_came()` in `sdk/orbeats_live.h` when its page opens. A mod that wants a map from BeatSaver uses `orb_maps` there, which works while Song Downloader is installed. `tests/live.h` stands in for both.
- A page that needs the game's keyboard makes its text field with `new_field()` in `sdk/orbeats_field.h`.
- `tests/game.h` is a small stand-in for the game with objects, strings, arrays, hooks and menus, for mods that build something in the menus. See `tests/hide-packs.c`.
- Raise `version` on every code update. Never replace a published binary. Include the generated `dist/<id>-<version>.prx`, picture and regenerated `index.json`. Changes in `map-mods/` need all three versions raised together.
- In the PR give license/source, behavior, limitations, data access, exact test results and rollback instructions. Separate host results from hardware evidence. For hardware tests close Beat Saber before changing files, keep backups and logs, test alone before combinations, then check a stock song, your target map, pause/restart and a second song. Mark missing checks explicitly.
