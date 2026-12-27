# Puppeteer: Recompiled

*The curtain rises again, now on PC.*

An unofficial, work-in-progress native PC port of the 2013 PlayStation 3 game *Puppeteer*, by **MrBrenske**, built together with Claude (AI).
It uses static recompilation with [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce).

> **There is no game in here.** No game code, no game files and no keys, also not in the download.
> You need your own legally obtained copy of the game. Please don't ask for or share game files here.

## How to play

You need Windows 10 or 11 (64-bit), a processor with AVX2, a DirectX 12 graphics card, 3 GB of free space, and a copy of your own
**European** disc (BCES00935, version 1.00).

1. Download `Puppeteer-Recompiled-…-Windows-x64.zip` from **[Releases](../../releases)** and unpack it in a normal folder, such as Documents.
2. Start **Puppeteer Launcher.exe** and choose your game: an ISO, or the folder with `PS3_GAME`. That's all it needs.
   The code on a PS3 disc is encrypted. The free program [RPCS3](https://rpcs3.net) opens it, in the background: the launcher uses the RPCS3 on your PC,
   or, when you say yes, gets the newest one from [its makers' GitHub](https://github.com/RPCS3/rpcs3-binaries-win/releases), checks it, and removes it again afterwards.
3. Click **Build game**. Your PC builds the game from your own copy. This happens once and takes some minutes; later updates usually take less than a minute.
4. Click **Play**.

**Other launchers:** the download has a `recomplauncher.json` for [RecompLauncher](https://recomplauncher.com). The same options work anywhere:
`"Puppeteer Launcher.exe" --prepare --game=<folder or ISO> [--get-rpcs3] --data=<folder>` builds the game without a window, and
`"Puppeteer Launcher.exe" --play --data=<folder>` starts it.

Don't share the `Puppeteer.exe` that comes out: it holds the game's own code.

### Which copies work?

| Copy | Works |
|---|---|
| European disc (BCES00935), folder or decrypted ISO | Yes |
| The same disc as an encrypted ISO, with its `.dkey` or `.key` file next to it (same name) | Yes |
| Digital version (pkg, such as NPEA00439) | Not yet |
| American, Japanese and Asian versions | Not yet |

The code of every version is a little different, so each one needs its own work. **Do you own another version?** Install or unpack it, choose its folder
in the launcher, and post the `version-info.txt` it makes in an [issue](../../issues). That file holds only numbers, nothing of the game. Please never post game files.

*Puppeteer* is the property of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Sony.

## What works

- The game runs from the first act to the credits in an automated walk through every scene. Normal play is still being tested.
- 720p up to 4K, and 60 frames per second (the game logic stays at 30, the GPU makes the in-between frames)
- All 14 languages of the European disc: pick one in the launcher
- Theatre lighting: light beams from the game's own lamps, soft shadows, bounce light and glow
- Keyboard, mouse and controller, all remappable
- Faster loading, and every effect ready before you see it: the launcher collects the game's 323 small drawing programs from your own disc, so the picture doesn't stutter at scene changes
- Steady frame timing: every picture stays on screen for the same time, as on the console, and the extra pictures of the 60 fps mode never hold the game up
- A launcher that takes your ISO or folder, opens and checks it, builds the game from it and changes the settings (English and Dutch)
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
- `effects/make_effects.py` collects the drawing programs from the disc. `places.txt` only says where they are, `pipelines.txt` how the game uses them.
- `builder/make_kit.sh` puts that kit together and `builder/make_release.sh` makes the zip. `builder/check_kit.py` looks for pieces of the game in it.
- To work on the port itself: get ps3recomp-ce at commit `7cd6f8a`, apply `patches/ps3recomp-ce-puppeteer.patch`, run
  `build_game.py --only-lift` to translate your own game, put its `ppu` output in `recompiled/` and its `spu` output in `spu/`, and build with
  CMake. `windows/confwin.sh` shows the settings for a Windows build made on Linux.

The translated code is derived from the game. **Never commit it.** The `.gitignore` blocks the usual names.

## Licence

Our own code is under the MIT licence, see `LICENSE`. Other parts are listed in `THIRD_PARTY.md`.
