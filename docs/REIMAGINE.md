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
