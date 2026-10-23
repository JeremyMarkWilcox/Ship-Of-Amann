// =============================================================================
// Data of src/ui/menus/DollEquipMenu.cpp (the equipment doll)
//
// build_rom.sh can't place a file's .data yet, so DollEquipMenu.cpp only
// declares it. Move it back into DollEquipMenu.cpp once it can. This file is
// not built yet. (Rev 1 address 0x800DEAB0; the symbol file calls it
// cheatStrings.)
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   gItemSlotBorg8Indecies at 0x800DEAB0 (ROM 0xDF6B0)
// =============================================================================

#include "globals.h"
#include "borg/Borgindecies.h"

// The picture of each empty equipment slot, in slot order.
u32 gItemSlotBorg8Indecies[15] = {
    BORG8_IconSlotSword, BORG8_IconSlotGlove, BORG8_IconSlotRing1,
    BORG8_IconSlotHelmet, BORG8_IconSlotAmulet, BORG8_IconSlotCloak,
    BORG8_IconSlotChest, BORG8_IconSlotBelt, BORG8_IconSlotBoot,
    BORG8_IconSlotShield, BORG8_IconSlotStaff, BORG8_IconSlotRing2,
    BORG8_IconSlotScroll1, BORG8_IconSlotScroll2, BORG8_IconSlotScroll3};
