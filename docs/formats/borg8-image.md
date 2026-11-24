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
| 0x06 | 2 | `unk06` | 0 in all 560 pictures of the ROM. **The port: the HD factor** (below) |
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

## HD pictures (the port, 2026-11-23)

A mod can carry a picture redrawn at 2 to 8 times the size (Jeremy's UI and fonts: 4). The file is an ordinary
Borg 8 file but for two things:
- the word at 0x06 is the factor **k** (`Borg8_PortScale`, `include/borg/borg8.h`; 0 or 1: an ordinary picture);
- the pixels are **Width x k by Height x k**. `Width` and `Height` stay the original's.

So everything that lays out by a picture's size (48 lines in 14 files) is untouched, and pictures can be replaced one
at a time, each with its own factor: nothing moves on screen.

- **Formats:** 8, 16 or 32 bits a pixel (RGBA32 for full colour, IA8 / IA16 for the white pictures the code tints,
  CI8 with its 256 colours). No 4-bit ones. At most 4096 pixels wide. `convert_b8.cpp` refuses anything else, and a
  file whose pixels are short.
- **The draw:** `N64BorgImageDraw` hands an HD picture to `Port_Image2DDrawHD` (`src/port/image2d_sharp.cpp`) after
  its wide-window step: the sharp mode's draw with the picture's own pixels in the copy's place (blocks of up to
  1016 texels, the same screen rectangle as the original's strips, the wide kind of rectangle in a wide window).
- **The filter:** smooth (bilinear), whatever the 2D FILTER setting says: that setting is for the original's
  pictures. `AMANN_HD_FILTER=crisp` (an environment variable) draws them with point sampling, to compare.
- **Fonts:** an HD sheet keeps the grid (the main font: 3 columns x 46 rows; cells 12 x 9, so 48 x 36 at factor 4).
  `Font::SetupBorg8` measures it its own way (`PortMeasureHDSheet`): **a character is as wide as the last column of
  its cell with a pixel that isn't all zero bytes, on any row**, rounded up to a whole pixel of the original's size
  (the text code counts in those). The sheet's maker marks the width with pixels that are transparent but not zero
  (white with no alpha, 0xF0 in IA8, as the ROM's sheets do) and leaves the rest of the cell zero. (The ROM's own
  rule, the top row against a key pixel, can't be kept by a paint program.) Four cells of the ROM's main font (98,
  101, 102, 112) fill their cell with 0xF0 and are cut by the key: a maker copying widths takes the game's measure,
  not the pixels.
- **Not for the sky's gradients** (`BORG8_SkyGradient0-7`): `Sky.cpp` reads their pixels as Width wide.
- **Checks:** the data check's section "HD pictures" (9 checks: the converter's rules, the rectangle against an
  ordinary picture's whole, stretched, in part, as a full page and in a wide window, the filter, the count, an HD
  sheet's widths). The log's "2D draws" line ends with the HD draws so far.
