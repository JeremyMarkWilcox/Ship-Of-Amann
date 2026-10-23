# Combat: a guide to this folder

This folder holds the battle system of Aidyn Chronicles: everything from the
moment a fight starts until the loot is handed out. This guide explains, in
plain words, what each part does and how the parts work together. Every `.cpp`
file is one original source file from the game; its own header block gives
more detail and its ROM range.

## What combat does

When the party meets enemies on the map, the game leaves the normal "trek"
mode and switches to the combat game state:

1. **Set up** the battlefield: read which enemies this encounter has, cut the
   ground into a grid of cells, and place the party, an ally (Sholeh) and the
   enemies on it.
2. **Rounds and turns**: each round, every fighter gets 1 to 3 turns (more if
   they are quick), in a random order.
3. **A turn**: the player (or the AI, for enemies) moves the fighter on the
   grid, then attacks, casts a spell, uses a skill or a potion, or waits.
4. **Results**: hits and misses, damage numbers rising over the target,
   spells' visual effects, fighters falling or fleeing, reinforcements
   coming in.
5. **The end**: when one side has won, work out the loot, gold and
   experience, and free everything again.

## A battle, step by step (which file does what)

| Step | What happens | File |
|---|---|---|
| The fight starts | The combat game state takes over; it builds the combat data and runs the combat state machine every frame | `GameCombat.cpp` |
| Read the encounter | Enemies, ally and the party are placed at the map's reference points; the enemies' leader is chosen | `Encounter.cpp` |
| Build the grid | The ground under each cell is measured, then the fighters' cells are marked as taken | `grid/GridMap.cpp`, `grid/CombatGrid.cpp` |
| Every fighter | Each fighter becomes a `CombatEntity`: position, facing, moves left, flags, and all its actions | `CombatEntity.cpp` |
| Rounds and turns | Fighters are sorted into turns by speed, in random order; after each turn the sides are counted | `Turn.cpp` |
| The player's turn | Controller presses become actions; the C-button menus open the spell, skill and item lists | `Controls.cpp`, `ui/CVertMenus.cpp`, `ui/CombatSkills.cpp`, `ui/CombatItems.cpp` |
| An enemy's turn | The AI scores every possible action (a target, a cell to move to, a spell) and picks the best | `ai/Ai.cpp`, `ai/AiScores.cpp`, `ai/AiInfo.cpp` |
| Moving | Paths are found across the grid, going around taken and too-steep cells | `grid/GridPath.cpp`, `grid/CombatGrid.cpp` |
| Choosing targets | Who can be targeted, in which order the target cursor visits them, who is chosen | `grid/Targets.cpp` |
| Hitting | Roll to hit, damage, skills improving, messages in the text box | `CombatEntity.cpp`, `ui/CombatTextbox.cpp` |
| What you see | Camera, ground markers, the spell marker, target highlight, spell and potion effects, damage numbers, portraits and radar | `CombatCamera.cpp`, `visuals/`, `ui/Gui.cpp`, `ui/CombatRadar.cpp` |
| Sounds | Hit sounds for each weapon | `Sound.cpp` |
| The end | Loot, gold, experience; boss "killed" flags; the Shadow merge after the Shadow fight | `Encounter.cpp`, `BossFlag.cpp`, `ShadowMerge.cpp` |

## The folders

### `combat/` (the top level)

| File | What it does |
|---|---|
| `GameCombat.cpp` | The combat game state: setting up and freeing a fight, the state machine run every frame (waiting for animations, hits, a thrown weapon flying, victory, game over, pause), drawing the combat frame, and the Shadow draining fighters near it |
| `Encounter.cpp` | Starting a battle (placing everyone), enemy reinforcements, loot and experience at the end, the combat text boxes (the original file was called `combat.cpp`) |
| `CombatEntity.cpp` | One fighter: position on the grid, facing, attacks (melee, ranged, backstab), spells and resistance, potions and flasks, healing skills, the Troubadour's lute, damage and death |
| `Turn.cpp` | Rounds and turns: who acts how often and in which order, and checking after each turn whether a side has won |
| `Controls.cpp` | The controller during a battle: what each button does depends on the current combat state |
| `CombatCamera.cpp` | The camera: behind the active fighter, following the spell marker while a spell is aimed, framing two actors for special moments |
| `CombatMath.cpp` | Small helpers: the distance between two grid cells, and a skill-level division used by the Warrior skill |
| `Sound.cpp` | Which hit sound a weapon makes |
| `BossFlag.cpp` | After a won battle, mark every boss that took part as killed |
| `ShadowMerge.cpp` | When Alaron merges with his Shadow: stat points, the Shadow's better skills and its spells |

### `combat/ai/`: how computer-controlled fighters think

| File | What it does |
|---|---|
| `Ai.cpp` | Morale (will a fighter flee?), scoring every possible action, and carrying out the chosen one: walking a path, running to a flee point, attacking, casting |
| `AiInfo.cpp` | Sets up each AI fighter's `CombatAIInfo`: spare weapon, morale, the spells it can cast, and its fighting style (its "command") |
| `AiScores.cpp` | `gAIScoreList`, the list of scored choices: add, sort, keep the best |

### `combat/grid/`: the battlefield as a grid of cells

| File | What it does |
|---|---|
| `CombatGrid.cpp` | The grid (`CombatSubstructA`, at most 100 x 100 cells): ground heights, which cells are taken, and questions like "is this cell free?", "is the step too high?", "can one fighter see another?" |
| `GridMap.cpp` | Reads the grid's size from the map and measures the ground height of every cell |
| `GridPath.cpp` | Finds a path from one cell to another, then shortens it (cuts loops, merges steps in the same direction) |
| `Targets.cpp` | Choosing targets (`CombatSubstructB`): who can be targeted, the cursor order (in front first, by direction and distance), who is chosen. One list for weapons, one for spells |

### `combat/ui/`: the battle screen's menus and boxes

| File | What it does |
|---|---|
| `Gui.cpp` | The portraits along the screen edges (party right, enemies left) with health bars, coloured frames for allies and targets, crossbones over the fallen |
| `CombatRadar.cpp` | The small round radar: yellow = the focused fighter, green = allies, red = enemies |
| `CombatTextbox.cpp` | The caption box at the bottom ("X attacks Y") with the active character's portrait |
| `CVertMenus.cpp` | The C-button menus: can one open now, and opening, running, drawing and closing it |
| `CombatSkills.cpp` | The C-Down menu: battle skills (lay on hands, herbs, the lute) and the spells the character can cast |
| `CombatItems.cpp` | The C-Up menu: potions, and equipment with spell charges left |
| `CombatScrollMenu.cpp` | The scrolling list widget those menus use (smooth scrolling, pulsing highlight) |

### `combat/visuals/`: what you see during a fight

| File | What it does |
|---|---|
| `SpellVisuals.cpp` | Spell and potion effects: animations on the caster and target, big scenes over the target, tinting and petrifying actors, Light and Darkness changing the world's light |
| `PotionEffect.cpp` | Small hooks between the combat code and the spell visuals |
| `StatIndicator.cpp` | The damage (yellow) and healing (blue) numbers that float up over an actor |
| `Markers.cpp` | The ring of markers on the ground showing how far the active fighter can move |
| `SpellMarker.cpp` | The ring on the ground where an area spell will land |
| `TargetVisuals.cpp` | Possible targets pulse between dark and light while the player chooses |
| `AttackVisuals.cpp` | Hit effects that follow an actor (the game never adds any, so the list stays empty) |
| `HPColor.cpp` | The health bar's colour: green when healthy, through yellow-brown to red |

### `combat/globals/`

Global variables that used to be defined in the combat headers. They wait here
until the source file they really belong to is written. **These files are not
compiled.** Each one lists its variables' Rev 1 addresses.

## The key structs and headers (`include/combat/`)

| Header | Main types | What they are |
|---|---|---|
| `CombatStruct.h` | `CombatStruct` (one copy, `gCombatP`), `CombatBlock` | Everything about the current battle: the fighters (`combatEnts`), how many are alive, the turn data, the grid, the target lists, loot and experience pools. `CombatBlock` is the battle part of `gGlobals` (reached with `COMBAT_BLOCK`): the combat state bytes, the encounter and the combat actors |
| `CombatEntity.h` | `CombatEntity`, `CombatAIInfo`, `combat_aiscore`, `CombatAI` | One fighter; an AI fighter's extra data (attack mode, path, morale, spells); one scored AI choice; the AI's functions |
| `encounterDat.h` | `EncounterDat` | Which enemies a fight has, its loot, its battlefield, and whether it came from a monster party on the map |
| `substructA.h` | `CombatSubstructA` | The battlefield grid (heights and taken cells) |
| `substructB.h` | `CombatSubstructB` | One target list (who may be targeted, the cursor order, who is chosen) |
| `turn.h` | `CombatTurn` | The round's turn order |
| `CombatGui.h`, `markers.h`, `SpellMarker.h`, `Visuals.h`, `CombatStat.h`, `CombatCamera.h`, `control.h` | | The screen parts: portraits and radar, ground markers, spell marker, spell visuals, damage numbers, camera, controls |

The current **combat state** (what the battle is doing this frame) is a number
in `gGlobals.combatBytes[0]`; the states are the `CombatState_…` values in
`include/globals.h`. `GameCombat.cpp` runs the function for that state, and
`Controls.cpp` decides what each button does in it.

Some words used in the code:
- **Entity**: a character's game data (stats, items, spells); in a battle it
  gets a `CombatEntity`.
- **Actor** (`playerData`): the character's 3D figure on the map, which walks
  and plays animations. A fighter has both.
- **Cell**: one square of the battle grid.
- **Borg files**: the game's asset files (models, scenes, images); spell
  effects and markers are Borg scenes.

## What is still parked

A **parked** function is built from the ROM's own bytes instead of our C++,
because our C++ does not give exactly the same machine code yet. Its C++
attempt stays in the file under a `NOT MATCHING YET` note, and the maintainers' STUCK notes (not in this repository)
lists what was tried. Almost all of them have the right logic: the
difference is which register or stack slot the compiler picks, or how it
fills a branch's delay slot. That points to small differences between our
compiler (GCC 2.95.2) and the one the game was built with, not to wrong code.

No function is parked in this folder any more: all of its roughly 600 functions match.

Tricks that solved many combat functions are written up in
the maintainers' matching notes (not in this repository) and in the maintainers' STUCK notes (not in this repository)'s SOLVED rows: one
shared variable for a repeated call result, a counter set to 0 twice, a shared
`goto` label for common exits, and a barrier where the ROM's shared code starts.
