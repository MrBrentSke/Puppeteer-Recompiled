# Third-party parts

- **ps3recomp-ce** (MIT): `patches/ps3recomp-ce-puppeteer.patch` changes it, and `CMakeLists.txt`, `main.cpp`, `stubs.cpp` and `port_extension.*` started from its project template. Its licence:

  > MIT License
  > 
  > Copyright (c) 2026 Ned Heller / sp00nznet and the ps3recomp-ce Contributors
  > 
  > Permission is hereby granted, free of charge, to any person obtaining a copy
  > of this software and associated documentation files (the "Software"), to deal
  > in the Software without restriction, including without limitation the rights
  > to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  > copies of the Software, and to permit persons to whom the Software is
  > furnished to do so, subject to the following conditions:
  > 
  > The above copyright notice and this permission notice shall be included in all
  > copies or substantial portions of the Software.
  > 
  > THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  > IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  > FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  > AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  > LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  > OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  > SOFTWARE.

- **stb_image** (public domain / MIT): `puppeteer/stb_image.h`, licence text at the end of the file.
- **Cinzel** and **Jost** fonts (SIL Open Font License 1.1): `puppeteer/OFL-Cinzel.txt`, `puppeteer/OFL-Jost.txt`.

- **7-Zip's 7z reader** (Igor Pavlov, public domain): `launcher/7z`, unchanged, from https://github.com/ip7z/7zip.
- **RPCS3** (GPL-2.0, https://github.com/RPCS3/rpcs3) is not part of this project or its downloads. When the player says yes, the launcher gets the makers' own
  build from https://github.com/RPCS3/rpcs3-binaries-win and runs it once, as a separate program, to open the code of the player's own disc.

## Extra parts in the download (Releases)

The download has a `kit` folder with the tools that build the game on your own PC. The licence texts are in `kit/licenses`.

- **clang and lld** 18.1.8, from [llvm-mingw 20240619](https://github.com/mstorsjo/llvm-mingw/releases/tag/20240619) (Apache 2.0 with LLVM exception), unchanged.
- **Python** 3.12.7, from [python-build-standalone 20241016](https://github.com/astral-sh/python-build-standalone/releases/tag/20241016) (PSF licence), with unused parts left out.
- **mingw-w64** 11.0.1 headers and libraries (public domain and permissive licences), unchanged from the Ubuntu 24.04 package `mingw-w64-x86-64-dev`.
- **libstdc++, libgcc and their headers** 13.2.0 (GPL 3 with the GCC Runtime Library Exception), unchanged from the Ubuntu 24.04 package `gcc-mingw-w64-x86-64-posix` 13.2.0-6ubuntu1+26.1. Source: [launchpad.net/ubuntu/+source/gcc-mingw-w64](https://launchpad.net/ubuntu/+source/gcc-mingw-w64) and [ftp.gnu.org/gnu/gcc/gcc-13.2.0](https://ftp.gnu.org/gnu/gcc/gcc-13.2.0/).
- **glslang** (BSD and others) and **SPIRV-Tools** (Apache 2.0) by Khronos.
- **SDL2** (zlib licence): `SDL2.dll`.
