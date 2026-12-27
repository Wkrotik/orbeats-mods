# Mods for OrBeats

Mods for Beat Saber on the PS4 (CUSA12878, version 2.04). [OrBeats](https://github.com/Wkrotik/OrBeats) shows them under **Mods → Browse**, installs them on
the PS4 and starts them with the game. Their options are on the **Mods** page left of the game's main menu.

| Mod | What it does | Based on |
|---|---|---|
| Bail Out | Keep playing when your energy runs out. The song still counts as failed at the end, so no score is saved that you did not earn. | The idea of [BailOutMode](https://github.com/Zingabopp/BailOutMode) |
| Chroma | Shows the own colours that maps give to notes, walls and lights. Maps that ask for it can be played without it, too. | [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) by Mateusz Dera (GPL-3.0), see [map-mods](map-mods/README.md) |
| Counters | Shows more below your score in a song: misses, the average points of your cuts for each hand, and the exact percentage. | The idea of [CountersPlus](https://github.com/NuggoDEV/CountersPlus) |
| Developer Tools | **Debugging only, not for normal play.** Captures pictures, object lists and Unity messages to help diagnose mods and models. Off by default. | – |
| Intro Skip | Pull a trigger during a long intro to jump to two seconds before the first note. After the last note it jumps to the end of the song. | The idea of [Intro-Skip](https://github.com/Loloppe/Intro-Skip) |
| Jump Distance | Choose how early notes jump towards you, by reaction time or by distance, instead of what each map asks for. Off until you choose one on the Mods page in Beat Saber. | [JDFixer for Quest](https://github.com/Metalit/QuestJDFixer) by Metalit (GPL-3.0) |
| Leaderboards | Shows the world's scores next to your songs, from ScoreSaber or BeatLeader: page by page, with accuracy and pp, and where your own best score would stand. It only reads: scores can't be sent from a PS4. | – |
| Mapping Extensions | Plays maps with notes and walls outside the usual lanes, and in between them. Experimental. | [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) by Mateusz Dera (GPL-3.0), see [map-mods](map-mods/README.md) |
| Menu Extras | Skips the health warning when Beat Saber starts, and hides the advertisement for music packs in the main menu. Each has its own switch on the Mods page. | – |
| Noodle Extensions | Plays maps whose notes and walls fly, turn and move in their own ways. Experimental: very large maps can run slowly or stop the game. | [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) by Mateusz Dera (GPL-3.0), see [map-mods](map-mods/README.md) |
| Performance | Choose Game default, Balanced, Performance or a Custom resolution. Logs frame times. | – |
| Replays | Records every song you finish. A Replay button next to Play shows it again, through your eyes or from outside. Optional Capture Gallery video is experimental. | By HyperNfs |
| Saber Offset | Moves and turns the sabers in your hands, so that they fit how you hold your PS Move. Change it on the Mods page in Beat Saber and see it at once: the pointer in the menu moves along. | The idea of [EasyOffset](https://github.com/Reezonate/EasyOffset) |
| TrickSaber | Experimental cosmetic PS Move tricks. Off by default. | Inspired by [TrickSaber](https://github.com/ToniMacaroni/TrickSaber); independent PS4 implementation |
| TV Camera | Gives the TV a view of its own: smooth first person, third person, or your own camera files from Camera2 for PC. Choose separate views for the menu and songs. The settings no longer show a preview. | [Camera2](https://github.com/kinsi55/CS_BeatSaber_Camera2) by Kinsi (MIT), ported by HyperNfs |
| Tweaks | Turn off what gets in the way while you play: note debris, burn marks on the floor, sparks, bomb explosions, score numbers, saber clashes and beat lines. Debris and burn marks are off at first. | [Tweaks55](https://github.com/kinsi55/BeatSaber_Tweaks55) by Kinsi (MIT) |

Mods for PC and Quest don't run on the PS4. Each one here was written again for it.

## Updating and playing

Close Beat Saber, then use **OrBeats → Mods → Installed** to update. Update **all installed map extensions together**: the first one loaded supplies the shared engine. See [map mod limits and crash reports](map-mods/README.md).

- **Performance 1.1.0:** Balanced uses 90% resolution with reflections and smoke off. Performance uses 80% and also disables smoothing, wall effects, glow and distortion. Game default passes the game's settings through. Pick **Custom** with a percentage to use the six manual controls. Presets ignore those controls without erasing them. Old resolution choices remain Custom.
- **TrickSaber 1.0.0:** in **Mods → TrickSaber**, choose **Spin** or **Throw and return**. Hold either Move trigger during a song, then release. Throw moves the model up to 45 cm relative to your hand. Cuts and trails still follow your hand. This is not a physics throw. Other mods can also use the triggers; test separately first.

## Replay video (experimental)

Turn on **Save replays to the Capture Gallery** under **Mods → Replays**, then press **Replay** next to Play. The mod asks the PS4 to record the TV view
while you watch, not while you play. Leaving early keeps the part you watched; restarting discards that take. Wait for the export to finish before starting another replay.

Video is off by default. The PS4 recorder and gallery APIs are undocumented and have only been tested with stand-ins on a PC. If the system refuses a call,
look for `video:` in `/data/orbeats/logs/game.txt`. If the recorder fails to close, restart the game before trying again.
Video export is separate from the regular replay files in `/data/orbeats/replays`.

## Developer Tools (debug only)

**Do not install this for normal play.** Taking pictures and listing objects can stall the game. To debug a mod or model, enable debugging under **Mods → Developer Tools**.
Hold both triggers for two seconds and release, or choose a timer. The last five sets of JPEGs and optional object lists are kept in `/data/orbeats/logs/pictures`.
Close-ups need sabers or a note in the scene. Optional Unity messages go to `/data/orbeats/logs/game.txt` (up to 1,000 main-thread messages per game session).
Turn debugging off when done.

## Make a mod

[Porting guide and pull request checklist](CONTRIBUTING.md). Anyone can propose a mod. Native code needs review before it reaches the shared index.

A mod is one folder in `mods/` with `mod.c` and `mod.json`, and a picture in `pictures/` (PNG, 512 x 512). `sdk/orbeats_mod.h` is all it needs and has an
example at the top. Build it with clang, lld and the OpenOrbis toolchain; next to an OrBeats checkout that is only:

```
python3 build.py   # builds dist/ and index.json
python3 test.py    # runs the finished mods in the finished OrBeats plugin on this computer
```

- The names of the game's classes, methods and fields are the same as on PC. A hook gets the arguments of the game's method, then `method`.
- Never do anything outside `start()` and hooks. Return false from `start()` when something is missing.
- A mod must not contain files of the game or change charts. If a mod makes a song easier or replays it, the game must be told that the result does not count.
- A mod may only go online for what it is for, and has to say so in its description.
- Every change needs a new version in `mod.json`: the files of a version never change.
- Use only code whose licence allows it, and name where it comes from in `origin`.

OrBeats checks every download against the SHA-256 in `index.json`. The code here is GPL-3.0-only; Licences of other projects are next to the code that comes from them.
