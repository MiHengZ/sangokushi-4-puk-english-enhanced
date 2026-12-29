# Romance of the Three Kingdoms IV with Power Up Kit (Steam) — English Enhanced Patch

An unofficial fan translation of **三國志IV with パワーアップキット**, sold on Steam as
*Romance of the Three Kingdoms IV with Power Up Kit* (Koei Tecmo), into English, together with a
modern display for today's screens. The Steam release is the Japanese Windows version, and it has no
English option. *RTK IV* is the fourth game in the series: you pick a ruler in 2nd–3rd century China
and unify the land by developing your cities, winning over officers and fighting battles and duels.

> **Made with the help of an AI.** The translation and the new features were made with Claude
> (Anthropic) and tested in game by the patch author. Terms and names follow Koei's English *Romance
> of the Three Kingdoms* releases where they exist. Corrections are welcome.

The patch contains no Koei Tecmo files and changes none of the original ones: the Japanese game stays
installed and playable.

**[Download the latest release](../../releases/latest)**

## Video Demonstration

[![Watch the demonstration video on YouTube](docs/video.jpg)](https://youtu.be/_5oX3MvpiJQ)

*Click the picture to watch the demonstration on YouTube.*

## What's enhanced

### The whole map on one screen
- **All of China at once.** The strategy map fits on one screen, without scrolling.
- **Four zoom levels** with the mouse wheel: the whole map, the full width of the map, and the two
  views of the original game. It also works while windows are open.
- **Smooth camera** with **W A S D** when you are zoomed in, at the speed you like.
- **Any screen shape.** 16:9 and 16:10 screens are filled without stretching the picture. Where the
  map ends, the game's own background pattern continues to the edges.
- **Movable map panel.** Drag the panel with the small map and the commands anywhere you like. The game
  remembers its place.

### Sharp at any resolution
- **Full screen or a window of any size**, with a switch at any time. The old resolution menu at the
  start is gone.
- **Three picture modes:** *Crisp* fills the screen, *Pixel perfect* uses whole steps only, and
  *Blended edges* is softer.
- **Separate sizes** for windows and panels, the battlefield and duels. Text stays readable even with
  the whole map in view.
- Menus, battles, duels and the films are scaled to the screen as well.

### Easier to control
- **Smooth scrolling in lists** with the mouse wheel or W A S D. Lists follow the scroll bar as you drag
  it.
- **Alphabetical sorting** by officer, ruler, city and province name.
- **Skip pre-battle animation** with a click.
- **Type names on the keyboard** for your own officers and ranks.
- Windows move with the mouse while you drag them.
- **Esc** closes the game after asking, and the main menu has a **Quit Game** button.

### Other features
- **Steam overlay and game recording.** The game is shown through Direct3D 11, so the Steam overlay and
  recorders such as the Nvidia app work with it. See [Graphics and sound output](#graphics-and-sound-output) for the other options.
- **Bilingual launcher** with a 日本語 / English switch and a settings window for everything above. Steam
  keeps counting your play time.

## What's translated

- Menus, windows, buttons and system messages
- Everything the officers say, advice, story events and the endings
- Battles, duels and the tournaments of Duel Mode
- Officer biographies and item descriptions
- Officer, city, province and item names, in pinyin with the family name first (Liu Bei, Cao Cao,
  Sun Quan), including the guest officers from *Water Margin* and *Nobunaga's Ambition*
- The city names painted on the map, the command icons and the other graphics with text
- The story text of the opening and closing films
- The officer, city and portrait editors and Sound Mode of the Power Up Kit

The English text uses a pixel font made for this patch, to match the original art. Windows were widened
and rearranged with the game's own frames and patterns, so that names and labels fit.

## Installing

You need the Steam version of 三國志IV with パワーアップキット and Windows with the .NET Framework 4
(included in Windows 8, 10 and 11).

1. Download `San4WPK_EN_Enhanced_Patch_<version>.zip` from the [Releases](../../releases) page and
   unpack it anywhere.
2. Run `San4WPK_EN_Patcher.exe`. It finds the game through Steam; if it doesn't, use **Browse...** to
   choose the folder that contains `San4WPK.exe`.
3. Press **Install**.
4. In Steam, right-click the game > **Properties** > **General** > **Launch Options**, and paste the
   line the patcher shows (it is already on your clipboard).

Pressing **Play** in Steam now opens the launcher. Pick **English** in the list at the top right and
start the game.

If the patcher says that `San4WPK.exe` is not the Steam version, run Steam's
**Verify integrity of game files** and try again.

**Uninstalling:** run `San4WPK_EN_Patcher.exe`, press **Uninstall**, and clear the Launch Options in
Steam.

## Keys

| Key | What it does |
|---|---|
| **Mouse wheel** or **F9** | Zoom the map; the wheel also scrolls lists |
| **W A S D** | Move over the map, or scroll the open list |
| **F8** | Change the size of the windows (on the map), the battlefield (in a battle) or the duel (in a duel) |
| **F11** or **Alt+Enter** | Full screen on / off |
| **Shift+F9** | Window shape: 16:9, 16:10 or the shape of the whole map |
| **Shift+F11** | Picture mode: Crisp, Pixel perfect or Blended edges |
| **Mouse click** | Skip the dragons before a battle |
| **Esc** | Skip the opening film; close the game (it asks first) |

The display and camera options are also under **Settings** in the launcher, with **English** selected.

## Graphics and sound output

If the picture or the sound causes trouble, change these under **Settings** in the launcher:

| Graphics | |
|---|---|
| **Direct3D 11** (default) | For the Steam overlay and game recording |
| **Direct3D 9** | Try this if Direct3D 11 causes problems |
| **Classic Windows (GDI)** | The way the original game draws |

| Sound | |
|---|---|
| **Modern (WASAPI)** (default) | Skips the sound effects of Windows and the sound driver |
| **Classic Windows** | The way the original game plays sound |

The Nvidia app only records the game in full screen.

## Save games

Both versions use the same save files, so you can switch at any time. Names are only translated on the
screen, and the files keep the Japanese ones. The settings of the English version are not stored in the
Steam Cloud folder.

Officers created in the English version can have longer names than the Japanese game allows. The Japanese
version shows only their family name.

## How it works

The patcher adds new files next to the game and changes none of the originals:

- `San4WPK_EN_Launcher.exe` — the bilingual launcher
- `English\San4WPK_EN.exe` — an exact copy of your own `San4WPK.exe`, made on your PC
- `English\ddraw.dll` — translates and extends the game while it runs; only the copy above loads it
- `English\San4_EN.dat` — the English texts and lettering

## Known issues

- Left in Japanese on purpose: the title logo, the credits in the opening film and the rulers' characters
  on the flags. The PDF manual that comes with the game is Japanese only.
- Very long names, mostly of the *Nobunaga's Ambition* guests, are shortened in small fields.
- Windows Security (Defender) may report the launcher, the patcher or `ddraw.dll` as a trojan, because
  they are small and unsigned. Their source code is in every release zip and in this repository. If one
  gets quarantined, restore it under Windows Security > Virus & threat protection > Protection history.

Bug reports are welcome in [Issues](../../issues). Please add a screenshot, a note of where it happened,
and `San4FullMap.log` from the game's `English` folder.

## For developers

This repository holds the English translation tables and the source code of the patch. It does not contain
the game, its program or its data files.

| Path | Contents |
|---|---|
| `tr/` | Translation tables: interface, messages, officer and place names, lettering |
| `glossary/` | Glossary of game terms |
| `src/` | Source of `ddraw.dll` (C): display, camera, sound, translation and layout; `build.sh` builds it with MinGW |
| `launcher/` | Source of the launcher and the patcher (C#), with `build_release.bat` |
| `font/` | The pixel font, and Almendra Bold for two titles |
| `tools/` | Python tools: file formats, extraction, builder of `San4_EN.dat` |
| `NOTES.md` | Technical notes: file formats, program addresses and how the parts fit together |

## Credits

- Translation and programming: **Motrini**, made with Claude
- The titles "Semifinal" and "Final" are drawn with
  [Almendra Bold](https://fonts.google.com/specimen/Almendra) by Ana Sanfelippo (SIL Open Font License)
- Romance of the Three Kingdoms IV with Power Up Kit © Koei Tecmo. This is an unofficial fan project, not
  affiliated with or endorsed by Koei Tecmo. 三國志 and Romance of the Three Kingdoms are trademarks of
  Koei Tecmo Games Co., Ltd. You need your own copy of the game to use this patch.
