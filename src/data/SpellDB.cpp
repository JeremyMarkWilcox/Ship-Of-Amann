// =============================================================================
// Data: the spell database
//
// A table in the cartridge ROM, in 6 groups (one per school of magic). Each
// group starts with a small header (how many spells it has), followed by its
// spells. Init() copies everything into RAM (gSpellDBp->spells) and remembers
// where each school starts (schools2[school] = index of its first spell).
// GetIcon() tells which icon a spell uses in the menus.
//
// Used by: spell books, combat, menus.
//
// ROM: 0x6E280-0x6E750 (Rev 1); yaml name "SpellDB"
//
// BUILD: SpellDB 6e280   (yaml file name, ROM start: this file is finished and built into the ROM)
//
// All functions match. Orphaned only matched once load_db_array_size returns
// void (found with decomp-permuter): an unused return value
// changes which registers GCC picks.
// =============================================================================

#define FILENAME "../data/spelldb.cpp"   // for RomCopy's error messages

#include "gameclasses/spells.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const spellDBROM = ROM_PTR(u8, spellDBROM_OFFSET);   // the spell table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define SPELL_SCHOOLS 6

// Read only the sizes and make room for all spells (unused by the game).
void SpellDB::Orphaned() {
    u32 pos = 0;
    load_db_array_size(spellDBROM, &Total, &pos);
    ALLOCS(spells, Total * sizeof(SpellRAM), 52);
    u8 first = 0;
    for (u8 i = 0; i < SPELL_SCHOOLS; i++) {
        load_db_array_size(spellDBROM, Schools + i, &pos);
        schools2[i] = first;
        first += Schools[i];
        pos += Schools[i] * sizeof(Spell_ROM);   // skip the school's spells
    }
}

// Copy spell `index` from the ROM table (at byte offset *pos) into RAM.
void SpellDB::Load(u8 index, u32* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        Spell_ROM rom;
        u8 space[ROMCOPY_BUFFER];
    } buf;
    SpellRAM* spell = spells + index;
    u32 p = *pos;
    ROMCOPYS(&buf.rom, spellDBROM + p, sizeof(Spell_ROM), 78);
    memcpy(spell->name, &buf.rom, 0x17);
    spell->name[0x17] = '\0';
    spell->Id = (ItemID)(buf.rom.ID.id + buf.rom.ID.type * 0x100);
    spell->school = buf.rom.School;
    spell->damage = buf.rom.Damage;
    spell->stamina = buf.rom.StaminaCost;
    spell->CastedMagic = buf.rom.TargetAmmount;
    spell->target = buf.rom.Target;
    spell->aspectFlag = buf.rom.aspectFlag;
    spell->wizard = buf.rom.WizardRequired;
    spell->Aspect = buf.rom.Aspect;
    spell->range = buf.rom.Range;
    spell->ingredient = buf.rom.Ingredient;
    spell->expMod = buf.rom.EXP_Modifyer;
    *pos = p + sizeof(Spell_ROM);
}

// Load the whole spell table into RAM, school by school.
void SpellDB::Init() {
    u32 pos = 0;
    load_db_array_size(spellDBROM, &Total, &pos);
    ALLOCS(spells, Total * sizeof(SpellRAM), 260);
    u8 next = 0;
    for (u8 i = 0; i < SPELL_SCHOOLS; i++) {
        load_db_array_size(spellDBROM, Schools + i, &pos);
        schools2[i] = next;
        for (u8 j = 0; j < Schools[i]; j++, next++) Load(next, &pos);
    }
}

// Release the table again.
void SpellDB::Free() {
    HFREE(spells, 285);
}

// The menu icon of spell `id` (0 if it has none).
u8 SpellDB::GetIcon(ItemID id) {
    u8 index = GETINDEX(id);
    // pairs of (spell, icon), ended by SpellInd_NONE (Rev 1's table: 8 icons differ
    // from the older game, e.g. Lightning 0, Strength 5, Teleportation 7)
    u8 SpellIconIDs[] = {
        SpellInd_Immolation, 0,     SpellInd_Escape, 7,          SpellInd_RemovePoison, 4,
        SpellInd_AirShield, 1,      SpellInd_ControlElem, 6,     SpellInd_debilitation, 3,
        SpellInd_DragonFlames, 0,   SpellInd_EarthSmite, 0,      SpellInd_Fireball, 0,
        SpellInd_Lightning, 0,      SpellInd_Strength, 5,        SpellInd_Wind, 0,
        SpellInd_Teleportation, 7,  SpellInd_Brilliance, 5,      SpellInd_Stupidity, 3,
        SpellInd_Banishing, 6,      SpellInd_Charming, 6,        SpellInd_ControlMarquis, 6,
        SpellInd_Endurance, 5,      SpellInd_SenseAura, 6,       SpellInd_Weakness, 3,
        SpellInd_CheatDeath, 5,     SpellInd_AcidBolt, 0,        SpellInd_AuraOfDeath, 2,
        SpellInd_ControlZombies, 6, SpellInd_CrushingDeath, 0,   SpellInd_Darkness, 2,
        SpellInd_Haste, 5,          SpellInd_Exhaustion, 3,      SpellInd_Stamina, 5,
        SpellInd_tapStamina, 3,     SpellInd_WallOfBones, 8,     SpellInd_SpiritShield, 1,
        SpellInd_Mirror, 4,         SpellInd_VsElemental, 4,     SpellInd_VsNaming, 4,
        SpellInd_VsNecromancy, 4,   SpellInd_VsStar, 4,          SpellInd_DispelElemental, 4,
        SpellInd_DispelNaming, 4,   SpellInd_DispelNecro, 4,     SpellInd_DispelStar, 4,
        SpellInd_Photosynthesis, 5, SpellInd_SolarWrath, 2,      SpellInd_StarlightShield, 1,
        SpellInd_Dexterity, 5,      SpellInd_Clumsiness, 3,      SpellInd_FrozenDoom, 8,
        SpellInd_Light, 2,          SpellInd_StellarGravity, 3,  SpellInd_WebOfStarlight, 8,
        SpellInd_Whitefire, 0,      SpellInd_WraithTouch, 3,     SpellInd_Poison, 0,
        SpellInd_NONE, -1
    };
    STACK_PAD(SpellIconIDs);
    // the table is u8, so its end marker SpellInd_NONE (-1) is 0xFF here
    for (u16 i = 0; SpellIconIDs[i] != (u8)SpellInd_NONE; i += 2) {
        if (SpellIconIDs[i] == index) return SpellIconIDs[i + 1];
    }
    return 0;
}
