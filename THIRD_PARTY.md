# Third-party material: what is used, where it comes from, under what terms

Nothing in this list is bundled unless the "In this repository" column says so. See README "Licensing".

| What | Source | Terms | In this repository |
|---|---|---|---|
| The game: Aidyn Chronicles: The First Mage (USA Rev 1) | the user's own cartridge dump | copyright THQ Inc. / H2O Entertainment; Nintendo (libultra, IPL3 boot code, RSP microcode) | **no**: read from `baserom.us.z64` at build time; `*.z64`, `build/`, `asm/`, `assets/` are git-ignored |
| Base project: splat yaml, symbol tables, headers, Ghidra pseudocode | [blackgamma7/Aidyn](https://github.com/blackgamma7/Aidyn) | **no licence file**; the author states no AI was used there | yaml and symbol file (mapped to Rev 1) and parts of `include/`: **yes**; `src_pseudo/`: no. Permission: asked and given (2026-10-21) for a new, separate repository (not a fork, nothing pushed to theirs) with thanks in the README |
| libultra 2.0I headers | [n64decomp/libreultra](https://github.com/n64decomp/libreultra), commit `1aca5c13ca041cef86f8dc194b727361dad9c09b` | no licence file; derived from Nintendo's SDK headers | as the `ultra/` git submodule (a pointer), never copied; the build patches its copy of `gbi.h` (`scripts/patch_gbi*.py`) |
| GCC 2.95.2 (32-bit x86 Linux build) | [decompals/old-gcc](https://github.com/decompals/old-gcc) release 0.17, `gcc-2.95.2.tar.gz`, sha256 `23da2192d39a6b829e8c5a26a1c8d211c4aa24849b71da088bc9a76e2e7ab781` | GPL-2.0-or-later | **no**: the user downloads it to `tools/gcc-2.95.2/` |
| modern-asn64 (SN-style assembler front end) | [RocketRet/modern-asn64](https://github.com/RocketRet/modern-asn64) | Unlicense (`scripts/modern-asn64.LICENSE`) | **yes**: `scripts/modern-asn64.py`, with our changes marked `aidyn:` |
| GNU binutils (MIPS cross tools) | Ubuntu package `binutils-mips-linux-gnu` | GPL-3.0-or-later | no (system package) |
| splat (`splat64`) | [ethteck/splat](https://github.com/ethteck/splat) | MIT | no (pip, `requirements.txt`) |
| spimdisasm, rabbitizer | [Decompollaborate](https://github.com/Decompollaborate) | MIT | no (pip) |
| miniLZO 1.06 (LZO1X) and UCL NRV2B decompressors | Markus F.X.J. Oberhumer, [oberhumer.com](http://www.oberhumer.com/opensource/) | GPL-2.0-or-later | the game ships them; `src/lib/LZ01.cpp` and `src/lib/LZB.cpp` recreate them to match the ROM and carry the original copyright and GPL notice; the project licence must be GPL-compatible |
| SN Systems N64 tools (`cc1n64.exe`, `asn64.exe`, ...) | the base project had them in `sn/`; decomp.me has images | proprietary, no licence | **no**: removed from this repository and from its whole history. Not needed: the build uses GCC 2.95.2 |
| asm-differ, decomp-permuter, m2c, g2dem (matching tools) | simonlindholm/asm-differ, simonlindholm/decomp-permuter (MIT), matt-kempster/m2c (GPL-3.0), the g2dem crate | their own licences | **no**: used while matching the code, not needed to build |
| ultralib (decompals' libultra rebuild) | [decompals/ultralib](https://github.com/decompals/ultralib) | no licence file | **no**: not used by this build (an optional experiment in the private project only) |

## Not used

No leaked Nintendo material (the 2020-21 "Gigaleak", leaked SDKs, original libultra source or `.a`
archives, SDK documentation) was used or looked at. libultra is taken from the user's own ROM as assembly.

## Upstream acknowledgements (from the base project's README)

halibabica (hacking and modding of Aidyn), TiberGuy (AidynEditor), Zoinkity (art assets and compression),
Wiseguy (compiler analysis and recomp data), example6 (image identification).
