# Save system (`src/save/`)

How Aidyn Chronicles stores a game. A save file lives on the **Controller
Pak** (the N64's memory card), which holds very little, so the game packs
everything as tightly as it can, bit by bit. The menus that save and load,
and the Controller Pak checks, are in `contpak/`.

All files here match the Rev 1 ROM byte for byte, except the few functions
listed under "Still parked" at the end.

## The bit stream (`SaveFile.cpp`)

The heart of the system. A `SaveFile` (`include/save/savefiles.h`) is a
cursor into a byte buffer:

- `dat`: the buffer
- `pos`: the position of the next bit, counted in **bits**, not bytes

`SaveParty::SaveBits(file, value, n)` writes the lowest `n` bits of `value`
and moves `pos` on by `n`; `SaveParty::LoadBits(file, n)` reads them back. So a skill level that
never goes above 10 takes 4 bits, not a byte. The sizes used for each kind
of value are the `SaveBits_...` defines in `savefiles.h`, for example:

| Value | Bits |
|---|---|
| a yes/no flag | 1 (`SaveBits_Bool`) |
| a skill or spell level | 4 (`SaveBits_Nibble`) |
| an item ID | 13 (`SaveBits_ItemID`) |
| experience | 24 (`SaveBits_Experience`) |

Reading must use exactly the same sizes in the same order as writing.

## What goes into a save

| File | What it saves |
|---|---|
| `QuestData.cpp` | the whole game: calls the others, then adds weather, sound volumes, screen mode, map position, minimap, voxel chart, play time, a small screenshot for the load menu, and a CRC to check the file |
| `SaveParty.cpp` | each party member: experience, stats, skills, equipment, spell book, spell and potion effects (and Alaron's name). An empty slot still takes the same number of bits, so every record has the same size |
| `SaveEntity.cpp` | characters who are not in the party right now (`gSaveEntity`, 9 slots: 0-3 mirror the party, 4-8 are Abrecan, Arturo, Becan, Godric and Keelin), so they come back unchanged when they rejoin |
| `GameStateFile.cpp` | the story's event flags, one bit each |

### The save file's layout (`SaveDatStruct`)

The parts of one save, in order:

| Part | Size |
|---|---|
| `headerDat` (`SavePartyHeader`) | the file header (with the play time) |
| `mapDat` (`mapFloatDat`) | where the player and the camera are on the map |
| `flags` | 640 bytes: the event flags (`GameStateFile.cpp`) |
| `screenshot` | 4096 bytes: the picture shown in the load menu |
| `minimap` | 64 bytes |
| `gameState` | 1984 bytes: the party, inventory and settings (`QuestData::Save`, through the bit stream) |
| `voxelChart` | 256 bytes; the last 4 are the checksum |

`SaveDatPointers` holds a pointer to each part of a loaded file.

## The Controller Pak (`contpak/`)

| File | What it is |
|---|---|
| `ContPakInit.cpp` | the checks before the title screen: is a pak there, is it readable, is there a save of this game or room for one? Each problem opens a message box ("continue without saving", "repair", ...) |
| `ContPakData.cpp` | `WidgetContPakData`, the save/load menu (`...Save` and `...Load` versions). A small state machine: one step per frame |
| `ContPakSliders.cpp` | the save slots shown as panels that slide left and right: a used slot shows its screenshot, name, time played and portraits |
| `ContPakWidget.cpp` | the Controller Pak message boxes, and the Controller Pak manager (lists all files on the pak and can delete them) |

The sliding list itself is the widget `WidgetMenuChild` in
`src/ui/widgets/WidgetMenuChild.cpp`.

### The save/load menu's steps (`OtherState` in `ContPakData.cpp`)

| State | What happens |
|---|---|
| 0 | test the Controller Pak |
| 1 | a pak error: show what went wrong |
| 2 | show "Reading from Controller Pak" for a moment, then start reading |
| 3 | read the save files |
| 4 | the save files are shown, waiting for the player (or the pak manager is open) |
| 5 | done: run the "done" function and close |
| 6 | cancelled: close and run the "cancel" function |
| 8 | the controller was pulled out: wait for it |
| 9 | show "Saving..." |
| 10 | after a short wait, write the save |
| 11 | after another wait, close "Saving..." |

## Still parked

These functions are built from the ROM's own bytes for now (see
the maintainers' STUCK notes (not in this repository) for what was tried):

- `QuestData::TakeSnapshot` (the load menu's screenshot)
- `check_controller_filestate` (`ContPakInit.cpp`)
- `ContPakWidget::LoadWindow`
