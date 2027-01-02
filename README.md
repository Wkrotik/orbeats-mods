# Mods for OrBeats

The mods of [OrBeats](https://github.com/Wkrotik/OrBeats), for Beat Saber on the PS4 (CUSA12878, version 2.04). The core and the popular mods of Quest and PC, rebuilt for the PS4, and some of our own.

OrBeats shows them under **Mods → Browse**, installs them on the PS4 and starts them with the game. Their options are on the **Mods** page left of the game's main menu and next to your songs.

**Start with** SongCore (your songs), PlaylistManager (your playlists), Mod Settings (the options) and Custom Models (sabers, notes, stages and characters).

| Mod | What it does | Based on |
|---|---|---|
| Bomb Qolorer | Bombs in a color of your own, with a switch for the game's. Only the first active renderer, as on Quest; custom materials can override it. | [TheZipCreator, v0.2.1](https://github.com/FrozenAlex/bomb-qolorer/tree/f817505803360b56d8b926da8519584e6e33f4fe) (GPLv3) |
| HitsoundTweaqs | Chain link sounds and volume only. Stock note timing, pitch and hit logic. | [GalaxyMaster2 and NSGolova, v1.0.3](https://github.com/NSGolova/HitsoundTweaqs/tree/4f64913c95038b8c7afd1774cea6c8074b1f1769) (MIT, see `mods/hitsound-tweaqs/LICENSE.upstream`) |
| SongCore | Adds the songs installed with OrBeats, as packs and with a tab of their own. From the map: names of difficulties, labels and pictures of modes, Lawless and Lightshow charts, the number of sabers, hidden rotation lines, and colours for notes, walls and lights, each with a switch. A **?** next to the song lists what the map needs, who made it, warnings and its colours. What a map says about itself needs songs installed with OrBeats 0.22.0 or newer, its pictures 0.23.0. Not yet: WIP levels, the API for other mods. The way songs are added is our own, for the PS4. | [raineaeternal, `851cb60`](https://github.com/raineaeternal/Quest-SongCore) (MIT, with its pictures, see `mods/songcore/LICENSE.upstream`) |
| PlaylistManager | Your playlists as packs next to your songs. A **+** beside each song adds it to a playlist, takes it out, starts a new one, or gives one another name. The `.bplist` files are those of Quest and PC. | [Metalit's PlaylistManager](https://github.com/Metalit/PlaylistManager/tree/7833ed50fc8d17fe12e9895fa48e628cb7ce97c9) and [PlaylistCore](https://github.com/Metalit/PlaylistCore/tree/3d8f0ad033a3d543c698fc3c2b6b6e297d4b6600) (GPL-3.0) |
| BetterSongList | Sorts and filters the song list, finds songs by their mapper, brings you back to the song you left, and shows stars, note speed and age below a song. Stars are those of the day you installed it. | [BetterSongList for Quest](https://github.com/bsq-ports/Quest-BetterSongList) (GPL-3.0), after Kinsi55's for PC |
| RecentlyPlayed | A category in the song selection with the songs you played last. | [Tatenshi, for Quest](https://github.com/Tatenshi/RecentlyPlayed) (GPL-3.0) |
| HitScoreVisualizer | Colours the score of each cut and shows what was good about it, from the files made for the PC mod in `/data/orbeats/hit-scores`. | [ErisApps, for PC](https://github.com/ErisApps/HitScoreVisualizer) (MIT) |
| SmoothedController | Steadier pointers in the menus. The sabers in songs are not touched. | [SmoothedController for Quest](https://github.com/FrozenAlex/SmoothedController) (GPL-3.0) |
| HidePacks | Takes packs of the game that you never play out of the list. The button is next to the pack; **Mods → HidePacks** shows the hidden ones again. | [ThiagoAnd, for Quest](https://github.com/ThiagoAnd/Quest.HidePacks/tree/3b47d7a167949efaad53887b3d11a19b6c27ab54) (GPL-3.0) |
| Score Percentage | The percentage of a score, after a song and in the song selection, and the difference to your best. No multiplayer, no pp. | What [ScorePercentage for Quest](https://github.com/Royston1999/ScorePercentage-Quest) shows; own code, because it has no license |
| Quick Restart | Hold the pause button, for as long as you choose, to begin a song again, also while you fail. | What [QuickRestart for Quest](https://github.com/ethanp4/quick-restart) does; own code, because it has no license |
| BSNightcore | Faster songs sound higher and slower ones deeper. | [Tatenshi, for Quest](https://github.com/Tatenshi/BSNightcoreQuest/tree/b54d1c60411889da29566407752c5d64b2dae872) (GPL-3.0) |
| SliceDetails | Where your cuts are off: the average score for each place of the grid, and behind each place the average angle and distance for each direction. In the pause menu and after a song, on a screen of its own. Arcs and chains do not count for the scores. | [ckosmic, for PC](https://github.com/ckosmic/SliceDetails/tree/9944696e6ed291a36ba431c00f6e72365a8f2c78) (MIT) |
| SongChartVisualizer | A chart of the notes per second of a song, with where you are and a word before the hardest part. Colors, size and place are yours. | [Shoko84, for PC](https://github.com/Shoko84/SongChartVisualizer/tree/7fcf0306edf50a6e7aa086fc3099c9df33a1a9c2) (GPL-3.0) |
| AntiVertigo | A dark floor below you in every song. | [RedBrumbler and FrozenAlex, for Quest](https://github.com/FrozenAlex/AntiVertigo/tree/502d00fe8eb51aeb529c631a6cf65ce7f8ad003b) (GPL-3.0) |
| Clock | The time, or how long you have been playing, in the menu and in songs. Color, size and place are yours. No stopwatches and no battery. | What [ClockMod for Quest](https://github.com/EnderdracheLP/ClockMod) does; own code, because it has no license |
| Custom Sounds | Your own sounds and menu music, see [below](#custom-sounds). | What [QuestSounds](https://github.com/EnderdracheLP/QuestSounds) does; own code, because it has no license. Decoder: [stb_vorbis](https://github.com/nothings/stb) (MIT or public domain) |
| Cover Expander | The cover of a song fills the background of its page, as bright and as solid as you like. | What [ImageCoverExpander for Quest](https://github.com/vcmikuu/ImageCoverExpander) does; own code, because it has no license |
| Mod Settings | The **Mods** page left of the main menu, with the options of all mods. The button **Mods** above the modifiers opens the same page next to your songs. | By HyperNfs, after [BeatSaberMarkupLanguage](https://github.com/monkeymanboy/BeatSaberMarkupLanguage) for PC |
| Unicode | Characters that the game has no letters for, such as Chinese, Korean, Cyrillic, symbols and emoji, instead of empty boxes. Uses the fonts of the PS4, and [Noto](https://github.com/notofonts) (OFL-1.1) for the rest. Emoji have one colour; Arabic letters are not joined. | [Metalit, for Quest](https://github.com/Metalit/Unicode) (MIT), see [unicode](mods/unicode/README.md) |
| Custom Models | Sabers, notes, stages and characters that OrBeats has converted, and the game's own avatar as the character. Sabers, notes and trails can have another size, which does not change what a cut is judged by. | By HyperNfs, see [custom-models](mods/custom-models/README.md) |
| PracticeTweaqs | Optional practice speed range, 1–300%, 599 steps. Uses existing PS4 controls, not Quest's extra buttons. | [NSGolova, v0.1.0](https://github.com/NSGolova/PracticeTweaqs/tree/59e453918f9e0ca16cc2afdd7e10f1ce1a5c1e33) (MIT, see `mods/practice-tweaqs/LICENSE.upstream`) |
| Chroma | Shows the own colours that maps give to notes, walls and lights. Maps that ask for it can be played without it, too. | [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) by Mateusz Dera (GPL-3.0), see [map-mods](map-mods/README.md) |
| Counters | Misses, cut averages and their three parts, precise score, successful cuts, notes and time that are left, and saber speed. Can hide the game's combo and multiplier. All of them are lines below the percentage, not at places of their own as on PC. | [Counters+ NotesCounter](https://github.com/NuggoDEV/CountersPlus/tree/b9d093c82ba989abf0651693dded49f0fb36167d), Caeden117 (MIT; notice in `mods/counters`) |
| Developer Tools | **Debugging only, not for normal play.** Captures pictures, object lists and Unity messages to help diagnose mods and models. Off by default. | – |
| Intro Skip | Pull a trigger during a long intro to jump to two seconds before the first note. After the last note it jumps to the end of the song. | The idea of [Intro-Skip](https://github.com/Loloppe/Intro-Skip) |
| Jump Distance | Choose how early notes jump towards you, by reaction time or by distance, instead of what each map asks for. Off until you choose one on the Mods page in Beat Saber. | [JDFixer for Quest](https://github.com/Metalit/QuestJDFixer) by Metalit (GPL-3.0) |
| BeatTogether | Experimental: songs with other players work on a PS4, but maps that need Noodle Extensions or Mapping Extensions have not been tried in a room yet. Multiplayer with players on PC, Quest and PS4, on the servers of [BeatTogether](https://github.com/BeatTogether) or on your own. Rooms with a code, open rooms and Quick Play are the game's own menus. Custom songs work for everyone who has the same map from BeatSaver. With Song Downloader, a song that the room picks and you don't have is installed by itself, usually before the countdown ends; when it takes too long, or a map needs a mod that you don't have, you watch that round. **It goes online** when you open Multiplayer: the server gets a random number instead of your PSN account, and the other players see the name on your PS4, or "Player" and a number if you prefer. PSN and PlayStation Plus are not used for these servers, only for the game's own. Not yet: a difficulty for each player, and creating rooms for more than five. | BeatTogether for Quest [`fab081d`](https://github.com/BeatTogether/BeatTogether.Quest) and MultiplayerCore for Quest [`ead38e4`](https://github.com/EnderdracheLP/MultiplayerCore.Quest) (MIT, see `mods/beat-together/LICENSE.upstream`) |
| Leaderboards | Shows the world's scores next to your songs, from ScoreSaber or BeatLeader: page by page, with accuracy and pp, and where your own best score would stand. It only reads: scores can't be sent from a PS4. | – |
| Mapping Extensions | Plays maps with notes and walls outside the usual lanes, and in between them. Experimental. | [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) by Mateusz Dera (GPL-3.0), see [map-mods](map-mods/README.md) |
| Menu Extras | Skips the health warning when Beat Saber starts, and hides the advertisement for music packs in the main menu. Each has its own switch on the Mods page. | – |
| Noodle Extensions | Plays maps whose notes and walls fly, turn and move in their own ways. Experimental: very large maps can run slowly or stop the game. | [Custom4Saber](https://github.com/Mateusz-Dera/Custom4Saber) by Mateusz Dera (GPL-3.0), see [map-mods](map-mods/README.md) |
| Song Downloader | Installs maps from [BeatSaver](https://beatsaver.com) while Beat Saber runs, without a restart. **Browse songs**, right of the main menu, opens a list with a search, an order and a filter. Each map has its cover, its mapper and the mods it uses; those that do not run on your PS4 are grey, and names of ranked maps are orange. The button beside a map downloads it, shows how far that is, and then opens the song in Solo. BeatTogether uses the mod for the songs of a room. **It goes online** only when you open or change the list or when a room needs a map, and only to BeatSaver. Songs become the same files as in OrBeats Manager, so you can remove them there. Needs SongCore 2.1.0. | [SongDownloader](https://github.com/darknight1050/SongDownloader) by darknight1050 for the list, [MultiplayerCore for Quest](https://github.com/EnderdracheLP/MultiplayerCore.Quest) for the rooms; the code for maps is OrBeats Manager's |
| Steady Frame Rate | Lowers the resolution of a song only while frames come late, and raises it again afterwards. Shows the frame rate if you like. Works together with Performance, which has the fixed settings. | The counter and the idea are from [GraphicsTweaks for Quest](https://github.com/FrozenAlex/GraphicsTweaks); own code, because it has no license |
| Performance | Choose Game default, Balanced, Performance or a Custom resolution. Logs frame times. | – |
| Play without VR | Beat Saber on the TV, without a headset and a camera. **With a DualShock 4:** the sticks move the sabers. **With two PS Moves** (experimental): you swing them yourself. Nothing sees where your hands are, only where the Moves point, so the mod works out the rest. Point a Move at the middle of the TV and press its Move button to set what is ahead, whenever a saber points to the side. Aim assist and dodging of walls can be turned off. Or in VR with a DualShock 4 instead of two Moves. Scores made this way are not sent. Not made for 90 and 360 degree songs. | By **HyperNfs** ([SaberCouch](https://github.com/HyperNfs/SaberCouch)); controls after [PadSaber](https://github.com/lastman2211/PadSaber) by lastman2211 (MIT, see `mods/play-without-vr/LICENSE.padsaber`); what a Move's sensors report is known from [REMovePS4](https://github.com/nekohaku/REMovePS4) by nekohaku |
| Replays | Records every song you finish. A Replay button next to Play shows it again, from where you stood or from any place outside. The triggers jump back and forth, and the pause menu has buttons for time, speed and view. Points are wrong after a jump. Optional Capture Gallery video is experimental. | By HyperNfs |
| Saber Offset | Moves and turns the sabers in your hands, so that they fit how you hold your PS Move. Change it on the Mods page in Beat Saber and see it at once: the saber in your hand moves along. | The idea of [EasyOffset](https://github.com/Reezonate/EasyOffset) |
| TrickSaber | Experimental cosmetic PS Move tricks: spin, or throw and return, each with its own speed. Off by default. | PS4 implementation with pressure response from [TrickSaber](https://github.com/ToniMacaroni/TrickSaber/tree/d9d48fd2431262b3d055a7f6bbfd70b5cc2a2280), Toni Macaroni (MIT; notice in `mods/trick-saber`) |
| TV Camera | Gives the TV a view of its own: smooth first person, third person, or your own camera files from Camera2 for PC, separately for the menu and songs. You choose where the camera stands, where it looks, its field of view, and what the TV shows. The TV follows while you change it. | [Camera2](https://github.com/kinsi55/CS_BeatSaber_Camera2) by Kinsi (MIT), ported by HyperNfs |
| Tweaks | Turn off what gets in the way while you play: note debris, burn marks on the floor, sparks, bomb explosions, score numbers, saber clashes and beat lines. Or have more of them: sparks and explosions from 0 to 500%, longer ones, and cuts in every color. Debris and burn marks are off at first. | [Tweaks55](https://github.com/kinsi55/BeatSaber_Tweaks55) by Kinsi (MIT) |

PC and Quest binaries do not run on PS4. These are native builds; some adapt licensed upstream source. Bomb Qolorer, HitsoundTweaqs and PracticeTweaqs are experimental, default off and require OrBeats 0.20.0.

## Updating and playing

Close Beat Saber, then use **OrBeats → Mods → Installed** to update. Update **all installed map extensions together**: the first one loaded supplies the shared engine. See [map mod limits and crash reports](map-mods/README.md).

- **BeatTogether, your own server:** choose "Your own" and put `{"ApiUrl": "http://…:8989", "StatusUri": "http://…/status", "MaxPartySize": 20, "DisableSsl": true}` into `/data/orbeats/beat-together.json`. The names are those of BeatTogether's settings on Quest.
- **Performance 1.2.0:** Balanced uses 90% resolution with reflections and smoke off. Performance uses 80% and also disables smoothing, wall effects, glow, distortion, shockwaves and the trails of burn marks. Game default passes the game's settings through. Pick **Custom** with a percentage to use the six manual controls. Presets ignore those controls without erasing them. Old resolution choices remain Custom. Compare `The game's own` and `sent to game` in the log to see which settings changed. This is not a measurement of the rendered image.
- **Saber Offset 1.0.1:** hold the PS Move as you do while playing and look at the saber in the menu. If it points too low, raise **Tilt up**; if the sabers should point apart, raise **Turn outwards**. **Along the blade** moves the grip up or down the handle. **Roll outwards** turns the saber around its own blade, so it only shows on models that are not round. The left hand mirrors the right one. **Reset to defaults** takes it all back. With your own saber model you need Custom Models 1.1.1 to see it move in the menu.
- **TrickSaber 1.2.0:** in **Mods → TrickSaber**, choose **Spin** or **Throw and return**. Hold either Move trigger during a song, then release. For a throw, swing your hand while you press: the model leaves with the speed of your hand, spins, and flies back when you release. The trail and effects move with it; cuts still follow your hand. Choose left/right spin rates and optional pressure scaling. Set Intro Skip 1.1.0 → Skip gesture → Both triggers to avoid skipping with a single trick. A simultaneous two-hand trick can still skip during the intro/outro window.
- **Tweaks 1.1.0** retains Original and Off for cut particles, with half, quarter and isolated particle groups. **Jump Distance 1.1.0** adds three optional full-distance ranges, using QuestJDFixer 3.4.0 half-distance bounds. **Counters 1.1.0** counts hitting a bomb as an attempt, not missing one.

For direct numerical and event comparisons, run `python3 quest/gameplay_parity.py /path/to/QuestJDFixer /path/to/TrickSaber /path/to/CountersPlus` with Git checkouts containing the revisions pinned in the script. It uses Clang to compare the real C helpers with Quest C++ and narrowly translated PC C# expressions, not Unity physics or display layout.

## Custom Sounds

Put files with these names into `/data/orbeats/sounds` over FTP while Beat Saber is closed, as `.ogg` (Vorbis) or `.wav` (16 bits), mono or stereo, up to 32 MB. What is missing keeps the sound of the game.

| File | Sound | Longest |
|---|---|---|
| `hit`, `bad-hit`, `miss`, `bomb` | Good cuts, bad cuts, missed notes (silent in the game) and bombs | 10 s |
| `click` | Buttons in the menu | 10 s |
| `cleared`, `failed`, `firework` | After a song | 30 s, fireworks 10 s |
| `menu-music` | Instead of the music in the menu, without previews and lobbies | 2 minutes |

The cut sounds of the game begin 0.185 seconds before the note, and sounds made for other platforms usually do, too. If yours begins with the cut itself, choose **Mods → Custom Sounds → Your cut sound begins → With the note**.

## Replay video (experimental)

On the PS4 tested, the Gallery module reported a successful load but the export functions were unavailable. Replays 1.1.2 logs which recording and export modules are visible when this happens. This is diagnostic, not a confirmed fix.

Turn on **Save replays to the Capture Gallery** under **Mods → Replays**, then press **Replay** next to Play. The mod asks the PS4 to record the TV view
while you watch, not while you play. Leaving early keeps the part you watched; restarting discards that take. Wait for the export to finish before starting another replay.

Video is off by default. The PS4 recorder and gallery APIs are undocumented and have only been tested with stand-ins on a PC. If the system refuses a call,
look for `video:` in `/data/orbeats/logs/game.txt`. If the recorder fails to close, restart the game before trying again.
Video export is separate from the regular replay files in `/data/orbeats/replays`.

## Developer Tools (debug only)

**Do not install this for normal play.** OrBeats 0.15.0 already logs main-thread Unity errors when add-ons are running. Use Developer Tools for extra messages, pictures and object lists. Taking pictures and listing objects can stall the game. To debug a mod or model, enable debugging under **Mods → Developer Tools**.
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

OrBeats checks every download against the SHA-256 in `index.json`. The code here is GPL-3.0-only; licences of other projects are next to the code that comes from them.

## Legal

This is an unofficial fan project. It is not made, endorsed or supported by Beat Games, Meta or Sony, and not affiliated with them. Beat Saber, Meta, Quest, PlayStation and PS4 belong to their owners and are only named to say what the mods work with.
The mods contain no files or music of the game and do not unlock paid content. Ports are not made or supported by the authors of the originals: please report problems with them [here](https://github.com/Wkrotik/orbeats-mods/issues), not there.
Everything comes without warranty, and you use it at your own risk.
