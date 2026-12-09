# VICE C64 for RetroFW

Commodore 64 emulator (VICE 2.4, x64) for RetroFW handhelds (RG300, RS-97, LDK), with a handheld quick menu and fixes for saving settings.

> **Status:** tested on a desktop build of the same code, not yet confirmed on real hardware. Reports are welcome in the Issues.

## Install

Download `vice-c64-retrofw-*.ipk` from the [Releases](../../releases) page, copy it to the SD card and install it like any RetroFW package. It installs to `/home/retrofw/emus/vice/` and appears in gmenu2x as **VICE C64**.

## Quick menu (SELECT)

| Item | What it does |
|---|---|
| Load game | Pick a .d64/.t64/.prg/.crt… file and start it (autostart) |
| Insert disk/tape | Put a disk in drive 8 or a tape in the datasette, without restarting |
| Next disk | Swap to the next disk of a multi-disk game (shows e.g. 2/3) |
| Save state / Load state | One state per game, in `saves/<game>.vsf` |
| Button mapping | Per game: map the d-pad and A/B/X/Y/L/R to joystick actions or C64 keys (`saves/<game>.map`) |
| Joystick | Swap joystick port 1/2 |
| Virtual keyboard, Warp speed, Reset | |
| Save settings | Settings are also saved when you quit |
| All settings | The complete VICE menu |

B goes back. The file browser starts in `/home/retrofw/roms/c64` and remembers the last folder.

Tapes: PLAY is pressed automatically when the C64 asks for it; `.t64` files are loaded through VICE's kernal traps.

## Building

The build makes one fully static MIPS binary (musl + SDL 1.2), using [zig](https://ziglang.org) as the cross compiler and the static SDL from the [uae4all2 RetroFW port](https://github.com/eldontyrellcorp/retrofw-uae4all2) (`retrofw/build-deps.sh`).

```sh
TC=/path/to/tc/bin DEPS=/path/to/prefix sh build/retrofw/build.sh
```

Output: `build/retrofw/vice-c64.ipk`. A `flex` command must exist on PATH for configure only (the lexer sources are pre-generated).

RetroFW changes are marked `#ifdef RETROFW` (mainly `src/arch/sdl/x64_ui.c`, `uimenu.c`, `uifilereq.c`, `kbd.c`, `src/resources.c`, `src/autostart.c`). See the original `README` for VICE itself. Licence: GPL v2.
