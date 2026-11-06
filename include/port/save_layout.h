// PORT (stage K1, B01): the save's layout version. Code: src/port/save_layout.cpp.
//
// The N64's save keeps WIL, INT, STR and DEX (base and current) in 5 bits each (SaveBits_StatOther), so a stat
// above 31 wraps on the way back (Sholeh's 35 -> 3: B01). Ours keeps them in 6 bits. Which layout a save has is
// written in a byte the ROM never used, SaveDatStruct::unk0x20[0] (zero in every N64 and pre-K1 save):
//   0  the N64's layout (5-bit stats)      1  ours (6-bit stats)      2  N10: the enhancements' settings follow the
//   screen mode in the bit stream (port/enhance.h Port_EnhanceSaveBits; a 0 or 1 save has none: the new-game choices)
//   3  U29: the wind and the party's spell orders follow them (port/save_extra.h; older: Port_SaveExtraDefaults)
// QuestData::SaveToFile writes the byte (always the newest layout), QuestData::LoadFile reads it before the bit
// stream is read, and the widths in include/save/savefiles.h follow gPortSaveLayout, so the stream's reading code
// (SaveParty, CharStats) is unchanged. The MemoryMaker's copy (include/engine/memaker.h) has the byte at the same
// offset. A newer version than we know is read as the newest we know, with a log line.

#pragma once

#include "typedefs.h"

enum PortSaveLayout : u8 {
    PORT_SAVE_LAYOUT_N64 = 0,   // 5-bit WIL/INT/STR/DEX
    PORT_SAVE_LAYOUT_K1 = 1,    // 6-bit
    PORT_SAVE_LAYOUT_N10 = 2,   // + the enhancements' settings (Q20)
    PORT_SAVE_LAYOUT_U29 = 3,   // + the wind and the party's spell orders (port/save_extra.h)
    PORT_SAVE_LAYOUT_NEWEST = PORT_SAVE_LAYOUT_U29
};

// The layout of the stream being written or read right now (the newest except while an older save is read).
extern u8 gPortSaveLayout;

// The width of WIL/INT/STR/DEX in the current layout (5 or 6): SaveBits_StatOther.
u32 Port_SaveBitsStatOther();

// Write the newest layout's version into a save (or MemoryMaker) record and select it for writing.
void Port_SaveLayoutBegin(void* record);
// Select the layout a record says it has, for reading (logs an old or unknown one). Returns the layout.
u8 Port_SaveLayoutRead(const void* record);
// Back to the newest layout (after a read).
void Port_SaveLayoutEnd();

// (S10, Continue) When a save was made: milliseconds since 1970 in unk0x20[1..8] (little-endian bytes; the pak's
// byte-order swap leaves the u8 array alone), written with the layout byte on every save (the player's, the
// autosaves, the tools'). 0: a save made before S10 (or by the N64), whose age is unknown.
void Port_SaveStampWrite(void* record);
u64 Port_SaveStampRead(const void* record);
