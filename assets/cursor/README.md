# The pointer's pictures (U46f)

Jeremy's art for the mouse's pointer in menus. Put here:

- `cursor.png`: the pointer. Meant as 16 x 16 (any size up to 256 works), RGBA, see-through where it isn't drawn.
  It clicks with its top-left pixel.
- `cursor-press.png` (optional): shown while the left button is held down. The same size as `cursor.png`.

The game draws each picture pixel as one game pixel (the window's height / 240, rounded), with hard edges, so a 16 x 16
picture is as big as an item icon. Without `cursor.png` the system's arrow stays. The game looks for `cursor/` beside
the exe first (the testers' zip has the pictures there: `tools/port/package.ps1` copies them), then for
`assets/cursor/` under the folder it was started from (the repo, while developing). The F2 panel keeps the system's
arrow.
