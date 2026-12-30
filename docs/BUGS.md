# Bugs: the tracker mirrored

A copy of Jeremy's bug tracker (the Google Sheet "Aidyn_B1_Bug_Tracker", Tracker tab, id
`1UmPNhhDVWMvw-_3gwXA6cQQXSD-BynuCRE-GOS0fQMA`), kept in step with it. **The sheet
is the source**: its columns are copied here as they stand; the port adds the two columns "ours" and "test" (the script or data check that would catch a fixed row coming
back; a dash and the reason where there is nothing to test; "none yet" where a fixed row has no test of its own),
and writes the sheet's Status column back after each fix.

**Testers, collision:** if you get stuck, blocked by something you can't see, or fall through the ground, take a
screenshot and note where you were (B12, B31). The N64 Editor's Play here then goes straight to the spot. Last mirrored
2026-12-30, up to B188 and Q100.

**The rule (stage K):** the Preset column decides the shape. `fixes` rows are fixed outright (a bug is a bug);
`enhanced` rows become toggles with vanilla the default (an options line and a CVar, as Sprint), each with a script
command so the harness can test both ways. A row is done when a script reaches the spot with the stage T tools and
`expect`s the right outcome.

**The order:** B01, B03, B02, B06, E02, E07, Q02, Q01, B07, B17 (with E04), then the rest by severity.

**Our status words:** `open` (nothing done), `not a bug` (works as the game designs it), `needs text` (a fix needs new dialogue lines), `map data` (a fix needs map changes), `script` (reproduced by a script, not yet fixed), `fixed <commit>`,
`toggle <CVar>` (an `enhanced` row done as a toggle), `moot on PC` (cannot happen in the port), `map data` (waits for
a map editor), `needs repro` (no way to reach it yet). "Sheet status" is the sheet's own Status column.

## K result (stage K closed 2026-10-27)

Every `fixes` row has an answer; what is left is the `enhanced` rows, which stage L makes toggles.

- **Bugs (32):** 17 fixed (B01, B02, B06, B10, B11, B13, B14, B17, B20, B21, B22, B23, B25, B26, B27, B29, B32);
  4 moot on PC (B03, B04, B05, B24: the N64's 4 MB, by every test); 3 not a bug (B15, B19, B28); 3 map data (B08,
  B12, B31: wait for a map editor; M, 2026-10-29: B12 and B31 not found, testers asked for screenshots); 1 needs text (B09: new dialogue lines); 4 `enhanced`, open (B07, B16, B18, B30).
- **Exploits (7):** 3 fixed (E02, E04, E07); 4 `enhanced`, open (E01, E03, E05, E06).
- **Quality of life (19):** all `enhanced`, open.
- Found on the way: B32 (the shields' protection that stayed), libultraship fixes 1-5 (fix 5: modify-vertex colours,
  K11o). A crash met in play from here gets its own row with its crash report (`crash-*.txt`).

## Bugs (188)

| ID | Title | Type | Preset | Severity | Where | Flag | Sheet status | Ours | Test |
|---|---|---|---|---|---|---|---|---|---|
| B01 | Sholeh's Intelligence drops to 3 after saving and reloading | bug | fixes | High | Sholeh, after she joins; any save/load | `FIX_STAT_SAVE_BITS` | Fixed (port, K1) | fixed 553ff54 (K1: `port/save_layout.h`, 6-bit stats, a save-layout version byte) | `bug-b01.txt` |
| B02 | Controller Pak saves corrupted, or the whole pak erased | bug | fixes | Critical | Saving / loading; title-screen pak checks | `FIX_CONTPAK_SAFETY` | Fixed (port, K3) | fixed K3 (`src/port/contpak.cpp`: atomic writes since A4, `<pak>.bak` on every write, recovery from it at start-up, repairs and erases logged; checks 333-336) | data check: A4 M6 Controller Pak (`CheckContPak`) |
| B03 | Giant Rat battle crashes the game ('System Crash') | bug | fixes | Critical | Road from Talewok/Gwernia to Erromon: past the lake with 3 signposts, giant rat on a hill in the pines | `FIX_COMBAT_REFPOINT_NULL` | Moot on PC (K2) | moot on PC (K2: the spawn-point, terrain and dialogue data all check out, checks 330-332; the pine rat parties fight clean; likely the N64's 4 MB) | `bug-b03.txt` (the 10-rat fight) |
| B04 | Freeze on first entry to the bog | bug | fixes | High | The bog, first visit | `FIX_BOG_FREEZE` | Moot on PC (K11d) | moot on PC (K11d: the entry trigger, the journal notice and three of the party conversations run to the end) | `bug-b04.txt` |
| B05 | Random lock-ups and crashes | bug | fixes | High | Anywhere; also when switching characters to the map screen in the menu | — | Moot on PC (likely fixed) | moot on PC (2026-10-27: likely fixed; the port's heap is 256 MB, not 4; K10 fixed a spell-record leak and K11f a read of a deleted dialogue answer that crashed on Windows; no random crash in any run since. A crash seen in play gets its own row with its crash report) | — (moot on PC; `bug-b24` plays the heaviest spot) |
| B06 | Ending cinematic never unlocks in the Theatre menu | bug | fixes | Low | Options > Theatre, after finishing the game | `FIX_THEATRE_ENDING` | Fixed (port, K4) | fixed K4 (`src/port/theatre.cpp`: cinematic flags noted in `<pak>.theatre` the moment they are set; the Theatre reads the save's flag or the list; checks 337-338) | data check: theatre (`CheckJournal`) |
| B07 | Dead party members cannot be revived (revival cut at the last minute) | QoL | enhanced | Medium | Whole game; the King says life crystals revive, but nothing does | `QOL_REVIVE` | Toggle (port, L1) | toggle `gAmannEnhRevival` (L1: ORIGINAL, AFTER BATTLE: the fallen get up after the battle with 1 HP) | `bug-b07.txt` |
| B08 | Farris stays after Shamsuk, or leaves without warning later | bug | fixes | Low | Forest after Shamsuk's Tower; Oisin Wood late game | `FIX_FARRIS_LEAVE` | Left as shipped (Farris's arc to Reimagined R01) | left as shipped (no story changes in the original; K11m: his farewell is one trigger spot on the forest road, Overworld (9,8)); Farris's arc in R01 | — (left as shipped) |
| B09 | Sholeh acts as if you rescued her even when you skipped the desert scene | bug | fixes | Low | Ugarit inn | `FIX_SHOLEH_INN_DIALOGUE` | Left as shipped (moved to Reimagined R02) | left as shipped (no new story text in the original; K11k: her inn talk has no lines for a first meeting there); R02 | — (left as shipped) |
| B10 | Sholeh can't be recruited if the party is full on first meeting in Ugarit | bug | fixes | Medium | Ugarit inn | `FIX_SHOLEH_RECRUIT` | Fixed (port, K11f) | fixed K11f (with a full party her tales set flag 522, and from then on her inn talk's "Will you join me?" ended without adding her; `src/port/dialogue_patch.cpp` makes that line add her; check 349) | `bug-b10.txt` |
| B11 | Gate cutscene plays after you have already passed the gate | bug | fixes | Low | Beach south of the floating tree / desert gate toward Ugarit | `FIX_GATE_CUTSCENE_ORDER` | Not started | fixed K11m (Pandara's pre-gate scene never tested the gate being passed; passing it now marks her scene done; check 356) | `bug-b11.txt` |
| B12 | Walk through walls / under the map | bug | fixes | Low | Desert northwest of Ugarit; Jundar Desert canyon | `FIX_UGARIT_WALL` | Not found | not found (M, 2026-10-29: the spots couldn't be found in the N64 Editor or in game, and the collision sections are ruled out; testers asked for screenshots, as B31's wall; K11a: walking past the world's edge no longer crashes) | — (not found: the Watch list) |
| B13 | Falling through the ground, reset to start point | bug | fixes | Medium | Various | — | Fixed (port, K11b) | fixed K11b (the fall rescue looped from a spot in the air; one rescue per fall, a grounded reference point when the spot has nothing below, another cell through the load-game teleport, saves keep the last safe spot) | `bug-b13.txt` |
| B14 | Floating palm tree | bug | fixes | Low | Where the bog meets the beach to its east, facing the ocean | `FIX_FLOATING_TREE` | Fixed (port, K11o) | fixed K11o (a tree at Overworld (17,18) stood 2.6 above the sand, the only one of its model's 263 uses; set on the ground by a map fix) | `bug-b14.txt` |
| B15 | Shamsuk's Tower 'destroyed' after using its portal | bug | fixes | Low | Shamsuk's Tower | — | Needs repro | not a bug (K11m: destroying the tower is the party's plan) | — (not a bug) |
| B16 | Farris agrees to hand over the Necromancy staff, but it can't be obtained | bug | enhanced | Low | Eastern Beaches north of Ugarit | `FIX_NEC_STAFF` | Not a bug (cut content; moved to Reimagined R01) | not a bug (cut content: the staff, Ehud's Staff 0739, is never given; left as shipped; Reimagined R01) | — (not a bug) |
| B17 | Wand and scroll charges go wrong (unused wands show 0, 5 or 10; Wall of Bones wand equipped before first use has 0) | bug | fixes | High | Inventory / spell items | `FIX_WAND_CHARGES` | Fixed (port, K10) | fixed K10 (`LoadGear` put every piece's charges on gear slot 0; `EquipGearWithCharges` by ID; checks 342-345; K10a: a used wand keeps its own inventory slot, check 346; played through in P4) | `bug-b17.txt` |
| B18 | NPCs who hold key items stop appearing (e.g. Terminor shop) | QoL | enhanced | Low | Terminor and elsewhere | — | Not a bug (day/night shop hours; Reimagined R03) | not a bug (L: Terminor's shops keep a day/night schedule, flag 5284; the Helm of Defense is always sold at STTE06); R03 | — (not a bug) |
| B19 | Banner of Gwernia (Ramsay's Banner) doesn't appear in the inventory | bug | fixes | Low | Gwernia quest item | `FIX_BANNER_INVENTORY` | Researching | not a bug (K11n: the banner is a story event; nothing gives the Banner of Gwernia item, which has no effect: cut content) | — (not a bug) |
| B20 | Lighthouse Scroll asks for Wizard 11 (unreachable) or shows 0 | bug | fixes | Low | Port Saiid lighthouse | `FIX_LIGHTHOUSE_SCROLL` | Needs repro | fixed K11n (four scrolls have no spell and the detail read the rank of "spell -1"; none is shown for them now; check 357) | data check: D5 databases, scrolls (`CheckTableExtents`) |
| B21 | Tamberlain never appears in Terminor except in the inn cutscene | bug | fixes | Medium | Terminor | `FIX_TAMBERLAIN_SPAWN` | Fixed (port, K11h) | fixed K11h (after the troll bridge fight without the Ardra talk neither of his inn objects' flags held; `src/port/flag_patch.cpp` makes the first meeting's flag "neither the Ardra talk nor the desert"; check 351) | `bug-b21.txt` |
| B22 | Negative gold hangs any dialogue that checks money | bug | fixes | Low | Any money check in dialogue (e.g. boat rental, Port Saiid) | `FIX_GOLD_CLAMP` | Fixed (port, K11j) | fixed K11j (a dialogue's gold check cut the gold to 16 bits: 65535 in the low half was the script's "no value" and the game stopped; 65536 read as none; capped at 65000 now) | `bug-b22.txt` |
| B23 | Saving in glitchy spots corrupts the save | bug | fixes | High | Chaos Island; east side of Darkling Bog; under the desert; near the hole in the sky / floating tree | `FIX_SAVE_POSITION_CHECK` | Fixed (port, K11a) | fixed 4303261 (K11a: past the world's edge the game crashed and a save there crashed on every load; held inside the cell, such a save loads; the edge's void and fall loop: B13) | `bug-b23.txt` |
| B24 | Crash in Terminor when switching party members | bug | fixes | High | Terminor (swapping in Niesen) | — | Fixed (port, P1; likely cause) | P1: the always-open shop's room (Terminor (13, 5), STTE06) has a model asking materials 5243 and 5244 (two display lists each) for lists 2-4; the ROM reads the list before its check (a crash screen on the N64, a crash on PC); the missing lists are skipped now. (K11c before: ten swaps in Terminor, no crash; a small bench leak and unchecked copies fixed) | `terminor-shop.txt`, `bug-b24.txt` |
| B25 | Sholeh still appears in the desert after joining | bug | fixes | Medium | Desert on the way to Ugarit | `FIX_SHOLEH_DUPLICATE` | Fixed (port, K11f) | fixed K11f (her desert spot only hid at the Ugarit gate, and talking to her again added a second Sholeh; a talking NPC is hidden while that character is in the party, and a member is never added twice; check 348) | `bug-b25.txt` |
| B26 | Chests found already open on a new game | bug | fixes | Low | Unknown | — | Fixed (port, K11k) | fixed K11k (three pairs of different chests shared an opened flag: opening one showed the other opened, its loot gone; `src/port/map_patch.cpp` gives the second of each its own; checks 353-354) | `bug-b26.txt` |
| B27 | Becan stays at the Erromon inn instead of returning to his shop | bug | fixes | Low | Erromon inn and shop | `FIX_BECAN_SHOP` | Fixed (port, K11l) | fixed K11l (the shop showed him only while his inn talk's flag was clear; a flag-rule fix drops it; check 355) | `bug-b27.txt` |
| B28 | Cheat Death sometimes doesn't save the character | bug | fixes | Medium | Combat | `FIX_CHEAT_DEATH` | Not a bug (K11i) | not a bug (K11i: saves once, with twice the casting power in HP; lasts 3 combat rounds a level, and out of combat it runs out with the game's clock; check 352) | data check: cheat death (`CheckCheatDeath`; not a bug) |
| B29 | Mirror spell lasts an unclear time and its area-spell behaviour is inconsistent | bug | fixes | Low | Combat | — | Researching | fixed K11n (Mirror's soak was never taken off when the spell ended; it ends with it now; check 358) | data check: spell ends (`CheckSpellEnds`) |
| B30 | Escape spell soft-locks the game when used (unused spell) | bug | enhanced | Low | Only reachable by modding the spell back in | — | Not reachable (cut content; Reimagined R04) | not reachable (L: only Ardra knows Escape and trains no one; the scroll 110C is given nowhere); left as shipped; R04 | — (not reachable; Reimagined R04) |
| B31 | Hole in the sky, and a texture wall that blocks the path | bug | fixes | Low | East edge of Darkling Bog (sky); Chaos Island, tree by a rock wall near the Marquis (wall) | `FIX_MAP_SEAMS` | Not found | not found (M, 2026-10-29: the Chaos Island wall looked over in the N64 Editor and walked in game; the bog's sky hole looked for with the editor's game view and walk mode; testers asked for screenshots) | — (not found: the Watch list) |
| B32 | Spirit Shield and Starlight Shield leave lasting protection when they end | bug | fixes | Low | Combat, any time the spell ends | — | Fixed (port, K11n) | fixed K11n (found in the code: they gave back half the protection they added, so every cast left +level for good; check 358) | data check: spell ends (`CheckSpellEnds`) |
| B33 | The Stamina spell lowers Stamina instead of raising it (and lowers it again when it ends) | bug | fixes | Medium | Combat (Necromancy; the scroll in shops 32 and 70) | `FIX_STAMINA_SPELL` | Fixed (port, L4 236a55e) | fixed (L4 236a55e: +2 per rank, taken back when it ends; check 362) | data check: B33, the Stamina spell (`CheckSpellEnds`) |
| B34 | Closing a trainer's page crashes the game (no report, no box) | bug | port | High | Any trainer: first met at Oriana's, after the goblin ambush | — | Fixed (port, 2026-10-31) | fixed: the page freed the trainer's skills and spells (game heap) with the system's `delete` (the ROM's operator delete was the game heap's; the port's is not); Windows ended the game at once. Now FREE (src/ui/menus/party/MenuSpells.cpp). Found by Jeremy in the testers' build; reproduced from his autosave | trainer-close.txt |
| B35 | In battle the right stick both turns the camera and presses the C buttons (pushing it down opens the spells menu) | bug | port | Medium | Any battle, with a gamepad | — | Fixed (port, S8, 2026-11-02) | fixed: the stick is no longer mapped to the C buttons; the port makes them from it: menus always, walking never, in battle only with the stick pressed in (R3), the camera still then. Found by Jeremy testing | battle-stick.txt |
| B36 | Cradawgh's Body reveals the Eastern Beach on the pause map (the region was meant for Map 13) | bug | fixes | Low | Pause map; Cradawgh's Body (dialogue 1069) | `FIX_MAP13_REGION` | Fixed (port, U6) | fixed 07a18d8 (`key_item_flags_2` slots 14/15 in `src/port/data_patch.cpp`; sweep S-01) | data check: data fixes (`CheckSweepDataFixes`) |
| B37 | Enemies whose path is blocked step into the blocked square (ending on top of another fighter) | bug | fixes | Medium | Every battle | `FIX_AI_BLOCKED_STEP` | Fixed (port, U2) | fixed db7b138 (`Ai.cpp` `WalkStraightLine`: the last good cell; sweep S-02) | `bug-b03.txt` |
| B38 | Collision property 25 reads past the end of its table (no effect so far; depends on the build) | bug | port | Low | Every map load | — | Fixed (port, U6) | fixed 07a18d8 (`EnvPropBools` 26 entries; sweep S-03) | `static_assert` (the build stops: `ZoneEngine.cpp`) |
| B39 | The Shadow merge never raises Alaron's Shield skill (the test is inverted) | bug | fixes | Low | After the Shadow battle | `FIX_SHADOW_SHIELD` | Fixed (port, U4) | fixed db7b138 (`ShadowMerge.cpp`; sweep S-07) | data check (`CheckAuditFixes`) |
| B40 | A fallen member revived (REVIVAL, FIGHT ON) keeps the spell and potion buffs or drains they fell with | bug | port | Low | Battles with REVIVAL or FIGHT ON | — | Fixed (port, U3) | fixed db7b138 (`Entity::RemoveStatBuff` without the dead test; sweep S-09) | data check: a spell ends on a fallen character (`CheckEntityLeak`) |
| B41 | Lugash's scene in the Barrow shows Dougal, Sholeh, Baird and Donovan even when they aren't in the party | bug | fixes | Medium | The Barrow, Lugash (dialogue 1233) | `FIX_LUGASH_ACTORS` | Fixed (port, U1) | fixed db7b138 (`dialogue_patch.cpp`: the member checks' jumps; sweep S-15) | `lugash-scene.txt` |
| B42 | Haste, Stellar Gravity and the shield spells don't do what their texts say | bug | fixes | Low | Combat | — | Fixed (port, U7/U8) | fixed 07a18d8 (Haste 2 per rank, Stellar Gravity to 0 in `SetMovementRange`; the shields' texts say 2 per rank; sweep S-11) | `spell-movement.txt` |
| B43 | The Charisma Potion takes 2 Gemstones; its description says 1 | bug | fixes | Low | Alchemy | — | Fixed (port, U6) | fixed 07a18d8 (`potionRecipies`: 1 Gemstone; sweep S-12) | data check: data fixes (`CheckSweepDataFixes`) |
| B44 | Text slips: Tap Stamina scroll text, swapped Teleportation / Wraith Touch names, Oriana's Scroll's placeholder | bug | fixes | Low | Item names and descriptions | — | Fixed (port, U8) | fixed 07a18d8 (`Port_PatchRomStrings`, `Port_PatchItemName`; sweep S-13) | data check: text fixes (`CheckSweepDataFixes`) |
| B45 | Sense Aura calls a monster's weakness "Resistant to ..." (Trolls to fire, Skeletons to smashing) | bug | fixes | Low | Combat, Sense Aura rank 7+ | — | Fixed (port, U10) | fixed 397a1fe (`print_element_resist`: "Vulnerable to" above 1.0; sweep 2 S2-01) | `item-details.txt` |
| B46 | The item panel shows a weakness as a negative resistance ("Resists: Fire -50" on the Ice Stiletto) | bug | fixes | Low | Item details | — | Fixed (port, U10) | fixed 397a1fe (`ItemDetail.cpp PrintResistance`: "Vulnerable:" with "+50"; sweep 2 S2-02) | `item-details.txt` |
| B47 | The armour panel's "Total Protection" and "Total Defense" count only the armour and shield | bug (label) | fixes | Low | Item details, armour and shields | — | Fixed (port, U10) | fixed 397a1fe (renamed "Armor Protection" / "Shield Defense", Jeremy's choice; sweep 2 S2-03) | `item-details.txt` |
| B48 | The Chaos Shield is priced 1,000, below weaker shields (the Spirit Shield 1,750) | bug (balance) | fixes | Low | Shops, Chaos enemies' loot | — | Fixed (port, U10) | fixed 397a1fe (`Port_PatchArmor`: 2,500, Jeremy's choice; sweep 2 S2-07) | `item-details.txt` |
| B49 | The Throwing Iron's range is 100, ten times the other short throwing weapons | bug (data) | fixes | Low | Combat, thrown weapons | — | Fixed (port, U11) | fixed 0d60e5c (`Port_PatchWeapon`: 10, Jeremy's choice; sweep 2 S2-07) | data check: sweep 2 (`CheckSweepDataFixes`) |
| B50 | Locked chests open with any Thief skill (the port read every lock as level 0) | bug | fixes | High | Every locked chest (118) | — | Fixed (port, U13) | fixed 6eacf39 (`LockLV` a `u16`; sweep 3 C-01; a port bug) | `chest-lock.txt` |
| B51 | Gear spells and potions come back wrong after a load (Boots of Speed as Debilitation: +10 STR) | bug | fixes | High | Saves with gear spells or potions | — | Fixed (port, U13) | fixed 6eacf39 (`LoadSpellEffect` / `LoadPotionEffect` read in order; sweep 3 B-02; a port bug) | data check: sweep 3 B-02/B-03 (`CheckSweep3Fixes`) |
| B52 | After a gap in the gear list a second piece of the same kind can be worn; its resistance ignored | bug | fixes | Medium | Party menu, gear | — | Fixed (port, U13) | fixed 6eacf39 (loops to `maxItems`; sweep 3 A-01) | `gear-slots.txt` |
| B53 | Gear spells that last for ever get an 87-hour timer after a load | bug | fixes | Low | Saves with gear spells | — | Fixed (port, U13) | fixed 6eacf39 (`SaveTimer` 0xFFF; `Port_LoadSheetEffects`; B-03) | data check: sweep 3 B-02/B-03 (`CheckSweep3Fixes`) |
| B54 | Two Goblin Camp chests share one trap flag | bug | fixes | Low | Goblin Camp (5, 7), (5, 3) | — | Fixed (port, U13) | fixed 6eacf39 (`map_patch.cpp`: flag 4981; C-02) | data check: map fixes (`CheckMapPatches`) |
| B55 | Fire and Inferno Flasks ignore resistances | bug | fixes | Low | Combat, flasks | — | Fixed (port, U13) | fixed 6eacf39 (`CalcAttackResist` in `FlaskAttack`; A-05); U40 (2026-11-24): an immune target's line says "is immune: no damage", not "loses 1 hit point" | data check (`CheckAuditFixes`) |
| B56 | With two holding spells on one target, the first to end frees it | bug | fixes | Low | Combat | — | Fixed (port, U13) | fixed 6eacf39 (`ReverseSpellEffect`; A-06) | data check (`CheckAuditFixes`) |
| B57 | Items priced above 65,535 gold cost almost nothing (Boots of Speed at Tamberlain) | bug | fixes | Medium | Four shops | — | Fixed (port, U13) | fixed 6eacf39 (held at 65,535 in `InitShop`, `GetGoldPrice`; C-03) | `bug-b57.txt` |
| B58 | The Acid Flask's description promises continuous damage; it lowers Protection | bug (text) | fixes | Low | Alchemy | — | Fixed (port, U13) | fixed 6eacf39 (potion text 3; A-04) | data check: sweep 3 A-04 (`CheckSweep3Fixes`) |
| B59 | A hit on an immune target reads as a dodge | bug (text) | fixes | Low | Combat | — | Fixed (port, U13) | fixed 6eacf39 ("is unharmed."; A-07); since 2026-11-24 "is immune: no damage.", as the flasks (U40: one wording) | `bug-b59.txt` |
| B60 | Experience above 16,777,215 wraps around when saved and lowers the level | bug | fixes | Low | Saves | — | Fixed (port, U13) | fixed 6eacf39 (held in `AddExp`; B-06) | data check: sweep 3 B-06 (`CheckSweep3Fixes`) |
| B61 | Trahern's Sword can be sold before it is returned (his quest can't finish) | bug | fixes | Low | Shops; dialogue 936 | — | Fixed (port, U13) | fixed 6eacf39 (`Barter.cpp`; C-05) | `bug-b61.txt` |
| B62 | A trap's message shows the rolled damage, not what was taken | bug (text) | fixes | Low | Traps | — | Fixed (port, U13) | fixed 6eacf39 (`TrapMenu.cpp`; C-05) | `bug-b62.txt` |
| B63 | QUEST GUIDE: a finished step comes back as the next step (after the voyage home, Niesen's sacrifice, Roog's Cave, a dismissal, Dougal's betrayal) | bug (port) | fixes | Medium | The quest guide | — | Fixed (port, U14) | fixed cd7e7ee (`guide.cpp` done flags; `CheckGuideClears`; sweep 4 B4-01 to B4-05) | data check: quest guide, the flags the game clears (`CheckGuideClears`) |
| B64 | QUEST GUIDE: the marks can point at a door not shown yet or locked for good | bug (port) | fixes | Low | The quest guide | — | Fixed (port, U14) | fixed cd7e7ee (`guide.cpp` `DoorOpen`; `CheckGuideWay` with the story's flags; A4-02) | data check: quest guide, the way with the story's flags (`CheckGuideWay`) |
| B65 | The aim marker for a thrown weapon is magenta, not green | bug (port) | fixes | Low | Combat | — | Fixed (port, U14) | fixed cd7e7ee (`GameCombat.cpp`; A4-01) | `throw-target.txt` (its shot approved 2026-11-23: M25; a CHANGED shot shows in check everything's report) |
| B66 | Two stacks of one item (a used and a fresh wand): picking either uses the first | bug (port) | fixes | Low | The pack | — | Fixed (port, U14) | fixed cd7e7ee (`InvShopControl.cpp`, `InvShop.cpp`; C4-03) | data check: inventory (`CheckInventoryCharges`) |
| B67 | The desert party of Skeleton Archers and Wights is often a single Skeleton, and beating it removes it for good | bug (data) | fixes | Medium | Overworld (15,25) | — | Fixed (port, U15) | fixed 78f6107 (`map_patch.cpp` size 5-6; `CheckPartySizes`; sweep 4 C4-01) | data check: monster parties (`CheckPartySizes`) |
| B68 | Some monster parties never field their last enemy (a Bandit Boss, a Human Bandit) | bug (data) | fixes | Low | Overworld (8,12), (5,8) | — | Fixed (port, U15) | fixed 78f6107 (`map_patch.cpp` sizes; C4-02) | data check: monster parties (`CheckPartySizes`) |
| B69 | Heal With Herbs uses up the herb when the healer is too tired to try | bug | fixes | Low | The Healer menu | — | Fixed (port, U15) | fixed 78f6107 (`Party.cpp` `HerbHeal`, `HealingFunc2`; C4-04) | data check (`CheckAuditFixes`) |
| B70 | With no gold, the traders' spice and the sailor's legend (1 gold each) come free | bug | fixes | Low | The forest road; Port Saiid | — | Fixed (port, U16) | fixed 6354b7b (`dialogue_patch.cpp` gold checks, new lines; B4-07) | data check: dialogue fixes (`CheckDialogueGoldChecks`) |
| B71 | Climbing the ladder to the third floor of the Chaos Isle tower stops the game (the camera ends up inside Alaron) | bug | fixes | High | Chaos Isle tower, level 2 (1,3), the ladder "fromL2" | — | Fixed (port, U17) | fixed c43cd8a (`Camera::Mode1`: out behind the player when straight above the aim; D-01, the door tour) | chaos-tower |
| B72 | Four doors leave the camera inside a wall, a pillar or a house on arrival, so Alaron can't be seen | bug | fixes | Low | The farmhouse exits near Talewok (Overworld (9,12)), Ugarit (13,1) "weap_train_exit", Jundar's school (1,1) "ApprenQtrL1" | — | Fixed (port, U18) | fixed 1a0795e + f830896 (`map_patch.cpp` `kPointPatches`: three exits face their door, ApprenQtrL1 moved clear of the pillar; Ugarit's hallwayB left as shipped: the floating room) | door-arrivals |
| B73 | Some enemies spawn where the battle grid doesn't reach and can't move all battle | bug | fixes | Medium | 11 of the 28 battlefields (battlefield 20, terrain 18: no fighter on the grid; 4/5, 12/13, 14/15, 16, 18, 24-27: a few spawn points) | — | Fixed (port, U22) | fixed 70258a7 (`include/port/battle_grid.h`: the grid reaches the ground's far edge, the ROM ignored the map's origin; `CheckBattleGrids`, check 393) | battle-tour-tools |
| B74 | A rare crash when a battle ends ("FreePlayer: Invalid Free") | bug | fixes | High | Any battle against a map party (seen at Overworld (14,27), (5,23)) | — | Fixed (port, U22) | fixed 70258a7 (`Wander.cpp` `FreeWanderHead`: the freed wanderer list's pointer and count cleared; the battle's end walked it) | data check (`CheckAuditFixes`) |
| B75 | A battle freezes after a Gorgon's Frozen Doom or a Web of Starlight lands on Alaron | bug | fixes | High | Any battle with a hold spell (Frozen Doom, Web of Starlight, Wall of Bones) | — | Fixed (port, U23) | fixed 59f6bdc (`Actor.cpp` `IsFrozen`: not until the animation it is in has finished; the N64's 2-3 ticks a frame hid it) | hold-spell |
| B76 | A battle that ends while someone is still held by a spell can crash as it closes | bug | fixes | High | Any battle ending with a hold spell on someone | — | Fixed (port, U23) | fixed 59f6bdc (`SpellVisuals.cpp` `combatspellvisuals_free`: the actors' list freed after the holds end; the ROM wrote into it after freeing) | hold-spell |
| B77 | Big monsters (Dracoverns, Manticores, Sand Worms) start a battle standing inside each other | bug | fixes | Low | Battles with 2-4 cell enemies (parties and camp ambushes) | — | Fixed (port, U24) | fixed b1e47b5 (`src/port/battle_grid.cpp` `Port_BattleFreeStart`: the nearest free square, clear of the fighters already placed) | big-spawns |
| B78 | Casting Escape freezes the battle for good | bug | fixes | High | Any battle: a party member casts Escape | — | Fixed (port, U25) | fixed 83abd71 (`GameCombat.cpp` `CombatStateFunc_2` / `FinishAttack`: a fled caster's turn ends as the AI's fleeing does, a fled target counts as hit; the ROM waited for the freed actor) | spell-escape |
| B79 | Wraith Touch stops the game when its spell hits | bug | fixes | High | Any battle: Wraith Touch on an enemy | — | Fixed (port, U25) | fixed 83abd71 (`src/borg/Scene.cpp` `SceneGetLocatorPos` / `SceneGetLocatorMtx`: an undefined locator returns false, the emitter stops; the hit visual asks locator 4 of the target's model, which no fighter has) | spell-wraith-touch |
| B80 | Detect Moon Phase or Detect Sun Phase cast in a battle stops the game | bug | fixes | Medium | Any battle: either Detect spell cast | — | Fixed (port, U25) | fixed 83abd71 (`src/ui/Sundial.cpp` `ToggleMoon` / `ToggleSun`: nothing without a sundial, which a battle frees with the map HUD) | spell-detect-phase |
| B81 | Talking to an NPC whose conversation ends on its first step crashes the game | bug | fixes | Medium | Erromon's shopkeeper (0242) before flag 131; NPC 0214 (dialogue 901) before flag 457 | — | Fixed (port, U26) | fixed (`src/world/ObjectJumpTables.cpp` `monsterpary_func`: the mode is gone once the talk ended inside `dialoug_func`; the ROM wrote to address 0) | dialogue-tour-tools |
| B82 | An unwritten scene in Erromon stops the game when stepped on ("numFoci < 2") | bug | fixes | Low | Erromon cell (1,9), the spot at (3.4, 16.1): dialogue object 2, dialogue 994 "this dialog isn't BORGED yet" | — | Fixed (port, U26) | fixed (`src/port/map_patch.cpp`: map 4731 object 2 loads with size 0; the game's own crash) | data check: placeholder scene (`CheckPlaceholderScene`) |
| B83 | Returning a library book ("Return this Book") can crash the game | bug | fixes | High | Any library book (a background scene running a command after its map is freed; seen with Ugarit (9,9)'s book, dialogue 1208) | — | Fixed (port, U26) | fixed (`src/dialogue/DialogueActors.cpp` `DialogCallbackC`: the reference point is looked up only for the walk commands; the ROM read freed memory) | `bug-b83.txt` (with `heap-poison`) |
| B84 | Baird's rhyming scene stops the game on two of its three first answers ("No Free Cameras!") | bug | fixes | High | Overworld (18,26), Baird's scene (dialogue 1194): "Ah ha!" or "More battle, less prattle" | — | Fixed (port, U26) | fixed (`src/engine/camera/CameraVoxel.cpp` `AllocScriptCamera`: with all seven in use the camera nearest its end is retired; the scene allocates eight in one frame; the game's own crash) | `bug-b84.txt` |
| B85 | A potion drunk on the map is lost by saving and loading | bug | fixes | Medium | Anywhere: Strength, Dexterity, Defence, Clarity, Charisma or Stealth Potion from the pause menu's pack, then save and load | — | Fixed (port, U29 `fa0c547`) | fixed (`src/save/QuestData.cpp` + `SaveParty.cpp` `Port_SaveSheetEffects`: each member's effects saved from the member, not the bench copy `SaveEntity::Copy` made without them; the gear's own effects left to the gear) | save-fixes |
| B86 | A save made in a storm or fog loads with a calm wind (ranged attacks lose the weather's penalty) | bug | fixes | Low | Anywhere: save in a storm (rain or snow) or fog, load | — | Fixed (port, U29 `fa0c547`) | fixed (`src/port/save_extra.cpp`: save layout 3 keeps the wind byte, applied again with the weather after the map reloads; an older save takes it from its weather) | save-fixes |
| B88 | A stick bound to a button on the Controls page presses it while walking or turning the camera (B35 back by hand) | bug | port | Medium | Options -> Controls: an action chosen, then a stick pushed (the page bound any press) | — | Fixed (port, U30 `3df85ca`; seen on Windows 2026-11-06: both sticks refused, face buttons bound) | fixed (`port/pad_bind.cpp` `Port_PadBindListen`: a stick's direction (SDL axes 0-3) is dropped and the page goes on listening; the triggers stay bindable; `port/main.cpp` `MigratePadLayout` layout 5: such mappings removed from a config, a button left without a pad binding gets its default) | — (by hand: a script can't move a real stick) |
| B89 | Indoors the rooms' fixed camera angles fight the camera stick and the mouse; turned freely the camera swung out through small rooms' walls | bug | port | Medium | Every interior: houses, shops, inns, dungeons | — | Fixed (port, U35 `a9c374c`, U35b `1d4edf1`, U35c `d5f075e`, U35d `c94205b`, U35e `a188ab7`, U35f `40ff7d7`; Windows, 2026-11-07: "jitters are gone") | fixed: U35 the room camera objects (211 indoors) skipped while walking (`Port_PadRoomCamerasOff`, `src/port/pad.cpp`; the first second after an arrival as shipped); U35b the camera kept inside the room indoors (`Port_CameraKeepInside`, `src/engine/camera/Camera.cpp`: the line from the aim to the camera tested against every triangle, the camera put just inside the first wall, never onto the aim); U35c 0.6 from the wall (not 0.3: the near clip showed the void) and the view eased up to 1.3 over the player's head when the camera is close (`Port_CameraViewLift`, view only, not through a ceiling); U35d indoors on the map the near plane 0.2, not 1.0 (`RenderZones`, `ZoneEngine.cpp`: the lifted view showed side walls 0.6-1.0 away cut open onto the void; outdoors and battles as shipped); U35e the real cause of the turned shots' black (measured): with the player under 0.6 from the wall behind him (every door's arrival spot) the camera could not be put 0.6 inside it and was left in the void: now 0.3 when 0.6 doesn't fit, else the camera's last spot inside the room (the turn stops at that wall); U35f (it jittered in every small room since U35b) the camera left to the game again and only the view point moved (`Port_CameraViewPos`): on the camera's own line short of the nearest wall (`Port_CollisionNearest`, `MapCollision.cpp`), felt early on lines 12.5 and 25 degrees either way and over no floor, the distance eased; measured per frame on Linux: no reversals of direction. playtesting, 2026-11-06: "with the dual stick it just fights your controls"; no setting | room-camera; the camera tour (`build/dev44/camtour/`, not in the repo) |
| B90 | In Ehud's Tower's top and the other walled open-air cells, the turned camera swung out through the walls (the void, or black) | bug | port | Low | Ehud's Tower (3,9); Gwernia Castle (1,1), (9,7), (15,3); Terminor (7,1), (7,3), (7,5); Ugarit (13,1)-(13,10), (14,9); MiscInteriors (5,1), (9,5); Jundar (11,7) | B89 | Fixed (port, U35g `997411e`; tracker row 91, green) | the camera tour's Ehud's Tower (3,9) turned shot: black. These 17 cells off the Overworld have the outdoor sky (their terrain), and U35d/U35f went by the sky: their walls didn't stop the view. `Port_CameraViewPos` (`Camera.cpp`) and the near plane 0.2 (`RenderZones`, `ZoneEngine.cpp`) now go by the map: everywhere but the Overworld. Measured per frame (turns at Ehud (3,9), Terminor (7,3), Gwernia Castle (9,7), Ugarit (13,5)): the view short of the walls, no reversals; on the Overworld the view is the camera's own | the camera tour; a per-frame probe (not in the repo) |
| B91 | In a wide window the battle box's portrait and text stay at their 4:3 place; the dialogue box's moved to the window's left edge (H5) | bug | port | Low | Every battle | — | Fixed (port, U42) | fixed (`src/combat/ui/CombatTextbox.cpp` `CombatTextboxWidget_Tick`: the box drawn inside its own side scope, so in wide its portrait, frame and text sit at the window's left edge, as H5 meant; the band and its gradient stay stretched (`src/borg/Image.cpp`). Art audit pick 1: "I like these") | `battle-text`'s and `throw-target`'s screenshots (M25), approved on Windows after the fix |
| B92 | A help line on the pause menu's RULES page is cut off: REVIVAL's "CUT FROM THE GAME: THE FALLEN ARE GONE" (a Q46 leftover) | bug | port | Low | Pause menu > Options > RULES: THIS GAME, REVIVAL selected | — | Fixed (port, U42) | fixed (`src/port/enhance.cpp`: "AS SHIPPED: THE FALLEN ARE GONE", 218 pixels; the old line was 274 on the page's 272, the only one over. Every help line the options pages can show is measured in pixels with the game's font: `Options_HelpLines` (`OptionsConfig.cpp`), `OPTIONS_HELP_X` / `OPTIONS_HELP_X1` (`optionsMenu.h`); the 38-character rule gone. Art audit pick 4) | data check `CheckHelpLines` (72 lines; it fails with the old line) |
| B93 | Merging with the Shadow gives Alaron +5 protection that is gone after the next load | bug | fixes | Medium | After the merge with the Shadow (M42), any load | — | Fixed (port, U41) | fixed (`src/save/QuestData.cpp` `QuestData::Load`: the merge's 5 given back to Alaron while flag 566 is set; `ShadowMergeBoost` adds it to `EXP->protection`, which the save doesn't keep and a load builds again from the entity row and the gear) | the story run's M42 (its compare) |
| B94 | BATTLE TEXT's damage and numbers can split across the battle box's rows: "(100 vs" on one row, "77)" on the next; "18" / "damage." | bug | port | Low | Every battle with BATTLE TEXT on (WITH NUMBERS for the roll) | — | Fixed (port, U43) | fixed (`src/port/battle_text.cpp` `Port_BattleTextAddDamage` / `Port_BattleTextAddNumbers`: "N damage." and "(roll vs chance)" joined by character 0x8A, which the game's font table draws with the space's own cell, so the box's wrap (`Font::PrintMain`, breaking only at a real space) moves each group to the next row whole; the log and the scripts read it as a space, the reading time counts the same words. Found reviewing U42's shots; "Sure we can fix it") | data check (none of 3,116 measured lines splits them; 1,146 did); `battle-text`'s screenshots |
| B95 | The mouse pointer disappears on the name entry when you start a new game | bug | port | Low | The name entry (New Game; Rename on the pause menu's Game page) | (none) | Fixed (U53): the keys are mouse targets: point to select, click to type, OK and backspace too | `InputMenu::Render` / `PortMouseKey` (`src/ui/menus/InputMenu.cpp`), `PORT_MOUSE_NAME_KEY` (`src/port/mouse_menu.cpp`). Jeremy's playtest, session 1 (2026-11-26) | mouse-name |
| B96 | On the party page the mouse hit the other pause pages' hidden targets: the double arrow went only right, an unseen left arrow lit above it, the inventory list's clicks went to the options list | bug | port | Low | Pause menu, party page, with the mouse | (none) | Fixed (U60): only the page shown adds mouse targets | `PauseWidget::Render` (`BigAssMenu.cpp`), `Port_MouseTargetsOff`. reports 2026-11-27-201906, -202112 | mouse-party, mouse-menus |
| B97 | On the title's name entry no click and no key reached the game for two minutes (B / C didn't go back), though the pointer still moved the key cursor | bug | port | Medium | The title's New Game name entry (once; the same as U50's 2026-11-25 case) | (none) | Closed (2026-12-12): the cause found in U62 (an ImGui window keeping the input); not seen since | The F11 box's focus freed it: an ImGui window holding the input (`ControlDeck::KeyboardGameInputBlocked` / `MouseGameInputBlocked`). report 2026-11-27-205851 | by hand |
| B98 | The menus' BACK button drew as a white box with faint letters | bug | port | Low | Every menu with the pointer up (U64) | (none) | Fixed (U65): drawn after the menus by the game's widget handler | `Port_MouseBackDraw`, `WidgetHandler::Render`. F11 report 2026-11-27-222841 | mouse-back |
| B99 | A lit arrow or list title stays gold after it is clicked (the party page's double arrow, STATS) | bug | port | Low | Pause menu, party page, with the mouse | (none) | Fixed (U65): its colour given back at the click | `Port_MouseFrameDone` (`mouse_menu.cpp`). F11 reports 2026-11-27-213712, -214115 | by hand |
| B100 | On the Save page MORE FILES can't be clicked, so the only save can only be overwritten | bug | port | Medium | Pause menu > Save Game (and Load), with the mouse | (none) | Fixed (U65): MORE FILES and its arrows are mouse targets (Left / Right as the arrows show) | `MoreFilesTargets` (`ContPakSliders.cpp`). F11 report 2026-11-27-213554 | by hand (a throwaway script) |
| B101 | Opening the pause menu's settings, the page sits 25 pixels right, then the rows jump left | bug | port | Low | Pause menu > Options | (none) | Fixed (U65): the page is no longer moved 25 right (the game's offset, before the port's layout) | `WidgetOptionsMenu::InitConfigMenu`. F11 report 2026-11-27-213415 | menus |
| B102 | In conversations and cutscene captions the letters have square stubs on their right (not on the paper pages) | bug | port | Low | Every conversation and caption, wide window | (none) | Fixed (U67): the side shift rounded to whole game pixels | The box's text was moved by a fractional shift, each letter's rectangle rounded up past its texture. `Port_PictureSideShift`. F11 reports 2026-11-27-232205 to -232334 (text-draws.txt) | by hand |
| B103 | The blue stamina rope shows on the camp page, before the page on the black screen after a battle, and alone as a menu closes | bug | port | Low | The pause menu and after-battle pages, BATTLE INFO on (U72) | (none) | Fixed (U73): the rope a child widget clipped with its page and faded with the bar | `WidgetHealthGold` (`HealthGold.cpp`). F11 reports 2026-11-28-115804, -120059, -120156 | battle-info |
| B104 | The battle's pause menu opened outside your turn shows a right arrow, but R goes nowhere | bug | port | Low | The pause menu opened with Start during an enemy's turn (only the options page exists then) | (none) | Fixed (U73): the arrow left out there. The equip pause (Start on your own turn: the party page, arrows both ways) is untouched | `InitOptionsMenu` (`OptionsMenu.cpp`). F11 report 2026-11-28-115944 | fight |
| B105 | The quest guide's line (NEXT: ...) has square stubs on some letters, as the conversations had (B102) | bug | port | Low | The HUD's quest line, QUEST GUIDE on; any picture drawn part-way into a pixel or scaled | (none) | Fixed (U75): a part's texels stretched to its rounded edge | Text at 0.65: a glyph 4.55 pixels wide drawn 5 wide smeared its last column (the rectangle's far edge rounded up, the texture clamped). `DrawBlocks` (`image2d_sharp.cpp`). F11 report 2026-11-28-123347 (text-draws.txt) | quest-guide |
| B106 | The K beside DETAILS shows outside its page, as the stamina rope did (B103) | bug | port | Low | The party page's stats, BUTTON ICONS on: the black screen before the after-battle page, a menu closing | (none) | Fixed (U75): the K clipped to the page's span as the page's widgets are | `Port_ButtonIconBadge` (`button_icons.cpp`), `PauseWidget::Render`. F11 report 2026-11-28-123836 | by hand |
| B107 | A left click doesn't open a chest (or talk, or a door) while walking, though X does and the controls list says a click is A | bug | port | Low | Walking free | (none) | Fixed (U75): the left button is A while walking too | `Port_PadMouseButtons` (`pad.cpp`). F11 report 2026-11-28-123928 | by hand |
| B108 | After a victory the black behind the pages comes up before the page and stays after it closes | bug | port | Low | The after-battle pages (TRAIN, TREASURE), wide window | (none) | Fixed (U77): the black only between the rolls, as wide as the page is open; U78 (the middle alone is jarring): the whole window darkened, 90% at the page fully open (U78b: it hides the battle's place changing to the map's), fading with it | Q64 drew the 4:3 middle black for as long as the victory's picture showed, page or not. `draw_screenshot_background` (`PauseMenu.cpp`). F11 report 2026-11-28-172906 | fight |
| B109 | BUTTON ICONS: YOURS shows the pad's buttons only after a pad button is pressed, not when a pad connects | bug | port | Low | The DETAILS key and every other button label, a pad connected while playing with the keyboard | (none) | Fixed (U78): a pad connecting (or there at the start) shows its labels; the last one going shows the keyboard's | The labels followed the last key or button pressed only. The controls pop-up's input read (`port/main.cpp`). 2026-11-28 | by hand |
| B110 | The camera jerks around near objects: indoors (Gwernia Castle) pillars and furniture pull it in and out, outdoors tree trunks make it jump | bug | port | High | Walking: every map but the Overworld (U35f's view point), and the Overworld's trees (the game's own follow camera) | (none) | Fixed (U79): the side lines that pulled the view in are gone; the view's distance moves at most 0.15 a frame in and 0.08 out (faster, 0.4 since U79b, only when a wall crosses the camera's own line; a post across it that ends within 1.6 on both sides doesn't count, U79b; U79c: the lines beside it let the view 1.0 past a wall, the lift over the head at most 0.5 and never steeper than 55 degrees; U81: a free camera, the N64's swing behind Alaron and its jumps taken out; U82: blocked, it turns round him towards the side that's clear instead of only diving in; U83: the floor test under the view's line looks down to 3 below the aim, and the turn only for something really between them; U84: upright shapes lower than 0.3 over Alaron's head, crates, tables, barrels, don't stop the view; U86: the view's direction glides (at most 4 degrees a frame), it moves out by at most a third of his running away so it doesn't hang back and rush, and edge-only blocks bring it in late and slowly; `AMANN_CAMERA_LOG=1` logs it); on the Overworld the view glides after the game's camera instead of jumping with it | `Port_CameraViewPos` (`Camera.cpp`). Measured on Linux: the castle's (7, 5) 4.9 to 1.5 in six frames with the camera's line clear; the Overworld's (11, 8) 5.2 to 7.1 in one frame. F11 reports 2026-11-30-171025, -172039, -175806 (pillars, after U79), -182103 (too close, almost straight down), -182215 (it swings round in rooms), -210059 (still pulls round objects), 2026-12-01-154507 (a pull running straight in a small room), -171153 (snaps, hangs back, pulls in by the slanted wall) | camera |
| B111 | QUEST GUIDE says "Leave the hut" before you have spoken to Oriana | bug | port | Low | Oriana's hut after the ambush, QUEST GUIDE on | (none) | Fixed (U79): "Speak to Oriana, then leave the hut" (talking to her, dialogue 917, and the door's trigger both set flag 51) | `kSteps` M03 (`guide.cpp`); the tracker's Quest Guide tab. F11 report 2026-11-30-170144 | quest-guide |
| B112 | In a conversation (and in a menu's picture taken from one) the land past 125 is gone with DRAW DISTANCE on FAR or FARTHER | bug | port | Low | Conversations on the map, DRAW DISTANCE FAR / FARTHER; a conversation that gives items (the loot page's picture) | (none) | Fixed (U80): a conversation's far plane grows with the setting, 125 x far / 180 (125 at ORIGINAL) | `RenderZones` (`ZoneEngine.cpp`). The game draws conversations to 125 and the walk to 180; the far cells reach 240 / 330. F11 report 2026-11-30-171147 (dialogue 920 gave the items) | draw-distance |
| B113 | The AUTOSAVING note's letters sit at the top of their plate | bug | port | Low | The autosave note, top right of the map | (none) | Fixed (U82): the letters in the plate's middle | `Port_AutosaveDraw` (`autosave.cpp`). F11 report 2026-11-30-210451 | autosave |
| B114 | Turning a controller on hides the mouse pointer, and turning it off doesn't bring it back | bug | port | Low | Menus, a pad turned on and off | (none) | Fixed (U84): the pointer shows while the mouse and keyboard are in use (moving the mouse makes them so; a pad's button, or one connecting, makes the pad so) and its state is set again every 15 frames and whenever the device changes, not only when the menu's rule changed; U85: his MOUSE IN MENUS was off, which turned the menus' mouse off altogether; the setting now only decides whether the pointer stays while a pad is in use ("simply a setting to show the mouse WHEN the gamepad is on"), the menus always take the mouse | `port/main.cpp` (the cursor's block). F11 report 2026-12-01-165302. 2026-12-01. What hid it on connecting was not found (libultraship's ImGui leaves the cursor alone: NoMouseCursorChange); the reassertion covers it | mouse-menus |
| B115 | The camera spins quickly to the sides when walking straight across a small room | bug | port | Medium | Gwernia Castle (map 4) cell (11, 7), the small room with the round fireplace column | (none) | Fixed (U90): the second report's `camera.txt` (2026-12-01-183632) showed the game's own camera swinging round Alaron, 37 degrees a frame, 180 in 12 frames, as he walked through the middle. Cause (reasoned from the code and that record): the mouse holds the camera the whole time Alaron walks (`port/pad.h`), and the held camera (`HeldCamera`) turned from the point it stood at when the hold began, which stays put in the room; walking past it swung the camera. Free, the held camera now turns from where it is by the yaw added that frame. U89: every F11 report holds `camera.txt` (now with held, yaw and the camera mode) | `Port_CameraViewPos` (`Camera.cpp`), `report.cpp`. F11 reports 2026-12-01-182410, -183632 ("It is in the middle of the room that triggers the bazzar pull") | camera |
| B116 | On the Overworld the camera sits behind the forest's tree walls and looks through them | bug | port | High | The Overworld, a clearing walled by trees (Alaron's start, cell (9, 8)), the camera turned towards a wall | (none) | Fixed (U91): the walls stop the view on the Overworld too, kept 1.2 from them (its near plane is 1.0); no floor test and no turning round them there | `Port_CameraViewPos` (`Camera.cpp`). The view's wall checks were indoors only (the Overworld's tree trunks made it jump, B110); the free camera (U81) can be turned to face a wall. F11 report 2026-12-02-142343 (camera.txt: the camera 5 behind Alaron, the tree walls 3.3-4.4 from him) | camera |
| B117 | Opening a menu again soon after one closes shows the world without the land around Alaron's cell | bug | port | High | Any map, a menu (the map, the pause menu, a shop) opened within a second or two of closing one | (none) | Fixed (U92): the cells around Alaron, the far cells and the actors stay loaded while a menu is open (with the Expansion Pak's memory, as the game already does for a battle) | `GameTrek.cpp` (the menu's snapshot frames: `FreeZoneEngineMemory`). The N64 freed them for the menu's memory and loaded them again after, a cell at a time: his log had menus 30-130 retraces apart. F11 reports 2026-11-30 ("the landscape past the UI menu unrendered") and 2026-12-02-142843 | pause |
| B118 | Running down the castle ramp, the camera spins back towards the castle | bug | port | High | The Overworld below Gwernia Castle (cell (13, 7) into (13, 6)), the camera turned with the mouse or stick; any cell edge crossed while it is held | (none) | Fixed (U94): a yaw the game sets back to 0 (crossing into the next cell), or a jump over 45 degrees in a frame, turns the held camera nothing | `Camera::HeldCamera` (`Camera.cpp`). U90 turned the held camera by the yaw's change each frame; the game's reset of the yaw at a cell edge read as a turn of the whole way back (137 degrees in one frame in the report's camera.txt). Reproduced on Linux from the report's save: 48 degrees in a frame at the edge, after the fix at most 1.4. F11 report 2026-12-02-163630 | camera |
| B119 | Opening the pause menu in a battle crashes the game | bug | port | High | Any battle (Abrecan's turn in the report), Start pressed for the pause menu, with QUEST GUIDE on + MAPS | (none) | Fixed (U95): the guide's map marks find no way from a battle and fall back to a door into the step's region | `Search` (`guide.cpp`). The pause menu builds its map page, whose quest marks search from the game's place; in a battle that is the arena's (region 16, outside the guide's 16 regions), so the search indexed past its lists (MSVC: "vector subscript out of range", then an access violation). Linux: region 16 seen in the battle; the new script `bug-b119-battle-pause` opens the menu on Alaron's turn and the fight goes on. Crash reports 2026-12-02-164644 and -164651 | crash |
| B120 | In a shop the party's other members can't be shown | bug | port | Medium | Any shop, C-left / C-right (the right stick in menus, J / L) or a click on a portrait | (none) | Fixed (U97): they switch as on the party page; the shop's lists stay as they are, and an item's details compare it with the member shown (GEAR COMPARE) | `WidgetDollMenu::CLeftFunc` / `CRightFunc` (`DollMenuControl.cpp`), `CHorizontal` (`DollMenu.cpp`). The ROM switched members only outside a shop; in one, `CHorizontal` now changes the portraits and the member's numbers only (the shop holds the party list's inventory widget, which isn't rebuilt). Script `bug-b120-shop-members`. F11 report 2026-12-02-173102 | menus |
| B121 | A song started with 1 or 2 Stamina takes the rest of its cost from Endurance, then stops at the round's end | bug | port | Low | Any battle: Perform with 1-2 Stamina | (none) | Fixed (U105, 44b0d22) | a song needs its 3 Stamina to start (`CombatEntity`'s Play Music). Stamina audit, finding 3 | `stamina-costs` |
| B122 | In battle Lay On Hands is only offered with 11 - Healer Stamina, though it costs 3 | bug | port | Low | Any battle: a Healer's C-down menu | (none) | Fixed (U105, 44b0d22) | offered at 3, as the Healer menu (`Entity::HealHandsCheck`). Finding 4 | data check |
| B123 | A trap goes off when nobody has the Stamina to try disarming it | bug | port | Low | Trapped chests and doors | (none) | Fixed (U105, 44b0d22) | "X is too tired to disarm the trap." and it stays (`TrapMenu.cpp` `Port_DisarmTired`); no Mechanic at all: it still goes off. Finding 1 | `stamina-costs` |
| B124 | A lock or a trap fails when the best Thief or Mechanic is too tired, though another member could do it | bug | port | Low | Locked or trapped chests and doors | (none) | Fixed (U105, 44b0d22) | the best tries; too tired: a box lists the others who can, and Cancel (`Lockpick.cpp`, `TrapMenu.cpp`, `Port_StaminaOthers`). Finding 5 | `stamina-costs`, `stamina-pick` |
| B125 | Haggling stops when the best Merchant is too tired, though another member could haggle | bug | port | Low | Any shop | (none) | Fixed (U105, 44b0d22) | the next best Merchant who can pay haggles (`Party::Barter`). Finding 5 | a changed copy of `price-details`, run by hand |
| B126 | Selling, dropping or equipping one of two wands or scrolls of a kind (one used, one fresh) in a shop takes the first one, whichever row is picked | bug | port | Low | Any shop: selling, Z and "Equip it now?"; a chest's drop | (none) | Fixed (U107, 9fb400c) | each row sells, drops or equips its own slot (`DollBarterConfirm`: `PortRowSlot`, `PortTakeRowOfSlot`; `shop_equip.cpp`; `PartyInventory::SlotAsNew` for the one just bought), as U14 (B66) did for using and equipping. Sweep 5 S5-B1 | `bug-b126-two-stacks-sell`, `bug-b126-two-stacks-equip` |
| B127 | The saves' pictures pile up: every save leaves a 381 KB picture in saves/pictures, the autosave's after every door and battle too | bug | port | Medium | Saving: the autosave, the Save page | (none) | Fixed (U107, 9fb400c) | a save's picture goes when the save is written over or deleted unless another save shows it; the Save page closed unsaved takes its own (`Port_SavePictureForgetFile`, `Port_SavePictureForgetUnsaved`). Pictures piled up before stay. Sweep 5 S5-E2 (option 2) | data checks: the rule; real saves on both paks (Controller Pak section) |
| B128 | Switching CART TRAVEL off in a town leaves its carter selling trips until the party leaves | bug | port | Low | A town with a cart (CART TRAVEL on when it loaded) | (none) | Fixed (U107, 9fb400c) | sent away at once (`SendCartersAway`: his wanderer freed, his object inactive), hidden (`Port_CartHidden` in `some_monster_check`), silent (`Port_CartTalk`). Sweep 5 S5-A2 | `bug-b128-cart-off` |
| B129 | F11 pressed while the "What happened?" box is open makes a second report, and the note goes to that one | bug | port | Low | F11 bug reports | (none) | Fixed (U107, 9fb400c) | `Port_ReportRequest` ignores F11 while the box is open (logged). Sweep 5 S5-E1 | data check: `CheckReportNoteBox` |
| B130 | A cart ride's hours don't wear off potions and spells | bug | port | Low | CART TRAVEL's rides | (none) | Fixed (U108, 1d74420) | the ride gives the party's potions and spells its ticks (`Entity::IncEffects` in `Port_CartFrame`, as on foot); once a game a popup warns first (flag 4980). Sweep 5 S5-A1 | `bug-b130-cart-effects` |
| B131 | The party page's list title (Inventory and the others) or a page arrow stays gold after the pointer leaves it | bug | port | Low | The party page (mouse) | (none) | Fixed (37b6fe8; Jeremy checked it in the game 2026-12-22) | a lit picture that stops being a target gets its own colour back the next time it is one (`StaleAdd`, `sStale` in `src/port/mouse_menu.cpp`) | by hand (the party page: click the list's title a few times, then move away) |
| B132 | The sundial, compass and portraits can show faintly round the pause menu when the PC is slow to draw as it opens | bug | port | Low | The pause menu, opened from the map | (none) | Fixed (2026-12-22) | the menu waits until a frame without the HUD has really been drawn (30 frames at most; before, 6, drawn or not) and takes its picture from the buffer that has it (`Port_GfxWorldFrameDrawn`, `PictureBuffer`). What is left of Q62 (U49) | data check: `CheckWorldFrames` |
| B133 | The mouse pointer takes seconds to come back after a while hidden, and can leave the window in a battle | bug | port | Low | Battles, conversations and scenes (mouse) | (none) | Fixed (2026-12-22; Jeremy checked it) | it shows at once, in the middle of the picture (or beside the chosen entry in a battle's menu), and stays in the window in battles and while hidden (`PointerComeBack`, `PointerKeepIn` in `port/main.cpp`; `Port_CursorCount`). A left click also picks at once in a held spell or item menu | data checks: the pointer's count and place; `mouse-battle-2` |
| B134 | A left click casts an area spell at the mouse pointer after the keys moved its marker | bug | port | Medium | Battles: Fireball and the other area spells (mouse and keys) | (none) | Fixed (2026-12-22; Jeremy checked it) | the click casts where the keys left the marker, until the pointer moves again (`Port_MouseBattleKeysAim` in `src/port/mouse_battle.cpp`) | `mouse-battle-2` |
| B135 | A rare crash on any screen (watch list W08) | bug | port | High | Anywhere | (none) | Fixed (2026-12-22) | a loop that runs three times a frame read a list that had just been freed (libultraship's `Context::Tick`); the list is now kept until the loop is done (`cmake/patch-libultraship.cmake`, fix 7). The same bug is in libultraship itself | — (Windows only; not on demand) |
| B136 | The sound crackles or runs late after a skipped conversation, until the game is closed | bug | port | Medium | Anywhere, once a long conversation has been skipped | (none) | Fixed (84b3322) | an output that ran dry for two seconds was given up on for good. It is judged after every buffer now, tried again every 2 seconds, and starts again with a short silence (`Port_AudioOutRetrace`, `src/port/audio_out.cpp`) | data checks: the sound output |
| B137 | The sound stops for good when Windows' sound device fails | bug | port | Medium | Anywhere: the device's format changed, another program taking it, some PCs waking up | (none) | Fixed (84b3322) | a stream that fails is opened again (libultraship's `WasapiAudioPlayer`; `cmake/patch-libultraship.cmake`, fix 8) | by hand (Windows) |
| B138 | F11 also leaves full screen as it makes its report, and F2 catches the mouse | bug | port | Low | Anywhere, once any setting has been saved | (none) | Fixed (84b3322) | libultraship's `Config::Contains` said yes to every setting, so its own F11 and F2 keys stayed on beside the game's (`cmake/patch-libultraship.cmake`, fix 9) | by hand (Windows) |
| B139 | The picture is blurred when Windows' display scale is 125% or 150% | bug | port | Medium | The whole game, on a scaled display | (none) | Fixed (84b3322) | the exe says that it draws at the screen's real size (`port/ship-of-amann.manifest`) | by hand (Windows) |
| B140 | The game doesn't start from a folder with an accent in its name | bug | port | High | The first start | (none) | Fixed (84b3322) | file names are UTF-8 (`port/ship-of-amann.manifest`) | by hand (Windows) |
| B141 | Playing with a controller, the screen turns off; pressing Shift five times opens Windows' Sticky Keys box over the game | bug | port | Low | Long sessions with a controller; sprinting with Shift | (none) | Fixed (84b3322) | the screen stays on while the game is in front and was played in the last half hour; the Shift shortcut is off while it is in front (`AskWindows`, `port/main.cpp`) | by hand (Windows) |
| B142 | With DRAW DISTANCE on, the game crashes after walking for a while | bug | port | High | Any map with DRAW DISTANCE on | (none) | Fixed (aa60fa2) | a file's users are counted in 16 bits (`gBorgBytes`): the ROM's signed byte went round at 127, and a file was freed while in use. Sweep 6 S6-01 | data check: one file with 300 users (`CheckManyUsers`) |
| B143 | Talking with A to Captain Amann, Keelin or Edur stops the game; Godric's talk plays far away | bug | fixes | High | Captain Amann after the storm, Keelin in Terminor's inn, Edur in the forest, Godric by the road | (none) | Fixed (aa60fa2) | a talk takes the stage of the nearest spot that starts it (`Port_TalkStage`, `ObjectJumpTables.cpp`); the original always took the map's first. S6-02 | talk-stage |
| B144 | Keelin's first talk never ends when Dougal is in the party | bug | fixes | High | Port Saiid's inn (dialogue 1040) | (none) | Fixed (aa60fa2) | the missing link after Dougal's line is in (`dialogue_patch.cpp`, line 24). S6-03 | keelin-dougal; data check: all 892 conversations followed to their ends (`CheckDialogueEnds`) |
| B145 | A battle's first turn cast on oneself crashes | bug | fixes | High | Battles, after one that ended while the computer was moving someone | (none) | Fixed (aa60fa2) | what the last battle's turn left behind is cleared first (`CombatStateFunc_31`, `GameCombat.cpp`). S6-04 | first-turn-self |
| B146 | FIGHT ON turned back to ORIGINAL while Alaron lies there, then a flight: he is erased, and the autosave crashes | bug | port | Medium | A battle with FIGHT ON, in its pause menu | (none) | Fixed (aa60fa2) | Alaron gets up after a battle whatever the setting says by then (`BringOutYourDead`, `Party.cpp`). S6-05 | bug-q21-fight-on |
| B147 | An open portal's question stays up into a battle, and closing the battle's pause menu crashes | bug | port | Medium | Beside an open portal, when a wandering monster catches the party | (none) | Fixed (aa60fa2) | the question isn't asked while the screen fades (`portal.cpp`). S6-06 | portal-battle |
| B148 | One who dies of poison with a Weakness or an Exhaustion on stands again without a figure, and the game crashes at that turn | bug | port | High | Battles | (none) | Fixed (aa60fa2) | the dead stay dead when their spells end (`Combat_ActorDeath`, `GameCombat.cpp`). S6-07 | death-ends-spells |
| B149 | Two of the same ring worn (or two or three of a scroll): taking one off crashes the game or garbles the list | bug | fixes | High | The party page's gear | (none) | Fixed (aa60fa2) | each row has its own piece (`PortUnlistedGear`, `InvShop.cpp`); the original looked it up by the item's ID. S6-08 | two-rings |
| B150 | Loading a save crashes when all 16 one-shot sounds are in use, or on a map with more than 82 sound spots | bug | fixes | Medium | Loading a save | (none) | Fixed (aa60fa2) | a sound there is no room for stays silent (`Sfx.cpp`). S6-09 | data check: every sound in use (`CheckFullLists`) |
| B151 | A door, a load or a rescue with DRAW DISTANCE on can stop the game ("Too Many Items! Increase FREEQUEUE_QUEUESIZE") | bug | port | Medium | Thick forest with DRAW DISTANCE on | (none) | Fixed (aa60fa2) | room for 8,192 things to free (`freeQueue.h`; the ROM has 256). S6-10 | data check: thousands of things to free at once (`CheckFullLists`) |
| B152 | Stuck for good in a corner or hole of steep ground, running in place | bug | fixes | High | The Overworld's steep ground | (none) | Fixed (aa60fa2) | he can walk out, level or downhill, and after three seconds without getting out he is put back on the last level ground he stood on (`Port_WedgeWalk`, `Port_WedgeRescue`, `Actor.cpp`). S6-11 | stuck-hole |
| B153 | Falling for good in the room under the trapdoor of Ehud's Tower | bug | fixes | High | Ehud's Tower | (none) | Fixed (aa60fa2) | one who falls on after his rescue is put on the last level ground he stood on (`Actor.cpp`). S6-12 | fall-again |
| B154 | Loading a save crashes when someone's strength or shield skill was lowered below what their gear needs | bug | fixes | Low | Only after the developers' F2 panel | (none) | Fixed (aa60fa2) | what was worn when the game was saved is worn when it is loaded (`SaveParty.cpp`). S6-13 | data check: gear he could no longer put on (`CheckWornStaysWorn`) |
| B155 | More than 39 wandering parties around one spot would stop the game | bug | fixes | Low | Overworld (8, 14), where up to 37 were seen | (none) | Fixed (aa60fa2) | one there is no room for doesn't appear (`Wander.cpp`). S6-14 | data check: one wandering party too many (`CheckFullLists`) |
| B156 | Camping or hunting where the desert begins, on the way to Ugarit, stops the game | bug | fixes | High | Overworld (14, 25), (15, 24) to (15, 26), (16, 24), (16, 25) | (none) | Fixed (aa60fa2) | that land is past the end of the table of camp monsters; it takes the desert's (`Port_CampTableRow`, `hunt.cpp`; `load_camp_ambush`, `Globals.cpp`). S6-18 | camp-desert-edge; data check: every land the party can camp in |
| B157 | An Endurance or an Exhaustion that ends on a wounded member leaves a wrong maximum until the game is loaded | bug | fixes | Medium | Battles and the map | (none) | Fixed (aa60fa2) | the maximum gives back the whole amount, and only the current value is held at 1 (`Entity.cpp`, `Stats.cpp`). S6-15 | data check: maximum hit points (`CheckMaximums`) |
| B158 | A Stealth potion's effect ends when the game is loaded | bug | fixes | Low | Saving and loading | (none) | Fixed (aa60fa2) | potion 16 doesn't fit the save's four bits and was saved as 0; it is known by its time now (`LoadPotionEffect`, `SaveParty.cpp`). S6-16 | data check: a Stealth potion through a save |
| B159 | Two Rings of Healing: taking one off ends the healing of both until the next battle or load | bug | fixes | Low | The party page's gear | (none) | Fixed (aa60fa2) | the ring still worn keeps its spell on him (`WearsSpellTwice`, `Entity.cpp`). S6-17 | data check: one of two taken off |
| B160 | The game has no ending, and a lost battle no Game Over | bug | port | High | The King's last words in Gwernia Castle; any lost battle; the dragon Rooughah | (none) | Fixed (a3ccf87) | a list was read in the N64's byte order, so the ending, Game Over and the dragon's cinematic were never found; it is read by its fields (`dialoug_func`, `DialogueMode.cpp`), and the title closes a box left open before it waits (`IntroMusic.cpp`). S7-01 | ending, gameover |
| B161 | All saves can be lost when a save is cut short | bug | port | High | Every save and autosave | (none) | Fixed (3aba1b4) | the new file is on the disk before it takes the pak's name, a refused rename is tried again, the backup is used when the pak is missing, empty or zeros, and an autosave is one write instead of five (`contpak.cpp`, `autosave.cpp`). S7-02 | data checks: the pak's file (7); save-slots, continue, autosave |
| B162 | A pak with a bank of zeros takes no new saves, and its repair isn't offered | bug | port | Medium | The Save and Load pages, after a power cut | (none) | Fixed (3aba1b4) | a page table of zeros no longer passes as whole; the repair empties that bank, keeps the saves in the others and frees the room (`TableValid`, `osPfsRepairId`, `contpak.cpp`). S7-30 | data checks: the pak's file |
| B163 | The game closes at the turn of an enemy held by Stellar Gravity with one of the party beside him | bug | port | High | Battles: an enemy archer, knife thrower or bandit boss under Stellar Gravity | (none) | Fixed (fba65d6) | the spell can take the whole movement range since U7; the list of cells to strike from then had no entry, and its first was read. It has room for the cell he stands on (`ScoreWeaponCells`, `ScoreNearestCellPerTarget`, `Ai.cpp`). S7-03 | gravity-archer, gravity-held |
| B164 | The 16th save never shows on Load Game or Save Game | bug | port | Medium | The Load Game and Save Game pages | (none) | Fixed (fba65d6) | the original stopped reading one save short, which its four saves never showed (`ReadSaveFile`, `ContPakData.cpp`). S7-05 | sixteen-load |
| B165 | Falling without end from the rim of the hollow pillar under Ehud's Tower | bug | fixes | Medium | Ehud's Tower, the room under the trapdoor | (none) | Fixed (fba65d6) | B153's rescue put him back on the rim; a third fall in a row puts him on the last level ground he stood on (`Port_FallsAgain`, `Actor.cpp`). S7-06 | hollow-pillar, fall-again |
| B166 | The rescue for a stuck player can put him where another game's hero stood | bug | port | Low | Steep ground, after loading a save made while stuck | (none) | Fixed (fba65d6) | the places the rescue remembers are forgotten when a game is loaded or begun (`Port_FirmPlacesForget`, `Actor.cpp`). S7-07 | rescue-other-game |
| B167 | The rescue for a stuck player moves one who only runs against a hillside | bug | port | Low | Steep ground anywhere | (none) | Fixed (fba65d6) | the rescue waits until he has tried every side (`Port_WedgeTriedAround`, `Actor.cpp`). S7-10 | slope-not-stuck |
| B168 | "Travel through the portal?" is still on screen on the other side | bug | port | Low | The stone portals | (none) | Fixed (fba65d6) | the gate asked again between the fade and the arrival; it doesn't now (`Travel`, `portal.cpp`). S7-11 | portal-travel |
| B169 | The last two lines of the Controls page can't be reached | bug | port | Low | Options, Controls | (none) | Fixed (fba65d6) | a page holds 24 lines (Controls has 22), and the build stops if a page ever gets more (`OPTIONS_MAX_LINES`, `optionsMenu.h`). S7-12 | controls-all-lines, controls-last-lines |
| B170 | RANGER HARVEST changed in the pause menu does nothing until the next area | bug | port | Low | Picking plants on the map | (none) | Fixed (fba65d6) | the harvest is worked out again at the plant (`get_loot_reagent`, `ObjectJumpTables.cpp`). S7-17 | ranger-harvest-live |
| B171 | The ALL switch offers YOUR CHOICES from another game | bug | port | Low | The enhancements' pages (C-Up) | (none) | Fixed (fba65d6) | the mix it kept is forgotten when a game is loaded or begun (`enhance.cpp`). S7-18 | enhance-all-other-game |
| B172 | The saved volumes sink by a thousandth at each save | bug | fixes | Low | Options, Audio | (none) | Fixed (fba65d6) | the volumes are saved to the nearest thousandth, not cut off (`QuestData::Save`). With it: the pause menu's list of pages is cleared before use, and a copy from the ROM may go to any address (`BigAssMenu.cpp`, `RomCopy.cpp`). S7-22 | none yet |
| B173 | The ten-minute autosave can save between a talk and its fight, or a chest open and empty | bug | port | Medium | Autosaves | (none) | Fixed (fba65d6) | every autosave waits for most of a second of plain walking, and never falls with a box up, during a fade or with a warp waiting (`Walking`, `autosave.cpp`). S7-27 | autosave-between |
| B174 | CART TRAVEL off and on again in a town: the cart stands there without its carter | bug | port | Low | Towns with a cart | (none) | Fixed (fba65d6) | the carter comes back at once (`BringCartersBack`, `cart_travel.cpp`). S7-28 | cart-off-on |
| B175 | TURN ORDER off and on again in one round: the next round's portraits show this round's | bug | port | Low | Battles, the turn order row | (none) | Fixed (fba65d6) | a next round kept from before is drawn only for the round after this one (`Port_TurnOrderDraw`, `turn_order.cpp`). S7-29 | none (read in the code; no script can show it) |
| B176 | A crash the player isn't told about: the game's own stop closes the release without a word, and a crash in its own lists leaves an empty report | bug | port | Medium | The crash box and the crash report | (none) | Fixed (fba65d6, 6732066) | the game's own stop takes the road of every other crash: a report with the stack, and the box (`OnGameCrash`, `OnAbort`, `port/main.cpp`); the report's stack is written first, and a crash while the game's state is read ends that part only (`Port_ReportWrite`, `report.cpp`). S7-08 | by hand (Windows): the two buttons of the F2 panel |
| B177 | A controller that goes to sleep or is unplugged stays dead until the game is started again | bug | port | High | Any controller | (none) | Fixed (6732066) | with the DirectX window only a pad's coming and going was read from SDL's queue, which was full after about three minutes of play; the other events are thrown away every frame (`port/main.cpp`). S7-04 | by hand (Windows) |
| B178 | On the Controls page Escape becomes the button's key instead of cancelling | bug | port | Low | Options, Controls | (none) | Fixed (6732066) | Escape is known by its place on the keyboard, not by the name Windows gives it; a key whose name the font can't show gets the letter at that place on an English keyboard (`NameByPlace`, `port/pad_bind.cpp`). S7-13 | by hand (Windows) |
| B179 | In a window, Alt pressed alone stops picture and sound until the next key or click | bug | port | Medium | The game in a window | (none) | Fixed (6732066) | the window's menu, which Windows opens for Alt or F10, is refused (libultraship's `gfx_dxgi.cpp`; `cmake/patch-libultraship.cmake`, fix 10). S7-14 | by hand (Windows) |
| B180 | In a window or on a second monitor F11's note and its question box are in the wrong place | bug | port | Low | F11's bug report | (none) | Fixed (6732066) | both are placed from the game window's own corner (`port/debug_window.cpp`). S7-15 | by hand (Windows) |
| B181 | Closed from the taskbar while minimised: the next start is a title bar with no picture | bug | port | Low | The game in a window | (none) | Fixed (6732066) | a kept size under 320 x 240 is replaced by the default (`port/main.cpp`). S7-16 | by hand (Windows) |
| B182 | Holding the window for ten seconds writes a false freeze report; a real freeze's box can lie behind the full-screen game | bug | port | Low | The freeze watchdog | (none) | Fixed (6732066) | the watchdog asks Windows whether the window is being held, moved or in its menu; its box is shown on top (`HeldByWindows`, `watchdog.cpp`). S7-19 | by hand (Windows) |
| B183 | A power cut while the settings are written sets every setting and key back to the defaults | bug | port | Low | The settings file | (none) | Fixed (6732066) | the settings a start could read are kept as `ship-of-amann.cfg.json.bak` and used when the file is there but unreadable (`KeepSettings`, `port/main.cpp`). S7-20 | by hand (Windows) |
| B184 | A New Game begun after the credits or a Game Over starts with the last game's explored map rooms | bug | fixes | Low | The title's New Game, after a game has ended in the same run | (none) | Fixed (efa1adf) | the maps' marks are set by a load only; the marks as the program's start left them are put back for a new game (`set_title_screen`, `TitleFlycam.cpp`). Reachable since B160 | new-game-again |
| B185 | The saves are gone until the game is started again when another program holds the save file as the game reads it again | bug | port | Medium | Every save and autosave, with a sync, backup or antivirus program at work | (none) | Fixed (efa1adf) | the pak in memory is kept when the file can't be read again, and the next look reads it (`Port_ContPakRefresh`, `contpak.cpp`). From B161's fix | data check: the file changed and still held |
| B186 | A save file of all zeros and one failed write: no save can be made for the rest of the session | bug | port | Low | Every save and autosave | (none) | Fixed (efa1adf) | a failed write goes back to the new pak, not to the file's zeros (`OpenPak`, `contpak.cpp`). From B161's fix | data check: an all-zero pak whose first write fails |
| B187 | About 35 of the 96 kinds of enemies barely walk in battle | bug | port | High | Battles: boars, bears, wights, Firelords, elementals, the Chaos Major, Shamsuk and others | (none) | Fixed (a9eb0d9) | at 60 frames a second a walk's pauses between steps were counted tick by tick and ended it after a second; the time in which a walker doesn't get closer is counted three ticks at a time, a frame of the N64 (`Actor::MoveTo`, `ActorMove.cpp`; `CombatStateFunc_5`, `GameCombat.cpp`). S7-09 | battle-walk; aim-info, mouse-battle, mouse-battle-2 |
| B188 | The last flask of its kind does nothing when it hits | bug | fixes | Medium | Battles: a thrown Fire, Inferno, Sleep Gas or Acid Flask | (none) | Fixed (5c797ba) | the game put the weapon back in the thrower's hand as soon as no flask of that kind was left, at the throw, and the flight and the burst both ask for a flask in hand: the last one was thrown and nothing happened. The weapon comes back once the flask has landed (`SubtractPotion`, `CombatEntity.cpp`; `ThrownWeaponArrived`, `GameCombat.cpp`). The N64 game's own bug | flask-last |
| B87 | Loading a save reorders each character's spell list | bug | fixes | Low | Any member who learned spells out of their school's order (Lightning then Fireball shows Fireball first after a load) | — | Fixed (port, U29 `fa0c547`) | fixed (`src/port/save_extra.cpp`: save layout 3 keeps the party's order; benched characters still load in the save's order) | save-fixes |

## Exploits (13)

| ID | Title | Type | Preset | Severity | Where | Flag | Sheet status | Ours | Test |
|---|---|---|---|---|---|---|---|---|---|
| E01 | Alchemy money exploit: potions sell for far more than their ingredients cost | exploit | enhanced | Medium | Any shop, with an Alchemist | `FIX_POTION_PRICES` | Toggle (port, L0) | toggle `gAmannEnhPotionPrices` (L0: ORIGINAL, GENEROUS, FAIR, STRICT: a potion sells for at most 2x, 1x or 0.5x its ingredients' list price; checks 359-360) | `enhance-options.txt` |
| E02 | Buy/sell loop: some shops buy items back for more than they sell them | exploit | fixes | Medium | Any shop | `FIX_BARTER_FLOOR` | Fixed (port, K5) | fixed K5 (`Party::Barter` floored at -0.30: 30% off at most, the shop buys back at 65%; check 339) | data check: barter (`CheckBarter`) |
| E03 | Wall of Bones and stat-drain spells trivialise battles | exploit | enhanced | Low | Combat | — | Not a bug (strong by design) | not a bug (L: a drain or hold only stops the target moving; resist rolls; the Marquis has none against Wall of Bones, on purpose); left as shipped; found B33 | — (not a bug) |
| E04 | Keeping a wand equipped refills its charges at the start of every battle | exploit | fixes | Medium | Combat (Wall of Bones wand) | `FIX_WAND_CHARGES` | Fixed (port, K10) | fixed K10 with B17 (a wand after slot 0 came back full on every load) | data check: gear charges (`CheckGearCharges`) |
| E05 | Respawning enemies and regenerating gold allow unlimited farming | exploit | enhanced | Low | Erromon (back room: 444 gold), Cave Bear tent, Talewok Wizards' School wolves, Port Saiid outskirts, Dryad Forest | — | Fixed (port, L5 4c07186) | fixed (L5 4c07186: the four treasures without flags get their own, `map_patch.cpp`; the respawning packs and regrowing plants kept, as designed) | `bug-e05.txt` |
| E06 | Reloading rerolls chest loot and resets enemy positions | exploit | enhanced | Low | Any random chest (e.g. Erromon ladder chest: Wizard Hat / Witch Ring / Sapphire); enemies near Erromon | — | Not a bug (random by design; Reimagined R05) | not a bug (L: loot is rolled when a chest opens, with the running random-number generator); left as shipped; R05 | — (not a bug) |
| E07 | Strength potions and spells let you equip weapons you're too weak for | exploit | fixes | High | Any equip screen | `FIX_EQUIP_BASE_STAT` | Fixed (port, K6) | fixed K6 (`CharStats::getTrained` in `canEquipWeapon` / `GearMinStatCheck`: requirements against the trained stat; checks 340-341) | data check: equip (`CheckEquipRequirement`) |
| E08 | Weakness that hits the 1-Endurance floor gives back more than it took (a lasting Endurance gain until a load) | exploit | fixes | Low | Battles with Weakness casters | `FIX_WEAKNESS_CLAMP` | Fixed (port, U5) | fixed db7b138 (the effect keeps what it took in `Temp_enchant`'s `unkc`/`unk10`: 6 -> 1 -> 6; sweep S-08) | data check: Weakness gives back what it took |
| E09 | Taking Endurance gear on and off while wounded raises max HP each time | exploit | fixes | Medium | Party menu, Endurance gear | — | Fixed (port, U13) | fixed 6eacf39 (the maximum takes and gives back the whole amount; sweep 3 B-04) | data check: sweep 3 B-04 (`CheckSweep3Fixes`) |
| E10 | Saving wounded with +Endurance gear loads at full health with hidden extra HP | exploit | fixes | Medium | Saves | — | Fixed (port, U13) | fixed 6eacf39 (`CharStats::Save` at 0 or more; B-05) | data check: sweep 3 B-05 (`CheckSweep3Fixes`) |
| E11 | Re-hiring a benched member adds their spare starting weapons again | exploit | fixes | Low | Keelin, Abrecan, Arturo, Becan | — | Left as shipped (Jeremy) | left (B-01: "most won't bother with that exploit") | — (left as shipped) |
| E12 | Oriana's Letter sells for 100; every other story item is worth 0 | exploit | fixes | Low | Shops | — | Left as shipped (Jeremy) | left (B4-06: "they probably gave it so that you could get money early on") | — (left as shipped) |
| E13 | A companion who leaves under a potion keeps its bonus for good when he rejoins | exploit | fixes | Low | Abrecan, Arturo, Becan, Godric, Keelin (the five with a bench slot): a Strength or Dexterity Potion (Clarity, Charisma, Stealth: their skill bonus), then leave and rejoin | — | Fixed (port, U31 `15a20fe`; passed on Windows) | fixed (`src/gameclasses/Party.cpp` `RemoveAliveMember`: his potions end as he leaves, before `SaveEntity::BenchParty` copies him; the copy took the stats with the bonus but not the potion, so nothing took it off: until the next load. Found by the save tour, B6/B7) | dismiss-potion |

## Quality of life (100)

| ID | Title | Type | Preset | Severity | Where | Flag | Sheet status | Ours | Test |
|---|---|---|---|---|---|---|---|---|---|
| Q01 | Combat is very slow (10+ s per turn, big fights 30 min) | QoL | enhanced | High | Every battle | `QOL_FAST_COMBAT` | Moved to Reimagined (R06) | moved to Reimagined R06 (the original keeps its gameplay, minus the broken things) | — (moved to Reimagined) |
| Q02 | Attacks miss far too often | QoL | enhanced | High | Every battle | `QOL_ACCURACY` | Moved to Reimagined (R07) | moved to Reimagined R07 (the original keeps its gameplay, minus the broken things) | — (moved to Reimagined) |
| Q03 | Walking speed too slow; too much back-and-forth travel | QoL | enhanced | Medium | Overworld | `QOL_RUN_SPEED` | Done (port, I0) | toggle `gAmannSprint` (stage I0: the sprint button, twice as far a stride; the travel half is Q15) | `sprint.txt` |
| Q04 | Automatic camera can't be controlled and hides characters | QoL | enhanced | Medium | Overworld and dialogue | `QOL_CAMERA_CONTROL` | Done (port, I2) | done (I2: the right stick turns the camera while walking, the held camera pulls in at walls; conversations use the developers' shots: bad ones go on the Watch list) | `camera.txt` |
| Q05 | Party placed randomly at battle start; no formations | QoL | enhanced | Low | Battle start | `QOL_FORMATIONS` | Moved to Reimagined (R08) | moved to Reimagined R08 (the original keeps its gameplay) | — (moved to Reimagined) |
| Q06 | Stamina and spell components not shown on screen | QoL | enhanced | Low | Overworld and combat HUD | `QOL_HUD_STAMINA` | Done (N6) | BATTLE INFO: ORIGINAL / SHOWN (src/port/battle_info.cpp): the stamina slice in the health bars, spell costs in the battle menu and the spell panel; U103 (1302b32): the Healer and Troubadour skills' costs in the battle menu, what can't be paid refused (the costs outside battle: Q94) | `battle-info`, check 368 |
| Q07 | Saves take 28 blocks and only the pak in controller 1 works | QoL | enhanced | Medium | Save/load | `QOL_PAK_ANY_PORT` | Moot on PC (L0) | moot on PC (L0: the pak is a file, `saves/controller-pak-1.mpk`; no controller to plug it into. 28 blocks: one file holds four saves, Q20) | — (moot on PC) |
| Q08 | Heavy fog, pop-in and frame-rate stutter (even with Expansion Pak) | QoL | enhanced | Medium | Overworld | `QOL_DRAW_DISTANCE` | Done (N1) | DRAW DISTANCE (Graphics): ORIGINAL / FAR / FARTHER (src/port/draw_distance.cpp) | `draw-distance.txt` |
| Q09 | Shops are thin; Ugarit sells no reagents | QoL | enhanced | Medium | Shops, Ugarit | `QOL_SHOP_STOCK` | Moved to Reimagined (R09) | moved to Reimagined R09 (the original keeps its gameplay) | — (moved to Reimagined) |
| Q10 | Four of 14 recruits can't learn magic; Elemental overrepresented | QoL | enhanced | Low | Party building | `QOL_MAGIC_SCHOOLS` | Moved to Reimagined (R10) | moved to Reimagined R10 (the original keeps its gameplay) | — (moved to Reimagined) |
| Q11 | Slow opening and easy to get lost (areas look alike, hours finding the King) | QoL | enhanced | Low | Opening castle; overworld | `QOL_MAP_MARKERS` | Moved to Reimagined (R15) | 2026-10-30: "a huge undertaking and changes the game" | — (moved to Reimagined) |
| Q12 | Music often missing; sparse sound effects | QoL | enhanced | Low | Overworld | — | Moved to Reimagined (R16) | design: the ROM has 13 music objects and region songs only in the SE Overworld and some regions; nothing broken (N9 research) | — (moved to Reimagined) |
| Q13 | Merchant skill seems to do nothing; players can't see the discount | QoL | enhanced | Low | Shops | `QOL_SHOW_DISCOUNT` | Done (N3) | PRICE DETAILS: ORIGINAL / SHOWN (a line under the value says what the haggle did) | `price-details.txt` |
| Q14 | Troubadour skill's effect is never explained | QoL | enhanced | Low | Combat (party skill) | `QOL_SKILL_DESCRIPTIONS` | Done (N4) | SKILL DETAILS: ORIGINAL / WITH NUMBERS, every skill (src/port/skill_details.cpp; docs/SKILLS.md); THIEF HIT BONUS and RANGER HARVEST fix rows | check 366 |
| Q15 | Fast travel between portals you have already found | QoL | enhanced | Low | Overworld portals | `QOL_PORTAL_TRAVEL` | Moved to Reimagined (R11) | moved to Reimagined R11 (the original keeps its gameplay) | — (moved to Reimagined) |
| Q16 | Show why a spell was resisted | QoL | enhanced | Low | Combat | `QOL_RESIST_REASON` | Done (N5) | SPELL DETAILS: ORIGINAL / WITH NUMBERS (src/port/spell_details.cpp): the rolls in the battle messages | `spell-details`, check 367 |
| Q17 | Area spells hit unreliably; the edge of the movement area is unclear | QoL | enhanced | Low | Combat | `QOL_TARGETING` | Done (N8) | area-spell accuracy moved to Reimagined R13; the movement edge: MOVEMENT EDGE, ORIGINAL / DENSE / RING (src/port/move_edge.cpp) | `move-edge` |
| Q18 | No warning before areas you can't leave (Port Saiid bridge, Chaos Island, Shamsuk's Tower) | QoL | enhanced | Medium | Port Saiid, Chaos Island, Shamsuk's Tower | `QOL_POINT_OF_NO_RETURN` | Done (N2) | ONE-WAY WARNING: ORIGINAL / WARN (src/port/no_return.cpp); the bridge is no one-way | `no-return.txt` |
| Q19 | Larger amount of party members | QoL |  | Low | Combat | ???? | Moved to Reimagined (R12) | moved to Reimagined R12 (the original keeps its gameplay) | — (moved to Reimagined) |
| Q20 | More save slots: one pak file holds four saves (28 blocks each) | QoL | enhanced | Low | Save/load | `QOL_SAVE_SLOTS` | Done (N10) | 16 saves: the pak file has four banks (src/port/contpak.cpp); and each game keeps its own enhancement settings (FOR THIS GAME page, the save) | `save-slots`, `game-settings` |
| Q21 | Alaron's fall needn't end the battle | QoL | enhanced | Medium | Every battle | `QOL_ALARON_FALL` | Toggle (port, L2) | toggle `gAmannEnhAlaronFall` (L2: ORIGINAL, FIGHT ON: the rest fight on, he gets up with 1 HP; not in the goblin ambush or with the Shadow) | `bug-q21.txt`, `bug-q21-fight-on.txt` |
| Q22 | Sapphire Gem revives a fallen member in battle | QoL | enhanced | Low | Combat (item use) | `QOL_SAPPHIRE_REVIVE` | Toggle (port, L3) | toggle `gAmannEnhSapphireGem` (L3: ORIGINAL, LIFE CRYSTAL: a gem in the pack saves a member from a fatal blow, once each per battle, and is used up) | `bug-q22.txt` |
| Q23 | Enemy turns and the pauses between turns take long | QoL | enhanced | High | Every battle | `QOL_FAST_ENEMY_TURNS` | Done (L7, L7b) | toggle `gAmannEnhEnemyTurns` (ORIGINAL, FAST x1.5, FASTER x2: computer-controlled turns and the waits) | `combat-speed.txt` |
| Q24 | Fades into and out of battle take long | QoL | enhanced | Medium | Every battle | `QOL_SHORT_BATTLE_FADES` | Done (L7) | toggle `gAmannEnhBattleFades` (L7: ORIGINAL, SHORT: the four fades x3) | `combat-speed.txt` |
| Q25 | Conversation pans, gestures and walks can't be sped up | QoL | enhanced | Medium | Every conversation and scene | `QOL_FAST_CUTSCENES` | Done (L8) | toggle `gAmannEnhCutsceneSpeed` (ORIGINAL, FAST x1.5, FASTER x2: only while the menu is hidden) | `cutscene-speed.txt` |
| Q26 | A conversation can't be skipped | QoL | enhanced | Medium | Every conversation and scene | `QOL_CONVERSATION_SKIP` | Done (L9) | always available: hold Start 3 s, it skips to the next question | `conversation-skip.txt` |
| Q27 | PC controls: menus mix the move keys and the C keys; the mouse doesn't turn the camera | QoL | port | Medium | Every menu, walking | `QOL_PC_CONTROLS` | Done (I5) | layout 3 (port/main.cpp), the mouse (src/port/pad.cpp) | check 365 |
| Q28 | Audio: no master volume; ambience shares the SFX slider; SFX applied twice; labelled SOUND | QoL | port | Low | Options, Audio | `QOL_AUDIO_VOLUMES` | Done (I5) | MASTER, MUSIC, SFX, AMBIENCE (port/volume.h); the double SFX fixed | `menus.txt` |
| Q29 | Hairline seams between cells (sky-coloured lines along ground edges and up cliffs) | Visual | fixes | Medium | Outdoors, every region | `FIX_CELL_SEAMS` | Fixed (N7) | GBI_FLOATS (float vertices and matrices) and the seam weld (src/port/seam_weld.cpp): a cell's edge vertices snapped onto its drawn neighbours' | the log's "seam weld:" lines; `draw-distance` |
| Q30 | No autosave: a crash loses everything since the last manual save | QoL | port | Medium | Every map (after battles, through doors) | `QOL_AUTOSAVE` | Done (O2) | Its own pak (`saves/autosave-pak.mpk`, src/port/autosave.cpp, contpak.cpp's second pak): a ring of 5 after a battle, through a door, every 10 minutes; always on; an Autosaves entry on the title and in the pause menu, newest first; a bottom-right AUTOSAVING note (an icon later, O3); the player's pak is never written by it | autosave.txt |
| Q31 | No way to quit the game from its menus | QoL | port | Low | Title screen; pause menu (map and battle) | `QOL_QUIT_GAME` | Done (port, S9) | done: Quit Game last on the title's start menu and the pause menu's list, asking first (Quit / Stay); closes as the window does (S9b: the box's fill darkened, the title's shadow box one entry taller) | quit-game.txt |
| Q32 | No Continue on the title: the newest save has to be found by hand | QoL | port | Low | Title screen | `QOL_CONTINUE` | Done (port, S10) | done: every save stamped with when it was made; Continue first on the start menu when a save exists, loading the newest of the player's saves and the autosaves | continue.txt |
| Q33 | No way to see the controls in the game (the port's layout differs from the N64's; the keys can be rebound) | QoL | port | Low | Every screen | `QOL_CONTROLS_HELP` | Done (port, S11) | done: View / Tab shows the current screen's controls with the player's bindings (pad or keyboard names); the same button or B closes | controls.txt |
| Q34 | Quest guide: what to do next, for players who get lost | QoL | enhanced | Medium | The whole story | `QOL_QUEST_GUIDE` | Done (port, stage V) | done: QUEST GUIDE ORIGINAL / NEXT STEP / + COMPASS / + MAPS: V1 3bceb40 (journal lines, a line on the map), V2 a1d0fbb (the compass mark through the doors), V3 ad5ea67 (world map marks), V2b 67f6fa7 (the corner map's dot indoors) | quest-guide.txt |
| Q35 | Equipment doesn't show what you gain or lose, or who can equip it (was Reimagined R29) | QoL | enhanced | Low | The equipment screens; the shops | `QOL_GEAR_COMPARE` | Done (port, U32 `1301e36`; 19 Windows shots reviewed) | done: the GEAR COMPARE setting (ORIGINAL / SHOWN; `src/port/gear_compare.cpp`, the item panel in `ItemDetail.cpp`): the chosen member's numbers now (with the item) for weapons (damage, base hit, weapon skill), armour and shields (Dexterity, Stealth, beside the shipped two lines), gear (its damage and protection), every stat and skill the item changes, green better, red worse, in the party menu and the shops alike (a member is always chosen there); whether he can equip it by the game's own checks, or why not; who else can; lines that don't fit the panel left out, the equip line last | gear-compare |
| Q36 | No fast travel: long walks back to towns already visited (was Reimagined R30) | QoL | enhanced | Medium | The Overworld; a cart driver in each town | `QOL_CART_TRAVEL` | Done (port, U33 `c2ae99f`) | done: the CART TRAVEL setting (ORIGINAL / ON; `src/port/cart_travel.cpp`): a carter (avatar 0204, the Male Commoner) and a cart (model 3246, the one by Gwernia's statue) by the road into each of the six towns, shown once the town is reached (its arrival flag); his choice box lists the other towns reached, 10 gold a cell (the longer distance), 5 percent off per Merchant point (30 at most), an hour per 4 cells; the clock moves as at camp. Jeremy's choices: fares by distance less Merchant, no free setting; only reached towns, so no story list | cart-travel |
| Q37 | Camping for battles: a camp that always fights, with no ambush disadvantage (was Reimagined R31) | QoL | port | Medium | The calendar page's camp; the camp ambush table | (none: HUNT under CAMP, no setting) | Done (port, U34 `f7a8e98`, U34b `0bb32e1`) | done: HUNT on the calendar page (under CAMP, JOURNAL a line lower; `src/port/hunt.cpp`): where the party can camp and once ambushes have begun (flag 5004); a battle for sure from the camp ambush table (ROM CampEncounters: the terrain's row, the shipped level bands, that tier or its unused twin 5 further on: tiers 5-9 are a second set at the same levels, 1-22, read from the ROM 2026-11-06), met as a normal battle (no Ranger placement roll, flight allowed); won: the camp's rest and scene; fled or lost: no rest. Jeremy's choices: no setting (CAMP as shipped), nothing past level 20 (no harder groups in the data; the balance is R32's), no rest after fleeing | hunt |
| Q38 | Battle messages never say why an attack missed or did little (Ken's idea; research 2026-11-03) | QoL | enhanced | Low | Every battle: weapon and flask attacks, the party's and the enemies' | `QOL_BATTLE_TEXT` | Done (port, U36 `c40c44d`; tracker row 144, green. "it looks good"; to come: more lines, and where the text displays may change) | done: the BATTLE TEXT setting (ORIGINAL / DESCRIBED / WITH NUMBERS; `src/port/battle_text.cpp`, the lines in `include/port/battle_text_lines.inc`): the second line of an attack, from the numbers the game already has (the chance and the roll; the defender's dexterity, Warrior and shield for a miss's reason; the damage before and after Protection and resistance, the enchantment; for ranged night, weather, range and a moving target); 75 lines for 21 outcomes, by weapon family, a variant picked with a generator of its own (the battle's rolls as shipped: compared on Linux, 16 attacks the same with ORIGINAL and WITH NUMBERS) and never the same twice running; a line that doesn't fit the box's three lines with these names is skipped (the game's own if none fits); the line stays up 40 frames and 5 a word (state 4). Jeremy's choices: today's box (not waiting for Ken's layout), every attack, three levels | battle-text |
| Q39 | No way to see which mods are loaded, which files they change, or which mod wins a file | QoL | port | Low | The F2 panel; the log; the state report | (none: always on) | Done (port, M4 `c15cd2f`; tracker row 145, green) | done: F2 > Mods (N): each mod's name, version, author, path, description, files by kind, loaded so far, its files; a red "Made for another ROM" (flagged, still loaded); the conflicts and the mod that wins; the same summary in the log and the state report. mods always on, the list is for organization and debugging; 406 checks | check-data (M4 mods list) |
| Q40 | Mods load in no set order: which of two mods wins a file isn't up to the player | QoL | port | Low | The mods folder; the F2 panel | (none: always on) | Done (port, M5 `88d8e46`; tracker row 146, green) | done: mods load by file name, or as `mods/load-order.txt` lists them first; a later mod wins a file both replace; F2 > Mods numbers them with Up / Down (writes the file, the next start); the port hands libultraship each file (an empty folder lists nothing). Saves when mods change map objects: nothing for the port; the editor's next round warns on a shared flag. 412 checks | check-data (M4 mods list: mods order) |
| Q41 | An item's details need C-down held; no mouse click opens them | QoL | port | Low | The item screens; the shops | `QOL_DETAILS_CLICK` | Done (port, U44) | done (`src/ui/menus/party/ItemDetail.cpp` `Control`: opened with the right mouse button, the details stay until a second right click or B; C-down / K still hold them as shipped; `src/port/pad.cpp` counts the right button's presses. No setting. 2026-11-24: "a second right click or b") | checked by hand on Windows |
| Q42 | Indoors in widescreen the corner minimap stayed at the 4:3 picture's edge | QoL | port | Low | Indoors, PICTURE WIDE | (none: follows PICTURE) | Done (port, O3c `58b672e`; tracker row 148, green) | done 2026-10-31: at the window's right edge when wide, as the compass; listed later as an open offer by mistake | by hand (Windows: the look) |
| Q43 | The title's quit box: its text off-centre, the box tight | QoL | port | Low | The title's Quit Game box | `QOL_QUIT_BOX_LAYOUT` | Done (port, U44) | done (`src/port/quit.cpp`: the question and the choices each centred in the box as a block, 6 pixels of room around and 4 above the choices; the in-game question in two lines, the box as wide as its widest line, 150 at least) | `quit-game`'s screenshots |
| Q44 | The game's other choice boxes lighter than the quit box (read as overlapping the menu) | QoL | port | Low | Choice boxes over menus | `QOL_CHOICE_BOX_SHADE` | Done (port, U44) | done (`src/ui/widgets/ChoiceDia.cpp` `WidgetChoiceDia::Render`: every question box (one with a text) gets the quit box's near-opaque dark fill under its own: the shops', trainers', trap, Controller Pak, cart travel and loot boxes; the battle's spell, item and skill lists stay as shipped) | `quit-game`'s and the shops' screenshots |
| Q45 | No Linux build for players | Platform | port | Low | The whole game | (none) | Future (when requested) | the code already runs on Linux (the checks, headless); a playable build (window, sound, package) when someone asks; 2026-11-07: "most play on windows and we might as well just fix one build" | — (future) |
| Q46 | The game starts in 4:3; the FOR THIS GAME page doesn't fit (lower rows and BEGIN only after scrolling; in wide the help line cut off at the right) | QoL | port | Low | The FOR THIS GAME / ENHANCEMENTS pages; the picture and window defaults | (none) | **Done** (Q46a `4a91e4c`, Q46b `a4176ca`, Q46c `b07e199`; green on the sheet) | 2026-11-16: "make it full screen only": always wide (the PICTURE line gone), full screen by default, Alt+Enter for a window (libultraship's F11 moved off: F11 stays the report); the enhancements in three pages BATTLE / RULES / HELPERS (his pick), BEGIN on each new-game page, nothing scrolls. Q46b on the way: the Graphics group's hand-written line count (a crash after the PICTURE line went), one crash box in front with the contacts and the folder opened, F11's note | `menus`, `enhance-options`, `game-settings`, `picture-wide` |
| Q47 | The options pages' selected line fades pale and reads as disabled | QoL | port | Low | Every options page, title and pause; the new-game pages | (none) | Done (port, U44) | done (`OptionsConfig.cpp`: the selected line pulses to the page title's gold (title pages) or the darker purple `OPTIONS_ACCENT_DARK` (pause), fully drawn, not to see-through; every parchment list's pulse from `COLOR_BROWN2` to `COLOR_PORT_SELECT` (the darker purple) instead of the pale `COLOR_PURPLE1`: the save files, shops, trainers, crafting, healer, calendar, options list. "fix them all") | `menus`'s screenshots |
| Q48 | With a gamepad the mouse pointer is hidden: no choice to keep it for clicking menus | QoL | port | Low | Every menu, with a gamepad | (none) | Done (port, U45) | done (`src/port/mouse_menu.cpp`: while a menu is on screen the pointer shows; pointing highlights an entry, a click chooses it, a click on empty space does nothing, the wheel steps the list; hidden while walking, in conversations (but for their answers, with a chirp) and in battle outside its menus. Every scroll menu, the battle's menus and the options page's lines and arrows register their entries when drawn; question boxes and the options page are modal. MOUSE IN MENUS (Controls), on by default. 2026-11-25: "it is what really makes it a pc port") | script `mouse-menus` (the `mouse` script line, the `pointer` condition); data check (the window's pixel to the screen, the pick) |
| Q49 | In a wide window the battle box's text keeps the 4:3 column: BATTLE TEXT's lines wrap to three | QoL | port | Low | Every battle | (none) | Done (port, U42; no setting) | done (`CombatTextbox_TextRight`, `src/combat/ui/CombatTextbox.cpp`: in wide the text's right edge grows by twice the side scope's shift, the 4:3 gap to the radar kept, up to 315 at 16:9 (241 in 4:3, as shipped): of BATTLE TEXT's filled lines that take three rows in 4:3, 1,221 of 1,236 take two. Art audit pick 1, with B91) | data check `CheckBattleText` (the wide column) and `battle-text`'s screenshots |
| Q50 | No way to read back battle messages: one line at a time | QoL | port | Low | Every battle | (none) | Idea (art audit, not decided) | idea: hold a button and the band grows upward with the last 4-6 messages, older ones dimmer (the cinematic box's `resize`). Art audit 1C, `mock-2-log.png` | — (idea, not decided) |
| Q51 | The font's capital A measures wide: "Alaron" reads "A laron" | QoL | port | Low | The battle and dialogue boxes | (none) | Done (2026-12-22): one pixel tighter in the release's art mod | the original's font has an empty pixel after the A, and `Font::SetupBorg8` measures each letter from its bitmap; `tools/port/make_release_mod.py` takes it out of the redrawn font. With the mod out, the game's own spacing. Art audit 1E | by hand ("Alaron begins action" in a battle) |
| Q52 | Damage numbers are small, the fighter's own model can hide them, and a crit looks like any hit | QoL | port | Low | Every battle | (none) | Done (U47): drawn in front, no depth test | `StatIndicator.cpp`: the game's digits on a plane (pale yellow, 0.5 x 0.2; heals blue, 3x larger), depth-tested (`PlaneObj_SetupGfx(g, 9)`); idea: on top, 2x, a shadow copy, crits in another colour. Art audit pick 2, `mock-4-numbers.png` | a screenshot on Windows (battle-text) |
| Q53 | Nothing shows over a fighter when an attack misses, is parried, blocked or resisted | QoL | port | Low | Every battle | (none) | Idea (art audit, not decided) | idea: MISS / PARRIED / BLOCKED / RESISTED in the game's font over the fighter, from BATTLE TEXT's outcome (`battle_text.cpp`). Art audit 2B, `mock-4-numbers.png` | — (idea, not decided) |
| Q54 | A struck fighter doesn't flash | QoL | port | Low | Every battle | (none) | Idea (art audit, not decided) | idea: a few frames of tint on the struck model (the target pulse already tints actors: `TargetVisuals.cpp`). Art audit 2C | — (idea, not decided) |
| Q55 | The game's hit effects were cut: two effect scenes never play | QoL | port | Low | Every battle | (none) | Idea (art audit, not decided) | `CombatAttackVisuals::Add` (Borg7 0x1CFD, 0x1BE3) is never called; a throwaway script to see them first. Art audit 2D | — (idea, not decided) |
| Q56 | Aiming doesn't name the target: the box keeps "X begins action" | QoL | port | Low | Every battle, choosing a target | (none) | Done (U48): AIM INFO, ORIGINAL / NAME / FULL | idea: the target's name and health; with BATTLE INFO SHOWN the chance to hit and a weakness (BATTLE TEXT's sums). Art audit pick 5, `mock-3-aiming.png` | aim-info |
| Q57 | Nothing shows the round's turn order or the turns each fighter has left | QoL | port | Low | Every battle | (none) | Done (U51): TURN ORDER, ORIGINAL / SHOWN (name tags); portraits since U76 (Q81) | optional: a dot under each side portrait per turn left this round, the acting fighter framed gold (`Turn.cpp`, `Gui.cpp`). Art audit 2F | turn-order |
| Q58 | Text on the pause scroll is hard to read: light ink on a blotchy parchment | QoL | port | Low | Every page on the pause scroll | (none) | Done (U47): the options pages in BROWN2, the arrows dark purple | measured (RULES page): RED1 3.4:1 on the middle parchment, 1.7-2.6:1 on its blotches; ideas: a darker ink, a soft light plate under the text (`BORG8_GradientD`). With Q47. Art audit pick 3 | the options pages' screenshots (enhance-00-page-*, menus) |
| Q59 | A calmer parchment for the pause scroll (art) | QoL | port | Low | Every menu on the pause scroll | (none) | Idea (art audit, not decided) | the same parchment hand-painted at 2-4x in the same colours (`BORG7_PauseMenu`'s textures); needs art. Art audit 4D | — (idea, not decided) |
| Q60 | HUNT doesn't match CAMP and JOURNAL beside it | QoL | port | Low | The calendar page | (none) | Done in the release's art mod | HUNT is a picture in the same lettering as CAMP and JOURNAL (`TitleHunt`, `tools/port/make_titles.py`; `hunt.cpp` draws it when a mod has it). With the mod out it is font text, as before. Art audit 4F | by hand (the calendar page) |
| Q61 | The game's texts show N64 button icons with an Xbox pad | QoL | port | Low | Menus and messages with button icons | (none) | Done (U50): BUTTON ICONS: ORIGINAL / YOURS (stand-in letters until the repaint) | the font's button cells 0x7F-0x89 (`Font.cpp`); Xbox-style icons while a pad is used (art, or coloured discs with a letter). With Q48. Art audit 4G | by hand (Controls, then a page with an icon) |
| Q62 | In a wide window the HUD shows around the pause scroll | QoL | port | Low | The pause menu, on the map | (none) | Done (U49): the menu pictures without the HUD | the pause snapshot holds the HUD (the compass letters, the party frames); hide or dim it there. Art audit 4H | menus-01-options, pause |
| Q63 | CART TRAVEL's "Where to?" list has no panel behind it | QoL | port | Low | A town's cart | (none) | Done by U44 (the question boxes' dark fill) | the controls pop-up's dark panel behind it (`cart_travel.cpp`). Art audit 5.2 | cart-travel-01 |
| Q64 | After a battle the TRAIN and TREASURE pages sit on black bars in a wide window | QoL | port | Low | After every battle | (none) | Done (U49): the battlefield at the sides, the middle black | the battlefield's last frame dimmed behind them, as the pause snapshot. From Jeremy's art-battle run (2026-11-23) | fight-05-results, fight-06-loot |
| Q65 | Testing ORIGINAL against everything on means setting 21 rows one by one, and back | QoL | port | Low | The enhancement pages (pause menu and new game) | (none) | Done (U52): C-UP (or a click on its line) sets every game rule at once: your mix, all ORIGINAL, all ON (POTION PRICES at FAIR), your mix back | `Port_EnhanceAllNext` (`src/port/enhance.cpp`), the line in `OptionsConfig.cpp`. From the playtest plan (2026-11-26) | enhance-all, game-settings |
| Q66 | The save's picture on the Load and Save pages is a blurry 64x32 crop of the middle | QoL | port | Low | The Load and Save pages | (none) | Done (U58): the whole screen kept at 416x312 beside the save (`saves/pictures/`), shown sharp; the save's own picture unchanged | `src/port/save_picture.cpp`, `ContPakSliders.cpp` | save-slots, autosave |
| Q67 | F11 writes a report but asks nothing about what was wrong | QoL | port | Low | Any time F11 is pressed | (none) | Done (U59): a box asks the type, how bad (1-3) and a line of words, written into the report as "[bug 2] the words"; the pointer shows meanwhile | `port/debug_window.cpp` `DrawNoteBox`, `src/port/report.cpp`. From the playtest (2026-11-26) | by hand (F11 on a map) |
| Q68 | The pause menu's options are a very dark brown, unlike the party page; the help line sits dark under the torn edge | QoL | port | Low | Pause menu > Options, every page | (none) | Done (U61): the lines in COLOR_RED1 as the party page's lists; the help line white | `OptionsConfig.cpp` `InitMenu`. report 2026-11-27-202006 | menus, pause |
| Q69 | The name entry shows no way back; the F11 box is small; the pointer is large | QoL | port | Low | The name entry; F11; every menu with the mouse | (none) | Done (U62): "<B> BACK" under the keys (click or B); the box half the window with scaled text; the pointer at half the game pixel | `InputMenu.cpp`, `debug_window.cpp`, `cursor_art.cpp` | mouse-name |
| Q70 | The options pages have no BACK for the mouse; the name entry's BACK showed BUTTON ICONS' green stand-in; purple left on the controls pop-up, "Autosaving", the skip bar, the F11 notice | QoL | port | Low | Every options page; the name entry; those notes | (none) | Done (U63; the BACK rows replaced by U64's corner button): white for the purples | `OPTIONS_BACK_LINE` (`OptionsConfig.cpp`), `Port_MousePressButton` | menus, mouse-name |
| Q71 | No way back with the mouse that works the same on every menu | QoL | port | Low | Every menu with the pointer up | (none) | Done (U64): BACK bottom-left on every menu (white, yellow under the pointer; a click is B); the side button and Escape too | `Port_MouseBackDraw` (`mouse_menu.cpp`, from `Graphics::EndList`) | mouse-back, mouse-name |
| Q72 | BEGIN on the new-game pages doesn't stand out | QoL | port | Low | New Game > FOR THIS GAME | (none) | Done (U65): a skull either side (the font's) | `OptionsText_Begin`. F11 report 2026-11-27-213140 | new-game |
| Q73 | "BATTLE: THIS GAME" and the like push the left arrow under the scroll's roll | QoL | port | Low | Pause menu > Options: BATTLE, RULES, HELPERS | (none) | Done (U65): the titles BATTLE, RULES, HELPERS | `OptionsText_PageBattle` and the others. F11 report 2026-11-27-214209 | menus |
| Q74 | A redrawn main font leaves the narrow font's spots (party lists, item details, save panels) in the old letters | QoL | port | Low | With a mod that redraws the main font | (none) | Done (U68): the narrow face made from the main one, its letters shrunk evenly (x 0.818) | `Port_FontSlimFromMain` (`font_slim.cpp`) | data check |
| Q75 | The port's notes sit on plain square boxes | QoL | port | Low | BACK, Autosaving, the skip bar, the quest guide's hint, the controls pop-up | (none) | Done (U69): drawn on the game's ragged shadow picture (#229 ContPakBGShad) | `Port_ShadowPlate` (`shadow_plate.cpp`) | controls, conversation-skip, quest-guide |
| Q76 | With BUTTON ICONS: YOURS, DETAILS still shows the N64's painted C button, the player's key off-centre on a dark cap | QoL | port | Low | The party pages (party page, shops, lessons, results, loot) | (none) | Done (U70): the painted button covered with the page's parchment, the player's button bare in DETAILS' brown, centred | `PauseWidget::Render`, `Port_ButtonIconBadge`. F11 report 2026-11-28-111410 | by hand |
| Q77 | GEAR COMPARE says "No one else can" when no one else is in the party | QoL | port | Low | An item's details, GEAR COMPARE on, a party of one | (none) | Done (U71): the line left out while the party is one member | `gear_compare.cpp`. F11 report 2026-11-28-113745 | gear-compare |
| Q78 | BATTLE INFO's yellow stamina is lost in the party page's yellow rope | QoL | port | Low | The party page and battle portraits, BATTLE INFO on | (none) | Done (U72): stamina pale blue everywhere; on the party page the rope's stamina part drawn as the rope in pale blue | `Port_BattleInfoStaminaRope`, `WidgetHealthGold::Render`. F11 report 2026-11-28-113631 | battle-info |
| Q79 | Question boxes sit on a plain dark rectangle | QoL | port | Low | Every question box (quit, shops, loot) | (none) | Done (U73): on the black ragged plate (U69's) | `WidgetChoiceDia::Render`. F11 report 2026-11-28-120244 | quit-game, mouse-shops |
| Q80 | The quest guide's world-map marks are as big as the party's own marker | QoL | port | Low | Calendar page's world map, + MAPS on | (none) | Done (U74): half size, main a gold star, optional a blue square (stand-ins: Jeremy will draw two icons) | `WidgetMenuWorldMap::ShowMap`. F11 report 2026-11-28-115832 | quest-guide |
| Q81 | TURN ORDER's name tags are ugly; the turns should scroll as the fighters' portraits across the top, as the game's side portraits are | QoL | port | Low | Every battle, TURN ORDER on | (none) | Built (U76): ORIGINAL / PORTRAITS: the coming turns as portraits along the top on blue (party) or red (enemy) plates, the one acting leftmost, sliding left as turns pass, at least 5 (the round repeats); the side portraits and their bars hidden; centred, half a portrait apart, filling the top in big fights (U76b); each portrait's health / stamina bar at its right (U76c); a ragged blue / red rim a pixel past each, stamina darker blue (U76d); the next round drawn ahead and shown, the row gone once a side is down (U76e); the side portraits hidden in the battle's pause too (U76f) | `src/port/turn_order.cpp`, `combatgui_render` (`Gui.cpp`), `Port_ShadowPlateTinted`. F11 report 2026-11-28-123554. Allies' HP and stamina elsewhere: later (Jeremy) | turn-order |
| Q82 | Nothing says a stone portal was found, or that its twin is open; a working portal gives no hint to travel | QoL | port | Low | The stone portals: Gwernia Castle / Erromon, the keep / Jundar halls / Shamsuk's Tower, Chaos Island, the forest clearing | (none; no setting) | Built (U77): "Portal found" the first time a gate is walked into (and whether its twin is found); standing in an open gate asks "Travel through the portal?" (Travel / Stay; A at the door still travels) | `src/port/portal.cpp` (`Port_PortalTriggered`, `Port_PortalFrame`), `trigger_vobject_func`, `ProcessVoxelObjects`. F11 report 2026-11-28-123457. The gates found with check_borg's AMANN_CELL_OBJECTS | portals |
| Q83 | In battle pointing at an enemy aims and a click attacks: Jeremy wants a click to choose and the next to attack, as usual | QoL | port | Low | Choosing a target with the mouse (attacks, one-target spells, shots and throws) | (none) | Done (U78): pointing no longer aims; a click on a fighter aims at it, a click on the one aimed at confirms (an area spell's marker still follows the pointer) | `Port_MouseBattleApply` (`mouse_battle.cpp`); scripts `mouse-battle`, `mouse-battle-2`, `aim-info`. 2026-11-28 | mouse-battle |
| Q84 | Connecting a controller makes the game hitch with nothing on screen to say why | QoL | port | Low | Plugging in or turning on a pad while playing | (none) | Done (U83): "CONTROLLER CONNECTED" / "CONTROLLER DISCONNECTED" at the bottom centre for 3 seconds (a text stand-in for Jeremy's logo). The hitch itself, measured (U84-U86's timing builds and a stack catcher, 2026-12-01): not libultraship (its connect 1 ms) nor the sound; SDL scans every input device on the game's main thread at each change, DirectInput's scan (each device's product name) about 190 ms and again about 100 ms after, HIDAPI's about 105 ms. U87: OLD CONTROLLERS (Options, Controls, off): DirectInput off unless it is on (old and generic USB pads, some N64 adapters need it; a restart) | `Port_ControlsPadChanged` (`controls_help.cpp`), `old_pads.cpp`, `port/main.cpp`, `port/debug_window.cpp`. 2026-12-01 | by hand |
| Q85 | Nothing says whether the sprint key turned sprint on or off | QoL | port | Low | Walking, the sprint key (Shift, the left stick pressed) | (none) | Done (U84): "SPRINT ON" / "SPRINT OFF" for 2.5 seconds at the top right, under the autosave's note (the bottom right has the compass or the corner map), on the black ragged plate; U85: the two words drawn apart with a 4-pixel gap (the font's space is next to nothing at that size; F11 report 2026-12-01-165135) | `Port_SprintDraw` (`sprint.cpp`), `GameTrek.cpp`. 2026-12-01 | sprint |
| Q86 | The first opening of a menu stands still for a moment while its pictures are upscaled | QoL | port | Low | Any menu or page opened for the first time (or after 30 s unused) with the 2D filter UPSCALED | (none) | Done (U88): a copy not made yet is enlarged by a helper thread while the picture draws smooth for a frame or so; the enlarging's loops use plain pointers (the same bytes; quicker in a Debug build). Found by the hitch catcher (2026-12-01): 100-170 ms in `upscale.cpp`'s `Enlarge` on Jeremy's Debug build (a Release build about 5 times quicker: 20-40 ms) | `UpscaledForDraw` (`image2d_sharp.cpp`), `upscale.cpp`, `port/main.cpp`. 2026-12-01 | 2d-filter |
| Q87 | Holding Start to skip a conversation takes about 5 seconds, not 3 | QoL | port | Low | Any conversation or scene, Start held | (none) | Done (U93): the hold counts retraces (3 seconds at 60 a second), not controller reads; the game reads the pad about once in 1.8 retraces in a conversation on Windows, so 180 reads took about 5.3 seconds | `Port_DialogSkipPad` (`dialog_skip.cpp`). 2026-12-02: "change the hold to skip cutscene to 3 seconds instead of 5" | conversation-skip |
| Q88 | Alaron runs faster: half as fast again, and 2.5 times the game's pace sprinting; the camera keeps up | QoL | port | Low | On the map, everywhere (indoors too); Options, Controls: RUN SPEED | (none) | Built (U96): RUN SPEED FASTER (the default for players) or ORIGINAL; the camera's follow catches up as many times faster, eased, so it trails him by the same gap | `Port_SprintStep`, `Port_SprintCameraPace` (`sprint.cpp`); `Actor.cpp`; `Camera.cpp` (`Mode0`, `Mode1`); gAmannRunSpeed. 2026-12-02: "Alaron's run speed could be x1.5 speed of his normal speed, all of the time. And bump it up to 2.5 when sprint is on"; "even inside buildings it feels like he doesn't move". Script `run-speed` | camera |
| Q89 | Sections in the inventory: WEAPONS, ARMOR, ITEMS and KEY ITEMS pages; key items out of a shop's sell list | QoL | port | Low | The party page (pause menu and battle); shops; Options, Controls: INVENTORY | (none) | Built (U98, U98d): INVENTORY SECTIONS (the default for players) or ORIGINAL; the inventory shows ALL, WEAPONS, ARMOR, ITEMS or KEY ITEMS, tabs over its title, C-up (or a click) for the next, Left / Right to the other lists as the N64; every list grouped weapons, armour, items, key items; a shop's sell list without the key items it refuses (a map it buys stays) | `port/inv_sections.h`; `DollMenuLists::InitMenu` / `LRToggle`; `WidgetInvShop::PortShows` / `PortRebuild`, `CompareItems` (`InvShop.cpp`); `WidgetBarter` (the sell list made again with the shop's prices). F11 report 2026-12-02-173317; Jeremy's choices in 2026-12-02 (pages, not a button; a map that sells stays). Script `inventory-sections` | menus |
| Q90 | Equip gear in a shop: a question after buying, and Z on the pack | QoL | port | Low | Any shop; the member shown at the top (C-left / C-right, U97) | (none) | Built (U99): after buying gear the member shown can wear, "Equip the <item> on <member>?" (Equip / Keep it); Z on a pack row equips it on the member shown (a box says why when they can't); what comes off goes into the pack, to sell; "EQUIP" and the Z button under the party's list while it applies; the controls pop-up's SHOP page | `port/shop_equip.h`; `WidgetBarter::AFunc` (the question), `UpdateGoldText` (the hint); `bigAssMenu_PortZFunc` (`BigAssMenuOpen.cpp`). 2026-12-02: "Can you equip the weapon when you buy it? I felt like there isn't an option to ask 'Equip now'"; both ways. Script `shop-equip` | menus |
| Q91 | Sections in a shop's list: ALL, WEAPONS, ARMOR, ITEMS | QoL | port | Low | Any shop, with INVENTORY SECTIONS | (none) | Built (U100): tabs at the bottom of the shop's panel, Y (C-up) or a click for the next; Appraise moves to Z on the shop's side ("APPRAISE" and Z show there) | `WidgetInvShop::PortMakeTabs` (`InvShop.cpp`); `WidgetBarter::CUpFunc` / `PortAppraise` / `PortSectionShown`; `Port_ShopEquipZ`. F11 report 2026-12-03-200633 ("the Buy having sub catogeties like the inventory would be shopping a million times easier"); Jeremy chose Y with Appraise on Z. Script `shop-sections` | menus |
| Q92 | A shop's party list by who has it: a tab per member, then PACK | QoL | port | Low | Any shop, with INVENTORY SECTIONS | (none) | Built (U101): the party's side has a tab per member (their names) and PACK (what nobody wears, what can be sold), over its smaller SELL title; it opens on the member shown; Y (C-up) or a click for the next | `WidgetInvShop::PortOwnerTabs`, `PortShows(item, owner)` (`InvShop.cpp`); `WidgetBarter::CUpFunc`. F11 report 2026-12-03-203338. Script `shop-member-tabs` | menus |
| Q93 | Skills in sections: ALL, COMBAT, OTHER | QoL | port | Low | The party page's skills, a trainer's, after a battle; with INVENTORY SECTIONS | (none) | Built (U102): tabs over the member's SKILLS title, Y (C-up) or a click for the next; COMBAT is the weapons, the shield and Warrior, OTHER the rest (Wizard: its uses outside a battle); a trainer's list follows the member's | `PortSkillShown`, `WidgetSkillTrain::PortSectionChanged` (`SkillTrain.cpp`); the tabs now in `WidgetTrainShop` (`TrainShop.cpp`). F11 report 2026-12-03-200823. Script `skill-sections` | menus |
| Q94 | Show the hidden Stamina costs: STAMINA COSTS, and every skill that costs Stamina says so | QoL | port | Low | Shops, locks, traps, the Healer menu, armour crafting, the battle menu; the skills' descriptions | `QOL_STAMINA_COSTS` | Fixed (U103/U104, 1302b32) | STAMINA COSTS: ORIGINAL / SHOWN: "-N Stamina" / "needs N Stamina" outside battle (shop value line, lock, trap menu and success, Healer menu, armour crafting); BATTLE INFO does it in battle and refuses what can't be paid; the seven skills that cost Stamina say so in their descriptions whatever the setting; the Stamina stat's says what spends it. Facebook group feedback, 2026-12-08. Audit: docs/SKILLS.md | `stamina-costs`, the skill descriptions check |
| Q95 | A trainer says why a lesson can't be bought | QoL | port | Low | Any trainer: skills and spells | (none) | Built (U113): the cost lines show the game's own reason ("Can't learn this", "Can't train you further", "Already mastered"; spells: "Needs the Wizard skill", "Needs Wizard N", "Not of your school") in place of "XP Cost: 0", and the trainer's rows the member can't buy are faded | `PortWhyNot` (`SkillTrain.cpp`, `SpellTrain.cpp`: Confirm's refusals in its order); `WidgetMenuSpells::GetPrices`, `PortFadeLessons` (`MenuSpells.cpp`). F11 report 2026-12-03-200823. Script `trainer-reasons` | menus |
| Q96 | Leaving a shop offers the same person's lessons, and back | QoL | port | Low | Anyone who both sells and trains (Becan) | (none) | Built (U114): B in a shop asks "Train with <name>?" (Train / Leave), B in the lessons "Shop with <name>?" (Shop / Leave); the other screen opens from the map with no talk again. Only for someone whose talk has both a shop and a lesson command; B on the question stays in the screen | `src/port/shop_switch.cpp` (`Port_ShopSwitchNote` from `B13Com_Shop` / `B13Com_Train`, `Port_ShopSwitchAsk` in `Barter::BFunc` / `DollMenuControl::BFunc`, `Port_ShopSwitchTrek` in `GameTrek`); `Port_InitShopFor` / `Port_InitTrainerFor` (`DialogueMode.cpp`). F11 report 2026-12-03-201028. Script `shop-switch` | menus |
| Q97 | The first start: getting the ROM in | QoL | port | Medium | The first start | (none) | Built (84b3322) | the ROM is found beside the exe under any name or in a zip; if there is none, a box asks for it and a copy is kept; a wrong file is named for what it is (`rom_setup.cpp`) | data checks: a first start (`CheckSetup`) |
| Q98 | Controllers the game doesn't know | QoL | port | Low | Any controller that isn't an Xbox, PlayStation or Switch pad | (none) | Built (aa60fa2) | the community's list of 874 Windows controllers ships with the game (`assets/gamecontrollerdb.txt`), for older pads with OLD CONTROLLERS on | by hand |
| Q99 | Players keep F11 and F12; the developer keys are off | QoL | port | Medium | The whole game | (none) | Built (a5998fd) | F2, F4 to F7, F9 and F10 do nothing in a release build unless it is started with `--dev` (`DevKeys`, `port/debug_window.cpp`; `Port_LaunchDevKeys`) | data check: the developer's keys |
| Q100 | Play on after the ending: a save kept from before the last battle | QoL | port | Medium | Gwernia Castle's courtyard, in the last chapter | (none) | Built (a3ccf87) | the autosave made in the courtyard is also kept in a sixth place the five never write over ("Before the last battle" on the Autosaves page); Continue leads back there after the credits or a defeat; with ONE-WAY WARNING on, Sheridan's scene asks first (`last_battle.cpp`, `autosave.cpp`, `no_return.cpp`) | last-battle |

## Details

The sheet's "How to reproduce", "Code location" and "Source link" columns, verbatim, one entry per row.

### B01. Sholeh's Intelligence drops to 3 after saving and reloading

- **Repro:** Recruit Sholeh, note her INT, save, reload: INT reads 3.
- **Code:** src/gameclasses/Stats.cpp CharStats::Save / CharStats::Load + include/save/savefiles.h: SaveBits_StatOther = 5, so WIL, INT, STR and DEX are saved in 5 bits (max 31). A value of 35 reloads as 35 & 31 = 3. Likely cause; any of those stats above 31 wraps. Fix changes the save layout (SaveBits_CharStats). LoneSoldier's FAQ also notes some items push stats above the normal caps; check whether those can reach a saved value above 31. Trained stats cap at 30 (base_stat_cap: INT/WIL/DEX/STR 30), so only starting values above 31 from character data wrap; check src/data/EntityDB.cpp data for others.
- **Sources:** <https://www.mdoulos.com/projects/aidyn-chronicles-action-edition/>; <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>

### B02. Controller Pak saves corrupted, or the whole pak erased

- **Repro:** Not reproducible on demand. Reports: a 100-hour save lost; corruption 'every playthrough'; third-party paks seem to fail more. Two players tie it to using Strength boosts to equip gear (see E07) and one to saving in glitchy spots (see B23). Workaround used: alternate two save files.
- **Code:** Candidates: src/save/contpak/ContPakInit.cpp (check_controller_filestate, still parked as ROM bytes), Controller::RepairPak in src/engine/Controller.cpp (osPfsRepairId, offered from the error boxes), pak manager delete in src/save/contpak/ContPakWidget.cpp. Cause not found yet. A PC port that saves to files sidesteps it.
- **Sources:** <https://retrogametalk.com/threads/post-underrated-retro-games-that-could-be-great-if-fixed.18346/>; <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/68914945>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/53800205>

### B03. Giant Rat battle crashes the game ('System Crash')

- **Repro:** Save near the signposts, walk up the hill and engage the rat party.
- **Code:** Candidate: src/combat/Encounter.cpp Combat_GetSpawnPoint uses get_refpoint_by_name(...) without a NULL check; a battlefield missing one reference point would crash on battle start. FlyingOmelette's theory: the rat party respawned when it should stay beaten. Crash screen: src/engine/crashInfo.cpp.
- **Sources:** <https://flyingomelette.com/glitches.html>; <https://www.moviemistakes.com/game6631/bug>

### B04. Freeze on first entry to the bog

- **Repro:** Enter the bog for the first time; game locks (reporter thinks a cutscene failed to load). Second visit worked.
- **Code:** Unknown. Start with src/dialogue/Cinematic.cpp and region loading in src/world/BorgMaps.cpp.
- **Sources:** <https://flyingomelette.com/glitches.html>

### B05. Random lock-ups and crashes

- **Repro:** Play for a while. Emulator report shows 'Crash - 02.02a - Lot-Check Release, map = 0, portal = -1'. Reported crash spots: Gwernia inn cellar after the goblin, wolves by the Oisin Forest pond. Several players say the Expansion Pak means far fewer crashes.
- **Code:** Crash screen text: src/engine/CrashThread.cpp, src/engine/crashInfo.cpp. 'map/portal' are the LoadMap arguments in src/world/BorgMaps.cpp. Each crash needs its own entry once reproduced. Fewer crashes with the Expansion Pak points at running out of memory: src/engine/Heap.cpp, src/engine/MemCheck.cpp.
- **Sources:** <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>; <https://www.emutalk.net/threads/aidyn-chronicles-the-first-mage-freezing.49750/>; <https://flyingomelette.com/glitches.html>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/48260367>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/41817278>

### B06. Ending cinematic never unlocks in the Theatre menu

- **Repro:** Beat the game, load a save, open Theatre: the 4th (ending) entry stays dashes.
- **Code:** src/dialogue/Cinematic.cpp Cinematic::EndCase sets the cinematic's event flag in RAM, then goes straight to the credits (src/game/Game.cpp Credits_GameState). Nothing saves after the credits, so the flag never reaches a save. List: src/ui/menus/title/TheatreMenu.cpp AddAvailableCinematics. Hypothesis from code; confirm in play.
- **Sources:** <https://flyingomelette.com/glitches.html>; <https://www.moviemistakes.com/game6631/bug>

### B07. Dead party members cannot be revived (revival cut at the last minute)

- **Repro:** Let a party member die in battle: they are removed for good. LoneSoldier's FAQ: Life Gems were cut late after a 'fatal' error that randomly killed party members while walking; only the Cheat Death spell prevents death. The Sapphire Gem (likely the leftover life crystal) does nothing.
- **Code:** src/gameclasses/Party.cpp Party::BringOutYourDead (called after battle from src/combat/GameCombat.cpp) erases the dead member's saved record (SaveEntity::EraseEntityOfID) and removes them.
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>; <https://flyingomelette.com/glitches.html>; <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/65743877?page=1>
- **Found (L1):** no revival or life-crystal text in the ROM's dialogue or descriptions (the Sapphire Gem: "a rare and
  valuable gemstone", 10000 gold, two shops); the death flags 448, 450, 582, 613-620, 622, 623; Niesen's and Dougal's
  are set by story dialogue (1167, 1263), Rheda's read by 1167.
- **Done (L1):** the `revival` enhancement: AFTER BATTLE gets every fallen member up with 1 HP when the battle ends.
  Alaron's fall (Q21) and the gem in battle (Q22) are their own rows.

### B08. Farris stays after Shamsuk, or leaves without warning later

- **Repro:** Beat Shamsuk and leave the forest by an indirect route: Farris stays. Walking through Oisin Wood later can make him leave.
- **Code:** Story trigger in map/dialogue data, not engine code. Party changes run from dialogue commands (src/dialogue/DialogueFuncs.cpp).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/47544439>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/55910170>
- **Found (K11m):** his farewell is one scene on one trigger spot on the forest road (Overworld (9,8)), shown once
  Shamsuk is dead; leaving by another route never plays it, passing the spot much later does. The scene is staged on
  that spot, so a fix needs more trigger spots: map data.

### B09. Sholeh acts as if you rescued her even when you skipped the desert scene

- **Repro:** Reach Ugarit without meeting Sholeh in the desert, talk to her at the inn.
- **Code:** Dialogue data and event flags (borg13 dialogue, src/game/globals/eventFlag.cpp).
- **Sources:** <https://flyingomelette.com/glitches.html>
- **Found (K11k):** her inn talk (dialogue 1220) checks the desert meeting only for its greeting; every branch after it
  is written as a second meeting ("Once again I've brought my questions", "I still owe you the life debt"). There are
  no lines for a first meeting at the inn, so a fix needs new text. Recruiting her works either way (K11f).

### B10. Sholeh can't be recruited if the party is full on first meeting in Ugarit

- **Repro:** Talk to Sholeh in Ugarit with four party members the first time. (Second-hand, from a guide quoted on the board.)
- **Code:** Dialogue data (party-size check in her conversation).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/80695003>
- **Found (K11f):** dialogue 1220. A first talk goes to her questions, where "Will you join me in my quest?" adds her when
  there is room; with a full party only her tales are offered, and they set flag 522. With 522 set every talk takes
  the other branch, whose "Will you join me?" -> "I am honored..." -> "...glad to have your help though." ends the talk
  without adding her. Fixed by a dialogue fix applied at load (that line adds her and sets 523, as the first branch
  does). Reproduced and checked by `bug-b10.txt` (vanilla: the party stays at three).

### B11. Gate cutscene plays after you have already passed the gate

- **Repro:** Pass the desert gate while skirting the beach trigger, then walk back into it: Alaron and Abrecan talk about the gate as if not yet through.
- **Code:** Trigger in map data; the zone engine runs triggers (src/world/ZoneEngine.cpp).
- **Sources:** <https://flyingomelette.com/glitches.html>
- **Found (K11m):** Pandara's beach scene before the gate is shown once Shamsuk is dead and the gate was tried, until
  it has played; it never checks that the riddle was solved and the gate passed. Fixed: passing the gate marks her
  scene done (also for saves made before). `bug-b11.txt`.

### B12. Walk through walls / under the map

- **Repro:** Run into the wall at either spot; you end up in empty space or under the map, and can get stuck.
- **Code:** Map collision data; src/engine/collision/MapCollision.cpp.
- **Sources:** <https://flyingomelette.com/glitches.html>; <https://www.moviemistakes.com/game6631/bug>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/69816006>
- **Found (K11o):** map geometry (the walls' collision triangles); needs a map editor. Walking past the world's edge no
  longer crashes (K11a) and the fall rescue works (K11b).
- **Ruled out (M, 2026-10-29, with the N64 Editor's reader):** walls missing from the collision sections. The game tests
  only the triangles listed in the sections within radius + 1 of the player (`GetSphereCells`); for radius 1 only 7 of
  106,510 solid walls in the ROM have spots where neither they nor a wall facing the same way is tested (none in the
  desert). Still open: the game's walls are one-sided (`SphereHitsTriangle`: a sphere more than its radius behind a
  face isn't stopped), so a wall reached from behind, a gap between wall triangles or an untested edge are the
  candidates; the places need finding (the editor's Play here goes there).
- **Not found (M, 2026-10-29):** Jeremy couldn't find either spot, in the editor or in game. Left for a tester's
  screenshot (see "Testers, collision" at the top), like B31's Chaos Island wall.

### B13. Falling through the ground, reset to start point

- **Repro:** Gwernia throne room: after talking to the King, run toward the throne; Alaron drops through the floor, screen goes black, he reappears a few seconds later.
- **Code:** src/engine/collision/ (Collide2.cpp, MapCollision.cpp, Physics.cpp).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/69816006>; <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>

### B14. Floating palm tree

- **Repro:** Walk to the spot; one palm hangs at head height.
- **Code:** Map data (borg9), cosmetic.
- **Sources:** <https://flyingomelette.com/glitches.html>; <https://davidwonn.kontek.net/n64.html>; <https://www.moviemistakes.com/game6631/bug>
- **Found (K11o):** a tree at Overworld (17,18) (map 4418 object 11) stands 2.6 above the ground triangle under it, the
  only one of its model's 263 uses off the ground (the data check's floating-model listing, `AMANN_FLOATERS=1`). A map
  fix sets it on the sand. `bug-b14.txt` takes screenshots.

### B15. Shamsuk's Tower 'destroyed' after using its portal

- **Repro:** Go through the portal in the tower; reporter found the tower destroyed and did not know why. May be intended.
- **Code:** Unknown.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/71377917>
- **Found (K11m):** destroying the tower is the party's plan ("We go into the bog and we destroy the tower. Then we
  kill him."); not a bug.

### B16. Farris agrees to hand over the Necromancy staff, but it can't be obtained

- **Repro:** Meet Farris there; he promises the staff 'tomorrow, if you can find him'. No known way to get it.
- **Code:** Dialogue/quest data. Possibly cut content.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/78228266>
- **Found (L):** the staff is Ehud's Staff (`0739`), carried by Shamsuk (0% weapon drop); Farris's talk (dialogue
  1176) never offers it ("Look for me tomorrow" leads nowhere); dialogue only shows it as a prop. Not a bug: cut
  content, left as shipped.

### B17. Wand and scroll charges go wrong (unused wands show 0, 5 or 10; Wall of Bones wand equipped before first use has 0)

- **Repro:** Equip a Wall of Bones wand before using it once: it shows no charges ('dummy wand'). LoneSoldier saw 0, 5 and 10 charges on unused wands.
- **Code:** Candidate: inventory stacks share one ItemInstance. Party::MoveEquipToInventory (src/gameclasses/Party.cpp) adds the unequipped wand to the stack, then overwrites the stack's charges with the returned wand's; equip copies the stack's charges (itemtype_* / EquipGearWithCharges). Starting charges: ItemInstance::InitGear/InitArmor/InitWeapon (src/gameclasses/ItemInstance.cpp); note InitArmor passes spellLV as the count and SpellCharge as the rank, the reverse of the other two (field names may just be mislabelled). Use: Entity::DecSpellCharge (Entity.cpp).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/79382394>; <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/78228266>

### B18. NPCs who hold key items stop appearing (e.g. Terminor shop)

- **Repro:** Most Terminor shopkeepers vanish at night; a player lost the Helm of Defense purchase. Some may be intended day/night behaviour.
- **Code:** NPC schedules in map data; time of day in src/world/ (Weather/Sky).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/80695003>
- **Found (L, 2026-10-28):** Terminor's ten shopkeepers (entities STTE01-STTE10, `02B4`-`02BD`; talks 1128, 1129)
  follow computed flag 5284 ("CalendarToDNotNight", NOT 5283: time of day above 3). Day only (bits 0280): STTE03 cell
  (1,5), STTE04 (3,3), STTE05 (1,3), STTE07 (5,1), STTE09 (1,9), STTE10 (5,3). Night only (0380): STTE02 (1,7), shop
  65; STTE10 (5,5). Always: STTE06 (13,5), shop 69. STTE01 and STTE08 have no figure. The Helm of Defense (`0902`) is
  sold by shops 65 and 69, so it is always on sale at STTE06. No NPC holding a key item vanishes. 

### B19. Banner of Gwernia (Ramsay's Banner) doesn't appear in the inventory

- **Repro:** Obtain the banner; it is not listed in the inventory. Players disagree: one says it is a party-wide +2 damage bonus with no inventory item, so this may be intended.
- **Code:** Unknown: item list/sort or a quest-only item flag. Start with src/gameclasses/PartyInventory.cpp and src/ui/menus/party/DollMenuLists.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/69709917>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/72137012>
- **Found (K11n):** finding the banner is a story event (the Goblin Camp scene, then a campfire talk that sets a flag);
  nothing gives the "Banner of Gwernia" item, which has no spell or stat, and no code gives a damage bonus. Not a bug:
  cut content; an enhanced row could restore it.

### B20. Lighthouse Scroll asks for Wizard 11 (unreachable) or shows 0

- **Repro:** Check the scroll's requirement; use it by pressing A at the unlit lamp regardless.
- **Code:** Spell/scroll data (src/data/SpellDB.cpp) and the item detail screen (src/ui/menus/party/ItemDetail.cpp).
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>; <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11234>
- **Found (K11n):** four scrolls have no spell (Know Aspect, Detect Traps, Detect Chaos, the Lighthouse Scroll); the
  detail panel showed the wizard rank of "spell -1", whatever lies before the spell table. It shows none now.

### B21. Tamberlain never appears in Terminor except in the inn cutscene

- **Repro:** Trigger the inn cutscene before or after talking to the people by the well; Tamberlain is not in town. Reloading an earlier save didn't help.
- **Code:** NPC spawn conditions in map data / event flags. Unknown.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/80983201>
- **Found (K11h):** Tamberlain is the Staggering Ogre's innkeeper, three objects at the inn shown by computed flags:
  the first meeting (hidden by the Ardra talk, the trolls' rumour, the troll bridge fight, or two flags nothing sets),
  afterwards (the Ardra talk and not yet into the desert) and the reunion. Fighting the trolls before the Ardra talk
  left neither of the first two: only the Pome cutscene showed him. Fixed by a flag-rule fix at load (the first
  meeting now waits for the Ardra talk, and he is away in the desert part as the game intends). `bug-b21.txt`.

### B22. Negative gold hangs any dialogue that checks money

- **Repro:** Only reported with a GameShark 'max gold' code that wrapped gold negative; buying still worked, conversations with a gold check froze.
- **Code:** Dialogue gold commands in src/dialogue/DialogNode.cpp (B13Com_CheckPartyGold..., B13Com_TakeGold). Gold changes: Barter.cpp, BarterConfirm.cpp, CheatCodes.cpp (!bingo adds 100000 with no cap).
- **Sources:** <https://www.emutalk.net/threads/dont-use-this-cheat-on-aidyn.20155/>
- **Found (K11j):** the check read the gold cut to 16 bits. Any gold with 65535 in its low half (the cheat's
  0xFFFFFFFF, or exactly 65535) collided with the script's "no value" mark and the conversation had nowhere to go (the
  game's own "Invalid node to evaluate" stop); 65536 gold read as none. Fixed: the value is capped at 65000.
  `bug-b22.txt`.

### B23. Saving in glitchy spots corrupts the save

- **Repro:** Save at one of those spots, reload. One player reports problems, another none.
- **Code:** Candidate: the save keeps the map position and camera (mapDat) and the voxel chart (src/save/QuestData.cpp); a position out of bounds may reload into an invalid cell (src/world/BorgMaps.cpp, ZoneEngine.cpp).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/68914945>

### B24. Crash in Terminor when switching party members

- **Repro:** Switch party members in Terminor; black screen with yellow text and green lines; only a power cycle recovers.
- **Code:** Party changes in src/gameclasses/Party.cpp; the screen described is the crash screen (src/engine/crashInfo.cpp). Possibly memory (see B05).
- **Found (P1, 2026-10-31), the likely cause:** the always-open shop's room in Terminor (cell (13, 5), shopkeeper STTE06, shop 69; a cell on its own) has a model (four materials, Borg 2 files 5242-5245, 50 instructions) whose instructions ask materials 5243 and 5244, two display lists each, for lists 2, 3 and 4 (only 5242, with eight, has them). `BorgAnimDrawSceneRaw` (matched to the ROM) reads `dsplists[arg]` before its own `arg >= dsplistcount` check, so the N64 took the word after the table (material 0's flags, 0x305C) for a display list and read address 0x305C: an exception, the crash screen. Entering that shop crashed every time; the party swap in the report was likely where the player happened to be. Fixed: the check comes first and the missing list is skipped (logged once per material and list). Script `terminor-shop.txt`.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/41817278>

### B25. Sholeh still appears in the desert after joining

- **Repro:** Beat the Chaos Major group, recruit Sholeh in the desert: she joins but can still be found and recruited there. One player saw it right after letting Rheda leave.
- **Code:** NPC placement after recruitment: map/event data and src/gameclasses/Party.cpp (adding a member).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/50780870>
- **Found (K11f):** her desert talking spot (Overworld (19,26), dialogue 1197) is shown by flag 5432: the group beaten
  (490) and the Ugarit gate not yet passed (492); joining (523) isn't part of it. Back in the cell, her "You have
  returned" talk runs the add-member command again, and `Party::AddMember` didn't check for a member already there:
  two Sholehs. Fixed: no member twice, and a talking NPC isn't shown while that character is in the party (36 such
  NPCs of 14 recruits in the data). Reproduced and checked by `bug-b25.txt` (vanilla: party 3).

### B26. Chests found already open on a new game

- **Repro:** Reported on later playthroughs; seen twice by LoneSoldier.
- **Code:** Chest state flags: src/data/ChestDB.cpp; event flags in the save.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/44070212>
- **Found (K11k):** three pairs of different chests share their "opened" flag: Overworld (2,14) and (5,9); Overworld
  (8,10) and a building at MiscInteriors (1,9); two Goblin Camp rooms. Opening one shows the other opened, its loot
  gone, before it was ever reached. Fixed: the second of each pair gets flags of its own when the map loads.
  `bug-b26.txt`.

### B27. Becan stays at the Erromon inn instead of returning to his shop

- **Repro:** Talk to Becan at the inn before finding him at his shop (unconfirmed trigger).
- **Code:** NPC schedule / event flags in map data.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/44070212>
- **Found (K11l):** his shop showed him only while the flag his inn talk sets was clear (that flag otherwise only keeps
  his potion a one-time gift), so after talking to him at the inn he never stood in his shop again. Fixed by a
  flag-rule fix at load. `bug-b27.txt`.

### B28. Cheat Death sometimes doesn't save the character

- **Repro:** Cast Cheat Death; a character still died a few turns later as if it weren't active. Worked in another test.
- **Code:** Spell effects in src/gameclasses/Entity.cpp (spell enchantments); death handling in src/combat/GameCombat.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/54303339>
- **Found (K11i):** works as designed. It saves the character once (twice the casting power in hit points), lasts the
  spell's level x 30 s, which in combat is 3 rounds a level, and counts down with the game's clock outside combat, so
  a cast before a fight is usually gone by the first blow. Every damage path goes through the same save. Closed.

### B29. Mirror spell lasts an unclear time and its area-spell behaviour is inconsistent

- **Repro:** Cast Mirror; it blocked several rounds for one player; players disagree which area spells it stops.
- **Code:** Spell effects in src/gameclasses/Entity.cpp; spell resolution in src/combat/CombatEntity.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/60767587>
- **Found (K11n):** Mirror adds a soak of level x 3 spell power that was never taken off when the spell ended, so it
  lasted until it had soaked that much. It ends with the spell now. Which spells it meets is the game's rule: those
  the target can resist, when the resist roll succeeds.

### B30. Escape spell soft-locks the game when used (unused spell)

- **Repro:** Data-dump finding: casting Escape from the menu soft-locks; matters only if a mod restores it.
- **Code:** Spell data src/data/SpellDB.cpp; combat flee code src/combat/Turn.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/77367004>
- **Found (L, 2026-10-28):** Escape is spell `033C` (school 1), its scroll `110C` (price 5000). Only Ardra (entity
  137, `0228`) knows it; her one figure (map file 5303 object 6, dialogue 1013) has no train command (the game's 69
  train commands belong to other figures; a trainer teaches its own spells, `init_skill_trainer`). No shop, chest,
  loot table or dialogue gives the scroll. So no player can learn it: **not reachable, left as shipped.** The likely
  soft-lock, from the code (not run): its effect (`Entity.cpp`, `SpellInd_Escape`) calls `CombatEntity::Escaped()`,
  which frees the target's cell and removes its figure at once, during the spell's animation; `FinishAttack` then
  waits on a figure that is gone. Monsters flee through the same function on their own turn, outside an animation.

### B31. Hole in the sky, and a texture wall that blocks the path

- **Repro:** Face east from the spot in the bog; walk clockwise around the tree on Chaos Island.
- **Code:** Map data (borg9) and sky rendering (src/world/Sky.cpp).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/69816006>
- **Found (K11o):** map geometry (the sky's model, the Chaos Island collision); needs a map editor.
- **Chaos Island wall not found (M, 2026-10-29):** the island is Overworld cells (4-6, 22-23), not the Chaos Isle
  region. Jeremy looked over its collision in the N64 Editor and walked around the trees in game: nothing blocks the
  path. A check for small solid pieces with no model around them found a few there (posts in (4,23) map 3908, a wall
  below the ground in (6,23) map 3961, a lone piece with nothing under it in (4,22) map 3902); none in his way.
  Waits for a tester's screenshot.
- **Sky hole not found (M, 2026-10-29):** the sky has nothing to have a hole in: a flat gradient drawn on the screen
  (`Sky::RenderSky`, a picture per terrain), flat cloud pictures (`Clouds.cpp`) and the sun, moon and stars as flat
  pictures (`SkyObjects.cpp`). A hole must come from the world: a gap in a cell's model, or the edge of the 3 x 3 cells
  the game loads (`loadGameBorgScenes`, minus the neighbours a map hides: Borg 9 byte 0x1A), where the screen shows the
  horizon colour (reasoned). The bog is Overworld terrain 4 (x 12-18 along z 16-17, and (16,18), (17,18)); the N64
  Editor's game view (G) and walk mode (V) showed nothing there. Waits for a tester's screenshot.

### B32. Spirit Shield and Starlight Shield leave lasting protection when they end

- **Repro:** Found in the code (K11n): cast either shield, let it end: protection is higher than before; recast to
  stack it.
- **Code:** `Entity::ReverseSpellEffect` (src/gameclasses/Entity.cpp) took back level x 1 of the level x 2 the shields
  add (the Air Shield's was right).
- **Found (K11n):** fixed; check 358.

### B33. The Stamina spell lowers Stamina instead of raising it (and lowers it again when it ends)

- **Repro:** Learn Stamina (the Scroll of Stamina, `1154`, sold in shops 32 and 70; Necromancy school) and cast it on
  a member: their Stamina drops by 2 per rank, and by the same again when it wears off. Its description: "Target gains
  2 Stamina for each Rank of the spell."
- **Code:** src/gameclasses/Entity.cpp `ApplySpellEffect`, `SpellInd_Stamina`: `EffectModStats(STAT_STAM,
  -(level * 2))` (the decomp marked it "a bug"); its end (`ReverseSpellEffect`) is `RemoveStatBuff(STAT_STAM, lv * 2)`,
  which takes 2 per rank again.
- **Sources:** code review (L, 2026-10-28, found while researching E03).
- **Found (L4):** with the ROM's line the check reads rank 1: 30 > 28 > 26; repeated casts drain Stamina to 0 and past
  it the byte wraps (rank 10 read 106 > 86 > 66). **Fixed:** the cast adds 2 per rank and the existing end takes exactly
  that back (check 362: ranks 1-10, e.g. rank 5: 30 > 40 > 30).

### B36-B44. Found by the bug sweep (2026-11-02)

- By the sweep's own numbers: B36 = S-01, B37 = S-02, B38 = S-03, B39 = S-07, B40 = S-09, B41 = S-15, B42 = S-11, B43 = S-12, B44 = S-13.
  Fixed in stage U: U1-U5 `db7b138`, U6-U8 `07a18d8`. E08 = S-08 (U5).

### B45-B49. Found by sweep 2 (2026-11-02)

- By the sweep's own numbers: B45 = S2-01, B46 = S2-02, B47 = S2-03,
  B48 and B49 = S2-07 (the balance outliers; Jeremy chose to fix these two). Fixed in U10 `397a1fe` and U11 `0d60e5c`.
- All five are text or data only: the damage rules are untouched. The data check holds the Chaos Shield's price
  (2,500), the Throwing Iron's range (10) and Sense Aura's words for x0, x0.5, x1.25, x1.5 and x2.
- Left as shipped: S2-04 (armour's unused Strength value: Reimagined R23), the clones (R24), S2-05 / S2-06 (the
  debug weapons in hidden chests and the ST Gem: notes for R19), the EXP outliers (to discuss).

### B50-B62, E09-E11. Found by sweep 3 (2026-11-02)

- By the sweep's own numbers: B50 = C-01, B51 = B-02 (the two the port
  broke), B52 = A-01, B53 = B-03, B54 = C-02, B55 = A-05, B56 = A-06, B57 = C-03, B58 = A-04, B59 = A-07, B60 = B-06,
  B61 and B62 = C-05's notes, E09 = B-04, E10 = B-05, E11 = B-01. Fixed in U13 `6eacf39` (checks 380-384, the map fixes;
  scripts `chest-lock.txt`, `gear-slots.txt`, both seen on Windows 2026-11-02).
- Jeremy's choices: prices held at 65,535 (B57); the Acid Flask's text corrected, not its effect (B58); E11 left.
- Kept as shipped, no rows: enemies that flee still pay their EXP and loot (A-02: "you deserve the loot"); the
  reinforcements' flee test (A-03). The nine unwritten journal entries (C-04): Reimagined R25.

### B78-B80. Found by the spell tour (2026-11-05)

- The tour (its findings are SP-01 to SP-05): every spell cast
  by script at levels 1 and 10, every item used, 50 real-dice casts of each damaging and holding spell,
  103 Windows screenshots of the visuals. B78 = SP-01, B79 = SP-02, B80 = SP-03, fixed in
  U25 `83abd71` (scripts `spell-escape.txt`, `spell-wraith-touch.txt`, `spell-detect-phase.txt`, all seen on Windows
  2026-11-05).

### B81-B84. Found by the dialogue tour (2026-11-05)

- The tour (its findings are DL-01 to DL-04): 3,324 scripted
  runs over the 422 placed dialogues, every answer at least once, 90% of their lines run; B81 = DL-01, B82 = DL-02,
  B83 = DL-03, B84 = DL-04, fixed in U26. B82 and B84 are the game's own crash stops (the N64 would show its crash
  screen); B81 and B83 are writes and reads of freed memory the N64 survived or never met (B81's NPCs are gated by
  flags the map's triggers set on the way in; the tour's `warp` skipped them).
- The whole dialogue, with the unused lines marked (R21): `out/Aidyn dialogue.xlsx` (Jeremy's Drive copy "Aidyn
  dialogue"). 165 lines sit behind Diplomat checks below 2, which never pass (`Party::SkillCheck` gives 2 at least).

### B85-B87. Found by the save round-trip tour (2026-11-06)

- The tour (its findings are SV-01 to SV-03): the live game dumped
  before a save and compared after the load (`state-dump`, `state-compare`, U28) at the six story saves and nine odd
  moments, by the save library, the pause menu's pages, the autosave and a fresh process. B85 = SV-02, B86 = SV-01,
  B87 = SV-03, fixed in U29 ("All 3 should be fixed"; SV-03's way (a): the order kept in the save).
- B85: `QuestData::Save` writes each member from the copy `SaveEntity::BenchParty` has just made, and `SaveEntity::Copy`
  copies no spell or potion effects: the ROM's save always wrote empty effect slots (its load code for them was never
  fed). B86: the wind byte (`TerrainStruct::windByte`, read by `CombatEntity::NightCheck`) was never saved; after a load
  the clock's jump back can re-roll the weather on the first tick, and the game applies the saved rain and fog again
  (`QuestData::SetWeather`), now the wind with them. B87: the spell lists are saved school by school
  (`SaveSpellsFromSchool`) and rebuilt in that order.

### B91-B92, Q49-Q64. Found by the art audit (2026-11-23)

An audit of the UI and battles, from the kept screenshots, the code and Jeremy's art-battle run. Each row says what was
seen, measured or read in code, and its status whether it was built.

### B136-B141. Found while making the first start easy (2026-12-22)

- From reading the Windows side of the program and Jeremy's logs: the sound, the window, the file names and libultraship's
  own keys. Fixed in `84b3322`.

### B142-B159. Found by sweep 6 (2026-12-22)

- By the sweep's own numbers: B142-B155 = S6-01 to S6-14, B156 = S6-18, B157-B159 = S6-15 to S6-17. Fixed in `aa60fa2`.
- Found by a program that plays at random (about 1,250 hours of play, from 119 starting points: saves, reports and story
  points), by a memory checker over the data check and every script, and by reading every conversation, map object, chest
  and shop as data. Each new script fails or crashes on the build from before its fix.

### B160-B188 and Q100. Found by sweep 7 (2026-12-23)

- By the sweep's own numbers: B160 = S7-01, B161 = S7-02, B162 = S7-30, B163 = S7-03, B164 to B166 = S7-05 to S7-07,
  B167 to B169 = S7-10 to S7-12, B170 = S7-17, B171 = S7-18, B172 = S7-22, B173 = S7-27, B174 = S7-28, B175 = S7-29,
  B176 = S7-08, B177 = S7-04, B178 to B181 = S7-13 to S7-16, B182 = S7-19, B183 = S7-20. Fixed in `a3ccf87`, `3aba1b4`,
  `fba65d6` and `6732066`. B184 to B186 were found by trying to break those fixes, and fixed in `efa1adf`.
  B187 = S7-09, fixed in `a9eb0d9`. B188 was found that evening by scripts written for the code no test had run
  (`healer-menu`, `flask-miss`, `spell-refused`, `pick-back`, `crafting`), and fixed in `5c797ba`.
- Found by playing the last chapter through by script, by ending the game at every step of a save, by switching every
  setting in the middle of things, by reading the Windows side of the program, and by about 1,500 more random runs.
  Thirteen of the fifteen new scripts fail or crash on the build from before their fixes (`fall-again` is B153's test
  and `controls-last-lines` walks the page: both pass before and after).

### E01. Alchemy money exploit: potions sell for far more than their ingredients cost

- **Repro:** Buy herbs/spices/gems, brew potions in camp, sell them.
- **Code:** Recipes: src/ui/menus/crafting/PotionCraft.cpp (potionRecipies). Sell price: src/ui/menus/shops/InvShop.cpp WidgetInvShop::GetGoldPrice = price * (1 - barter) * 0.5. Fix is item price data.
- **Sources:** <https://www.mdoulos.com/projects/aidyn-chronicles-action-edition/>
- **Found (L0):** a shop pays half an item's list price (less the barter); the ingredients' list prices are spice 50,
  herb 10, gemstone 25 (shops sell them at 0.5x to 3x, and a shop's stock is whole each time it opens). Restore takes
  ingredients worth 150 and sells for 1250 (8.3x); Stamina 20 -> 150, Defence 50 -> 250, Dexterity 70 -> 250; Sleep
  and Antidote sell at a loss. The data check lists every potion in the four settings.
- **Done (L0):** the `potion-prices` enhancement: ORIGINAL (the help line says the prices are a bug), GENEROUS,
  FAIR, STRICT (at most 2x, 1x, 0.5x the ingredients' list price). The potions without a recipe keep their price.

### E02. Buy/sell loop: some shops buy items back for more than they sell them

- **Repro:** Port Saiid, house of the spell and herb seller: herbs sell for 4 and buy back for 5. Code predicts it whenever the party's best Merchant skill is 7+ above the shop's.
- **Code:** src/gameclasses/Party.cpp Party::Barter returns (merchSkill - bestSkill) * 0.05 with no floor. Below -1/3 the sell price (0.5*(1-b)) beats the buy price (1+b) in InvShop.cpp GetGoldPrice.
- **Sources:** <https://www.chaptercheats.com/cheats/n64/3015/aidyn-chronicles-the-first-mage-cheat-codes>; Code review (this tracker)

### E03. Wall of Bones and stat-drain spells trivialise battles

- **Repro:** Cast Wall of Bones; or max Stupidity/Weakness/Exhaustion etc. Enemies die when a stat hits 0.
- **Code:** Death at 0 stat: src/combat/CombatEntity.cpp (INT/WIL/DEX/STR == 0 check, ~line 2285). Spell data: src/data/SpellDB.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/71377917>
- **Found (L, 2026-10-28):** nothing dies from a drain. `CombatEntity::UpdateMoveFlag`: at 0 INT, WIL, DEX or STR (or
  petrified) the fighter can't move; Weakness can't take Endurance below 1 (`LimitStatSub`); Stupidity, Debilitation
  can reach 0. The hold spells (Wall of Bones, Frozen Doom, Web of Starlight) unset "can move" for the effect's time;
  the Shadow can't be held. Every hostile spell has a resist roll (`VSMagic`: WIL x 3 + END + level against its
  power); `MagicCheck` gives the Marquis no roll against Wall of Bones, on purpose (its wand is found on the way to
  him). **Not a bug: strong by design**, left as shipped. Found on the way: B33.

### E04. Keeping a wand equipped refills its charges at the start of every battle

- **Repro:** After using the wand once, keep it equipped: each new battle starts with full charges.
- **Code:** Same code as B17 (charge copy between inventory stack and equipped item).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/79382394>

### E05. Respawning enemies and regenerating gold allow unlimited farming

- **Repro:** Leave and re-enter the building/area: the gold or the enemies are back.
- **Code:** Map/encounter data (respawn and container flags); zone loading in src/world/ZoneEngine.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11234>; <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>
- **Found (L5, 2026-10-28):** a treasure is gone for good by its own event flag (a chest's "opened" flag; a loose
  pile's header flags B, set when taken, and C, read when the map loads). Without one, only the **voxel chart**
  remembers it (src/world/VoxelChart.cpp: 19 entries, 10 door trips each, counted down by `TeleportPlayer`; kept in the
  save). The game uses that on purpose: its 85 reagent plants regrow and its 234 monster packs without a "won" flag
  (of 1079) come back. Four real treasures have no flag, unlike every other: Overworld (14,21) barrel (1000 gold, loot
  083A, item 1008), MiscInteriors (11,3) chest (1500 gold, loot 0827, item 1009), MiscInteriors (9,9) pile (555 gold),
  Erromon (3,1) pile (444 gold, the tracker's back room). `bug-e05.txt` with the ROM: the pile is back after the tenth
  door trip (taken again: 888).
- **Fixed (L5):** the four get flags of their own (`src/port/map_patch.cpp`: opened flags 4986, 4985; the piles' flags
  B and C 4984, 4982, and their bits as every other pile's, 4780 -> 4580); now the pile stays gone. The respawning
  packs and regrowing plants are kept (respawning is a good thing). New tool `doors <n>`; `use` refuses an
  object that isn't active.

### E06. Reloading rerolls chest loot and resets enemy positions

- **Repro:** Save before a chest, open, reload until the wanted item appears.
- **Code:** Chest contents rolled at open time: src/data/ChestDB.cpp, src/world/ChestBoom.cpp. Probably leave in vanilla and fixes.
- **Found (L, 2026-10-28):** `get_chest_loot` rolls a chest's gold, a reagent chance and up to six items from its loot
  table when it is opened, with the game's shared random-number generator (it runs every frame), so a reload rolls
  again; wandering packs start from their wander nodes and move at random. 
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11234>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/79407504>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/80922251>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/79382394>

### E07. Strength potions and spells let you equip weapons you're too weak for

- **Repro:** Drink a Strength potion or cast Strength, equip a weapon above your base Strength; it stays equipped after the buff ends. Players link this to crashes and corrupted saves.
- **Code:** src/gameclasses/Entity.cpp Entity::canEquipWeapon and GearMinStatCheck test CharStats::getBase, which includes magic buffs (magicMod), not the trained Base value. Nothing unequips when the buff ends (RemoveStatBuff). Crash and save links unproven.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/68914945>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/48260367>; <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>

### Q01. Combat is very slow (10+ s per turn, big fights 30 min)

- **Repro:** Any battle; spellcasting roughly doubles turn time.
- **Code:** Turn flow src/combat/Turn.cpp, actions and animations src/combat/GameCombat.cpp, camera src/combat/CombatCamera.cpp.
- **Sources:** <https://gamespot.com/reviews/aidyn-chronicles-the-first-mage-review/1900-2702700/>; <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>; <https://www.mdoulos.com/projects/aidyn-chronicles-action-edition/>

### Q02. Attacks miss far too often

- **Repro:** Brenna 'still misses 90%' with max DEX and Thrown 8; party misses ~80% around level 7.
- **Code:** src/combat/CombatEntity.cpp: melee CombatEntity::AttackCalc1, ranged formula (~line 1453: night x0.7, moving target x0.8, rain), thrown (~line 1962).
- **Sources:** <https://gamespot.com/reviews/aidyn-chronicles-the-first-mage-review/1900-2702700/>; <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/71377917>; <https://www.mdoulos.com/projects/aidyn-chronicles-action-edition/>

### Q03. Walking speed too slow; too much back-and-forth travel

- **Repro:** GameSpot: Alaron 'would do well to run twice as fast'.
- **Code:** src/world/ActorMove.cpp (player movement).
- **Sources:** <https://gamespot.com/reviews/aidyn-chronicles-the-first-mage-review/1900-2702700/>

### Q04. Automatic camera can't be controlled and hides characters

- **Repro:** Talk to NPCs near walls; camera blocks the speaker.
- **Code:** src/engine/camera/Camera.cpp, CameraVoxel.cpp.
- **Sources:** <https://www.gamebits.net/aidyn/>; <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>
- **Found (L, 2026-10-29):** the right stick has turned the camera while walking since stage I2 (`ActorMove.cpp`, the
  held camera, which moves closer when a wall is in the way: `Camera::HeldCamera`). In conversations every shot is a
  script camera (`DialoguePreCallback`: cut, pan, close-up at a reference point or an actor) and between shots the
  camera holds the last one (logged in four conversations: script cameras 0-6, no focus, mode 2, nobody listed for the
  automatic framing, which never ran). **Done**: turn toward who you talk to; a shot that hides a speaker goes on the
  Watch list (`docs/WATCHLIST.md`). Considered and not built: the stick looking around during a held shot.

### Q05. Party placed randomly at battle start; no formations

- **Repro:** Start any battle.
- **Code:** src/combat/Encounter.cpp Combat_GetSpawnPoint (rand_range row choice).
- **Sources:** <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>

### Q06. Stamina and spell components not shown on screen

- **Repro:** Only visible in the pause menu.
- **Code:** Combat HUD src/combat/ui/Gui.cpp; party menu src/ui/menus/party/HealthGold.cpp.
- **Sources:** <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>
- **Found (N6, 2026-10-30):** HP = Endurance + Stamina + level, damage drains the Stamina first: the health bars hold
  the stamina as their first-lost slice, unmarked. Spells cost stamina - cast level (at least 1) and an ingredient,
  told to the player only when the cast fails; a spell without its ingredient is simply missing from the battle menu.
- **Done (N6):** BATTLE INFO (ORIGINAL / SHOWN): the stamina slice in yellow on the battle bars and the party menu's
  bar; the battle spell menu with every spell's cost, dimmed when it can't be paid now; the spell panel's cost line.
  Script `battle-info`; check 368.

### Q07. Saves take 28 blocks and only the pak in controller 1 works

- **Repro:** Put the pak in controller 2: not found.
- **Code:** Port 0 is hard-coded in the src/save/contpak/ calls (e.g. Controller::RepairPak(0), GetPFSERR(0)). On PC, saves should go to files.
- **Sources:** <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>

### Q08. Heavy fog, pop-in and frame-rate stutter (even with Expansion Pak)

- **Repro:** Travel in open areas.
- **Code:** src/engine/Gfx.cpp (video modes), src/world/Sky.cpp and Terrain.cpp. Mostly a port (A1) question.
- **Found (N1, 2026-10-30):** three things, none of them the fog itself: scenery is drawn only within its own draw
  distance (`header.size`: median 40 units, 90% at most 50 over the ROM's 8,447 objects: the pop-in); the far plane
  is 180 and the fog, linear in screen depth, starts at ~105 on a clear day (weather fog 0.1-0.75 brings it to 25-43:
  design); only 3 x 3 cells are loaded, so the land ends 101 units out near a cell's edge. The Expansion Pak only keeps
  models in memory. The stutter is the N64's (60 on PC).
- **Done (N1):** **DRAW DISTANCE** in the options' Graphics group, ORIGINAL by default. FAR: scenery reaches 2x, the
  far plane 240, the ring of cells outside the 3 x 3 drawn (models only). FARTHER: 3x, 330, two rings. The fog keeps
  the game's own planes (weather fog looks the same). `src/port/draw_distance.cpp`; the display list and the
  transparent-model table bigger on PC. Script `draw-distance.txt` (screenshots `draw-distance-*.png`).
- **Sources:** <https://www.gamebits.net/aidyn/>

### Q09. Shops are thin; Ugarit sells no reagents

- **Repro:** Visit Ugarit's herb and gem shops.
- **Code:** Shop stock data: src/data/ShopDB.cpp.
- **Sources:** <https://www.mdoulos.com/projects/aidyn-chronicles-action-edition/>

### Q10. Four of 14 recruits can't learn magic; Elemental overrepresented

- **Repro:** Compare recruits' schools.
- **Code:** Character data: src/data/EntityDB.cpp.
- **Sources:** <https://www.mdoulos.com/projects/aidyn-chronicles-action-edition/>

### Q11. Slow opening and easy to get lost (areas look alike, hours finding the King)

- **Repro:** New game.
- **Code:** Map screens: src/ui/menus/WorldMap.cpp, src/world/MiniMap.cpp.
- **Sources:** <https://gamespot.com/reviews/aidyn-chronicles-the-first-mage-review/1900-2702700/>; <https://www.gamebits.net/aidyn/>; <https://www.honestgamers.com/1454/nintendo-64/aidyn-chronicles-the-first-mage/game.html>

### Q12. Music often missing; sparse sound effects

- **Repro:** Travel; long silent stretches.
- **Code:** src/audio/ (Audio.cpp, Sfx.cpp); the region songs `src/world/BorgMaps.cpp` `LoadMap`/`SetBGM`; the music objects' bubbles `src/audio/Sfx.cpp`.
- **Found (N9, 2026-10-30):** nothing is broken: the silence is the ROM's content. Two music layers, both working:
  (1) **region songs** (`BorgMaps::LoadMap`, re-run at every cell change: a walk across a cell edge is a teleport,
  `set_teleport_obj_A` -> `TeleportPlayer` -> `LoadMap`): Gwernia Castle, Erromon, Ehud's Tower, Ugarit, Chaos Isle
  (two songs by cell parity), battles (a random track), the mage school's 7 cells of Jundar; the Overworld only in its
  south-east corner (13 cells around (13-17, 21-25) play 0x62C, the 22 desert cells (14-20, 25-28) play 0x5EA);
  everywhere else `Borg12Next = -1` stops the song at the cell boundary (no fade). Port Saiid, Goblin Camp, the
  Lighthouse, Terminor, Barrow, Roog's Cave, Ugarit2 and every interior have no region song. (2) **point sources**:
  the whole ROM has 13 music objects (`VOXEL_Audio` with `VoxAudio_BGM`) among 1,038 audio objects (1,025 ambience):
  the Overworld's 7 are circles 70-145 units wide on Gwernia's gate (8,8), Port Saiid's dock (3,15), Erromon's gate
  (9,13), Terminor's gate (13,7), the tower door in the bog (16,17) (the Ehud theme) and two at (1,6); Terminor town
  3, Misc Interiors 2, Ehud 1. All repeat, none hidden by an event flag, every song file exists. Most fall off
  linearly with distance (`Sound_Volume_proximity`): at the new-game start Gwernia's theme is 68 of 70 units away,
  3 percent loud. 136 of the Overworld's 172 cells never hear music; the roads between the towns are silent by
  design. Measured with a throwaway census over every map (`$HOME/k1/music_census.cpp`).
- **Closed:** design, not a bug (2026-10-30: "it is a remastered. It isn't a QoL"): moved to Reimagined
  (R16, more music across the Overworld and the silent regions).
- **Sources:** <https://www.neogaf.com/threads/lttp-aidyn-chronicles-the-first-mage.190773/>; <https://www.gamebits.net/aidyn/>

### Q13. Merchant skill seems to do nothing; players can't see the discount

- **Repro:** Buy with and without a Merchant; the only hint is C-Up 'appraise' text.
- **Code:** Price factor: Party::Barter (src/gameclasses/Party.cpp, costs the haggler 15 - skill Stamina per shop visit); appraisal text Party::ApraisePrice; price shown in src/ui/menus/shops/Barter.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>
- **Found (N3, 2026-10-30):** the skill works: the party's best Merchant haggles when a shop opens, (shopkeeper's
  skill - yours) x 5% off (floored at -30%), buying at list x (1 + b) and selling at list x (1 - b) / 2, for 15 - skill
  Stamina; nothing on screen says so (only "Value: N").
- **Done (N3):** **PRICE DETAILS** (Enhancements), ORIGINAL by default; SHOWN adds a line under the value:
  "Merchant -20 percent" buying, "Merchant +20 percent" selling, "Shop +15 percent" when the shopkeeper
  wins, "Too tired to haggle" without the Stamina (the font has no % sign). Script `price-details.txt`.


### Q14. Troubadour skill's effect is never explained

- **Repro:** In-game text: 'improves party performance and lowers enemy performance'; players can't tell what it does.
- **Code:** src/combat/CombatEntity.cpp CombatEntity::TroubadorMod: with a song level L, one side's hit chances are multiplied by 1.05 + L/100 and the other's by 0.95 - L/100 (applied in AttackCalc1 and the ranged/thrown formulas).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/79378692>
- **Found (N4, 2026-10-30):** every skill audited against its text: `docs/SKILLS.md`. Troubadour: Play Music
  succeeds on (skill x 5 + Intelligence) x 2 percent for 3 Stamina; while the song lasts the party's hit and casting
  chances are x (1.05 + level / 100) and the enemies' x (0.95 - level / 100). Two bugs on the way: the Thief's +10 to
  hit per level comes from any side (the text says from behind); the Ranger's harvest bonus is dead (clamped to 1.0).
  The Diplomat never fails a dialogue check (floored at 2): design, says Jeremy.
- **Done (N4):** **SKILL DETAILS** (ORIGINAL / WITH NUMBERS): the skills popup (party menu, skill list, C-down)
  shows each skill's numbers for all 12 skills, the 5 weapon classes and the shield. **THIEF HIT BONUS** (ORIGINAL /
  FROM BEHIND) and **RANGER HARVEST** (ORIGINAL / SCALED: a plant's amount x (1 + skill / 10)) as fix rows, ORIGINAL by
  default with the help saying the original is a bug. Check 366.


### Q15. Fast travel between portals you have already found

- **Repro:** Players want portals linked through a menu once visited.
- **Code:** Portal handling in src/world/ZoneEngine.cpp; map region loading src/world/BorgMaps.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/50292888>

### Q16. Show why a spell was resisted

- **Repro:** Spells fail with no reason given (magery, spell level, Intelligence).
- **Code:** Resist roll in src/combat/CombatEntity.cpp (~line 1754); combat text src/combat/ui/CombatTextbox.cpp.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/50292888>
- **Found (N5, 2026-10-30):** two rolls. The casting roll (`AspectMulti_check`): chance = INT x 4 + cast level x 6 +
  level, scaled by the time of day (solar casters) or the moon (lunar), by the Troubadour's song, at least 5, against
  d100; the cast level is the spell's level **capped by the Wizard skill**; the success margin's ladder step is the
  spell's power. The resist roll (`VSMagic`): will = WIL x 3 + END + LV (+ Vs spells, x aspect) against d100; the
  margin's step is the strength; strength >= power resists, less weakens the spell silently. The same "resists" text
  covers the cap on controlled or petrified foes (3), and an empty wand says "fails to cast".
- **Done (N5):** SPELL DETAILS (ORIGINAL / WITH NUMBERS): the same messages with the numbers; the "cast on" line
  says "power 6 - 2" and "resists: damage x0.50". Every roll in the port's log in every setting. Script
  `spell-details` (the dice forced with `roll <n>`); check 367.

### Q17. Area spells hit unreliably; the edge of the movement area is unclear

- **Repro:** Aim Dragon Flames and similar spells; targets are missed. Movement range hard to read.
- **Code:** src/combat/grid/Targets.cpp, src/combat/grid/CombatGrid.cpp, markers in src/combat/visuals/Markers.cpp.
- **Found (N8, 2026-10-30):** the area spells went to Reimagined (R13). The movement edge: a fighter may walk anywhere
  within `moveRange` (3-13 units from dexterity, `DEX_steps`; 1 next to an enemy, while playing music or near the
  Shadow) of where the turn began; `edit_playerdat_combat_pos` holds the actor inside that circle. The game marks
  it with 6, 16 or 20 pennants (`CombatMarkers::SetCount`, by range) a body's radius outside the real edge: a
  hexagon of dots 3.4 units apart for a new fighter.
- **Done (N8):** **MOVEMENT EDGE** (Enhancements; `PORT_ENH_MOVE_EDGE`, `move-edge`), ORIGINAL by default; DENSE: a
  pennant every 0.75 units all the way round; RING: the game's pennants and a thin white line on the ground at the
  true edge. For every fighter's turn. `src/port/move_edge.cpp`; script `move-edge.txt`.
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/50292888>

### Q18. No warning before areas you can't leave (Port Saiid bridge, Chaos Island, Shamsuk's Tower)

- **Repro:** Enter without preparing; players get trapped with no way to retreat or level.
- **Code:** Map triggers; a warning prompt could use src/ui/menus/MenuPrompt.cpp.
- **Found (N2, 2026-10-30):** Shamsuk's Tower is the EhudTower region, entered by the door "climbtop" in the Darkling
  Bog (Overworld (16, 17)): 170 teleporters inside, none out (the story's ending is the way out). The voyages are
  scenes from Port Saiid's dock (Overworld (3, 15)): 1057 to the Namer's (Cradawgh's) Isle, 1062 (the storm) to
  Chaos Island; the ships back are the beach scenes 1071 and 1065, shown by computed flags 5088 and 5031 (the isle's
  business done); the dock's "beach" / "beacha" teleporters are the later trips. The bridge at Port Saiid is no
  one-way: the knight's duel, nothing that closes behind the player (the engine can't close a bridge).
- **Done (N2):** **ONE-WAY WARNING** (Enhancements), ORIGINAL by default; WARN: at the tower's door, the two voyage
  spots and the later ships, while the way back is closed, the game's choice box asks "...Go on?" with Go on / Stay.
  `src/port/no_return.cpp`; script `no-return.txt`. Fixed on the way: the object-use table `gVoxelUseFuncs` had 11 of
  the ROM's 13 entries (using a door through it, as a disarmed trapped door does, crashed).
- **Sources:** <https://gamefaqs.gamespot.com/boards/196565-aidyn-chronicles-the-first-mage/48260367>; <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>

### Q19. Larger amount of party members

- **Repro:** Every battle
- **Code:** ????
- **Sources:** ----

### Q20. More save slots: one pak file holds four saves (28 blocks each)

- **Repro:** by the numbers (not played yet): a 32 KB pak has 123 pages for files and a save takes 28, so four saves fill it.
- **Code:** src/save/contpak/ (the game's pak pages); src/port/contpak.cpp (the pak file). Added in L0 from Q07 (on
  PC the pak is a file, so only the slot count is left of that row).
- **Found (N10, 2026-10-31):** the save and load menus read all 16 notes of the pak's directory (`SaveFileMax`,
  `ContPakData.cpp`) and list every save found; only the pak's 123 data pages (28 a save) held them to four. The
  game's free-page counters are bytes (`GetPakFreeBlocks8`: the title's room check, the save menu, the pak manager's
  "free" figure).
- **Done (N10a):** the port's pak file has **four banks** (128 KB; libultra's bank field: a page-table entry and a
  note's first page are `bank << 8 | page`, each bank its own page table and backup at its pages 1-2, the ID and the
  directory in bank 0): 492 data pages, **16 saves**. A one-bank pak (the port's before N10, an emulator's 32 KB pak,
  or the first pak of an emulator's 128 KB four-pak file) is grown to four banks when opened, the previous file kept
  as `<pak>.bak`; the game's repair grows an unusable one. The byte counters clamp at 255; the pak manager prints the
  real count (`Port_ContPakFreePages`). The data check's pak section covers the growth, sixteen full saves, a bank's
  damaged table. Script `save-slots.txt`: six saves through the menu (the page opens on the first save: Right once
  per save to reach Create New Save), the sixth loaded.
- **Done (N10b, Jeremy's design, 2026-10-30/31):** **each game keeps its own enhancement settings.** The title's
  Options page shows the global groups only (Audio, Graphics, Controls). New Game -> the name -> **FOR THIS GAME**:
  the ENHANCEMENTS rows a new game starts with (the config's choices, offered again next time; A steps a row) and
  BEGIN (A, or Start; B back to the name). In the pause menu the group is **ENHANCEMENTS: THIS GAME**: it changes the
  running game's settings only, saved with the game (the save's layout version 2: a row count and 3 bits a row after
  the screen mode) and read back when the save loads; the new-game choices are never written to by a game. A save
  from before N10 loads with the new-game choices. The Graphics rows (DRAW DISTANCE) stay one global setting. Script
  `game-settings.txt`.
- **Sources:** ----

### Q21. Alaron's fall needn't end the battle

- **Repro:** Let Alaron fall while others stand: the battle ends in a game over (or the goblin-ambush wake-up).
- **Code:** src/combat/GameCombat.cpp (state 13, `Combat_InitGameOver`, the Shadow's merge); src/combat/Turn.cpp. The
  goblin ambush must stay as shipped. Wanted (L1): the battle goes on; if the rest win he gets up with 1 HP.
- **Done (L2):** the `alaron-fall` enhancement (FIGHT ON). The check is in `CombatTurn::NextTurn`; the goblin ambush
  and any fight with the Shadow keep the game over (the Shadow fight ends when it reaches Alaron). He gets up in
  `Party::BringOutYourDead` (he must stay in slot 0).
- **Sources:** ----

### Q22. Sapphire Gem revives a fallen member in battle

- **Repro:** The Sapphire Gem does nothing (likely the cut life crystal).
- **Code:** combat item use and targeting (src/combat/grid/Targets.cpp, src/combat/CombatEntity.cpp). After B07 and
  Q21. Wanted (L1): used in battle on a fallen member, who gets up; the gem is used up.
- **Done (L3), as a life crystal** (no wasted turns): at a fatal blow the gem breaks and the member stays up
  with 1 HP; each member once per battle; in `Entity::DamageToLevel` after Cheat Death. The gem is a pack item (MISC),
  not worn.
- **Sources:** <https://gamefaqs.gamespot.com/n64/196565-aidyn-chronicles-the-first-mage/faqs/11367>

### Q23. Enemy turns and the pauses between turns take long

- **Repro:** watch the enemies' turns (2026-10-29: "a PC port, not an N64").
- **Found (L7):** one battle (a Giant Rat and two Wolves) timed state by state: loading the battle is 1.6 ms of computing;
  an enemy's turn is a walk (0-3 s), then either a fixed 2-second pause (`EndTurnAfterWait`, state 24, 120 frames) or an
  attack (~2 s) and a 1-second wait for the hit animations (state 4, 60 frames). Three enemies: 10-12 s a round, mostly
  pauses. The game measures time in elapsed frames (`delta`; the N64 often ran with 2-3).
- **Done (L7):** the `enemy-turns` enhancement (ORIGINAL, FAST, FASTER): `Combat_GameState` multiplies the delta by 2 or
  3 during a computer-controlled fighter's turn (`aiP`: enemies, charmed monsters) and the waits anyone's turn ends
  with (states 4, 24, 26); the player's choosing, walking and attacks as shipped. Walks speed up about 2x (the steering
  turns once per drawn frame), the pauses and attacks 3x: the enemies' opening turns 606 -> 270 frames.
- **L7b (2026-10-30: 3x "is getting to the territory we might as well auto decide the battle"):** FAST is now
  x1.5 and FASTER x2. The scale is kept in half steps; a half frame left over at x1.5 is carried to the next frame
  (`Port_EnhanceCombatDelta`), so the game still counts whole frames. The enemies' opening turns in the test battle:
  ORIGINAL 565 frames, FAST 401, FASTER 385 (the dice roll every frame, so each setting's battle goes differently).

### Q24. Fades into and out of battle take long

- **Found (L7):** the map fades out over 30 frames (`FadeToTrekState`), the battle fades in over 60 (state 31), the
  victory fades out (state 12) and the map fades back in over 30 (`initGameTrek`). Loading itself takes milliseconds.
- **Done (L7):** the `battle-fades` enhancement (ORIGINAL, SHORT): all four x3. The port's log times each part of a
  battle ("battle: loading / first turn / victory / results closed / back on the map after N ms").

### Q25. Conversation pans, gestures and walks can't be sped up

- **Repro:** start a new game: in the opening scene A shows a line at once, but the camera's pans, the gestures and the
  people walking can't be hurried (2026-10-29).
- **Found (L8):** a conversation's frame (`Dialog_GameState`) reads the controller (`cutScene_control_func`) and
  ignores it while the menu is hidden: a script camera running (`scriptcamera.counter1`), a gesture's or a command's
  timer (`timerFlag`, `HideMenuForStimulus`, `DialogHideMenu`) or actors moving (`controlLock`). The opening scene:
  1962 frames, 881 of them locked (321 camera, 343 timers, 218 walking). Everything in it advances by `delta`.
- **Done (L8):** the `cutscene-speed` enhancement (ORIGINAL, FAST, FASTER): while locked, the frame's delta x1.5 / x2
  (`Port_EnhanceCutsceneDelta`, half steps, a spare half frame carried); reading time and choosing as shipped. The
  opening scene with A every half second: ORIGINAL 1179 frames, FAST 867, FASTER 741. The fade at a scene's end is
  left as shipped.

### Q26. A conversation can't be skipped

- **Asked (2026-10-29):** "a great QoL for both versions if someone just wants to play"; held 5 seconds "so no
  one does it by mistake" (made 3 seconds on trying it: "5 seconds is longer than I thought"); it skips **to the next question** (agreed), so no choice is made for the player.
- **Found (L9):** Start does nothing in a conversation (the dialogue box has no Start function), in scenes (the dialogue
  game state) and in talks on the map (those run in the walking state, the box a widget; the player's controls are off
  while it is open). A question is a box with two or more answers (the scroll menu's `numChoices`; one answer is a
  "go on").
- **Done (L9), always available (no setting: nothing happens without a deliberate 3-second hold):**
  `src/port/dialog_skip.cpp`. Holding Start shows "HOLD START TO SKIP" and a purple bar at the top after half a second;
  letting go cancels. Full, the conversation runs on at turbo speed (8 retraces a frame, silent, as the test tools'
  turbo) with A pressed one read in eight, so every line takes the game's own path (flags, items, members, shops,
  battles); it stops at a question or when the conversation is over; Start must be let go before the next hold. The
  opening scene skipped and read through end with saves differing in 15 of 7176 bytes (the play time, the checksum and
  one small field). Also for the Reimagined version.

### Q27. PC controls: menus mix the move keys and the C keys; the mouse doesn't turn the camera

- **Repro (2026-10-30):** menus "sometimes use the move keys and sometimes use the C keys"; in some the C keys
  show details; Q and E don't page sideways; the mouse doesn't turn the camera like the right stick.
- **Found (I5):** the N64's menus move with the stick or the D-pad (`BaseWidget::Control`); the C buttons do each
  menu's extra jobs: C-down held for an item's details (closed when let go), C-up an appraisal (shops), C-left/right
  another party member (inventory), group (options) or the first / last page (long lists), L + C-up/down a page; in
  combat C-up / C-down held open the items / skills menus, C-left/right pick a throw target; nothing on the map. The
  pause menu's sections page with L / Z (left) and R (right). Layout 2 put the C buttons on the arrows and the pad's
  D-pad, L on E, R on R, nothing on Q; the mouse was read for nothing.
- **Done (I5): layout 3**, set once over port 1's bindings (`gAmannPadLayout` 3), rebindable on the Controls page as
  before. Keyboard: arrows = D-pad (they move through menus like WASD), C on **I/J/K/L**, L / R on **Q / E**, the rest
  as before (X A, C B, Space Start, Z, Shift sprint; T/F/G/H freed, R freed). Xbox pad: D-pad = D-pad, C on the
  **right stick** (pushed) and **Y = C-up, X = C-down**, LB / RB L / R, LT Z; walking, the right stick still turns the
  camera (C does nothing there). Mouse: **right button = C-down**; held while walking it captures the mouse and its
  movement turns and tilts the camera (`Port_PadSetMouse`; 1 px = 0.04 / 0.045 of the camera stick's push).
- **I5, after Jeremy tried it:** the mouse turns the camera by itself while walking free (captured, the cursor hidden:
  "you don't click anything in the game world"); in menus, conversations and combat it is let go, the **left button is
  A** and the right C-down. With the F2 panel showing it isn't captured (the panel stays usable) and doesn't turn
  the camera while the cursor is over the panel. The options page shows 11 rows (was 8). The Controls page's
  help lines say what the C buttons and the D-pad do now.

### Q28. Audio: no master volume; ambience shares the SFX slider; SFX applied twice; labelled SOUND

- **Asked (2026-10-30):** the Audio group says "SOUND" for the effects; a master volume; the background noise
  "can be very loud".
- **Found:** two sliders, the game's own (saved in each save). The maps' sound objects are music zones (the MUSIC
  volume) or background sounds (water, wind, crowds: the SFX volume, like every effect); nothing scales the whole mix.
  A one-shot effect is made with the SFX volume as its own (`PlayAudioSound`) and `renderAudioVoxel` multiplied by SFX
  again (four dialogue sounds passed SFX in as well: three times): SFX 50% gave 25%. At 100% (the default) no
  difference.
- **Done (I5):** the group is **MASTER, MUSIC, SFX, AMBIENCE**. MASTER scales the output at the very end
  (`audio_out.cpp`, after the levels and the test dump); AMBIENCE the maps' background sounds on top of SFX
  (`renderAudioVoxel`, telling a one-shot's bubble from a map object's by its voxel). Both PC settings for every save
  (CVars `gAmannVolMaster`, `gAmannVolAmbience`, saved when the options page closes; a script keeps them at 1.0).
  The double SFX fixed (one-shots scaled once; the dialogue's four sounds pass 1.0).

### Q29. Hairline seams between cells

- **Repro (2026-10-30):** thin sky-coloured lines along long straight ground edges and up a cliff face,
  outdoors, at PC resolution.
- **Found (N7):** the cell meshes are watertight inside (a census over 13 cells and 6,081 triangles: no T-junctions,
  no near-miss vertices); every seam is a cell boundary, where the two cells' shared vertices land 0.03-0.06 units
  (x16 units) apart after each cell's own part matrices. The N64's 320 x 240 and the TV's blur hid the gaps.
- **Fixed (N7):** N7a: float vertices and matrices throughout (GBI_FLOATS, libultraship and the game; the Borg2
  converter writes 24-byte vertices). N7b: the weld (`src/port/seam_weld.cpp`): when a cell's model is first drawn,
  its vertices within 0.25 of an already-drawn neighbour's are moved onto them (the 3 x 3 and the far cells).
  `AMANN_NO_WELD=1` shows the seams again for comparison.
