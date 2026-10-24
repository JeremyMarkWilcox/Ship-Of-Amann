// PORT (A3 D5): records the game copies straight from the ROM into its own structs.
//
// The N64 read these tables with ROMCOPYS and used them as they came: big-endian numbers, 32-bit offsets.
// On PC the numbers must be swapped, and a struct that holds a pointer is bigger than the record in the ROM.
// Each table is converted right after it is copied, in the function that loads it:
//   - byte-only records need nothing (the eight databases build their 16-bit fields from bytes themselves,
//     and the journal and theatre titles are read byte by byte);
//   - tables of plain u16 are swapped in place (string table sizes, cinematic captions, camp ambushes);
//   - the event flag table and the audio key table hold offsets, so they are rebuilt in their PC layout
//     by the two converters below.

#pragma once

#include <cstddef>
#include "typedefs.h"

struct GameStateFunnel;
struct audiokey_struct;

// A big-endian u16 as read into memory, in the PC's byte order.
inline u16 Port_Swap16(u16 v) {
    return (u16)((v >> 8) | (v << 8));
}

// A big-endian u32 as read into memory, in the PC's byte order.
inline u32 Port_Swap32(u32 v) {
    return (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24);
}

// Swap `count` u16 values in place.
void Port_Swap16Array(u16* values, size_t count);

// Big-endian reads from a byte buffer.
u16 Port_ReadBe16(const u8* p);
u32 Port_ReadBe32(const u8* p);

// The event flag table (ROM gamestatefunnel, `size` bytes, as copied from the ROM) into `out`, a full PC
// GameStateFunnel. Its two offsets stay offsets (setGSF_pointers turns them into pointers, as before),
// moved to where those arrays are in the PC struct. CRASHes if the table does not have the expected shape.
void Port_ConvertGameStateFunnel(GameStateFunnel* out, const u8* n64, size_t size);

// The audio key table (ROM audiokey, `size` bytes) into `out`, a full PC audiokey_struct. Its three offsets
// stay offsets (load_audiokey turns them into pointers), moved to the PC struct's arrays.
void Port_ConvertAudiokey(audiokey_struct* out, const u8* n64, size_t size);
