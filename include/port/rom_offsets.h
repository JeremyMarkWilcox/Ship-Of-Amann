// PORT: ROM offsets of the cartridge data blocks the game reads (the N64 linker's *_ROM_START /
// *_ROM_END and *DBROM symbols), as numbers. Each value is taken from the RomDat segment of
// docs/reference/aidyn_chronicles.rev1.yaml (US Rev 1): a block's START is its listed offset, its END
// is the next block's START. The yaml block each one comes from is named next to it.

#pragma once

#include <cstdint>

// Databases (each symbol is its block's start)
constexpr uintptr_t entityDBROM_OFFSET = 0x1fc2bf0; // EntityDB
constexpr uintptr_t weaponDBROM_OFFSET = 0x1fca180; // WeaponDB
constexpr uintptr_t armorDBROM_OFFSET = 0x1fcb560;  // ArmorDB
constexpr uintptr_t spellDBROM_OFFSET = 0x1fcc230;  // SpellDB
constexpr uintptr_t itemDBRom_OFFSET = 0x1fccaa0;   // ItemDB

// Item, stat, spell, skill and potion texts
constexpr uintptr_t itemdetails_ROM_START_OFFSET = 0x1fcecb0;   // String/ItemDetails
constexpr uintptr_t itemdetails_ROM_END_OFFSET = 0x1fcfb80;     // (String/StatDetails)
constexpr uintptr_t statdetails_ROM_START_OFFSET = 0x1fcfb80;   // String/StatDetails
constexpr uintptr_t statdetails_ROM_END_OFFSET = 0x1fcfe70;     // (String/SpellDetails)
constexpr uintptr_t spelldetails_ROM_START_OFFSET = 0x1fcfe70;  // String/SpellDetails
constexpr uintptr_t spelldetails_ROM_END_OFFSET = 0x1fd1210;    // (String/SkillDetails)
constexpr uintptr_t skilldetails_ROM_START_OFFSET = 0x1fd1210;  // String/SkillDetails
constexpr uintptr_t skilldetails_ROM_END_OFFSET = 0x1fd19a0;    // (String/PotionDetails)
constexpr uintptr_t potiondetails_ROM_START_OFFSET = 0x1fd19a0; // String/PotionDetails
constexpr uintptr_t potiondetails_ROM_END_OFFSET = 0x1fd2420;   // (ChestDB)

// Audio keys
constexpr uintptr_t audiokey_ROM_START_OFFSET = 0x1fe67c0; // Audiokey
constexpr uintptr_t audiokey_ROM_END_OFFSET = 0x1fe7bc0;   // (String/Common)

// Strings
constexpr uintptr_t commonstrings_ROM_START_OFFSET = 0x1fe7bc0; // String/Common
constexpr uintptr_t commonstrings_ROM_END_OFFSET = 0x1fea520;   // (String/Copyright)
constexpr uintptr_t copyright_ROM_START_OFFSET = 0x1fea520;     // String/Copyright
constexpr uintptr_t copyright_ROM_END_OFFSET = 0x1fea6a0;       // (Journal_)
constexpr uintptr_t journal_ROM_START_OFFSET = 0x1fea6a0;       // Journal_
constexpr uintptr_t journal_ROM_END_OFFSET = 0x1fec730;         // (TheatreMenu)

// Cinematic texts
constexpr uintptr_t cinematicText_ROM_START_OFFSET = 0x1fec790;      // CinematicText1
constexpr uintptr_t cinematicTextTable_ROM_START_OFFSET = 0x1fed4a0; // CinematicText_dat
constexpr uintptr_t cinematicTextTable_ROM_END_OFFSET = 0x1fed6b0;   // (RomStringController)

// Controller, combat, cheat, credit and potion-name strings
constexpr uintptr_t controller_ROM_START_OFFSET = 0x1fed6b0;    // RomStringController
constexpr uintptr_t controller_ROM_END_OFFSET = 0x1fedbc0;      // (RomstringCombat)
constexpr uintptr_t combatstrings_ROM_START_OFFSET = 0x1fedbc0; // RomstringCombat
constexpr uintptr_t combatstrings_ROM_END_OFFSET = 0x1fee0c0;   // (CampEncounters)
constexpr uintptr_t cheatstrings_ROM_START_OFFSET = 0x1fee930;  // String/Cheats
constexpr uintptr_t cheatstrings_ROM_END_OFFSET = 0x1feea20;    // (String/Credits)
constexpr uintptr_t credits_ROM_START_OFFSET = 0x1feea20;       // String/Credits
constexpr uintptr_t credits_ROM_END_OFFSET = 0x1fef140;         // (String/PotionNames)
constexpr uintptr_t potionnames_ROM_START_OFFSET = 0x1fef140;   // String/PotionNames
constexpr uintptr_t potionnames_ROM_END_OFFSET = 0x1fef240;     // (Blank_end)

// Blocks found in A2 T6 that the first version of this file didn't cover. Values: the symbol's N64
// address (docs/reference/symbol_addrs.rev1.txt, cartridge domain 0xB0000000 + offset) minus
// 0xB0000000; ENDs are the next yaml block's start.
constexpr uintptr_t borg_files_OFFSET = 0xe7260;               // Borg (all asset files)
constexpr uintptr_t borg_listings_OFFSET = 0x1f89c50;          // Borg_List
constexpr uintptr_t chestdb_OFFSET = 0x1fd2420;                // ChestDB
constexpr uintptr_t shopDBROM_OFFSET = 0x1fd31f0;              // inside the yaml's ChestDB block (the yaml has no ShopDB block)
constexpr uintptr_t dialouge_entity_OFFSET = 0x1fd51a0;        // DialogEntity
constexpr uintptr_t gamestatefunnel_rom_OFFSET = 0x1fdad10;    // GameStateFunnel
constexpr uintptr_t gamestatefunnel_rom_end_OFFSET = 0x1fe67c0;// (Audiokey)
constexpr uintptr_t cinematic_titles_OFFSET = 0x1fec730;       // TheatreMenu
constexpr uintptr_t cinematic_titles_end_OFFSET = 0x1fec790;   // (CinematicText1)
constexpr uintptr_t campAmbushTable_OFFSET = 0x1fee0c0;        // CampEncounters

// On the N64 the game used these symbols' addresses as cartridge addresses: it passed them to
// RomCopy (and on to osPiStartDma) and subtracted them to get sizes. On PC they are pointers whose
// value is the plain ROM offset; the PC osPiStartDma (A4) reads the player's ROM file at that offset.
// Never dereference one.
#define ROM_PTR(type, offset) ((type*)(uintptr_t)(offset))
