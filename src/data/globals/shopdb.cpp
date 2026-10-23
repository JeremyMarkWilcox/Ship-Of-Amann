// =============================================================================
// Global variables that used to be defined in shopdb.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game databases. Globals: gShopDBP.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gShopDBP at 0x800E2B60 (ROM 0xE3760)
// =============================================================================

#include "data/shopdb.h"

ShopDB* gShopDBP=NULL;
