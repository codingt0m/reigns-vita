# Reigns (PS Vita) – Unofficial port

[Français](README.md) · **English**

A free, unofficial port of *Reigns*, the card game by Nerial published by Devolver Digital, for PS Vita. The game does not run in an emulator: its engine was rewritten for the console, and it reads the pictures, sounds and texts from **your** Android copy.

### [⬇ Download Reigns-Vita-v1.1.1.vpk](https://github.com/codingt0m/reigns-vita/releases/download/v1.1.1/Reigns-Vita-v1.1.1.vpk)

You need this file and **your own APK** of *Reigns* for Android, version 2.0.88. The APK is not provided. Nothing to compile, nothing to prepare on a PC. [How to install](#installation).

**Version 1.1.1**: **the game has been played and tested on a real PS Vita** over several sessions: graphics, sound, touch, buttons, saving, menus and trophies. It runs at 60 frames per second. Installing from an APK was tested there too. If you find a bug, please report it.

| A card | The choice |
|---|---|
| ![A card and its question](docs/captures/carte.png) | ![The tilted card shows the answer](docs/captures/choix.png) |
| **The kingdom menu** | **The settings** |
| ![The kingdom menu](docs/captures/royaume.png) | ![Volume, voices and language](docs/captures/parametres.png) |
| **Preparation, on first launch** | **The LiveArea** |
| ![Preparing the data](docs/captures/installation.png) | ![The LiveArea screen](docs/captures/livearea.png) |

*Captured on a real PS Vita set to French. Game images © Nerial, Devolver Digital.*

## What works
- The game from start to finish: cards, reigns, duels, effects, the dungeon and the endings.
- Music, sound effects and voices.
- Touch and buttons, including in the menus.
- The game's 12 languages. It starts in the language of your console.
- Automatic saving after every card. When you come back, you get the same card.
- 63 trophies, with the NoTrpDrm plugin (see below).

The installation messages are in English, or in French if the console is set to French. In French, about a hundred texts of the mobile game are corrected.

Missing compared with the mobile game: the warning video at startup, the glow during the devil's visit, a few sound filters and the online leaderboard.

## Installation
**No game files are provided.** You need your own copy of *Reigns* for Android, **version 2.0.88**, as an APK. Without it, the port shows a message and stops there.

You also need:
- a PS Vita with HENkaku, h-encore or Ensō, and [VitaShell](https://github.com/TheOfficialFloW/VitaShell);
- *Enable Unsafe Homebrew* ticked in the HENkaku settings;
- `libshacccg.suprx` in `ur0:data/`, as for most ports. [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) installs it from the console.

1. Download `Reigns-Vita-v1.1.1.vpk` from the [Releases](../../releases) and install it with VitaShell.
2. Copy your APK to `ux0:data/Reigns/` (create the folder if it does not exist). Its name does not matter. If your copy is split into several `.apk` files, copy them all.
3. Keep 80 MB free on the memory card, then launch the game. On first launch it prepares its data and shows its progress: allow about 45 seconds. This only happens once.
4. Once the game has started, you can delete the APK from the console.

### Getting the APK from your phone
If *Reigns* is installed on your Android phone, you can extract the APK from a PC with [adb](https://developer.android.com/tools/adb), once USB debugging is enabled:

```
adb shell pm path com.devolver.reigns
```

The command prints one or more paths. Fetch each file with `adb pull` followed by the path, without the word `package:`. The game's version is shown on its page in the Android settings: it must be 2.0.88.

### Troubleshooting
- **A message is shown**: it says what is wrong (missing APK, wrong version, incomplete copy or full memory card). Fix it, then press Cross to retry.
- **The game closes before showing anything**: check `libshacccg.suprx` and the unsafe homebrew option.
- **The APK is rejected**: open it on a PC with 7-Zip, go to `assets/bin/Data` and compare these three files. The size of the whole APK can vary from one copy to another, even with identical contents.

   | File | Size | CRC32 |
   |---|---|---|
   | `data.unity3d` | 18,404,701 bytes | `4FB19BBF` |
   | `sharedassets0.resource` | 36,171,237 bytes | `B196493C` |
   | `resources.resource` | 9,969,472 bytes | `DBE18E11` |

### Updating and saves
To move to a new version, install its VPK over the old one: your save is kept. If a version asks to prepare the data again, put the APK back in the folder.

Your save is the file `ux0:data/Reigns/save.json`. Keep a copy before deleting this folder. To uninstall everything, delete the bubble, then the `ux0:data/Reigns/` folder.

### Trophies
They require the [NoTrpDrm](https://github.com/Rinnegatamante/NoTrpDrm) plugin. Without it, the game works, but without trophies.

1. Copy `NoTrpDrm.suprx` to `ur0:tai/`.
2. Add the line `ur0:tai/NoTrpDrm.suprx` under `*main` in `ur0:tai/config.txt`.
3. Restart the console, then launch the game.

Trophies have been tested on a real PS Vita and work.

## Controls
| | In game | In menus |
|---|---|---|
| **Touch** | Swipe the card left or right; touch the gauges to open the menu | Tap, drag the lists |
| **← →** or left stick | Tilt the card; press again to confirm | Move, adjust |
| **↑ ↓** | | Move, scroll |
| **Cross** | Confirm the answer | Confirm |
| **Circle** | Put the card back in the centre | Close |
| **START** | Open the menu | Close the menu |
| **L / R** | | Change tab |

Volume, voices, language and resetting your game are in the settings.

## Building
Not needed to play. You need CMake and [VitaSDK](https://vitasdk.org) with its libraries (including vitaGL, vitaShaRK, SceShaccCgExt, SDL2, math-neon and taiHEN), and the `VITASDK` variable set. No game files are needed.

```
cmake -S . -B build
cmake --build build
```

The package is `build/Reigns-Vita.vpk`.

## Reporting a bug
Open an [issue](../../issues), in French or English, saying what you were doing and, if possible, with a photo of the screen. Attach `ux0:data/Reigns/journal.txt`: it shows where startup stopped. Never attach your APK or the `jeu` folder.

## Credits
- ***Reigns***: Nerial, published by Devolver Digital. If you do not own the game, buy it.
- **Port**: codingt0m, with the help of an AI (Claude).
- **Libraries**: [VitaSDK](https://vitasdk.org), [vitaGL and vitaShaRK](https://github.com/Rinnegatamante) by Rinnegatamante, SDL2, and the [stb](https://github.com/nothings/stb) libraries by Sean Barrett.
- **Trophies**: NoTrpDrm, by Rinnegatamante.
- **Sound**: Vorbis header tables from [vgmstream](https://github.com/vgmstream/vgmstream).
- **Font** of the first installation screens: [Share Tech Mono](https://fonts.google.com/specimen/Share+Tech+Mono), by Carrois Type Design, under the SIL Open Font License.

The icon, background and trophies shipped in the VPK are original drawings. On first launch, the icon, background and loading screen are replaced by ones the program composes from the artwork in your APK. The new icon may need a console restart to appear on the home screen.

## Source layout
- `src/import/`: reading the APK and preparing the data;
- `src/core/`: the rules of the game;
- `src/engine/`: graphics, text and sound;
- `src/game/`: screens, menus and trophies;
- `donnees/` and `vita/`: the files shipped in the VPK;
- `licences/`: the texts of the libraries' licences.

## Licence
The code in this repository is under the MIT licence (see [LICENSE](LICENSE)). It does not cover the game, its images, sounds and texts, or the screenshots. The libraries and the font keep their own licences (see [LICENCES.md](LICENCES.md), in French).

## Disclaimer
Fan project, not affiliated with Nerial or Devolver Digital. This port is free and must not be sold. Please do not distribute the game's files: not the APK, not the prepared data, not a VPK containing them.
