# Puppeteer: Recompiled

*The curtain rises again, now on PC.*

An unofficial, work-in-progress native PC port of the 2013 PlayStation 3 game *Puppeteer*, by **MrBrenske**, built together with Claude (AI).
It uses static recompilation with [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce).

> **This repository contains no game.** No game code, no game files, no keys and no ready-to-play download.
> You need your own legally obtained copy of the game. Please don't ask for or share game files here.

*Puppeteer* is the property of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Sony.

## What works

- The game runs from the first act to the credits in an automated walk through every scene. Normal play is still being tested.
- 720p up to 4K, and 60 frames per second (the game logic stays at 30, the GPU makes the in-between frames)
- Theatre lighting: light beams from the game's own lamps, soft shadows, bounce light and glow
- Keyboard, mouse and controller, all remappable
- Faster loading
- A launcher that finds and checks your own copy of the game, unpacks a decrypted ISO and changes the settings (English and Dutch)
- Debug Mode in the pause menu: free camera, cheats, model viewer, texture viewer (English and Dutch)

## Known problems

- A rare crash with an unknown cause. A guard on Windows is meant to catch it.
- Two-player mode has not been tested.
- Button icons always show PlayStation buttons.

## What is in here

| Folder | Contents |
|---|---|
| `puppeteer/` | Everything written for this game: display, lighting, input, Debug Mode |
| `launcher/` | The Windows launcher; `launcher/bouw.sh` builds it with mingw-w64 |
| `patches/` | Changes to ps3recomp-ce |
| `spu/` | Registration table for the recompiled SPU programs (not the programs themselves) |
| `windows/` | Files for building and running on Windows |
| `tools/` | Test and helper scripts, written for one specific Linux setup |
| `docs/` | Technical notes (in Dutch) |

## Building

There is no one-click build yet; this is for people who know their way around recompilation.

1. Get ps3recomp-ce at commit `7cd6f8a` and apply `patches/ps3recomp-ce-puppeteer.patch` with `git apply`.
2. Use the decrypted executable from **your own** copy of BCES00935 v01.00 (Europe). Its SHA-256 is in `docs/NOTITIES.md`.
3. Recompile the PPU code with ps3recomp-ce. `tools/relift.sh` shows the options and hook addresses.
4. Recompile the SPU programs. `tools/zetkern.py` and `tools/zetom.py` show how the extra ones were done.
5. Build with CMake. `windows/confwin.sh` shows the settings for a Windows build made on Linux.

6. Put `Puppeteer.exe` and the launcher in one folder and start the launcher. It does not build the game for you yet.

The output of steps 3 and 4 is derived from the game. **Never commit it.** The `.gitignore` blocks the usual names.

## Licence

Our own code is under the MIT licence, see `LICENSE`. Other parts are listed in `THIRD_PARTY.md`.
