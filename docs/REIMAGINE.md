# Reimagined: ideas for the reimagined game

The ideas that go beyond the shipped game: new branches, cut content brought back with new design, story changes,
and changes to the game's own rules (Jeremy, 2026-10-28: the original keeps its native gameplay, minus the broken
things).
They are not enhancements of the port (those keep ORIGINAL the default, stage L); they belong to the reimagined
version (Jeremy, 2026-10-28). **The sheet is the source**: the "Reimagined" tab of the tracker
("Aidyn_B1_Bug_Tracker", id `1UmPNhhDVWMvw-_3gwXA6cQQXSD-BynuCRE-GOS0fQMA`, sheetId 1846299041; columns ID, Idea, Where
in game, What the ROM has, Design, Open questions, Related rows, Status). This file mirrors it and keeps the
code-side notes (dialogue numbers, flags, item IDs) found while researching.

| ID | Idea | Related | Status |
|---|---|---|---|
| R01 | Farris and the Staff of Necromancy: kill him for it, or let him keep it and recruit him | B16, B08 | Idea |
| R02 | Sholeh's first meeting at the Ugarit inn: lines for when the desert scene was skipped | B09, B10 | Idea |
| R03 | Terminor shop hours that aren't annoying | B18 | Idea |
| R04 | Escape: a learnable spell that works | B30 | Idea |
| R05 | Chest loot fixed per chest: reloading gives the same roll | E06 | Idea |
| R06 | Faster combat | Q01 | Idea |
| R07 | Attacks that miss less often | Q02 | Idea |
| R08 | Party formations at the start of a battle | Q05 | Idea |
| R09 | Richer shop stock (Ugarit sells no reagents) | Q09 | Idea |
| R10 | Recruits' magic schools | Q10 | Idea |
| R11 | Fast travel between portals you have found | Q15 | Idea |
| R12 | A bigger party | Q19 | Idea |
| R13 | Area spells that hit reliably | Q17 (first half) | Idea |
| R14 | Area names: label the game's areas with their names | | Idea |
| R15 | A gentler opening and help finding the way (map markers, where to go next) | Q11 | Idea |
| R16 | More music: songs across the Overworld's silent cells and the silent regions | Q12 | Idea |

## R01. Farris and the Staff of Necromancy

- **Where:** the Eastern Beaches north of Ugarit, Overworld cells (17,19) and (18,19), after Shamsuk dies.
- **What the ROM has (L, 2026-10-28, from B16's research):**
  - The staff is **Ehud's Staff** (weapon `0739`: class 5, hit 50, damage 4, Control Zombies x10 at level 6, price
    0). Shamsuk carries it; his loot table (table 52, "Ehud") drops weapons 0%.
  - Farris's beach talk is **dialogue 1176** (map files 4424 and 4458, object 1), shown while computed flag 5146 holds:
    not met yet (464, set when the talk ends), Farris alive (450 `PartyFarrisDeath`), Shamsuk killed (458
    `KilledShamsuk`). Three answers: "What happened?" (he can't control the zombies), "Let me help you." ("Look for me
    tomorrow"), "Then give it up." (he refuses, threatens). None gives the staff; nothing follows up.
  - Dialogues 1173, 1174, 1241, 1250 and 1251 show the staff as a prop (commands 51 `ShowItem`, 52 `HideItem`); command
    38 `AddItem` is never used with it. No shop or chest has it.
  - Farris (entity 151, `0299`, level 25) joins with the Jester's Mace (`073F`).
  - The late story's "destroy the staff" lines: dialogues 1146 (line 218), 1148 (line 27).
- **Design (Jeremy):** two branches.
  1. Fight Farris and take the staff from him. His death flag 450 is set, and the show rules already treat him as dead.
  2. Let him keep it: he can be recruited, and the staff stays equipped on him (can't be taken off).
- **Open questions:**
  - A weapon slot that can't be unequipped is new: it must survive saves and a dismiss and re-recruit.
  - The "destroy the staff" lines assume the enemy holds it: a line or two of new text per branch.
  - Maybe a third path: talk him out of it with a Diplomat or Merchant skill check (dialogue already has skill
    checks, command 25).
  - Design it together with B08 (Farris stays after Shamsuk, or leaves without warning: his farewell is one trigger
    spot on the forest road, Overworld (9,8), K11m; left as shipped in the port).

## R02. Sholeh's first meeting at the Ugarit inn

- **Where:** the Ugarit inn; the Jundar Desert scene before it.
- **What the ROM has (K11k):** her inn talk, dialogue 1220, checks the desert meeting only for its greeting; every later
  branch is written as a second meeting ("Once again I've brought my questions", "I still owe you the life debt"). No
  lines exist for a first meeting there. Recruiting her works either way (K11f, B10 fixed in the port: a dialogue data
  fix in `src/port/dialogue_patch.cpp` adds her at line 12).
- **Design:** new lines for a first meeting at the inn (no life debt), branching off the existing greeting check.
- **Open questions:** the tone of a first meeting; whether the life debt the desert scene gives gets another way in.

## R03. Terminor shop hours that aren't annoying

- **Where:** Terminor (region 8), its shopkeepers.
- **What the ROM has (B18, L):** each keeper's figure follows computed flag 5284 ("CalendarToDNotNight"). By day only
  (bits 0280): STTE03 cell (1,5), STTE04 (3,3), STTE05 (1,3), STTE07 (5,1), STTE09 (1,9), STTE10 (5,3). By night only
  (0380): STTE02 (1,7), shop 65; STTE10 (5,5). Always: STTE06 (13,5), shop 69. Talks: dialogues 1128, 1129. Map files
  5057, 5189, 5211, 5228, 5233, 5241, 5247, 5261, 6232 (object 2, 4 or 8).
- **Design ideas:** every shop always open; or keep the schedule but make it readable (a sign or a line saying when a
  shop opens; a night market that is clearly one); or knock to wake a closed shop for a price.
- **Open questions:** whether the night-only shop stays special; whether other towns keep schedules too (only
  Terminor's keepers were listed).

## R04. Escape: a learnable spell that works

- **Where:** combat (a school 1 spell); a shop or chest for its scroll.
- **What the ROM has (B30, L):** spell Escape (`033C`, school 1, stamina 8, icon 7; text and visuals present). Its
  effect (`Entity.cpp`, `SpellInd_Escape`) calls `CombatEntity::Escaped()` on the target when the battle allows fleeing
  (`encounterDat.canFlee`). Only Ardra knows it (level 10); her figure (Erromon school, dialogue 1013) is no trainer.
  The Scroll of Escape (`110C`, price 5000) is in no shop, chest, loot table or dialogue.
- **Note: the likely soft-lock** (from the code, not run): `Escaped()` frees the target's cell and removes its figure
  at once, in the middle of the spell's animation; `FinishAttack` then waits on a figure that is gone. A monster
  flees through the same function on its own turn, outside any animation.
- **Design:** make the scroll obtainable (a shop or a chest); fix the timing so the target leaves after the spell's
  animation; test it with learn and cast script tools (new).
- **Open questions:** where the scroll is sold or found; whether Escape on the whole party ends the battle as a flight,
  and what a fled battle gives (loot, EXP).

## R05. Chest loot fixed per chest

- **Where:** every chest with a loot table (and its gold).
- **What the ROM has (E06, L):** `get_chest_loot` (src/data/ChestDB.cpp) rolls a chest's gold (`GoldLo`-`GoldHi`, x2), a
  reagent chance and up to six item drops from its loot table when it is opened, with the shared random-number
  generator (`rand_range`), which runs every frame; a reload rolls again. The opened flag then keeps the chest empty.
- **Design:** seed each chest's roll from its map file, object number and a seed made at a new game (kept in the save):
  the same roll every time in one game; a new game differs.
- **Open questions:** combat loot too (`calc_loot`, the same tables), or chests only; whether the seed is shown (shared
  seeds for challenge runs).

## R06. Faster combat

- **From:** Q01 (turns take 10+ s, big fights 30 min; spellcasting roughly doubles a turn). Not researched yet.
- **Where to look:** turn flow `src/combat/Turn.cpp`; actions and animations `src/combat/GameCombat.cpp`; the camera
  `src/combat/CombatCamera.cpp`. The port's turbo test tool (F5) already runs the game faster.
- **To decide:** faster animations and camera moves, skipped waits, a speed setting, or fewer turns (combat rules).

## R07. Attacks that miss less often

- **From:** Q02 (Brenna misses 90% with max DEX and Thrown 8; the party ~80% around level 7). Not researched yet.
- **Where to look:** melee `CombatEntity::AttackCalc1`; the ranged (~line 1453: night x0.7, a moving target x0.8, rain)
  and thrown (~line 1962) formulas in `src/combat/CombatEntity.cpp`.
- **To decide:** the hit formula (skill and DEX weight), the penalties, or a floor on the hit chance. Measure the real
  hit chances first (a data check over levels and skills).

## R08-R13 (moved from the tracker's Q rows, 2026-10-28; not researched yet)

- **R08, party formations (Q05):** the party's places at a battle's start are random (`Combat_GetSpawnPoint`,
  src/combat/Encounter.cpp, a `rand_range` row choice). To decide: a formation the player sets.
- **R09, richer shop stock (Q09):** src/data/ShopDB.cpp (75 shops; their lists were dumped for E01 and B18). Ugarit
  sells no reagents.
- **R10, recruits' magic schools (Q10):** src/data/EntityDB.cpp; four of the 14 recruits can't learn magic.
- **R11, fast travel between found portals (Q15):** `TeleportPlayer` (src/world/ZoneEngine.cpp); a visited portal would
  need remembering (a flag each, in the save).
- **R12, a bigger party (Q19):** MAXPARTY is 4, the bench (SaveEntity) 9; combat places, the party menu and the save
  are sized for it (a save-layout version, as K1). B07's revival and Q21's fall already loop over the whole party.
  Jeremy mentioned 8.
- **R13, area spells that hit reliably (Q17's first half):** src/combat/grid/Targets.cpp, CombatGrid.cpp. The
  movement area's edge (display) stays in the port as Q17.

## R14. Area names (2026-10-29; polish, for later)

- Label the game's areas with their names, shown in the game. Jeremy expects to set them by hand: the map files carry
  no names (the N64 Editor's region names are its own labels). To decide: how they show (on entering an area, on the
  map screen) and how an area's edges are set (by cell, by region).

## R15. A gentler opening and help finding the way (2026-10-30; from Q11)

- Reviews: a slow opening, areas that look alike, hours finding the King. Jeremy moved Q11 here: "a huge undertaking
  and changes the game". Not researched yet; the map screens are `src/ui/menus/WorldMap.cpp`, `src/world/MiniMap.cpp`.
  To decide: markers on the map screen, a pointer to the next quest step, a shorter opening. Goes with R14 (area
  names).

## R16. More music across the Overworld and the silent regions (2026-10-30; from Q12)

- **What the ROM has (N9 research, `docs/BUGS.md` Q12):** region songs (`BorgMaps::LoadMap`, `SetBGM` per cell:
  the lists of zone ids are in the code, re-run at every cell change) for Gwernia Castle, Erromon, Ehud's Tower,
  Ugarit, Chaos Isle, battles, 7 mage-school cells and the Overworld's south-east (13 cells 0x62C, 22 desert cells
  0x5EA); 13 music objects (`VOXEL_Audio` + `VoxAudio_BGM`, circles of 70-145 units on the towns' gates and the
  bog's tower door, loudness falling linearly with distance). 136 of the Overworld's 172 cells and eight whole regions
  (Port Saiid, Goblin Camp, Lighthouse, Terminor, Barrow, Roog's Cave, Ugarit2, the interiors) have no music.
- **Design (to decide):** which songs where: extend the zone lists (a song per terrain, or per area with R14's
  names), or place music objects with the N64 Editor (a mod: the point sources are map objects, so no code at all for
  those); a fade at the cell boundary instead of the ROM's hard stop (`clear_music_values`); whether the towns' point
  sources hold full volume inside their circle. Jeremy (2026-10-30): "it is a remastered. It isn't a QoL".
- **Open questions:** the songs available (the ROM's 30-odd Borg12 songs: cinematic tracks could serve as area
  music); whether silence on the roads was meant as atmosphere.

## Port features carried over

- The conversation skip (Q26, L9: hold Start 3 s, to the next question) is wanted in the Reimagined version too
  (Jeremy, 2026-10-29); it is port code (`src/port/dialog_skip.cpp`), so a Reimagined build has it as is.
