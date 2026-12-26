# Puppeteer: Recompiled

*The curtain rises again, now on PC.*

An unofficial, work-in-progress native PC port of the 2013 PlayStation 3 game *Puppeteer*, by **MrBrenske**, built together with Claude (AI).
It uses static recompilation with [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce).

> **There is no game in here.** No game code, no game files and no keys, also not in the download.
> You need your own legally obtained copy of the game. Please don't ask for or share game files here.

## How to play

You need Windows 10 or 11 (64-bit), a processor with AVX2, a DirectX 12 graphics card, 3 GB of free space, and a decrypted copy of
your own **European** disc (BCES00935, version 1.00).

1. Download `Puppeteer-Recompiled-…-Windows-x64.zip` from **[Releases](../../releases)** and unpack it in a normal folder, such as Documents.
2. Start **Puppeteer Launcher.exe** and choose your game (a folder with `PS3_GAME`, or a decrypted ISO). It also asks for `EBOOT.elf`:
   make that with RPCS3 (Utilities, Decrypt PS3 Binaries) from `EBOOT.BIN` in `PS3_GAME/USRDIR`.
3. Click **Build game**. Your PC builds the game from your own copy. This happens once and takes some minutes.
4. Click **Play**.

**Other launchers:** the download has a `recomplauncher.json` for [RecompLauncher](https://recomplauncher.com). The same options work anywhere:
`"Puppeteer Launcher.exe" --prepare --game=<folder or ISO> --eboot=<EBOOT.elf> --data=<folder>` builds the game without a window, and
`"Puppeteer Launcher.exe" --play --data=<folder>` starts it.

Don't share the `Puppeteer.exe` that comes out: it holds the game's own code.

*Puppeteer* is the property of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Sony.

## What works

- The game runs from the first act to the credits in an automated walk through every scene. Normal play is still being tested.
- 720p up to 4K, and 60 frames per second (the game logic stays at 30, the GPU makes the in-between frames)
- Theatre lighting: light beams from the game's own lamps, soft shadows, bounce light and glow
- Keyboard, mouse and controller, all remappable
- Faster loading
- A launcher that finds and checks your own copy, unpacks a decrypted ISO, builds the game from it and changes the settings (English and Dutch)
- Debug Mode in the pause menu: free camera, cheats, model viewer, texture viewer (English and Dutch)

## Known problems

- A rare crash with an unknown cause. A guard on Windows is meant to catch it.
- Two-player mode has not been tested.
- Button icons always show PlayStation buttons.

## What is in here

| Folder | Contents |
|---|---|
| `puppeteer/` | Everything written for this game: display, lighting, input, Debug Mode |
| `builder/` | Builds the game from the player's own copy |
| `launcher/` | The Windows launcher; `launcher/bouw.sh` builds it with mingw-w64 |
| `patches/` | Changes to ps3recomp-ce |
| `spu/` | Registration table for the recompiled SPU programs (not the programs themselves) |
| `windows/` | Files for building and running on Windows |
| `tools/` | Test and helper scripts, written for one specific Linux setup |
| `docs/` | Technical notes (in Dutch) |

## Building

Players don't need this: the launcher does it all. For developers:

- `builder/build_game.py` goes from `EBOOT.elf` to `Puppeteer.exe`: it checks the file, translates the PowerPC and SPU code with
  ps3recomp-ce, compiles the result and links it with our own code. The launcher runs it with the kit from the download.
- `builder/make_kit.sh` puts that kit together and `builder/make_release.sh` makes the zip. `builder/check_kit.py` looks for pieces of the game in it.
- To work on the port itself: get ps3recomp-ce at commit `7cd6f8a`, apply `patches/ps3recomp-ce-puppeteer.patch`, run
  `build_game.py --only-lift` to translate your own game, put its `ppu` output in `recompiled/` and its `spu` output in `spu/`, and build with
  CMake. `windows/confwin.sh` shows the settings for a Windows build made on Linux.

The translated code is derived from the game. **Never commit it.** The `.gitignore` blocks the usual names.

## Licence

Our own code is under the MIT licence, see `LICENSE`. Other parts are listed in `THIRD_PARTY.md`.
