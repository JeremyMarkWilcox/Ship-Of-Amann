# Gwernia Reborn

A native PC port of *Aidyn Chronicles: The First Mage* (N64, 2001, US Rev 1), built from its
decompilation on [libultraship](https://github.com/Kenix3/libultraship). Bugs are fixed;
quality-of-life changes are options you can turn on or off.

## You need your own ROM

To play, you supply your own legally dumped US Rev 1 ROM of the game. This repository contains no game
data and never will.

## Status

Early. The project is in stage A2: getting the code to compile on PC. See
[docs/PORT_PLAN.md](docs/PORT_PLAN.md).

## Building

Coming in task T3; see [docs/PORT_PLAN.md](docs/PORT_PLAN.md).

## Credits

- **TallGaming**: the byte-matching C++ decompilation this port is built from.
- **[blackgamma7](https://github.com/blackgamma7/Aidyn)**: the base project the decompilation started
  from (the ROM layout, symbol tables, headers and Ghidra pseudocode). Used with permission.
- **Thanked by the base project:** halibabica (hacking and modding of Aidyn), TiberGuy (AidynEditor),
  Zoinkity (art assets and compression), Wiseguy (compiler analysis and recomp data), example6 (image
  identification).

- **[Harbour Masters](https://github.com/HarbourMasters) and Kenix3**: [libultraship](https://github.com/Kenix3/libultraship),
  the library this port runs on.
- **Tools behind the decompilation:** decompals (old-gcc), n64decomp (libreultra), RocketRet (modern-asn64),
  ethteck and contributors (splat), Decompollaborate (spimdisasm, rabbitizer).

Third-party material, where it comes from and under what terms: [THIRD_PARTY.md](THIRD_PARTY.md).

## Disclosure

The decompilation's C++, headers and documentation were written with AI assistance (Anthropic's Claude)
under the direction and review of its maintainer. The base project (blackgamma7/Aidyn) was made without AI.
No leaked Nintendo material (SDKs, source, libraries, documents) was used.

## Licence

GPL-3.0: see [LICENSE](LICENSE).
