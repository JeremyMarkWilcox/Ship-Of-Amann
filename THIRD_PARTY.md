# Third-party material: what is used, where it comes from, under what terms

Nothing in these lists is bundled unless the "In this repository" column says so. See README "Licence".

## Used by the PC port

| What | Source | Terms | In this repository |
|---|---|---|---|
| The game: Aidyn Chronicles: The First Mage (USA Rev 1) | the player's own cartridge dump | copyright THQ Inc. / H2O Entertainment; Nintendo | **no**: the port reads the player's ROM at run time; ROM files (`*.z64`, `*.n64`, `*.v64`) are git-ignored |
| The decompilation (the C++ in `src/` and `include/`) | TallGaming's matching decompilation, built on blackgamma7's base project | see the base project row | **yes**: this repository started as a copy of it |
| Base project: splat yaml, symbol tables, headers, Ghidra pseudocode | [blackgamma7/Aidyn](https://github.com/blackgamma7/Aidyn) | **no licence file**; the author states no AI was used there | yaml and symbol file (mapped to Rev 1, now in `docs/reference/`) and parts of `include/`: **yes**; `src_pseudo/`: no. Permission: asked and given (2026-10-21) for a new, separate repository with thanks in the README |
| libultraship | [Kenix3/libultraship](https://github.com/Kenix3/libultraship) | MIT; its bundled libraries carry their own licences | planned as a git submodule (A2 task T3) |
| miniLZO 1.06 (LZO1X) and UCL NRV2B decompressors | Markus F.X.J. Oberhumer, [oberhumer.com](http://www.oberhumer.com/opensource/) | GPL-2.0-or-later | the game ships them; `src/lib/LZ01.cpp` and `src/lib/LZB.cpp` recreate them and carry the original copyright and GPL notice; the project licence must be GPL-compatible (GPL-3.0 is) |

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
