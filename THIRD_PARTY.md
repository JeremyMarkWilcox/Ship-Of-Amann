# Third-party material: what is used, where it comes from, under what terms

Nothing in these lists is bundled unless the "In this repository" column says so. See README "Licence".

## Used by the PC port

| What | Source | Terms | In this repository |
|---|---|---|---|
| The game: Aidyn Chronicles: The First Mage (USA Rev 1) | the player's own cartridge dump | copyright THQ Inc. / H2O Entertainment; Nintendo | **no**: the port reads the player's ROM at run time; ROM files (`*.z64`, `*.n64`, `*.v64`) are git-ignored |
| The decompilation (the C++ in `src/` and `include/`) | TallGaming's matching decompilation, built on blackgamma7's base project | see the base project row | **yes**: this repository started as a copy of it |
| blackgamma7's original decompilation: splat yaml, symbol tables, headers, Ghidra pseudocode | [blackgamma7/Aidyn](https://github.com/blackgamma7/Aidyn) | **no licence file**; the author states no AI was used there | yaml and symbol file (mapped to Rev 1, now in `docs/reference/`) and parts of `include/`: **yes**; `src_pseudo/`: no. Permission: asked and given (2026-10-21) for a new, separate repository with thanks in the README |
| libultraship | [Kenix3/libultraship](https://github.com/Kenix3/libultraship) | MIT; its bundled libraries carry their own licences | **yes**: a git submodule, with our fixes applied when it's built (`cmake/patch-libultraship.cmake`) |
| lzokay (LZO1X decompressor) | [AxioDL/lzokay](https://github.com/AxioDL/lzokay), commit `db2df1fcbebc2ed06c10f727f72567d40f06a2be` | MIT, copyright (c) 2018 Jack Andersen (the notice is below) | **yes**: `src/lib/LZ01.cpp`, changed |
| RetDec (its NRV2B decompressor) | [avast/retdec](https://github.com/avast/retdec), commit `9450585772e6f1c18e5f0b2ad5518a18d6bce71e` | MIT, copyright (c) 2017 Avast Software (the notice is below) | **yes**: `src/lib/LZB.cpp`, changed |
| The list of game controllers | [mdqinc/SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), commit `3fcd764d7663159540146fc2840e044938581c1e` | zlib, copyright (c) 1997-2025 Sam Lantinga (the notice is in THIRD_PARTY_LICENSES.txt) | **yes**: `assets/gamecontrollerdb.txt`, only its lines for Windows |
| stb_vorbis (OGG decoder) | [nothings/stb](https://github.com/nothings/stb) | public domain or MIT, by Sean Barrett (the notice is at the end of the file) | **yes**: `src/lib/stb_vorbis.c` |
| The menus' art | Jeremy Wilcox's redraws of the game's menu pictures; the calendar page and the title card are the game's own, enlarged and cleaned up | the original pictures: copyright THQ Inc. / H2O Entertainment | **no**: a mod file in the release zip (`mods/00_Ship_Of_Amann_Art.o2r`) |

Until 2026-12-09 (U111) those two files were recreations of Markus Oberhumer's miniLZO and UCL (GPL-2.0-or-later). They
are no longer in the port.

## Used only by the archived N64 build (`legacy/n64/`)

These were needed to rebuild the original ROM byte for byte. The PC port doesn't use them.

| What | Source | Terms | In this repository |
|---|---|---|---|
| libultra 2.0I headers | [n64decomp/libreultra](https://github.com/n64decomp/libreultra), commit `1aca5c13ca041cef86f8dc194b727361dad9c09b` | no licence file; derived from Nintendo's SDK headers | **no**: was the `ultra/` submodule, never copied; removed in A2 task T1 (libultraship replaces it). The N64 build patched its copy of `gbi.h` (`legacy/n64/scripts/patch_gbi*.py`) |
| GCC 2.95.2 (32-bit x86 Linux build) | [decompals/old-gcc](https://github.com/decompals/old-gcc) release 0.17, `gcc-2.95.2.tar.gz`, sha256 `23da2192d39a6b829e8c5a26a1c8d211c4aa24849b71da088bc9a76e2e7ab781` | GPL-2.0-or-later | **no**: was downloaded by each user |
| modern-asn64 (SN-style assembler front end) | [RocketRet/modern-asn64](https://github.com/RocketRet/modern-asn64) | Unlicense (`legacy/n64/scripts/modern-asn64.LICENSE`) | **yes**: `legacy/n64/scripts/modern-asn64.py`, with changes marked `aidyn:` |
| GNU binutils (MIPS cross tools) | Ubuntu package `binutils-mips-linux-gnu` | GPL-3.0-or-later | no (system package) |
| splat (`splat64`) | [ethteck/splat](https://github.com/ethteck/splat) | MIT | no (pip, `legacy/n64/requirements.txt`) |
| spimdisasm, rabbitizer | [Decompollaborate](https://github.com/Decompollaborate) | MIT | no (pip) |
| asm-differ, decomp-permuter, m2c, g2dem (matching tools) | simonlindholm/asm-differ, simonlindholm/decomp-permuter (MIT), matt-kempster/m2c (GPL-3.0), the g2dem crate | their own licences | **no**: used while matching the code |
| SN Systems N64 tools (`cc1n64.exe`, `asn64.exe`, ...) | the base project had them in `sn/` | proprietary, no licence | **no**: removed from the decompilation and its whole history; never used |
| ultralib (decompals' libultra rebuild) | [decompals/ultralib](https://github.com/decompals/ultralib) | no licence file | **no**: never used by the build |

## Not used

No leaked Nintendo material (the 2020-21 "Gigaleak", leaked SDKs, original libultra source or `.a`
archives, SDK documentation) was used or looked at. The N64 build took libultra from the user's own ROM as
assembly; the PC port uses libultraship's reimplementation instead.

## Upstream acknowledgements (from the base project's README)

halibabica (hacking and modding of Aidyn), TiberGuy (AidynEditor), Zoinkity (art assets and compression),
Wiseguy (compiler analysis and recomp data), example6 (image identification).

## The MIT licence of lzokay and RetDec

Copyright (c) 2018 Jack Andersen (lzokay)

Copyright (c) 2017 Avast Software (RetDec)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of
the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
