# The story run and story points (M16, from Eternal Chaos)

A testing net for the story: the game plays its own story, step by step, checks each step, and saves a **story
point** after each one. A point loads in seconds, so any part of the story can be played or tested without playing
up to it. Built in Eternal Chaos (its M16, M17 and M20) and brought over 2026-11-23: the same code in both games. Ship
Of Amann plays the original story, so its path can grow step by step to the whole game; M01-M03 are written so far.

## The files
- `tools/port/story/main.txt`: the story path. `setup` (once, after the new game), then `step <id> [<variant>]`
  blocks; each holds indented script lines (`include/port/script.h` has every command). An id is a quest guide step
  (`M01`-`M46`, `O01`-`O18`, `src/port/guide.cpp`) or a name of its own; a `#` comment after the id is what the
  editor shows. Script lines and flag numbers only: no game text in the repo.
- `tools/port/story/profiles.txt`: `profile <name>` blocks of script lines put on top of a point (a level, gold,
  items...): one point tested with different characters. One example (`example`) so far.
- Found beside the exe, or in the repo two folders up (`build/dev44`), or in the working folder.

## Running
- `ship-of-amann --story-run [from <step>] [to <step>] [slow]`, or a script line `story-run [from <step>] [to <step>]
  [slow]`.
  From a new game (or the point before `from`), each step is played, then checked:
  its own `expect` lines; nothing left open (popups closed, no text box), the player standing; for a guide step, the
  step no longer current and the next main step current (the guide's own rules, whatever the guide setting); then
  the state dumped, saved as `saves/library/story-<step>.sav`, loaded and compared (`state-compare`).
  A step whose checks failed stops the run **before its save** (the old point stays); a step that fails after its
  save (the compare) loses its note, so `story-point` says to run the story again.
- **The run is fast (M17):** every step starts at turbo 16 (16 game retraces per drawn frame, silent) with the skip
  tool on (A through a scene's lines, Start through a cinematic, the pages after a battle), and its checks run at
  turbo 16 too. Turbo changes nothing in the game (its clock counts retraces, drawn or not); the skip tool's presses
  only come sooner than the step's own. Measured on M01-M03: the same flags, and story points equal to a slow run's
  in everything but the play time (220 s of game time against 293 s; at turbo 16 about 15 s on the clock, with a few
  more for the new game). A step that needs the game's speed or its own presses says so in its lines (`turbo 1`,
  `skip off`): the next step starts fast again. `slow` at the end of the line runs it all at the game's speed, with
  only the step's own presses: to watch a run.
- The report: `logs/story-run.txt` (beside the exe): each step `ok` with its time and the flags it set and cleared
  (named where `include/game/Flagindecies.h` names them), or `FAILED` and why; the log has the `FAILED` lines (they
  say `script line <n>` of the run's own script: the step is the report's).
- `ship-of-amann --story-point <step> [profile <name>]`, or a script line `story-point <step> [profile <name>]`:
  a new game, the point loaded, the profile's lines, then the player (or the script) has the controls. A point
  whose path lines (the setup and every step up to it) changed since it was made is still loaded, with a warning to
  run the story again (the note `story-<step>.txt` keeps the date and a hash of those lines).
- The editor: File > Story points lists the steps and their points, plays from one (with a profile) and runs the
  story (all, or from a step); its window shows the last report. (In its Eternal Chaos build: the Ship Of Amann build
  greys the window out for now.)

## Writing a step
- Start each step where the last one left the player; warp only where the story itself moves the player (or where a
  walk would only test walking). `talk` from far away crashes the camera: warp next to the talker first.
- Finish with what the story sets: `expect flag <n> on` (the guide step's done flag: `src/port/guide.cpp`).
- The skip tool presses A at a question too (the first answer). A step that picks another answer: `skip off` before
  the talk, the answer, then `skip on`.
- Close what a step opens: a trainer's screen is game state 5 (`press-until game 1 B`), a shop 7; a popup can come a
  moment after a screen closes (`wait 60` before `press-until popup 0 B`). `use` and saves work only while walking.
- A dialogue spot (`use <object>` on a type 9 map object) starts its dialogue whether the story is there or not;
  test from the spot the story uses.
- **The guide's check:** after a guide step, the next main step in the guide's table that isn't done must be current
  (a sub-step such as M30a counts: its name is the step's id). Where that step needs a flag a later place sets, the
  step's lines go on to that place. A step that still can't pass it takes a name of its own (none since M30a, M30b
  and M33a, 2026-11-24); two guide steps one talk runs together are one step under the second's id (M24, M42).
- **`compare-ignore <prefix>...`** (2026-11-24): a known difference this step's save and load make, left out of the
  run's compare (the dump's key names: `member0.exp`); with a comment saying why. M42 has the one so far.
- **Wandering monsters stay off** (`battles off` in the setup): a step that turns them on for its own fights turns
  them off again (M21-keeper), or a party catching the player at a later warp ends the run.

## Recording a step (M20)
A step can be written by playing it. While the recorder is on, the game writes what happens as a step's script lines:
not the buttons pressed, but the words a step is written in.
- **Start and stop:** F4 in the game (a note on the map: `RECORDING: F4 STOPS`); `ship-of-amann --story-point <step>
  --record-steps` (recording from the moment the player has the controls; the editor's File > Story points, **Record**
  on a point's row); a script's `record-steps start` / `record-steps stop`.
- **Written to** `logs/recorded-step.txt` beside the exe (the last one; the editor's Story points window shows it,
  with Copy) and `logs/recorded-steps/step-<date>-<time>.txt` (every one).
- **What is written:** `skip off` (a recorded step carries its own presses); a `warp` to where the recording began;
  the walk as `walk-to` points (the path walked, straightened; a tool's `warp` as a `warp`); A on an object as `use
  <object>`, on a talker as `talk <hex entity>`; a conversation as `wait-until box 1`, each question answered as
  `press-until answers <n> A`, `answer <k>`, then `press-until box -1 A`; a fight as `win-battle` with the skip tool
  for its pages (a fight in which the player's fighter never got a turn, a scripted one, as A through it); a shop or
  a trainer's screen as its wait and B out; a cinematic as Start through it; a popup on the map as B; a change of
  region (a door, a scene that moves the player) as `wait-until region <n>`. Each wait's timeout is the usual one, or
  twice what it took while recording and ten seconds.
- **At the end:** `expect flag <n> on` for each story flag the stretch set (twelve at most; the calendar's, the
  weather's and the terrain's flags, which follow the clock, chance and the ground, go in a comment with the rest).
- **Then:** the file's step is named `NEW`: give it its name (a guide step's id checks the guide too), read it
  through, paste it into `main.txt`, and run the story from it. The run saves and loads between steps, so a recorded
  step starts from its own `warp`.
- **Not recorded:** what is bought, sold or trained (the screen is closed with B: add `buy` / `train` lines by hand if
  the story needs them); the pause menu; a fight's own moves. A walk is replayed in straight lines between its points:
  where a recorded walk squeezes past something, check the step once.

## The path so far
- M01: Edur's talk at the start (flag 45). M02: the forest road, the goblin ambush and the dream (47).
  M03: Oriana's hut: her talk (50), walking to the door (51 comes on on the way), the door out to Gwernia's map.
- **M04-M43 (2026-11-24, the test audit's item 8):** made from the story tour's six scripts (2026-11-04; they live
  beside their saves in `build/dev44/saves/library`, git-ignored), one step per section: 45 steps from a new game to
  the dragon Rooughah. Each warps next to its talker or trigger (the story is tested, not the walking: Jeremy) and
  wins the story's fights with `win-battle`; each starts with `skip on`, as the tour played them, so a `slow` run
  works too. Steps of their own beside the guide's: `leave-castle` (98), `yeraza-invite` (169), `yeraza-dinner`
  (190, 192: O07's flag), `school-hall` (217), `M21-keeper` (the keeper's talk and the three parties on his rock),
  `M33-shamsuk` (458; since 2026-11-24 `M33`, and M30 is split into M30, M30a and M30b: 47 steps, each new guide step
  checked). Not on it yet: M16 (optional) and the O steps.
- Linux (2026-11-24): the 45 steps pass in 2,136 s of game time (2,225 s `slow`, the same story flags); `./check
  --script` with `story-run` takes about 63 s there. The first three alone: 221 s of game time, about 4 s.
- **Found by the run (2026-11-24):**
  - **The Shadow merge's +5 protection is lost at the next load** (`ShadowMergeBoost` adds it to the sheet's
    protection, which the save doesn't keep: the load rebuilds it from the gear): the original's own bug. **Fixed the
    same day** (U41, tracker B93: a load gives it back while flag 566 is set); M42's `compare-ignore member0.exp` gone,
    so its compare is the test.
  - **The quest guide showed no main step** between the goblin chief and leaving his camp (M10 needed 156), and after
    sailing back from Cradawgh it showed M30 (Niesen at the inn) before M28 (M28 needed 327 and 335, set on leaving
    Port Saiid and reaching Talewok; M30 needs only 320). Seen with the `guide` script line at those moments. **Fixed
    the same day** (`src/port/guide.cpp`, `docs/PORT_PLAN.md` V4): M10 needs Kitarak's death (154), M28 the voyage
    back (323). M09 and M27 still go on to the camp's exit and to Talewok: Txomin's talk wants 156, Ardra's scene 327
    and 335.
  - **The other two gaps, filled the same day** (Jeremy: "I rather have too many than annoying gaps"; V5 in
    `docs/PORT_PLAN.md`): between Niesen's talk and the trigger on the way to the tower (M31 needs 403) two new main
    steps, M30a (Tamberlain's scene in Terminor, 413) and M30b (the road south to the trigger, 403); between Shamsuk
    and the desert gate (M34 needs 477) M33a. Their hints are drafts for Jeremy to write. A throwaway build that logged
    every moment the player walks with no main step current found these two gaps on the whole path, and none after.
