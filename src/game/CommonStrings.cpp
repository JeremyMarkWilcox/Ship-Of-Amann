// =============================================================================
// Game: the common strings (texts shared by many menus)
//
// The game keeps most of its short texts (item and skill names, weather,
// days of the week, error messages, ...) in one string table in the cartridge
// ROM. Init() loads that table once (RomString::Load) and points many label
// lists into it, e.g. weekday_labels[0] is "Monday". Free() releases it.
// The lists are just positions in the same table; see COMMONSTRING_* in
// commonstrings.h for what each entry is.
//
// Used by: app start (Init), the memory maker (Free + Init when reloading).
//
// ROM: 0x84150-0x842D0 (Rev 1); yaml name "commonstrings"
//
// Both functions match in C++.
// =============================================================================
// BUILD: commonstrings 84150

#include "globals.h"
#include "game/romstring.h"
#include "include_rom.h"
// (the debug build also needs gameStateMod.h and gamestateCheats.h for its extra labels)
#include "combat/CombatStruct.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

// Start and end of the common string table in the cartridge ROM (set by the linker).
static u8* const commonstrings_ROM_START = ROM_PTR(u8, commonstrings_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const commonstrings_ROM_END = ROM_PTR(u8, commonstrings_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Load the common string table and point all label lists into it.
void CommonStrings::Init(void) {
    gGlobals.CommonStrings = RomString::Load(commonstrings_ROM_START,
                                             commonstrings_ROM_END - commonstrings_ROM_START);
    commonstrings = gGlobals.CommonStrings;
    encounterType_labels = &Cstring(EncounterRand);
    walking_labels = &Cstring(AniStop);
    element_labels = &Cstring(ElementNone);
    Spell_error_labels = &Cstring(Ok05);
    skill_strings = &Cstring(SkillAlchemist);
    weapon_strings = &Cstring(WeaponBite);
    aspect_labels = &Cstring(AspectNone);
    magic_school_labels = &Cstring(SchoolChaos);
    Stat_labels = &Cstring(StatINT);
    humidity_labels = &Cstring(HumidNone);
    timeofday_labels = &Cstring(TimeOfDayDawn);
    moon_phase_labels = &Cstring(MoonPhaseDark);
    dark_storm_labels = &Cstring(StormDark);
    weekday_labels = &Cstring(DayMon);
    terrain_labels = gGlobals.CommonStrings + 0x14f;
    precip_labels = &Cstring(PrecipClear);
    ground_labels = &Cstring(Collide00);
    price_strings = &Cstring(PriceAppraise0);
#if DEBUGVER
    debug_switch_labels = &Cstring(VoxelType0);
    boolean_labels = &Cstring(BoolFalse);
    cheatStatus_labels = &Cstring(CheatOption0);
#endif
    task_failure_labels = gGlobals.CommonStrings + 0x58;
    equip_error_labels = gGlobals.CommonStrings + 0x5f;
#if DEBUGVER
    on_off_labels = &Cstring(Off);
    debug_state_labels = &Cstring(DebugStates0);
    bool_labels = &Cstring(BoolFalse);
#endif
}

// Release the common string table again.
void CommonStrings::Free(void) {
    GlobalsAidyn *globals = &gGlobals;   // the ROM keeps &gGlobals in $s0
    if (globals->CommonStrings) {
        RomString::Free(globals->CommonStrings);
        // (the table pointer cleared first and as a plain word: then GCC orders the
        // four stores like the ROM)
        *(u32 *)&globals->CommonStrings = 0;
        commonstrings = NULL;
        task_failure_labels = NULL;
        equip_error_labels = NULL;
    }
}
