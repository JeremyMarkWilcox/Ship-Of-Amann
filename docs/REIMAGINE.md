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
| R17 | The Dragon's horn test: a weak Troubadour can fail it (the written, bypassed branches) | sweep S-16 | Idea |
| R18 | The 20 shops no one can open: their stock brought into the game | sweep S-17, R09 | Idea |
| R19 | Cut spells and items given a place (12 unlearnable spells, amulets, wands, keys, maps) | sweep S-18, R04 | Idea |
| R20 | The monster parties that never appear | sweep S-19 | Idea |
| R21 | The cut dialogue: Farris's Oriana hint, the book's other messages, unplaced talks | sweep S-20 | Idea |
| R22 | Wind as its text says: it clears fog (as shipped it never does, and its end makes fog) | sweep S-10 | Idea |
| R23 | Armor's Strength requirement: the records carry one (Leather 7, plate 10-12, Sheridan's 20), never enforced | sweep 2 S2-04 | Idea |
| R24 | Equipment clones and price outliers (the Heater Shield is the Buckler exactly) | sweep 2 S2-07 | Idea |
| R25 | Nine journal entries no event writes (the Mirari caves, the first Dryad, the dark lighthouse, the knight on the road, the sea voyage, Fyrsil's hope, Lugash and the Horn under the Barrow, find Fyrsil) | sweep 3 C-04 | Idea |
| R26 | EXP outliers: the first map's Wolf (level 2) gives 450, Town Guard and Female Jundar (level 1) 250, the Giant Bat (level 2) 50 | sweep 2 S2-07 | Idea |
| R27 | A guide line on the ground: a path round cliffs and water to the quest guide's next door or goal | Q34 (stage V) | Idea |
| R28 | A bigger pack (128 different items now), and no gift lost when it's full | sweep 4 C4-05 | Idea |
| R29 | Equipment that shows what you gain and lose (green better, red worse), the same numbers in shops, who can equip what | N3, N5, U10, R23 | Moved to the port: Q35 |
| R30 | Fast travel by cart to towns and areas already visited (a setting: no carts, carts for a fee, free carts) | R11, R15, R14 | Moved to the port: Q36 |
| R31 | Camping for battles: ambushes that keep scaling, and a Hunt camp that always fights | R26 | Idea |
| R32 | Rebalance combat as one set: hit chances, Wall of Bones, level and stat caps, enemy strength | R06, R07, R13, R26, R31 | Idea |
| R33 | HD textures: pictures bigger than the original's (up to 255 x 255), drawn on the same models | the editor's E8f | Idea |
| R34 | The N64 Editor's next rounds, as the tool for building the Reimagined world | Q39, Q40, R14, R16, R33 | Ongoing |
| R35 | Eternal Chaos starts in full screen by default, and its settings pages fit (as Remastered's Q46) | Q46, T0b | Idea |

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

## R17-R22. From the bug sweep (2026-11-02; Jeremy: "make a note to explore in reimagined")

Cut or unfinished content the sweep found in the ROM's data (the whole evidence: `claude/SWEEP_FINDINGS.md` in the
claude.ai project). On the sheet's Reimagined tab (rows 18-23) since 2026-11-02.

- **R17, the Dragon's horn test (S-16).** Dialogue 1268 (Roog's Cave, "DragonStage", end flag 587), line 36: a
  Troubadour check (skill 9) with outcomes 0 -> line 37, 1 -> 43, 2+ -> 50. Lines 37 and 43 are jumps straight to 50
  (the success), so the written failures never play: 38-42 ("the sound is wrong your song is weak ... weak human
  remove yourself or burn") and 44-49 ("why is it the same but different from the song that was played at Darkling
  Hills", with a choice: "You have aged and hear things differently" -> "NO ... Begone!", or "I am the one who was
  there" -> on). **Open question:** what a failure costs (the scene ends with "Begone!": a retry later, a cost?).
- **R18, the shops no one can open (S-17).** 20 of the 75 shop records are never opened by a dialogue (a shop opens
  only with its keeper speaking, command 44). With stock worth having: **STUG09 (02D1)**, standing in Ugarit cell
  (1, 9) with a "news" talk (1203) and no shop line (three wands 1010, 100F, 100E; scrolls 115B, 1146, 1150
  Photosynthesis, 114C Light, 1135; the Lunar Ring 0C08; 0C0A); **STTA08-STTA11 (02AE-02B1)**, four Talewok scroll
  shops (20 scrolls, some sold nowhere else: vs Star, Dragon Flames, Immolation, Lightning, Strength, Dispel Star);
  **STTE01 (02B4)** Terminor weapons and armour, **STTE08 (02BB)** shields; STUG12 (02D4), STMI03 (029A), Xibid
  (02DB, weapons and a Sapphire), Cadme (02DD). The rest belong to non-merchants (a Dryad, Ardra, Bowden, Gabrion, Dust
  Devils: a reagent or two). Goes with R09 (Ugarit sells no reagents). **The shop tour (2026-11-06,
  `claude/SHOP_TOUR_PLAN.md`) confirms the 55 others open and sell as their data says**, and adds two shipped quirks:
  the Jundar canyon hermit Fyrsil (dialogue 1236, Overworld (17, 27)) trains with STUG02's record (Merchant 7, Shield
  10) because his avatar is a dialogue-entity ID (0x140D) that `init_skill_trainer` reads into the entity table at its
  list position (28): he could get a record of his own; Ugarit's seven 1204 keepers (and Terminor's STTE10 at (5, 5)
  and (1, 7)) stand only at night (flags 5283 / 5284 from the clock): a word in the guide, or daytime hours.
- **R19, cut spells and items (S-18).** No shop, chest, loot table, dialogue, trainer or recruit gives: the spells
  Escape (R04), Control Marquis, Detecting Traps, Opening, Wraith Touch, Crushing Death, Poison, Photosynthesis and
  Light (only in the unopened STUG09), Detect Moon Phase, Detect Sun Phase, Stealth; 15 of the 18 map items (the pause
  map comes from walking instead); the Wizard's Wand (0D0B), Boots of Striding (0F05), the Marquis', Mirror and Haste
  Amulets (1309, 1306, 1304), the ST Gem (1303), the Gem of Aspect (0D1C), wands Immolation (0D18), Teleportation
  (0D15), Frozen Doom (0D11), Darkness (0D10), vs Necromancy (0D06), the Blood and Skull Keys, the Letter to Kitarak,
  Sulphur, and 14 scrolls (among them Fireball's; the spell itself is taught). Four of the spells have no description
  text (Detecting Traps, Opening, Detect Moon, Detect Sun: the spell panel's lookup would need one, sweep S-14).
- **R20, monster parties that never appear (S-19).** Eight parties are shown by a flag nothing sets: on the first map
  (Overworld (9, 8)) two Wolves, a Giant Rat and a Goblin Scout (flags 52, 64); a Goblin Scout in (10, 8) and a Bear in
  (10, 9) (flag 64); a Lizard Man Sgt in Misc Interiors (11, 5) (1536); a Firelord in Ehud's Tower (7, 13) (4297).
  Probably a tutorial or story trigger that was removed.
- **R21, cut dialogue (S-20).** Farris's hint in 1168 behind flag 454 (lines 62-88: "Use the portals, use them well.
  Go where Oriana dwells. Go before you are too late and darkest magic seals her fate."); the talking book 1209's other
  messages behind flag 542 (lines 3-15, "...you must only find me and cast the spell of joining"); three shop talks
  placed nowhere (945, 1084, 1085); 52 stray lines in 34 dialogues (mostly alternate greetings).
  **The dialogue tour (2026-11-05, `claude/DIALOGUE_TOUR_PLAN.md`):** every line of the 883 dialogue files, with the
  unused ones marked, is in the spreadsheet "Aidyn dialogue" (`out/Aidyn dialogue.xlsx`): 1,143 lines nothing reaches
  (78 whole dialogues nothing starts, and lines with no path), 165 more behind Diplomat checks below 2 that never pass
  (the game's Diplomat check gives 2 at least: dialogues 872, 920 and others have a "poor diplomat" branch no player
  ever saw), and the rest marked used or unverified with the check that gates them. The Windows screenshots of every
  placed dialogue's first box (2026-11-06) add two polish lists: a second "this dialog isn't BORGED yet" placeholder,
  on a talking NPC in Ehud Tower cell (15,3) (dialogue 1327, flags 458/1425; 994 is the object one), and 19
  conversation cameras whose object sits inside geometry (877, 886, 887, 900, 959, 963, 970, 979, 985, 1058, 1069,
  1135, 1147, 1263, 1272, 1276, 1278, 1319, 1328: the first frame is a wall face or grey void) — watch list W09, to
  compare against the N64 before any is moved.
- **R22, Wind (S-10).** Its text: "attacks one target, and dispels any fog that may be present on the battlefield".
  Nothing clears the fog: cast on an enemy it only damages; cast on an ally it stores an effect nothing reads, and when
  that ends the battle's weather is set to fog (every ranged attack then takes the fog penalty). Left as shipped in the
  original (Jeremy, 2026-11-02: "sounds like the spell should be called fog").

## R23-R24. From sweep 2 (2026-11-02, `claude/SWEEP2_FINDINGS.md`)

- **R23, armor's Strength requirement (S2-04).** Each armor and shield record has a value (`rom0x1d`) the game copies
  and never reads: Cloth 0, Leather 7, Scale and Chainmail 8, the plates 10-12, Chaos Armor 18, Sheridan's Armor and
  Shield 20, shields 8-16. The same range as the weapons' Strength requirement, which is enforced (as gear's Strength
  and Intelligence are). Enforcing it would be a new rule: anyone can wear plate in the original.
- **R24, clones and price outliers (S2-07).** The Heater Shield is the Buckler exactly (Defense 2, Protection 1, 50
  gold). (The Chaos Shield's price, 1,000 under the weaker Spirit Shield's 1,750, was raised to 2,500 in the port: U10.)
- **Noted for R19 (cut items):** two debug weapons, the Hockey Stick and Lightreaver (hit 100, damage 10, 32,000;
  Lightreaver makes its wielder immune to physical damage), lie in chests no flag shows (Gwernia Castle (5, 3), Misc
  Interiors (5, 3)); the ST Gem's text says it stores Stamina but its record does nothing.
- **The EXP outliers: now R26 (below).**

## Port features carried over

- The conversation skip (Q26, L9: hold Start 3 s, to the next question) is wanted in the Reimagined version too
  (Jeremy, 2026-10-29); it is port code (`src/port/dialog_skip.cpp`), so a Reimagined build has it as is.

## R25. From sweep 3 (2026-11-02, `claude/SWEEP3_FINDINGS.md`)

- **R25, the journal's unwritten entries (C-04; Jeremy: "reimagined").** Nine of the journal's 71 entries are shown by
  event flags nothing sets (no dialogue, map object, computed flag or code; `AMANN_FIND_FLAGS` lists none): 142 the Mirari
  caves, 223 the first Dryad (`FLAG_JournalMetDryad`, unused), 274 the lighthouse is dark, 287 a knight blocks the road,
  297 the sea voyage began, 390 hope from Fyrsil, 511 Lugash under the Barrow, 512 the Horn under the Barrow, 513 find
  Fyrsil. (Entry 66, flag 542, is R21's.) Each could be set from the event it describes (`kImplications` in
  `src/port/flag_patch.cpp`).
- **Kept as shipped (Jeremy):** enemies that flee still give their EXP and loot ("you deserve the loot"); reinforcements
  step in for the fallen each round, and only while more than half the enemies stand can a waiting one with low morale
  run off instead (A-03). Re-hiring a benched member (Keelin, Abrecan, Arturo, Becan) adds their spare starting weapons
  to the pack again (B-01): left ("most won't bother with that exploit").

## R26-R27. Moved here (2026-11-03)

- **R26, the EXP outliers (sweep 2 S2-07; Jeremy: "Put EXP outliers into reimagined for now").** Per enemy level, most
  give 50-150 EXP; the first map's Wolf (level 2) gives 450, the Town Guard and Female Jundar (level 1) 250, the Giant
  Bat (level 2) 50, the Wyvern (level 11) 350. Left as shipped in the original. Open: meant or data slips (Jeremy with
  Ken); even them out, or keep a few as hard fights that pay well.
- **R27, a guide line on the ground (from Q34, the QUEST GUIDE; Jeremy: "same with the line on the ground").** The port's
  guide points through the map's doors (the compass mark, the world map marks, the corner map's dot): a direction, not
  a walkable path. A trail drawn on the ground from the player to the next door or goal, walking round cliffs and water,
  would search a path over the cell's collision triangles (Borg9). Open: its look (dotted trail, footprints, a glow),
  its cost a frame, and whether it fits the original's look.

## R28. Moved here (2026-11-03)

- **R28, a bigger pack (sweep 4 C4-05; Jeremy: "lets leave it ... Add to Reimagined since that is where we are going
  to tear everything open").** The pack holds 128 different items (the same item stacks to 99 in one slot); a save
  stores exactly those 128 slots (`PartyInventory.cpp` `Save` / `Load`), so a bigger pack is a new save layout (older
  saves still loading, as K1 did). A gift from a conversation into a full pack is lost without a word
  (`DialogueActors.cpp` `B13Com_AddItem` ignores `AddItem`'s false). Short of a bigger pack: hold a gift that didn't fit
  until there's room, or open the treasure screen with it so the player can drop something. Open: how big (or
  unlimited); the pack menu with many more rows; folding in the 80 fixed stack slots and 13 special ones (unused, as
  on the N64).

## R29-R31. Jeremy's ideas (2026-11-04)

- **R29 and R30 moved to the port** (Jeremy, 2026-11-04: R29 "should be remastered... it doesnt introduce anything
  new so it fits"; R30 "a QoL I think even the Remastered could use"): tracker rows **Q35** (`QOL_GEAR_COMPARE`: gains
  and losses in green and red, the same numbers in shops without colour, who can equip what) and **Q36**
  (`QOL_CART_TRAVEL`: ORIGINAL / CARTS FOR A FEE / FREE CARTS; a cart driver in each town to the towns already reached;
  closed while the story wants a path walked). Their notes are in `docs/BUGS.md`.
- **R31, camping for battles** (Jeremy, 2026-11-04, replacing his first idea of a marker left by each beaten group: "I
  def over engineered that"). How camping works now: `Party::CampCheck` rolls 1d100 against (15 - the best Ranger, up to
  10) / 15 x the terrain's risk (`camp_float_array`, 0-50; 0 = no ambush, e.g. towns and dungeons), and only once the
  party has more than Brenna; so a Ranger of 10 cuts the chance to a third. `load_camp_ambush` (`src/game/Globals.cpp`)
  takes the enemies from the ROM table CampEncounters (ROM 0x1FEE0C0): 27 terrains x 10 tiers of two entries (enemy,
  min, max), but reads only tiers 0-4, by the average level (above 5, 10, 15, 20). Past level 20 the ambushes stop
  getting harder, and tiers 5-9, with tougher late-game enemies, are never used. Nothing checks the story. The design:
  ambushes keep scaling past level 20 with tiers 5-9 and the story's progress; two camp choices, **REST** (as now: heal,
  risk an ambush, the Ranger lowers the risk) and **HUNT** (a battle for sure, whatever the Ranger; rest after
  winning). More choices were judged more confusing than useful. Open: whether tiers 5-9 are higher levels or a second
  half of the story; what HUNT gives (normal loot and EXP, a full heal after); no HUNT where the risk is 0.

## R32. Rebalancing combat as one set (2026-11-04)

Jeremy: the game is too hard against its enemies and Wall of Bones is overpowered both ways (it petrifies: close to an
instant win for whichever side lands it), so taking Bones away alone may leave the player unable to win. Hit chances
(R07; Brenna missing 90% with max DEX), Bones, the level and stat caps (level cap 40: `MAX_LEVEL` in
`src/gameclasses/Entity.cpp`) and enemy strength are tied together and change as one set (he thought of a single
NORMAL / REBALANCED switch), so they belong here, not in the port ("the port stays just a port"). Measure first: the
party's levels at each story save, real hit chances by level and skill, how often Bones lands either way. Related: R06,
R07, R13, R26, R31.

**Numbers (2026-11-05, the spell tour's step C; `claude/SPELL_TOUR_R32.md`):** 21 spells x 2 setups (level 5 / Wizard
5 / INT 18, and 10 / 10 / 30) x 3 targets (Goblin, Troll, Wraith) x 50 real-dice casts. Wall of Bones lands every
time on a Goblin and holds it at once (a lone held enemy ends the battle); on a Troll 11 of 50 at the mid setup, 47 of
50 at max; on a Wraith 17 and 36. A Troll (will 151) resists 39 of 50 mid casts of anything. Jeremy (2026-11-05): a
rebalance may also be offered in the Remastered. **Also for the rebalance (SP-04, left as shipped in the Remastered):**
only wands and scrolls lose a spell charge (`Entity::DecSpellCharge`); the Helm of Tempests (3 charges of Lightning 25
in the data), the Gloves of Healing, the Nightdrake Mantle, the Stormdrake Claws, the three belts, the Heart of
Elisheva and the Marquis' Amulet cast for ever.

## R33. HD textures (2026-11-07)

Bigger, sharper versions of the game's pictures, drawn on exactly the same models (as Ship of Harkinian's HD texture
packs); an optional pack, never the default (the original's crisp look stays). Jeremy (2026-11-07): "maybe I'll add new
textures in the future since 255 is easily possible on pc"; put here to revisit. The N64 Editor's E8f replaces textures
at their original size, which works in the port today.

**What the ROM and the port do (researched 2026-11-07):** a texture (Borg 1) stores its width and height in one byte
each (255 at most). `borganim_LoadTextureImage` (`src/borg/Anim.cpp`) loads one with a single `gDPLoadBlock`, which
libultraship's PC macro caps at 4,096 units (`MIN(lrs, G_TX_LDBLK_MAX_TXL)`): a unit is a texel for RGBA32 and the
16-bit formats, two for the 8-bit ones, four for the 4-bit ones; past it Fast3D gets a cut-short picture. A model's
texture coordinates are in texels of the original's size, and Fast3D divides them by the loaded picture's width
(`interpreter.cpp`, `u / tex_width`): a bigger picture would show only its top-left part. Fast3D draws only the base
level (other texture-memory addresses go to its second slot); the tile fields (9-bit line, 12-bit tile size) hold 255.

**The port task (when revisited):** (1) `gDPLoadBlockWide` (libultraship has it; Fast3D reads `G_LOADBLOCK_WIDE`) for
a texture past the cap; (2) the bigger picture drawn as if it were the original's size scaled up, through Fast3D's
`h_byte_scale` / `v_pixel_scale` (today only for textures loaded from archives as resources): a small libultraship
patch letting the port give a texture address its scale (a new feature, not a bug fix: Jeremy's call under the
"patches only for libultraship bugs" rule), or mod textures loaded through libultraship's resource path; (3) the mod's
texture records the original's size in the header's unused word (`unk14`, always 0 in the ROM), read by the port's
converter (`convert_b1.cpp`); a data check and a test mod. Then the editor's Replace accepts bigger pictures. Open: the
art (hundreds of textures that must tile cleanly), mixing HD and original pictures in one area.

## R34. The N64 Editor (2026-11-07)

Jeremy's Vulkan engine turned Aidyn world editor (its own repo, `N64 Game Engine`; plans `claude/EDITOR_PLAN.md` and
`claude/EDITOR_E8_PLAN.md` in the claude.ai project). Jeremy (2026-11-07): it matters more for Reimagined, so its
further rounds are listed here. **Built (E0-E8):** maps, models, scenery and the sky drawn; collision and map objects
edited; objects found; areas labelled (`data/areas.json`, for R14); gameplay warnings after a collision save; palette
previews; textures replaced at their own size (bigger ones: R33); `.o2r` mods saved; Play here starts the port on the
spot. The port lists the loaded mods (M4, Q39) and sets their load order (M5, Q40). **Next round (agreed 2026-11-07):**
warn when a new or copied map object keeps an event flag already in use (a copied chest would open with the original)
and offer a free one; saves need nothing in the port (an object's state rides on its own flag). **Open:** Jeremy's
Windows test of E8 (when he next mods); which flags are free (map objects, dialogues and the code all use them).

## R35. Full screen by default, settings pages that fit (2026-11-07)

The same as Remastered's Q46 (Jeremy's screenshots: the FOR THIS GAME page's 19 rows and BEGIN scroll; in wide
the help line runs off the right edge). Eternal Chaos starts in full screen by default; its own settings pass (T0b in
`claude/REIMAGINED_TIER1.md`) leaves about 8 rows, which fit one page. Open: "full screen" as the window, the picture
WIDE, or both. (Reimagined is named **Aidyn Chronicles: Eternal Chaos** from 2026-11-07.)
