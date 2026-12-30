// PORT (stage U6): fixes to the game's data tables, made right after Port_FillData copies them from the ROM.
// Code: src/port/data_patch.cpp. Each fix checks the ROM's value first and leaves a table that doesn't hold it alone.

#pragma once

#include "typedefs.h"

// Apply the fixes. Returns how many values it changed.
int Port_PatchData();

// Fix armor or shield record `armor` (loaded by ArmorDB::Load) if it's one the port changes. Takes an ArmorRam*.
struct ArmorRam;
void Port_PatchArmor(ArmorRam* armor);
// The same for weapon record `weapon` (WeaponDB::Load, after the range is scaled).
struct WeaponRam;
void Port_PatchWeapon(WeaponRam* weapon);

// Fix item `id`'s name (21 bytes, loaded by ItemDB::LoadItem) if it's one the sweep found wrong.
void Port_PatchItemName(u16 id, char* name);

// Fix texts of a description table loaded by RomString::Load (`romAddr` names the table; `count` strings). A fix that
// fits is written over the ROM's text; a longer one replaces the string's pointer (never string 0's: RomString::Free
// frees the table through it).
void Port_PatchRomStrings(const void* romAddr, char** strings, u32 count);

// Turn the text fixes off (the data check's walk of the ROM's raw tables) or on (the default).
void Port_RomStringFixes(bool on);
