// INCLUDE_ROM and PARKED_ATTEMPT: how a function that is not matching yet is taken from the ROM (see MATCHING_TIPS.md).

#pragma once

// Parked functions (none are parked now): a finished file may keep a function that doesn't match
// yet as the ROM's own bytes, so the rest of the file (our C++) can be built into the ROM now.
// Write it where the function's C++ would be, with the mangled name, ROM offset and size in bytes:
//     INCLUDE_ROM("TransferGear__10SaveEntityP9CharSheetT1Uc", 0x18D40, 0x104);
// scripts/parked_rom.py makes parked/<name>.s from the ROM at build time (never in git).
// Keep your best C++ attempt next to it in an `#if 0` block marked NOT MATCHING YET.
// ONLY for functions that use no constants (.rodata: floats, strings, jump tables).
// (.previous: the included file switches to .text; go back to the section GCC thinks it is in,
// or the next PARKED_ATTEMPT function after a parked one lands in .text.)
#define INCLUDE_ROM(sym, rom, size) __asm__(".include \"parked/" sym ".s\"\n\t.previous")

// Functions WITH constants: keep the C++ attempt compiled (so the file's constants stay in
// order) and put this comment line right above it, with the same three values:
//     // PARKED: TransferGear__10SaveEntityP9CharSheetT1Uc 0x18D40 0x104
// scripts/parked_patch.py then puts the ROM's bytes in place of that function's code in the
// object. The C++ attempt must compile to the same size as the ROM function.

// Functions WITH constants whose C++ attempt is a DIFFERENT size (free functions only): the
// code comes from the ROM (INCLUDE_ROM), and the attempt is compiled under another name into a
// section the link drops, so the file's constants stay in order. scripts/attempt_rodata.py fills
// jump-table words that point into the attempt with the ROM's values.
//     INCLUDE_ROM("dialoug_func__FUs", 0x<ROM offset>, 0x<size>);   (the function's real values)
//     // NOT MATCHING YET (regs): ...
//     #define dialoug_func dialoug_func_attempt
//     PARKED_ATTEMPT u8 dialoug_func(u16 x) { ... }
//     #undef dialoug_func
#define PARKED_ATTEMPT __attribute__((section(".text.attempt")))
