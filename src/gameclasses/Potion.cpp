// =============================================================================
// Game classes: potion effects
//
// A PotionEffect is a potion that is working on a character right now (for
// example +10 Strength for 3 hours): which potion, how strong, and how long it
// still lasts. This file also loads the potion names from the ROM's string
// table, and has a small helper that fills in a StatMod.
//
// Used by: characters (entity), combat, the potion crafting menu.
//
// ROM: 0x7A8D0-0x7A9F0 (Rev 1)
// =============================================================================
// BUILD: potion 7a8d0

#include "globals.h"
#include "gameclasses/itemInstances.h"
#include "gameclasses/potion.h"
#include "game/romstring.h"
#include "combat/Visuals.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

// Start and end of the potion name table in the cartridge ROM (set by the linker).
static u8* const potionnames_ROM_START = ROM_PTR(u8, potionnames_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const potionnames_ROM_END = ROM_PTR(u8, potionnames_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define NO_SPELL_VISUAL 0xFFFF

// Start potion effect `id` with strength `pow` for `t` ticks.
void PotionEffect::Init(u8 id, u8 pow, u32 t) {
    ID = id;
    power = pow;
    timer = t;
    SpellVisualIndex = NO_SPELL_VISUAL;
}

// Remove the effect's glow from the combat scene (if it has one).
void PotionEffect::RemoveSpellVisual() {
    if ((SpellVisualIndex != NO_SPELL_VISUAL) && (gGlobals.gameStateA == GameStateA_Combat)) {
        EndPotionVisuals(SpellVisualIndex);
    }
}

// Count the timer down by `mag` * `delta` (or by 10 in-game seconds if `mag`
// is 0). Returns true if the effect had already run out.
bool PotionEffect::DecTimer(u16 mag, int delta) {
    if (timer == 0) return true;
    if (mag) {
        u32 step = mag * delta;
        if (step < timer) timer -= step;
        else timer = 0;
    } else if (timer > SECONDS(10)) timer -= SECONDS(10);
    else timer = 0;
    return false;
}

// Load the potion names.
void load_potion_romstring(void) {
    char*** names = &potion_names;   // (the original takes the address first)
    *names = RomString::Load(potionnames_ROM_START, potionnames_ROM_END - potionnames_ROM_START);
}

// Free the potion names.
void clear_potion_romstrings(void) {
    RomString::Free(potion_names);
}

// Set a stat change: `mod` points on `stat`. (The same as SetStatMod.)
void SetStatMod2(StatMod* statMod, u8 stat, s8 mod) {
    statMod->stat = stat;
    statMod->mod = mod;
}
