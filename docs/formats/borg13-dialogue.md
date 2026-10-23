# Borg type 13: dialogue scripts

A **Borg 13** file is one conversation, or one scripted scene. It holds:
- a list of script lines ("commands"),
- the actors taking part,
- the text.

This page comes from `include/borg/borg13.h` and `src/borg/Dialog.cpp`
(loading). The code that runs the scripts is in `src/dialogue/`: see its
README, which describes the script behaviour in more detail. Read
[borg-common.md](borg-common.md) first. **(guess)** marks what the code
doesn't prove.

## Layout (`Borg13Data`, data in its own block)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `commands_pointer` | offset of the script lines (0x38 bytes each) |
| 0x04 | 4 | `actors` | offset of the actor table: 4 u16 per actor |
| 0x08 | 4 | `text` | offset of the text |
| 0x0C | 2 | `ID` | the dialogue's number **(guess)** |
| 0x0E | 2 | `flag` | unknown |
| 0x10 | 2 | `baseTextSize` | **(guess: size of the text)** |
| 0x12 | 1 | `CmdCount` | number of script lines |
| 0x13 | 1 | `ActorCount` | number of actors |
| 0x14 | 1 | `start_func` | **(guess: the first line or start mode)** |
| 0x15 | 1 | `libraryType` | unknown |
| 0x16 | 2 | — | padding |

When the file is loaded, the three offsets become pointers. The header also
gets a table with one word per actor, filled in later by the dialogue code.

## A script line (`borg13command`, 0x38 bytes)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 8 x 4 | `ops[4]` | up to 4 commands (below) |
| 0x20 | 2 | `text_marker` | where this line's text is (signed) |
| 0x22 | 2 | — | unknown |
| 0x24 | 2 | `minValue` | a line under a "check" line is picked when the check's value is between minValue... |
| 0x26 | 2 | `maxValue` | ...and maxValue (65000: no upper limit) |
| 0x28 | 8 | `children` | the lines that can follow this one (0xFF: no more) |
| 0x30 | 1 | — | unknown |
| 0x31 | 1 | `bitmask` | bits 0-2: the line type; 0x80: already shown |
| 0x32 | 6 | — | unknown |

**Command** (`Borg13Op`, 8 bytes):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 2 | `val` | the command's value (an actor, a flag, an item, a reference point...) |
| 0x2 | 1 | `com` | the command number (`B13_Commands` in borg13.h) |
| 0x3 | 1 | — | unknown (padding?) |
| 0x4 | 4 | — | unused |

The commands cover:
- **camera moves:** cut, pan, follow an actor
- **actors:** create, walk, run, face
- **checks:** event flags, party members, items, stats and skills, gold
- **game state:** set or clear event flags, give or take gold and items, add
  or remove party members
- **other:** start a shop, a battle or training, play a sound, heal at camp,
  end the dialogue

The comments in `borg13.h` describe each command.
