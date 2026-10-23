# Borg files: what all types share

"Borg" is the game's name for its asset files (textures, models,
animations, pictures, maps, sounds, music, dialogue). This page explains
what every Borg file has in common. The type pages are listed at the end.

This page comes from our headers (`include/borg/borgHead.h`, `n64Borg.h`)
and the loader (`getBorgItem`, `SetBorgListing` and `decompressBorg` in
`src/borg/BorgMain.cpp`). Anything not proven by that code is marked
**(guess)**.

All numbers are big-endian, like everything on the N64. Offsets are in
hexadecimal. Sizes are in bytes.

## Where the files are

The cartridge ROM holds two blocks:
- the **listing table**, one entry per file,
- the **file block**, which holds the files themselves.

At start-up the game calls `SetBorgListing(listing, files)` with the ROM
position of each. (The code that calls it is not decompiled yet.)

### The listing table

The table starts with an 8-byte header: the first 4 bytes are the number of
files, and the next 4 bytes are unused **(guess)**. Then comes one 16-byte
entry per file (`BorgListing`). A file's number (its **index**) is its
position in this table.

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 2 | `Type` | the Borg type, 0 to 14 (signed) |
| 0x2 | 2 | `Compression` | 0 none, 1 LZ01x, 2 LZB (see below) |
| 0x4 | 4 | `compressed` | size of the file in the ROM |
| 0x8 | 4 | `uncompressed` | size after unpacking |
| 0xC | 4 | `Offset` | where the file starts, counted from the start of the file block |

`include/borg/Borgindecies.h` has names for many file numbers.

### Compression

| Value | Name | Used for | Code |
|---|---|---|---|
| 0 | none | the file is copied as it is | — |
| 1 | LZ01x (LZO) | text tables, some files | `src/lib/LZ01.cpp` |
| 2 | LZB (NRV2B) | most Borg files | `src/lib/LZB.cpp` |

## Loading a file

`getBorgItem(index)` loads file *index*:

1. It reads the file's listing entry.
2. It makes a **header** in RAM (`borgHeader` and its type's extra fields).
   It unpacks the file either **into a separate block** or **right after the
   header**, depending on the type (table below).
3. It calls the type's **func_a**, which turns the offsets stored in the
   file into real pointers.
4. It calls the type's **func_b**, which fills the header in and loads any
   other files this one needs.

Every header starts with the same 8 bytes:

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 4 | `index` | the file number, or -1 for a private copy |
| 0x4 | 4 | `unk` | always set to 0 by the loader |

### Where the data goes, per type

| Types | Data is... | So the file starts with... |
|---|---|---|
| 0, 1, 2, 6, 11, 12, 13, 14 | in its own block; the header keeps a pointer to it | the type's data struct (e.g. `Borg1Data`) |
| 3, 4, 5, 7, 8, 9, 10 | right after the header (header size: `gBorgHeaderSizes[type]`) | the struct that follows the header fields (e.g. `Borg5Data` inside `Borg5Header`) |

### Offsets become pointers

Inside a file, every pointer field holds an **offset**. The offset is counted
from the start of the type's data struct, which is the start of the file. Its
func_a adds the address of that start. Some fields hold **file numbers**
instead, and func_b (or the code that uses the file) replaces them with
loaded files. Examples:
- a model's lists of textures, geometry and lights,
- the instruments of a piece of music.

### Shared files and private copies

- **Shared:** normally a file is shared. A second load only counts up a user
  counter (`gBorgBytes[index]`) and returns the same data.
- **Private copy:** calling `setBorgFlag()` before the load makes a private
  copy instead (index -1). The game does that for files it changes, like
  pictures, procedural textures and particles.
- **Freeing:** each type has a free function. For a shared file it only
  counts down (`dec_borg_count`). The data is freed when the last user lets
  go.
- **Bookkeeping:** `borg_mem[type]` and `borg_count[type]` keep the memory
  used and the number of loads per type.

## The types

| Type | What | Page |
|---|---|---|
| 0 | unused ("GEN") | — |
| 1 | texture | [borg-models.md](borg-models.md) |
| 2 | geometry (vertices, display lists, materials) | [borg-models.md](borg-models.md) |
| 3 | camera perspective | [borg-models.md](borg-models.md) |
| 4 | light | [borg-models.md](borg-models.md) |
| 5 | model ("scene") | [borg-models.md](borg-models.md) |
| 6 | animation | [borg-animation.md](borg-animation.md) |
| 7 | animated object (actor model) | [borg-animation.md](borg-animation.md) |
| 8 | 2D picture | [borg8-image.md](borg8-image.md) |
| 9 | map cell (collision and objects) | [borg9-map.md](borg9-map.md) |
| 10 | collision material: no pointers, no extra data; unused by the game | — |
| 11 | sound sample | [borg-audio.md](borg-audio.md) |
| 12 | music | [borg-audio.md](borg-audio.md) |
| 13 | dialogue script | [borg13-dialogue.md](borg13-dialogue.md) |
| 14 | "game states": two offsets at data 0x8 and 0xC; unused by the game | — |
