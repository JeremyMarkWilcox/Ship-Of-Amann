# Screenshots compared with approved copies (M25, from Eternal Chaos)

Built in Eternal Chaos and brought over 2026-11-23 (the same code in both games); Windows (the Linux check draws
nothing). A script's screenshot is compared with an approved copy of the same shot, so a run says which pictures
changed. Code: `src/port/screenshot.cpp`, `include/port/screenshot.h`.

## The files (beside the exe; the game's pictures: never in a repo)
- `screens/<name>.png`: a script's `screenshot <name>`, as before.
- `screens/approved/<name>.png`: the picture as it should be.
- `screens/changed/<name>.png`: for a changed shot, the new shot dimmed with every changed pixel red.
- `screens/compare.txt`: the last result of every shot, a line each:
  `<same|CHANGED|size|new> <name> <percent of the pixels changed> <worst difference> <width>x<height>`.

## What counts as changed
A pixel is changed when a colour channel differs by more than 12 of 255 (the frame is read back in 5 bits a channel,
so one step is 8). The picture is `CHANGED` when more than 0.05 percent of its pixels are, `size` when the shot and the
approved copy aren't the same size (another window size or resolution: approve again), `new` when there is no
approved copy yet. F12's shots and a bug report's aren't compared.

A changed shot is flagged, not a failure: a picture changes when the art does. The log says
`screenshot <name>: CHANGED from its approved copy: 2.31% of the picture ...`, and the script's last lines count them.
Check everything lists them under the script's row (still ok) and counts them in its summary (2026-11-23).

## Using it
1. Run scripts that take shots (`--script tools\port\scripts\menus.txt`, the tours, `check-everything.bat`).
2. The first time every shot is `new`: look at them, then approve:
   `ship-of-amann --approve-screens all` (or `--approve-screens <name> <name>...`), or the N64 Editor's
   File > Screenshots (Approve, Approve all changed and new; Shot / Approved / Difference open the pictures; in its
   Eternal Chaos build: the Ship Of Amann build greys the window out for now).
3. After a change to the game, run the same scripts again: `compare.txt`, the log and the editor's window show what
   changed; approve the ones that are meant.

Pictures match run to run on the same PC, build and window size (the game runs on a fixed clock under a script). A
graphics driver update or another resolution can move a few pixels or all of them: approve again.

## Checked
The data check's section "M25 screenshots compared with approved copies" (4 checks, with made-up pictures through
the same save a real shot takes): a PNG the port wrote reads back pixel for pixel; new, same, a one-step difference
still the same, a changed block CHANGED with its difference picture, another size, approving one and all.
