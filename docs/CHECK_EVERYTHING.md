# Check everything (M18, from Eternal Chaos)

One command that runs every standing check, one after another, and gives one pass / fail report. Built in Eternal
Chaos and brought over 2026-11-23 (the same code in both games; each has its own list).

## Running it
- **`check-everything.bat`** in the repo's root (a double click): runs it and shows the report at the end.
- `ship-of-amann --check-everything` (the same; `start "" /wait build\dev44\ship-of-amann.exe --check-everything`
  from a terminal). Exit code 0: everything passed; 1: something failed; 2: it couldn't start (a box says why).
- **`check-everything.bat quick`** / `ship-of-amann --check-everything quick`: **the quick list**
  (`tools/port/check/quick.txt`, the test audit, 2026-11-23): the data check, the six scripts that record their sound
  and the bug scripts (`bug-*`), `throw-target` (B65's shot), with the sounds' SHA-1s: about 40 minutes, for a look
  after a change. The full list before a build goes out. The report is the same file; its head says "(the quick
  list)" after the time.
- **`check-everything.bat release`** (or `release quick`; the test audit's item 7, 2026-11-24): the same with
  `build\release`'s exe, the testers' build (README, "Building"), before each zip: optimised code can
  behave differently from the Debug build (uninitialised memory, undefined behaviour). Any folder under `build\`
  works: `check-everything.bat <folder> [quick]`. The report and the runs' logs are in that folder
  (`build\release\logs\check-everything.txt`). Its screenshots are compared with `build\dev44`'s approved copies
  (the .bat copies the new and newer ones into `build\release\screens\approved` first) and its sounds with the same
  SHA-1s: a difference only the release build shows is a finding (the optimiser), not a new value for the list.
  `tools\port\package.ps1` warns when the build hasn't passed the full list since its exe was built.
- The N64 Editor: **File > Check everything**: a button, and the report as a page that fills in while it runs (in its
  Eternal Chaos build; the Ship Of Amann build greys the window out for now).

The exe starts itself again for each run and waits for it, so the game's window opens and closes by itself, once
per script and once for the story run. Leave the windows alone while it runs (a script ignores the controller, but a
closed window is a failed run). On Windows a script plays at the game's speed (its sound is recorded): Ship Of
Amann's list has every script in `tools/port/scripts` (161 on 2026-12-23), about two hours in all, so it suits a run
while you're away; put a `#` before lines to run fewer, or run the quick list. `sweep7` is
another list: the data check and the 31 scripts written or changed for the fixes of the test sweep of 2026-12-23
(`check-everything.bat sweep7`, about 40 minutes). The story run is fast (M17).

## The list: `tools/port/check/everything.txt`
One line per run, in the order they are run; `#` starts a comment.
- `data`: the data check (`--check-data`).
- `script <name>`: `tools/port/scripts/<name>.txt` (`--script`).
- `story`: the story run (`--story-run`, `docs/STORY_RUN.md`). It makes the story points again.
- `sound <name> <SHA-1>`: the standing list of the recorded sounds. After the runs, `audio/<name>.wav` (beside the
  exe; a script's `audio-dump <name>`) must have been written by this check and have that SHA-1 (the file's, as
  `sha1sum` or `certutil -hashfile <file> SHA1` give it; the SHA-1 a script logs is of the samples alone, another
  number). The game runs on a fixed clock, so a sound is the same run after run until the game changes.
  **A sound changed on purpose:** the report shows the new SHA-1; put it in the list (and in `quick.txt`). The values
  are the same on Windows and Linux. The first Windows run (2026-11-23) gave other values for all five: a script's
  `screenshot` waits a retrace for its frame on Windows, and on Linux, where nothing is drawn, it went on at once, so
  each shot put Windows a retrace behind (and `fight`'s battle went another way). The Linux check waits the same
  retrace now, and its five sounds equal Windows' byte for byte. `menus`' sound isn't listed: it still differs (its
  Controls page waits for a press, which times out on Linux).

A new regression script: add a `script` line (and a `sound` line if it records one; a bug's script goes on the quick
list too). **Every script in `tools/port/scripts` is on the list and passes** (the test audit, 2026-11-23): the data
check's section "M18 check everything's lists" fails for a script that isn't on it, a line naming no script, or a
quick list whose scripts aren't all on the full list or whose `sound` lines differ from it (a sound changed on purpose
changes in both). Runs that are tours, not tests, live elsewhere: the dialogue tour's screenshot runs are in
`tools/port/tours/dialogue-shots` (Windows; they fail on Linux, which draws no frames).

`tools/port/check/<name>.txt` is a list of its own: `--check-everything <name>` (`quick`, or one made for an
afternoon's work: letters, digits, - and _).

## The report: `logs/check-everything.txt` (beside the exe)
Written again as each run starts and ends, so it can be watched.

    Check everything, 2026-11-12 16:50:01
    state: done in 77 s                      (while it runs: "state: running script fight (13 of 21)")
    result: PASSED (21)                      (or "FAILED (2 of 21)"; only once done)
    ok      data            30.5 s  478 passed, 0 failed (30.5 s)
    FAILED  script fight    4.5 s   2 FAILED line(s)
        script line 12 FAILED: ...
    -       story                            (not run yet)
    FAILED  sound fight             is <SHA-1>, the list has <SHA-1>

A row is `status <tab> what <tab> time <tab> summary`; its details (the run's `FAILED` log lines, the data check's
`[FAIL]` lines, a failed story step) are the lines under it, four spaces in. A script's screenshots CHANGED from
their approved copies (`docs/SCREENSHOTS.md`) are listed under its row too, and its summary counts them ("passed; 1
screenshot(s) CHANGED from the approved copies"); the row stays ok (a picture changes when the art does: look, then
approve again or fix). Since 2026-11-23 (the test audit: B65's test is `throw-target`'s approved shot). Each game run's whole log is kept as
`logs/check-everything/<name>.txt` (`story.txt` for the story run); the data check's is `logs/check-data.txt`, the
story's report `logs/story-run.txt`.

A run that never ends is stopped (the data check after 20 minutes, a script after 30, the story after 60) and fails.
A second check started while one runs is refused; a check that died leaves its report saying "running": delete the
report (or wait 40 minutes) to start again.

## The code
`src/port/check_all.cpp` (`include/port/check_all.h`): the list, the runs' results, the sounds, the report; plain
C++, run on Linux too (`check --check-everything <exeDir> [<list>]`). Starting the exe: `port/main.cpp` (`RunSelf`,
SDL's processes). The editor: `src/editor/EditorCheckAll.cpp`, `CheckReport.cpp` (it runs the full list).
