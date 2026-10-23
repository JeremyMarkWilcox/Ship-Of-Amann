# Borg 9: map cell data (collision and map objects)

A **Borg 9** file holds everything about one map cell except its looks:
- the collision triangles,
- a grid of "sections" that says which triangles and objects are where,
- the cell's **voxel objects** (chests, doors, lights, sounds, triggers,
  people, ...).

The 3D models you see are separate Borg files (types 5 and 7). A Borg 9
file refers to them by number.

This page comes from our headers (`include/borg/borg9.h`,
`include/borg/borg9/b9phys.h`, `include/borg/borg9/b9voxel.h`) and from the
code that reads the data:
- `src/borg/CollisionZone.cpp`: loading
- `src/engine/collision/`: collision tests
- `src/world/`: the zone engine and the object code

Anything not proven by that code is marked **(guess)**.

The general Borg file layout (the common header, numbering, compression)
belongs to the Borg system: see [borg-common.md](borg-common.md).

All numbers are big-endian, like everything on the N64. Offsets are in
hexadecimal. Sizes are in bytes.

## How the game uses it

- **Loading.** `loadBorg9(n)` loads Borg file number *n* (see `getBorgItem`
  in `src/borg/BorgMain.cpp`). Then `borg9_func_a` turns the file's stored
  offsets into real pointers (see "Offsets become pointers" below).
- **Setup in the zone engine.** When a cell loads, the zone engine
  (`src/world/ZoneEngine.cpp`) does three things:
  - gives every triangle its material (`attachPhysicsProperties`),
  - decides which objects are active (`VoxelObjects_Activate`),
  - registers the monster parties and the sound objects.
- **Every frame.** The collision code only looks at the sections that a
  moving sphere can reach, and the object code runs the objects in the
  sections near the player.

## The file

The file starts with the common Borg header (8 bytes: `borgHeader`, see [borg-common.md](borg-common.md)). The
game fills it in when the file is loaded. After it comes the **map block**,
`Borg9Data`. Every stored offset is counted from the start of this block.

(guess) The rest of the file (vertices, triangles, sections, objects and
the index lists) follows the map block. The order is not known for sure;
the game only reaches these parts through the offsets.

### Map block (`Borg9Data`, 0x4C bytes)

| Offset | Size | Our name | What it is |
|---|---|---|---|
| 0x00 | 12 | `floatsA` | The corner of the section grid in world units: x, y, z. Only x and z are used. |
| 0x0C | 8 | `floatsB` | The size of one section: x size, z size. |
| 0x14 | 6 | `unk1` | Not read by any code we know. |
| 0x1A | 1 | `byte0x1a` | One bit per neighbouring cell: when this cell is the centre, the neighbours with a set bit are not loaded. |
| 0x1B | 1 | `byte0x1b` | One bit per neighbouring cell, also read by the drawing code (`RenderZones`): whether that neighbour is drawn even when it is out of view (guess). |
| 0x1C | 2 | `shortA` | Grid width: number of sections along x. |
| 0x1E | 2 | `shortB` | Grid depth: number of sections along z. |
| 0x20 | 4 | `unk` | Not read by any code we know. |
| 0x24 | 2 | `borghpys_count` | Number of collision triangles. |
| 0x26 | 2 | `field9_0x26` | Not read by any code we know (guess: the number of vertices). |
| 0x28 | 2 | `voxelObjCount` | Number of voxel objects. |
| 0x2A | 2 | `collideSectionCount` | Number of sections (should be width x depth). |
| 0x2C | 4 | `collideCount` | Offset of the **triangle index list** (u16 values). The sections point into it. The name in our header is misleading: it is a list, not a count. |
| 0x30 | 4 | `someint` | Offset of a second shared list (the sections' `unk4` points into it). No code reads it. |
| 0x34 | 4 | `lightCount` | Offset of the **object index list** (u16 values). The sections point into it. Also misnamed: it is a list. |
| 0x38 | 4 | `verts` | Offset of the vertex list (x, y, z floats, 12 bytes each). |
| 0x3C | 4 | `phys_pointer` | Offset of the triangle list (`borg9_phys`, 0x20 bytes each). |
| 0x40 | 4 | `someInt_2` | An offset that is turned into a pointer, but no code reads it. |
| 0x44 | 4 | `voxelObjs` | Offset of the voxel object list (0x6C bytes each). |
| 0x48 | 4 | `collideSections` | Offset of the section list (`CollideSection`, 0x14 bytes each). |

### Offsets become pointers

`borg9_func_a` turns each offset in the table above into a pointer by
adding the start of the map block. After that, two more kinds of offsets
are fixed:
- **Triangles:** each triangle's three vertex offsets are counted from the
  start of the vertex list.
- **Sections:** each section's list offsets are counted from the start of
  their shared list (triangle index list, second list, object index list).

So the file holds no real addresses. That is how one file can be loaded
anywhere in memory.

## The section grid

The cell is divided into `shortA` x `shortB` square sections:
- **Which section a point is in:** (x - corner x) / section x size, and
  (z - corner z) / section z size (`GetPosCell`).
- **Its number in the section list:** x + z x width (`GetVoxelOffset`,
  `getCollideSection`).

A moving object only needs the sections within reach of its path
(`GetMoveCellRange`, `GetSphereCells`). The sections let the game test a
few triangles instead of all of them.

### Section (`CollideSection`, 0x14 bytes)

| Offset | Size | Our name | What it is |
|---|---|---|---|
| 0x00 | 4 | `collideIndecies` | Offset (in the triangle index list) of this section's triangle numbers. |
| 0x04 | 4 | `unk4` | Offset in the second list; never read. |
| 0x08 | 4 | `voxelIndecies` | Offset (in the object index list) of this section's object numbers. |
| 0x0C | 2 | `collideCount` | How many triangle numbers. |
| 0x0E | 2 | `field4_0xe` | Not read (guess: the count for the second list). |
| 0x10 | 2 | `voxelSceneCount` | How many object numbers. The scene drawing, the lights and the object checks all walk this list. |
| 0x12 | 2 | `field7_0x12` | Padding (guess). |

## Collision triangles (`borg9_phys`, 0x20 bytes)

| Offset | Size | Our name | What it is |
|---|---|---|---|
| 0x00 | 12 | `verts[3]` | The three corners: offsets in the vertex list (pointers after loading). |
| 0x0C | 12 | `normal` | The direction the triangle faces (x, y, z floats). Collision ignores a triangle when the movement goes the same way as its normal. |
| 0x18 | 4 | `physProp` | Material number. At load it is replaced by a pointer to the game's material table (`EnvProps`), which holds friction, bounce and the callbacks. |
| 0x1C | 2 | `flags` | Triangle flags (`Borg9PhysFlags`), for example "re-compute the normal" (0x100), "use the default trigger callback" (0x1000), "no extra thickness" (0x2000). Bits 0x04-0x80 mark edges and corners for the sphere tests. |
| 0x1E | 2 | `GroundType` | Ground kind and trigger group (`Borg9GroundFlags`), see below. |

**Ground type.** The top four bits (0xF000) say what kind of triangle it is.
At load time (`attachPhysicsProperties`) the field is rebuilt:
- **0:** a plain triangle.
- **0x2000:** part of a trigger area (teleport, camera or dialogue object).
- **0x1000:** can be switched by a trigger object (see "Triggers" below).
- **0x4000:** only there with the Expansion Pak. Without it, the triangle
  is turned off.

After loading:
- the low 5 bits are the material's kind (from `physProp`),
- bits 5-11 hold a 7-bit group number (from the file's low bits),
- the top bits stay.

(guess) The low 5 bits choose the surface type for things like footstep
sounds.

## Voxel objects (`voxelObject`, 0x6C bytes)

Every object has a 0x28-byte header followed by 0x44 bytes of data. What
the data means depends on the object's type. Objects can link to up to two
other objects by number (for example a teleporter to its reference points).

### Object header (`voxelHeader`, 0x28 bytes)

| Offset | Size | Our name | What it is |
|---|---|---|---|
| 0x00 | 12 | `pos` | Position (x, y, z floats). |
| 0x0C | 4 | `size` | Radius: how close the player must be. |
| 0x10 | 4 | `timestamp` | Set at run time (when it was last used). |
| 0x14 | 2 | `Bitfeild` | Flags (`VoxelFllags`), see below. |
| 0x16 | 2 | `type` | Object type (`Vobject`), see below. |
| 0x18 | 4 | `LinkID[2]` | Numbers of up to two linked objects (0xFFFF: none). |
| 0x1C | 2 | `flagA` | Event flag numbers that control the object (their meaning depends on the type). |
| 0x1E | 2 | `flagB` | |
| 0x20 | 2 | `flagC` | The event flag that can flip the object's visibility (with flag 0x80). |
| 0x22 | 2 | - | Padding. |
| 0x24 | 4 | `ptr0x24` | Set at run time; only dynamic lights use it. |

Flags in `Bitfeild`:
- 0x20: only without the Expansion Pak
- 0x40: only with it
- 0x80: visibility flipped by event flag `flagC`
- 0x200: used
- 0x2000: touching it uses it
- 0x8000: active

The other bits are not understood yet.

### Object types and their data

| Type | Name | Data (0x44 bytes) |
|---|---|---|
| 0 | Scene | Up to three models (`borgArray`: draw distance, Borg 5 or Borg 7 number), rotation, scale, tint colour, model count, flags (Borg 7 instead of Borg 5, tint, full bright). |
| 1 | Container | A chest, bag, box, barrel or a herb, spice or gem patch: open and explode event flags, trap level (0xFF: none), loot category, loot type, lock level, gold, a fixed item, and 7 loot slots filled at run time. |
| 2 | Light | Three colours, light type (still, alternating, sine, random flicker), blend values. |
| 3 | Audio | A sound (Borg 12 number), pan, volume, random repeat times, flags (repeat, no fade, no pan, music). The rest is filled at run time. |
| 4 | Wander node | A point that wanderers walk between: start position, radius, randomness, timer, flags, sibling nodes. |
| 5 | Monster party | Up to 8 enemy entries (enemy id, min, max), the party's leader, loot, size limits, wander node, flags, and a dialogue (Borg 13 number). |
| 6 | Reference point | A named place used by other objects (teleport targets, camera aims, script positions). |
| 7 | Teleporter | Doors, ladders, portals: the target map (region, cell x, cell y), target reference points for position and camera, trap, lock and secret-door values, a name. |
| 8 | Camera | A camera change when the player enters: aim reference point, camera flags (cut, pan, sine move, copy position or aim), three vectors. |
| 9 | Dialogue | A dialogue or script (Borg 13 number), a map position, a reference point, a name. |
| 10 | Trigger | Does something when used: set an event flag, change a linked object's animation, or switch the trigger triangles of one group (the 7-bit number in the ground type) by changing their flags. |
| 11 | Save point | Never used (you can save anywhere). |
| 12 | Code | One in a corner of each cell, usually empty (guess: an editor marker). |

The exact field layouts are in `include/borg/borg9/b9voxel.h` (one struct
per type: `Scene_obj_dat`, `container_Dat`, `light_dat`, `audio_obj_dat`,
`wandernode_dat`, `monsterparty_dat`, `referencepoint_dat`,
`teleport_dat`, `voxelCamera`, `dialoug_dat`, `Trigger_dat`).

## Open questions

- What the never-read fields hold: `unk1`, `unk`, `field9_0x26`, the second
  shared list (`someint` / section `unk4`), and `someInt_2`.
- The order of the parts after the map block.
- The exact meaning of the ground type's low 5 bits, and of several object
  flags.
- How `byte0x1b` is really used by `RenderZones` (that function is still
  parked).
