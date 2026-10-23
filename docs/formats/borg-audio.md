# Borg types 11 and 12: sound samples and music

- A **Borg 11** file is one sound sample (a recorded sound).
- A **Borg 12** file is one piece of music. It plays Borg 11 samples as
  its instruments.

This page comes from `include/borg/borg11.h`, `borg12.h`, `include/audio/SFX.h`
and the loaders:
- `src/borg/Sample.cpp`
- `src/borg/DCMModule.cpp`

The music player itself is in `src/audio/` (see its README). Read
[borg-common.md](borg-common.md) first. **(guess)** marks what the code
doesn't prove.

## Type 11: sound sample (`Borg11Data`, data in its own block)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 4 | `flag` | 0x10 always set; 0x4: 8-bit samples; 0x8: 16-bit big-endian samples |
| 0x4 | 4 | `len` | length of the wave data in bytes |
| 0x8 | 4 | `samples` | number of samples |
| 0xC | 4 | `wav` | offset of the wave data (PCM, mono) |

## Type 12: music (`Borg12Data`, data in its own block)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x00 | 4 | `instruments` | offset of a list of Borg 11 file numbers, one per instrument |
| 0x04 | 4 | — | unknown |
| 0x08 | 4 | `channelCount` | number of channels |
| 0x0C | 4 | `instrument_count` | number of instruments |
| 0x10 | 4 | `dataSize` | size of the channel data |
| 0x14 | 4 | `byteIndex` | **(guess: a start position in the channel data)** |
| 0x18 | 4 | `ptr0x18` | offset of one 16-byte entry per instrument (below) |
| 0x1C | 4 | `channelDat` | offset of the channel data (the notes; read by the music player) |

**Instrument entry** (`dcmStruct2`, 16 bytes):

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0x0 | 4 | `instrumentDat` | set at load: the instrument's `Borg11Data` |
| 0x4 | 4 | `sampleStart` | **(guess: loop start)** |
| 0x8 | 4 | `sampleEnd` | **(guess: loop end)** |
| 0xC | 4 | `loops` | only the last byte is used: the loop count (usually 0xFF) |

When a piece of music is loaded (`borg12_func_a`):
- its three offsets become pointers
- every instrument number is replaced by the loaded Borg 11 file

Freeing the music frees its instruments too.
