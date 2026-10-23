# Borg types 1-5: textures, geometry, cameras, lights and models

A 3D model in Aidyn is a **Borg 5** file. It doesn't hold the pictures and
triangles itself: it lists other Borg files by number:
- textures (type 1)
- pieces of geometry (type 2)
- lights (type 4)
- an optional camera (type 3)

When a model is loaded, those files are loaded too.

This page comes from `include/borg/borg1.h` to `borg5.h` and the code that
reads them:
- `src/borg/BorgMain.cpp`: loading and set-up (`InitBorgScene` is the
  model's func_b)
- `src/borg/Anim.cpp`: matrices and drawing

Read [borg-common.md](borg-common.md) first. Offsets are from the start of
each struct; pointer fields hold offsets in the file (see "Offsets become
pointers" there). **(guess)** marks what the code doesn't prove.

## Type 1: texture (`Borg1Data`, data in its own block)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 2 | `type` | pixel format: 0 RGBA16, 1 IA16, 2 CI8, 3 IA8, 4 I8, 5 CI4, 6 IA4, 7 I4, 8 RGBA32 |
| 0x02 | 2 | `flag` | 0x40 detail / 0x80 sharpen (texture LOD modes), 0x100 procedural (the game draws into it), 0x200 moving, 0x20 (render-mode choice) |
| 0x04 | 1 | `Width` | in pixels |
| 0x05 | 1 | `Height` | in pixels |
| 0x06 | 1 | `lods` | number of extra mipmap levels (read signed) |
| 0x07 | 1 | `move` | moving textures: each nibble is the movement in one direction |
| 0x08 | 4 | `dList` | offset, optional |
| 0x0C | 4 | `bmp` | offset of the pixels (all mipmap levels, one after another) |
| 0x10 | 4 | `pallette` | offset, optional (CI formats) |
| 0x14 | 4 | — | always 0 |

Notes:
- **Moving textures** keep two bitmaps: the one shown and the one being
  written (`Borg1Header::bitmapA`/`bitmapB`). `moveBitmap16`/`moveBitmap32`
  scroll one into the other.
- **Procedural textures** get their own copy of the pixels.

## Type 2: geometry (`Borg2Data`, data in its own block)

One piece of a model: vertices and the display lists that draw them.

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `alpha` | float, inverted: 0 opaque, 1 transparent |
| 0x04 | 4 | `dsplistcount` | number of display lists |
| 0x08 | 4 | `scale` | float; the positions are multiplied by it when drawn |
| 0x0C | 12 | `pos` | 3 floats **(guess: not read by the drawing code)** |
| 0x18 | 12 | `rot` | 3 floats, radians **(guess: not read)** |
| 0x24 | 4 | `locator` | only the 4th byte (0x27) is read: this piece's locator number |
| 0x28 | 4 | `hidden` | bit 0: don't draw |
| 0x2C | 4 | `dsplists` | offset of a table of offsets, one per display list |
| 0x30 | 4 | `vertlist` | offset of the vertices (loaded into RSP segment 0xE) |
| 0x34 | 4 | `vertlist2` | offset of a second vertex list (segment 0xA) |
| 0x38 | 4 | `vertcount` | number of vertices; when 0x3C is set, the load replaces it with the address of a RAM copy |
| 0x3C | 4 | `unk0x3c` | offset of a small table (the vertices get copied to RAM when it's present) **(meaning unknown)** |
| 0x40 | 4 | `materials` | offset of one 20-byte material per display list (below) |
| 0x44 | 12 | — | unknown |

**Material** (`Borg2Struct`, 0x14 bytes):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `flags` | how to draw it: back-face culling, lighting, smooth shading, texture filter, Z buffer, texture wrap/mirror, environment mapping (`Borg2StructFlags`) |
| 0x04 | 16 | `tint` | 4 floats: red, green, blue, and (inverted) alpha |

The header adds, for each display list, a 32-command buffer of render
settings. It is built the first time the list is drawn (`setStaticMode`).
For environment-mapped materials, the header also gets two `LookAt`
structs.

## Type 3: camera perspective (`Borg3Data`, follows a 0x10-byte header)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `unk0` | float, always 0 **(only an unused getter/setter reads it)** |
| 0x04 | 4 | `fovy` | float, field of view (always 45) |
| 0x08 | 4 | `nearplane` | float |
| 0x0C | 4 | `farplane` | float |
| 0x10 | 4 | `unk10` | float, always 1 **(unused)** |
| 0x14 | 4 | `aspect` | float, always 4:3 |
| 0x18 | 4 | `viewportP` | pointer, set at run time |
| 0x1C | 4 | `mtx_` | pointer to two projection matrices, set at load |
| 0x20 | 16 | `viewport` | an N64 `Vp` (scale and translation) |

## Type 4: light (`Borg4Data`, follows the 8-byte header)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `unk0` | unknown |
| 0x04 | 12 | `red`, `green`, `blue` | floats, 0 to 1 |
| 0x10 | 4 | `l` | pointer to two N64 `Light`s (one per frame buffer), set at load |
| 0x14 | 4 | — | unknown **(garbage bytes?)** |

The light's direction is not in the file. It comes from a model part (a
transform), every frame.

## Type 5: model (`Borg5Data`, follows a 0x10-byte header)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `transformCount` | number of parts |
| 0x04 | 4 | `borg4Count` | number of lights |
| 0x08 | 4 | `borg2Count` | number of geometry pieces |
| 0x0C | 4 | `borg1Count` | number of textures |
| 0x10 | 4 | `aniTextureCount` | animated textures (not supported: the game crashes with a message if one is used) |
| 0x14 | 4 | `instructionCount` | length of the draw program |
| 0x18 | 4 | `transforms` | offset of the parts (0x40 bytes each, below) |
| 0x1C | 4 | — | unused |
| 0x20 | 4 | `unused20` | offset, never read |
| 0x24 | 4 | `borg3` | camera file number, or -1 |
| 0x28 | 4 | `borg4` | offset of a list of light file numbers |
| 0x2C | 4 | `borg2` | offset of a list of geometry file numbers |
| 0x30 | 4 | `borg1` | offset of a list of texture file numbers |
| 0x34 | 4 | `aniTextures` | offset (0x18-byte entries, unused) |
| 0x38 | 4 | `instructions` | offset of the draw program (below) |
| 0x3C | 4 | `ParticleDat` | offset of the particle emitters (0xC0 bytes each) |
| 0x40 | 4 | `ParticleCount` | number of particle emitters |

**Part** (`Borg5Transform`, 0x40 bytes):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 2 | `flag` | 0x2: matrix already computed this frame; 0x100: has linked parts to compute; 0x200: billboard (always faces the camera) |
| 0x02 | 1 | `mtxOp` | how to build the matrix: 0 rotate+scale+move, 1 the same around a pivot, 2 rotation by minus the angles, 3 direction only, 4 (see `Borg5Transform_op4`) |
| 0x03 | 1 | `tier` | number of linked (child) parts |
| 0x04 | 4 | `links` | offset of a list of the linked parts' numbers |
| 0x08 | 4 | — | unknown |
| 0x0C | 4 | `matrices` | set at load: the part's matrices (fixed-point and float) |
| 0x10 | 12 | `rot` | 3 floats, degrees |
| 0x1C | 12 | `pos` | 3 floats |
| 0x28 | 12 | `scale` | 3 floats |
| 0x34 | 12 | `pivot` | 3 floats (op 1) |

If the model has a camera, part 0 is the camera.

**The draw program.** It is a list of 16-bit instructions: the high byte is
the command, the low byte its value.

| Command | Meaning |
|---|---|
| 1 | use texture *value* (0xFF: no texture) |
| 2 | compute and load the matrix of part *value* |
| 3 | animated texture (not supported: crashes with a message) |
| 4 | use geometry piece *value* and load its vertices |
| 5 | draw display list *value* of the current geometry piece |

**Loading a model** (`InitBorgScene`):
- replaces the camera, light, geometry and texture numbers with loaded files
- turns each part's link numbers into pointers
- allocates one buffer for:
  - every part's matrices
  - the camera's matrices
  - every light's two `Light`s
  - the RAM vertex copies
  - the `LookAt`s

`BorgAnimLoadScene` then wraps the model in a scene (`SceneData`) for
drawing.
