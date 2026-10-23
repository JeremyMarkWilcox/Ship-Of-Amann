# Borg type 8: 2D pictures

A **Borg 8** file is a flat picture. Menus, fonts, logos, portraits, the
splash screens and the pause screen backgrounds are all Borg 8 files.

This page comes from `include/borg/borg8.h` and `src/borg/Image.cpp`. Read
[borg-common.md](borg-common.md) first. **(guess)** marks what the code
doesn't prove.

## Layout (`Borg8Data`, follows the 8-byte header)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 2 | `format` | 1 RGBA32, 2 RGBA16, 3 IA16, 4 CI8, 5 IA8, 6 I8, 7 CI4, 8 IA4, 9 I4 |
| 0x02 | 2 | `Width` | in pixels |
| 0x04 | 2 | `Height` | in pixels |
| 0x06 | 2 | — | unknown |
| 0x08 | 4 | `palette` | offset of the palette (only for CI8 and CI4; otherwise set to NULL at load) |
| 0x0C | 4 | `offset` | offset of the pixels |

The pixels are stored row by row, in the N64's usual texel formats:
- 4-bit formats pack two pixels in a byte
- the palette is 16-bit RGBA colours (16 entries for CI4, 256 for CI8)

Numbers for many pictures are in `include/borg/Borgindecies.h` (`BORG8_*`).

## How the game uses it

- **Loading:** `loadBorg8(n)` always makes a private copy, and
  `borg8_func_a` turns the two offsets into pointers.
- **Drawing:** `N64BorgImageDraw` draws a part of the picture at a position,
  scaled and tinted. The RDP's texture memory holds only 4 KB, so a big
  picture is drawn in horizontal strips: it loads a strip, draws it, then
  loads the next one.
- **Coordinates:** positions are for a 320x240 screen. `borg8DlistInit`
  sets the scale for the real screen size.
