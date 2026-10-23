// INCLUDE_ROM and PARKED_ATTEMPT: how the N64 build took a not-yet-matching function from the ROM.

#pragma once

// PORT: parking was an N64-build tool (see legacy/n64/BUILD.md). A finished file could keep a
// function that didn't match yet as the ROM's own bytes, so the rest of the file could be built
// into the ROM:
//     INCLUDE_ROM("TransferGear__10SaveEntityP9CharSheetT1Uc", 0x18D40, 0x104);
// with the best C++ attempt next to it (in `#if 0` marked NOT MATCHING YET, as a
// `// PARKED: <symbol> <ROM offset> <size>` function, or compiled under another name with
// PARKED_ATTEMPT into a section the link dropped). No function is parked any more, and on PC
// both macros expand to nothing.
#define INCLUDE_ROM(sym, rom, size)
#define PARKED_ATTEMPT
