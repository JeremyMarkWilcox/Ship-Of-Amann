# Watch list: things for testers to look out for

Places in the game that look or play wrong and need someone standing there to pin them down: **visual** (floating or
missing models, holes), **colliders** (walking through walls or under the map, invisible walls) and **conversation
camera** (a scripted shot that hides the speaker or looks at a wall). Each is fixed one at a time once its place is
known, most as a mod made with the N64 Editor (stage M). **The sheet is the source**: the tracker's "Watch list" tab
("Aidyn_B1_Bug_Tracker", sheetId 1188184751; columns ID, Kind, Where, What's wrong, Source, Related rows, Status, Fix).
This file mirrors it.

## For testers

- **Press F11 where it happens.** The port writes a report with a screenshot, the map, the cell and Alaron's position
  (`build/dev44/crashes/<date-time>/`, stage J). Send that folder; that's everything needed to find the spot again.
- **Conversation camera:** the camera can be turned with the right stick while walking (stage I2), but once a
  conversation starts every shot is the developers' (found 2026-10-29). Face who you talk to first; if a shot still
  hides the speaker, press F11 on that line.
- Collision: if you get stuck, are blocked by something you can't see, or fall through the ground, press F11 there.

## The list

| ID | Kind | Where | What's wrong | Source | Related | Status |
|---|---|---|---|---|---|---|
| W01 | Collider | Desert northwest of Ugarit (spot not known) | Walk through a wall into empty space or under the map | Tracker B12; not found in the editor or in game (2026-10-29) | B12 | Needs a report |
| W02 | Collider | Jundar Desert canyon (spot not known) | Walk through a wall, end up under the map | Tracker B12; not found | B12 | Needs a report |
| W03 | Visual | East edge of Darkling Bog (Overworld terrain 4), facing east | A hole in the sky | Tracker B31; not found with the editor's game view and walk mode | B31 | Needs a report |
| W04 | Collider | Chaos Island (Overworld (4-6, 22-23)), a tree by a rock wall near the Marquis | A texture wall blocking the path | Tracker B31; not found | B31 | Needs a report |
| W05 | Visual | Overworld (1,15), at (49, 47) | A boulder (model 2062) 5.0 above the ground (1 of 74 uses) | Data check, `AMANN_FLOATERS` (K11o) | B14 | Checked 2026-12-22: not floating. The boulder sits on the ground; the 5.0 is down to the floor of a small room under it |
| W06 | Visual | Overworld (5,23), at (33, 57) | Model 2288 18.3 above the ground (1 of 21 uses) | Data check, `AMANN_FLOATERS` | B14 | Checked 2026-12-22: not floating. One of a row of rocks set into the cliff's edge; the 18.3 is down to the ground below the cliff |
| W07 | Visual | Overworld (4,23) | Model 2196 5.7 above the ground (2 of 16 uses) | Data check, `AMANN_FLOATERS` | B14 | Checked 2026-12-22: not floating. Two of four matching pieces at one height along a wall; the 5.7 is down to the ground in front of it |
| W08 | Crash | Anywhere (seen twice during scripted runs: a hung death scene 1299; walking in Ehud Tower) | Access violation inside libultraship `Context::Tick` on a freed tickable component (0xDDDD...); reruns passed | Crash reports `build/dev44/crashes/2026-11-05-192351`, `2026-11-06-111407` (the dialogue tour, 2026-11-06) | U26 | Fixed 2026-12-22 (B135): `cmake/patch-libultraship.cmake`, fix 7 |
| W09 | Visual | Conversation cameras of dialogues 877, 886, 887, 900, 959, 963, 970, 979, 985, 1058, 1069, 1135, 1147, 1263, 1272, 1276, 1278, 1319, 1328 | The first frame shows a wall face, a cave face or grey void: the scene's camera object sits inside geometry (shipped data) | The dialogue tour's screenshots (`build/dev44/claude-view/dlgf/`) | R21 | Compare against the N64 before moving any |

## Notes

- The sky is a flat gradient with flat clouds, sun and moon (`Sky::RenderSky`): a "hole in the sky" can only be the
  world's models or the edge of the loaded cells (2026-10-29).
- The data check's floating-model listing (`AMANN_FLOATERS=1`) lists 388 map objects above the ground under them; most
  are meant (lamps, signs, birds, bridges). W05-W07 were the ones that float in only one or two of a
  model's uses (checked 2026-12-22: none of them floats).
