# Rogue for the BBC Micro (PiTubeDirect Native ARM)

A port of the classic Unix game **Rogue 5.4.4** (*Exploring the Dungeons of Doom*, by Michael Toy, Ken Arnold and Glenn Wichman) to the **BBC Micro Model B**, running on a **PiTubeDirect** Raspberry Pi co-processor in **Native ARM** mode.

The original game code is kept as close to the Unix version as possible. Underneath it are two small layers written for the BBC:

| Folder | What it does |
|---|---|
| `beebrt/` | Runtime: start-up code, the calls to the BBC's operating system across the Tube, and file handling (whole-file loads and saves, with LZSS-compressed saved games so they fit on a DFS disc) |
| `beebcurses/` | A small curses library with just the functions Rogue needs, drawing through VDU codes. It has a PC back end too, for testing in a Linux terminal |
| `roguebeeb/` | Rogue 5.4.4, with the machine-dependent code replaced by `mdbeeb.c` and a start menu in `beebstart.c` |

## Features

- **Save mode** (saved games are kept, so you can reload after dying), **Hardcore** (original rules) or **Invincible** (a cheat ring of invincibility; no Top Ten entry)
- **Unix look** (letters and symbols, as on the original) or **DOS look** (smiley face, item pictures and double-line walls)
- **BBC screen** (MODE 0) or **Raspberry Pi HDMI screen in colour**
- Solid walls, Z X : / movement keys as well as the cursor keys and hjkl, SHIFT LOCK as run mode, game commands on the function keys

## What you need

- BBC Micro Model B
- PiTubeDirect co-processor (Pi Zero tested), with `cmdline.txt` on its SD card containing `copro=15` (Native ARM) and `vdu=1` (needed for the HDMI colour option). `cmdline.txt` must stay a single line.
- A DFS or MMFS disc system
- Optional: a mini-HDMI cable from the Pi to a screen, for colour

## Building (Linux)

Install the tools once (Debian, Ubuntu or Mint):

```
sudo apt install build-essential gcc-arm-none-eabi libnewlib-arm-none-eabi libncurses-dev
```

Then build:

```
cd roguebeeb
make beeb      # makes ROGUE and ROGUE.inf for the BBC
make pc        # optional: makes rogue_pc to play-test in a Linux terminal
```

The three folders must stay side by side, because `roguebeeb/Makefile` uses `../beebrt` and `../beebcurses`.

## Putting it on a disc

Put **only `ROGUE`** onto an **empty** DFS disc image, with load and execution addresses of **8000 / 8000** (that's what `ROGUE.inf` holds; MMB Explorer reads it if it sits next to `ROGUE`). The game makes its own `SCORES` and save files. Putting other files on the disc first can lead to saves overwriting the program.

## Running

```
*DIN 8          (or whichever MMFS slot holds the disc)
*RUN ROGUE
```

If the start-up banner doesn't mention the Native ARM co-processor, type `*FX 151,230,15` then press Ctrl-Break.

## Credits and licence

Rogue is copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman, and is distributed under the BSD-style licence in `roguebeeb/LICENSE.TXT`, which must be kept with the source. The Rogue 5.4.4 source used as the starting point came from https://github.com/Davidslv/rogue.

PiTubeDirect is by Hoglet, Dominic Plunkett and contributors: https://github.com/hoglet67/PiTubeDirect
