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

So far this builds an empty libultraship window titled "Gwernia Reborn"; the game code joins in the
next tasks ([docs/PORT_PLAN.md](docs/PORT_PLAN.md)). libultraship is a git submodule, pinned to its
release tag `2.0.0.0`.

### Prerequisites (Windows, x64)

- **Visual Studio 2022 Build Tools** (or Visual Studio 2022) with the "Desktop development with C++"
  workload, which includes the **MSVC v143** x64 compiler and a **Windows SDK** (10 or 11).
- **Git**, **Python 3** and **CMake** 3.24 or newer (CLion bundles CMake and Ninja).

libultraship's other dependencies (SDL3, GLEW, libzip, zlib, bzip2, nlohmann-json, tinyxml2, spdlog,
ImGui and a few small libraries) are downloaded and built automatically when CMake first configures the
project. That first configure takes a while (around 15-30 minutes) and needs an internet connection. On
Windows they come from [vcpkg](https://vcpkg.io), which is cloned into `build/vcpkg/` (git-ignored, shared
by all build folders). A `VCPKG_ROOT` environment variable is ignored, because the Visual Studio developer
environment sets it to Visual Studio's own read-only vcpkg. To use your own vcpkg checkout, pass
`-DVCPKG_ROOT=<folder>` when configuring (the build runs `git pull` in it).

### Getting the code

```
git clone --recursive https://github.com/JeremyMarkWilcox/gwernia-reborn.git
```

If you already cloned without `--recursive`:

```
git submodule update --init --recursive
```

### CLion

1. Open the `gwernia-reborn` folder.
2. *Settings > Build, Execution, Deployment > Toolchains*: add a **Visual Studio** toolchain (pointing at
   Visual Studio 2022) with architecture **amd64**, and move it to the top.
3. *Settings > Build, Execution, Deployment > CMake*: make sure the profile uses that toolchain, then let
   CMake load (the first time is the long dependency build described above).
4. Pick the **gwernia-reborn** configuration and build or run it.

### Command line

From an "x64 Native Tools Command Prompt for VS 2022":

```
cmake -S . -B build/x64 -G "Visual Studio 17 2022" -T v143 -A x64
cmake --build build/x64 --config Debug --target gwernia-reborn
```

The program is `build\x64\Debug\gwernia-reborn.exe`. vcpkg builds the dependencies with the newest MSVC
installed, and the game must use the same version or linking fails (for example `unresolved external symbol
__std_find_first_of_trivial_pos_1` in spdlog). If you have more than one v143 toolset installed and
Visual Studio's v143 default is an older one, use the Ninja build below, which takes the compiler
`vcvars64` selects (the newest).

Or, with Ninja (what CLion uses):

```
cmake -S . -B build/ninja-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/ninja-debug --target gwernia-reborn
```

It writes its settings (`gwernia-reborn.cfg.json`) and `logs/` next to the executable.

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
