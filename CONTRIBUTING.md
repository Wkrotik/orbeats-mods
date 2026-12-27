# Porting a mod to OrBeats

Anyone can submit a pull request. Manager installs native code into the game process. A checksum detects a corrupt download, not a malicious publisher. Keep the default catalog reviewed: maintainers should read the source, rebuild it independently and compare the resulting bytes before merging. Do not run untrusted builds on a console or on a runner with credentials.

## 1. Define the port

- Describe the player-visible behavior and unsupported features. A PC DLL or Quest binary cannot run here. Start with one feature and a way to turn it off. Note trigger conflicts and whether it works with custom models, restarts and replays.
- Check redistribution rights before copying code. Include required notices and licenses, link the source and revision in `origin`, and distinguish an independent implementation from a source port. No game files, songs, dumps, credentials or private symbols.
- Target CUSA12878 2.04. Verify types, method signatures, overloads and object lifetimes against your own permitted development inputs. Do not rely on offsets from another platform. If the supported SDK cannot provide a capability, propose a plugin change separately.

## 2. Make the smallest working mod

Create `mods/<id>/mod.c`, `mods/<id>/mod.json` and `pictures/<id>.png` (512 x 512). Use 1–32 lowercase letters, digits or hyphens for the permanent ID. See [the SDK example](sdk/orbeats_mod.h) and [Performance](mods/performance/mod.c). Example metadata:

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

Use at most seven `ORB_SWITCH` / `ORB_CHOICE` rows. Settings persist per profile by key and numeric index. Append values rather than reordering them. Do not add telemetry. This catalog serves static files; downloads, retries and updates are not successful installs. There is no install counter.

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
- Raise `version` on every code update. Never replace a published binary. Include the generated `dist/<id>-<version>.prx`, picture and regenerated `index.json`. Changes in `map-mods/` need all three versions raised together.
- In the PR give license/source, behavior, limitations, data access, exact test results and rollback instructions. Separate host results from hardware evidence. For hardware tests close Beat Saber before changing files, keep backups and logs, test alone before combinations, then check a stock song, your target map, pause/restart and a second song. Mark missing checks explicitly.
