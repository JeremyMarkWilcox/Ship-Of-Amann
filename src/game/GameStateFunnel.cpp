// =============================================================================
// Game flow: event flags (the "game state funnel")
//
// The game remembers story progress and world state as numbered event flags
// in one big table (GameStateFunnel), loaded from the ROM at start. This file
// loads and frees that table, reads and sets single flags, and keeps a few
// groups of flags in step with the game: the time of day and calendar, the
// weather, the terrain, and the party's best stat and skill values (so
// dialogue can test them). A value is stored in a group as one bit per flag.
// (The original file name was ./src/gamestatefunnel.cpp.)
//
// Used by: almost everything that checks story progress (dialogue, triggers,
// maps, menus), the calendar, weather and terrain code, and stat/skill changes.
//
// ROM: 0x204E0-0x20A20 (Rev 1); yaml name "gamestatefunnel"
// All 11 functions match.
// =============================================================================
// BUILD: gamestatefunnel 204e0

#define FILENAME "./src/gamestatefunnel.cpp"

#include "globals.h"
#include "game/eventFlag.h"
#include "world/world.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/rom_records.h"   // PORT: the table is converted to its PC layout (A3 D5)
#include "port/flag_patch.h"     // PORT (K11h)
#include "port/theatre.h"       // PORT (K4, B06): the Theatre's unlocks beside the pak

// The event flag table in the ROM (copied to the heap at start).
static u8* const gamestatefunnel_rom = ROM_PTR(u8, gamestatefunnel_rom_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const gamestatefunnel_rom_end = ROM_PTR(u8, gamestatefunnel_rom_end_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Party members checked for the best stat or skill (from the last one down).
#define PARTY_SLOTS 4

// A stat changed: store the party's best value of it in its flag group.
// (The game asks find_event_flag_array_index to search 0 entries, so this
// never finds a group.)
void Event_flag_stat(u8 stat) {
    if (gameStates == NULL) return;
    // (pins, last resort: the ROM copies the found index to $v1 and builds the
    // offset in $v0; 20+ shapes and types failed)
    s32 index IN_REG("$3") = find_event_flag_array_index(stat, eventflagArrayStats, 0);
    if (index == 0) return;
    s32 offset IN_REG("$2") = index * sizeof(event_flag_array);  // (pin: the ROM builds it in $v0)
    event_flag_array* group = (event_flag_array*)((u8*)eventflagArrayStats + offset);
    s8 best = 0;
    for (u8 i = PARTY_SLOTS; i != 0; i--) {
        CharSheet* member = PARTY->Members[i - 1];
        if (member && !Entity::isDead(member) && best < CharStats::getModded(member->Stats, stat)) {
            best = CharStats::getModded(member->Stats, stat);
        }
    }
    if (best != group->val) {
        if (best < 0) best = 0;
        group->val = best;
        set_flag_array(group->to, group->from, best);
    }
}

// A skill changed: store the party's best level of it in its flag group.
// (Never finds a group either, see Event_flag_stat.)
void event_flag_skill_(u8 skill) {
    if (gameStates == NULL) return;
    // (pins, last resort: the ROM copies the found index to $v1 and builds the
    // offset in $v0; 20+ shapes and types failed)
    s32 index IN_REG("$3") = find_event_flag_array_index(skill, eventflagArraySkills, 0);
    if (index == 0) return;
    s32 offset IN_REG("$2") = index * sizeof(event_flag_array);  // (pin: the ROM builds it in $v0)
    event_flag_array* group = (event_flag_array*)((u8*)eventflagArraySkills + offset);
    u8 best = 0;
    for (u8 i = PARTY_SLOTS; i != 0; i--) {
        CharSheet* member = PARTY->Members[i - 1];
        if (member && !Entity::isDead(member) && best < member->Skills->getModdedSkill(skill)) {
            best = member->Skills->getModdedSkill(skill);
        }
    }
    if (best != group->val) {
        group->val = best;
        set_flag_array(group->to, group->from, best);
    }
}

// Store `value` in the flags first..last, one bit per flag (lowest bit first).
void set_flag_array(EventFlag first, EventFlag last, u16 value) {
    if (gameStates == NULL) return;
    if (first >= gameStates->bitFlags || last >= gameStates->bitFlags) return;
    last++;
    for (; first < last; first++) {
        u8 bit = value & 1;
        value >>= 1;
        Struct_State* state = &gameStates->States_pointer[first];
        state->Flag = bit;
    }
    gameStates->flag = true;
}

// The index of the entry for `id` in the first `count` entries of `list` (count if none).
s32 find_event_flag_array_index(char id, event_flag_array* list, u8 count) {
    for (u8 i = 0; i < count; i++) {
        if (list[i].skill_stat == id) return i;
    }
    return count;
}

// Load the event flag table from the ROM.
u8 load_gamestateFunnel() {
    u32 size = gamestatefunnel_rom_end - gamestatefunnel_rom;
    // PORT: the N64 copied the table straight into the struct. On PC the struct is bigger (its offsets become
    // 8-byte pointers) and the numbers are big-endian, so the ROM bytes go to a scratch buffer first and are
    // converted into the PC struct.
    u8* rom = (u8*)HALLOC(size, 291);
    ROMCOPYS(rom, gamestatefunnel_rom, size, 293);
    ALLOCS(gameStates, sizeof(GameStateFunnel), 291);
    Port_ConvertGameStateFunnel(gameStates, rom, size);
    Port_PatchFlagRules(gameStates);   // PORT (K11h): fixes to computed flags' rules (port/flag_patch.h)
    HFREE(rom, 293);
    setGSF_pointers(gameStates);
    return true;
}

// Free the event flag table.
u8 clear_gamestatefunnel() {
    FREE(gameStates, 312);
    return true;
}

// Read event flag `flag` (flag 0 is always false, flag 1 always true).
u8 getEventFlag(u16 flag) {
    switch (flag) {
        case FLAG_False:
            return false;
        case FLAG_True:
            return true;
        default:
            return get_eventFlag_(gameStates, flag) != 0;
    }
}

// Set event flag `flag` to `state` (flags 0 and 1 can't be changed).
void setEventFlag(u16 flag, u8 state) {
    if (flag > FLAG_True && flag < gameStates->bitFlags) set_journalentry_flag(gameStates, flag, state);
    if (state) Port_TheatreFlagSet(flag);   // PORT (K4, B06): a cinematic's flag is noted beside the pak at once
    if (state) Port_FlagSetImplies(flag);   // PORT (K11m, B11): flags that follow from it (port/flag_patch.h)
}

// Store the time of day, the calendar and the moon phase in their flag groups.
void SetFlagArray_on_Time(u8 timeOfDay, u8 day, u8 week, u8 season) {
    set_flag_array(FLAG_CalendarToDA, FLAG_CalendarToDC, timeOfDay);
    set_flag_array(FLAG_CalendarDayA, FLAG_CalendarDayC, day);
    set_flag_array(FLAG_CalendarWeekA, FLAG_CalendarWeekC, week);
    set_flag_array(FLAG_CalendarSeasonA, FLAG_CalendarSeasonC, season);
    set_flag_array(FLAG_CalendarMoonA, FLAG_CalendarMoonB, TerrainPointer->moonPhases);
    set_flag_array(FLAG_CalendarWeekdayA, FLAG_CalendarWeekdayF, week * 7 + day);
}

// Store the weather in its flag group.
void set_weather_flags(u8 weather) {
    set_flag_array(FLAG_WeatherRainA, FLAG_WeatherRainB, weather);
}

// Store the terrain type in its flag group.
void set_terrain_flags(u8 terrain) {
    set_flag_array(FLAG_TerrainA, FLAG_TerrainD, terrain);
}
