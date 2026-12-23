# PandoryDX-Amiga

Better Amiga support for a Pandora Box DX arcade cabinet that runs PandoryDX.

Add Amiga games from the USB stick, change emulator settings with the arcade controls, and stop the cabinet's buttons from typing letters into your games. After PandoryDX is installed, the SD card can stay in the box.

![The settings menu](docs/settings-menu.png)

## What you get

- **Button fix.** The cabinet's buttons are wired as keyboard letters, and the emulator passed those on to the Amiga. Fire also typed an "A", for example, which made the car in the *All Terrain Racing* Christmas demo invisible while accelerating. The buttons no longer type letters.
- **Settings menu.** Hold **D + E** for about a second during a game. Choices are saved for each game.
- **Amiga 500 mode** for older games that misbehave on an Amiga 1200.
- **A newer emulator** (P-UAE 2.6.1 with fixes up to December 2026) next to the original one.
- **Trackball as a mouse** (experimental, see below).

Your existing emulator is not replaced. The installer keeps a backup of your `pandory.xml` and only changes the Amiga lines in it.

## What you need

- A Pandora Box DX with PandoryDX installed on its SD card. This was made and tested on one **DX 3A**; other models are untested.
- A USB stick, formatted as FAT32.
- Your own Kickstart files. They are copyrighted and **not included**:

| File name | Kickstart | MD5 |
|---|---|---|
| `kick40068.A1200` | 3.1 for the Amiga 1200 | `646773759326fbac3b2311fd8c8793ee` |
| `kick34005.A500` | 1.3 for the Amiga 500 | `82a21c1890cae844b3df741f2762d48d` |

## Install

1. Copy everything **inside** the `stick` folder to the root of the USB stick. You should then have `pandory_config` and `roms_pandory` there.
2. Put the Kickstart files in `roms_pandory/bios`. Create the folder if it isn't there.
3. Put the stick in the box and start it.
4. Run **install-amiga** from the game menu. It is near the end of the list. Wait until you are back in the menu.
5. Switch the box off and on.

Something wrong? Look in `pandory_config/install-log.txt` on the stick.

**To undo it**, run **restore-config** from the game menu and restart the box. This puts your original `pandory.xml` back, without any changes you made to it since installing.

## Add games

1. Put each game in its own `.zip` file. A bare `.adf` does not start.
2. Copy the zip to one of the folders below.
3. Restart the box. New games appear at the end of the list.

| Folder in `roms_pandory` | Use it for |
|---|---|
| `amiga` | Most games. Starts as an Amiga 1200 |
| `amiga500` | Older floppy games that have problems in `amiga` |
| `amiga-light` | Heavy games: draws every 2nd frame, with simpler sound |
| `amiga-new` | Games that need the newer emulator. It is a bit slower |
| `amiga-trackball` | Mouse games, played with the trackball |

What can be in the zip:

- **Floppy images**: `.adf`, `.adz`, `.dms` or `.fdi`. With several disks in one zip, the first one is started; there is no known way to change disks in the Pandora menu.
- **WHDLoad games**: the *unpacked* game, with its `.slave` file directly in the zip and not in a folder. An `.lha` inside a zip does not work.
- **Hard disk images**: `.hdf`.

Keep a game under about 30 MB unpacked, because it is unpacked into memory.

## Settings menu

Hold **D + E** for about a second while playing. The game pauses.

| Control | Does |
|---|---|
| Joystick up/down | Choose a setting |
| Joystick left/right | Change it |
| A | Change or select |
| B | Close |

Settings with a `*` need **Restart game**. In `amiga-new`, quit the game and start it again instead: restarting from the menu can give a black screen there.

| Problem | Try |
|---|---|
| Slow game or crackling sound | *Screen updates*: every 2nd. *Sound quality*: simple |
| An old game misbehaves | *Amiga model*: A500, then *Restart game* |
| Long loading times | *Disk speed*: 2x or more. Some games need normal speed |
| You want to start over | *Back to standard settings* |

Settings are stored in `pandory_config/amiga-settings` on the stick.

## Buttons in Amiga games

| Cabinet button | Amiga |
|---|---|
| A | Fire |
| B | Second fire button / right mouse button |
| C | Space |
| D | Up (jump) |
| E | Right Shift |
| F | Switch between joystick and mouse |
| 1P Start | Left mouse button |
| Coin | On-screen keyboard |

Hold 1P Start for the Pandora menu.

## Known limits

- The box is not fast. Many AGA games (made for the Amiga 1200) are too heavy for it. Amiga 500 games usually do better.
- The trackball does not see very slow rolling. The trackball board itself leaves that out, so software can't fix it.
- `amiga-trackball` does not have the button fix or the settings menu yet. It expects the trackball board on `/dev/ttyUSB0`; speed and direction are set in `pandory_config/trackball.txt`.
- Saves made inside a game are probably lost. Use the Pandora menu's save states.

## How it works

The add-ons are small libretro cores that sit between RetroArch and the real Amiga emulator (`puae_libretro.so`). They pass everything on, answer some of the emulator's settings questions themselves, and draw the menu over the last frame.

| File | Source |
|---|---|
| `puaepad`, `puae500`, `puaelight`, `puaenewpad` | `src/amigapad.c`, built with different options |
| `tbpuae` | `src/tbpuae.c` |
| `puaenew` | [libretro-uae](https://github.com/libretro/libretro-uae), branch `2.6.1`, unmodified |

To build them yourself, run `src/build.sh` for the add-ons (needs clang, lld and llvm-strip) and `src/build-puaenew.sh` for the newer emulator (needs git, make and `pip install ziglang`).

## Credits and licences

- This project is licensed under the GNU GPL version 2, see [LICENSE](LICENSE). You may use, change and share it, as long as you share your version under the same licence, with its source.
- The menu letters in `src/font.h` come from the default bitmap font in [Pillow](https://github.com/python-pillow/Pillow) and keep their own terms.
- [P-UAE for libretro](https://github.com/libretro/libretro-uae) by its authors, under the GNU GPL version 2. `puaenew_libretro.so` is built from commit [`7cb57ad`](https://github.com/libretro/libretro-uae/tree/7cb57adb4b83f7d00c02c34f84a400afd4d0613e) with `src/build-puaenew.sh`. The licence is in [licenses/libretro-uae-COPYING](licenses/libretro-uae-COPYING).
- PandoryDX by [Team Pandory](https://github.com/TeamPandory).

This is an unofficial hobby project, not connected to Team Pandory, 3A or the libretro team. Use it at your own risk and keep a backup of your SD card and USB stick.
