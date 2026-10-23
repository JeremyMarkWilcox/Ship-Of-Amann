# debug/: debug-only code

The developers built a debug version of the game with extra tools. This
retail cartridge (US Rev 1) still calls some of them, but their insides were
switched off when the game was compiled for release (`#if DEBUGVER`).

## The files

| File | What it does |
|---|---|
| `N64Print.cpp` | the on-screen debug message box (`N64PRINT()`). In the debug build L fades it and R+Start switches it on or off; in the retail game almost every function is empty or returns a fixed value. The debug-build code is kept in the file (under `#if DEBUGVER`) so the original behaviour stays readable. |

Header: `include/debug/N64Print.h`. Nothing here is parked: all 10 functions
match.

Other debug leftovers live with the code they belong to, for example the
retail crash screen in `engine/crashInfo.cpp` and the debug drawing helpers
in `engine/Gfx.cpp`.
