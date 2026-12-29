# Custom Models

By HyperNfs. A part of the OrBeats plugin from 0.8.0 to 0.22.0. No code from Quest: neither Qosmetics nor Quest CustomModels has a license.

| File | What it is |
|---|---|
| `mod.c`, `notes.h` | Sabers, stages, characters and notes in the game |
| `bsm.h` | The files. The same as `app/core/bsm.h` of OrBeats, which writes them |
| `fx.h`, `body.h`, `model_color.h` | Trails and sparks, a body that follows the head and two hands, the colours of the hands |
| `avatar.h` | The game's own avatar as the character |
| `motion.h`, `particles.h`, `moving.h` | Parts that move by themselves, particles, and how both get into the game |

The PS4 can't run the shaders of PC models, so OrBeats turns them into `.bsm` files. It takes `.saber`, `.whacker`, `.plat`, `.bloq`, `.cyoob`, `.avatar`, `.vrm` and ReeSabers
presets (`.json`, `.reesaber`), and says what it had to leave out: figures that an animation bends, changing colours, swinging hair, moving fingers. Animations that run by
themselves become keys for each part; those that wait for a cut or a miss are left out. Particles become emitters with the same settings, without collisions and with noise that
only looks similar. Trails, motion blur and sparks of ReeSabers presets are close to the original, not the same.

- **Notes** change with the next song. Only the visible mesh is swapped, not the collider. Arrows, dots, chain heads and links, and bombs follow
  [CustomNotes](https://github.com/legoandmars/BeatSaberCustomNotes) (MIT). Note models are static. Ghost Notes and Disappearing Arrows keep the game's own.
- **Stages** follow CustomPlatforms: a stage that the map asks for comes first, then the choice for songs or for 90 and 360 degree songs. The menu has its own. Only one is in
  memory, so another one in the menu means a short load after each song. How sabers are coloured follows CustomSabersLite.
- **Shiny notes and sabers** (`BeatSaber P/Complete`, `Tach/Complete`): OrBeats works out the shader's formula when it converts them: the model's own colour in the light of its lamp, and what
  the surface mirrors from the model's own picture as a second layer on top. The light and the mirrored picture stay where they are while you move.
- **Placeholders** in stages follow CustomPlatforms: `_dark_replace` becomes the game's own dark material. In the menu only the fog ring, the floor, the notes and the pile of notes make room for a stage. A stage with a wide floor of the dark material keeps the game's floor and fog ring and stands on them (since 1.0.2): on the PS4 that material alone was nearly black.
- Damaged files are refused: wrong material numbers, points or rotations.
- **See your body** is off until it is turned on (since 1.0.4): the TV and the mirrors show the character, the headset does not.
- **The default character** is the game's own avatar, as made in its avatar editor (since 1.1.0). The game loads and dresses it itself, the way it does for the multiplayer lobby. It only has a
  head, a body and hands. **(None)** shows no character. If the game can't give one, there is none, and the log says why.
