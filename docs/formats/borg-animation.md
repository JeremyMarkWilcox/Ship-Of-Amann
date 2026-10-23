# Borg types 6 and 7: animations and animated objects

- A **Borg 6** file is one animation. It changes values over time: the
  rotation, position or scale of a model's parts, a material's tint, or any
  float in another Borg file.
- A **Borg 7** file is an animated object, such as a character or a monster.
  It has a set of animations (Borg 6 files) and rules for which animation
  may follow which.

This page comes from `include/borg/borg6.h`, `borg7.h` and the code that
reads them:
- `src/borg/BorgMain.cpp` (`borg6_func_a/b`, `borg7_func_a/b`)
- `src/borg/Anim.cpp` (`ConnectBorg6ToScene`, `AdvanceTrack`, `ApplyTrack`,
  `Borg7_TickAnimation`, `takeBranch`)

Read [borg-common.md](borg-common.md) first. **(guess)** marks what the code
doesn't prove.

## Type 6: animation (`Borg6Data`, data in its own block)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 4 | `borg5` | the model (Borg 5 file number) this animation was made for |
| 0x4 | 4 | `struct1Count` | number of tracks |
| 0x8 | 4 | `struct1` | offset of the tracks (0x18 bytes each) |
| 0xC | 4 | `aniLength` | length in frames (ticks) |

**Track** (`Borg6Struct1`, 0x18 bytes). One track animates one thing.

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `borgInd` | for types 0, 2, 3: the Borg file number of the target file |
| 0x04 | 4 | `type` | what `target` means: 0 an offset into the data of Borg file `borgInd`; 1 the number of a part of the scene's model; 2 the number of a material of Borg 2 file `borgInd` (its tint); 3 the file itself **(guess: unused)** |
| 0x08 | 4 | `target` | see `type` |
| 0x0C | 4 | `channelMask` | which values the track animates, one bit each (for a model part: 3 rotation, 3 position, 3 scale) |
| 0x10 | 4 | `struct2Count` | number of channels |
| 0x14 | 4 | `struct2` | offset of the channels (0x10 bytes each) |

**Channel** (`Borg6Struct2`, 0x10 bytes). One channel is one animated
number.

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 2 | `lastFrame` | the frame of the channel's last key (read signed) |
| 0x2 | 2 | — | unknown |
| 0x4 | 4 | `struct3` | offset of the key frames (8 bytes each) |
| 0x8 | 4 | `loopType` | what happens at the last frame (types 0 to 2; all three restart the channel in the retail game) |
| 0xC | 4 | — | unknown |

**Key frame** (`Borg6Struct3`, 8 bytes):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 2 | `frame` | the frame this key starts at |
| 0x2 | 2 | `mask` | which of up to 4 values the key gives (bit 0 = value 0, ...; read signed) |
| 0x4 | 4 | `values` | offset of the values (floats, only the ones in `mask`) |

The keys of a channel follow each other until the one whose `frame` is the
channel's `lastFrame`.

### How playing works

At load (`borg6_func_b`), every channel gets 4 floats of playback state:
the value, and three "per tick" numbers **(probably speed, acceleration and
its change)**. On each tick (`AdvanceTrack`):
- when the channel reaches the next key, the key's values are copied in
  (missing ones become 0)
- otherwise the per-tick numbers are added: speed to value, acceleration to
  speed, and so on (mask bits 1-3 say which)

`ApplyTrack` then writes the channel values into the target, weighted by
the animation's `weight` (always 1.0).

`ConnectBorg6ToScene` resolves every track's target once, when the
animation is attached to a scene.

## Type 7: animated object (`Borg7Data`, follows the header)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 4 | `transformIndex` | the model part whose position is the object's position (used for walking) |
| 0x4 | 4 | `subCount` | number of animation sets |
| 0x8 | 4 | `firstSet` | the set to start with |
| 0xC | 12 each | `sub[]` | the animation sets (below) |

**Animation set** (`Borg7Struct1`, 12 bytes):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 4 | `borg6` | the animation (Borg 6 file number) |
| 0x4 | 2 | `flag` | 0x2: don't attach the animation when ticking normally **(guess at the meaning)** |
| 0x6 | 2 | `subSubCount` | number of branches (read signed) |
| 0x8 | 4 | `p` | offset of the branches (4 bytes each) |

**Branch** (`Borg7Struct2`, 4 bytes). A branch says which animation may
come next:

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 1 | `ani` | the animation number this branch is for (0xFF: any) |
| 0x1 | 1 | `weight` | chance in percent |
| 0x2 | 1 | `flag` | bit 0: this branch may interrupt the playing animation |
| 0x3 | 1 | `toSet` | the set to go to (signed) |

### How playing works

`Borg7_TickAnimation` runs every tick. When the current animation ends, it
takes a branch from the current set:
- it rolls a number from 0 to 99 and goes through the branches for the
  current animation number (or 0xFF), counting their weights down
- the first branch that takes the roll below 1 wins (`takeBranch` loads the
  new set's animation)
- if none wins, the animation restarts

When the game asks for another animation, branches with flag bit 0 may
interrupt the current one.

The last Borg 6 files used are kept loaded (`aniChache`: up to 3; the game uses 1 during battles without the Expansion Pak). After each tick,
the object's movement (`moved`, from the part `transformIndex`) is what
moves the character on the map.
