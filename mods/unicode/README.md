# Unicode

After [Unicode for Quest](https://github.com/Metalit/Unicode) by Metalit (MIT, `LICENSE.upstream`), 6faf283. The idea and the place are the same: when the game finds no letter in its own fonts, the mod gives it one. On Quest, Android draws it as a picture. Here the game's own font engine does it, as in BeatSaberMarkupLanguage for PC.

| Font | For |
|---|---|
| `SST-Medium.otf`, `SSTJpPro-Regular.otf`, `SCEPS4Yoongd-Medium.otf`, `DFHEI5-SONY.ttf`, `SSTArabic-Medium.otf` | Latin, Cyrillic, Greek, Japanese, many symbols, Korean, Chinese, Arabic. They are part of every PS4 and are read from there. They are not in this repository and must not be |
| `more.ttf` | Thai, Hebrew, phonetic and mathematical letters, more symbols |
| `emoji.ttf` | Emoji in one colour |

The last two are parts of the [Noto fonts](https://github.com/notofonts) (SIL Open Font License 1.1, `OFL.txt`), made with `fonts.py`. The mod writes them to `/data/orbeats/fonts`. A font of the PS4 with the same file name in that folder is used instead of the PS4's own.

- A font is opened when the first character needs it, so a menu can stop for a moment then.
- The log says which fonts were opened, and what the game's font engine answered if it could not.
- Arabic letters are not joined, and Arabic and Hebrew run from left to right. The game's text does not know better, on Quest neither.
- Skin tones and other marks that change the emoji before them are left out.
