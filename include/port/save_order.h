// PORT: the save file's byte order (stage A4 M7). Code: src/port/save_order.cpp.
//
// A save (SaveDatStruct, 7168 bytes) is mostly bytes: the event flags, the minimap and the party's bit stream are
// written byte by byte, and the screenshot is a picture (N64 byte order, like every texture since A3). The rest are
// numbers copied in as raw structs: the header (play time, the party's item IDs), the map position (floats and
// shorts), the voxel chart's entries (a u16 and a u32 each) and the checksum. On the Controller Pak they are in N64
// byte order, so a save is the same bytes as on the N64 and moves between the port and emulators; in memory, where
// the game reads them, they are native.
//
// The checksum (lib/CRC.cpp) is taken over the save's N64 form, as the N64 took it.

#pragma once

struct SaveDatStruct;

// Native <-> N64 byte order, in place (the same swap both ways). At the pak boundary: before writing a save, on a
// copy; right after reading one.
void Port_SaveSwapOrder(SaveDatStruct* save);
// QuestData's checksum calls, over the N64 form of a native save.
void Port_SaveSetChecksum(SaveDatStruct* save);
bool Port_SaveVerifyChecksum(const SaveDatStruct* save);

#include <string>
// In a running game (walking on a map): save it with the game's own code, write the save to the Controller Pak as
// the save menu does (note "CHRONICLES" "Z"), read it back, load it (without moving the player) and save again.
// True if the save read back is the one written and both saves are the same bytes; *report says what happened. The
// note is deleted again afterwards. Test only (src/port/save_roundtrip.cpp): the Linux boot test, M8's script.
bool Port_SaveRoundTrip(std::string* report);
