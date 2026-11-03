// PORT (stage U6): fixes to the game's data tables (include/port/data_patch.h), from the bug sweep (2026-11-02;
// the findings: claude/SWEEP_FINDINGS.md in the claude.ai project).
//
// S-01, the map items' regions (key_item_flags_2, ROM 0xE3A70): a key item that is a map reveals its region of the
// pause map (an event flag 788-805) when picked up (PartyInventory::AddKeyItem2). The table gave the Eastern Beach
// (799) to slot 14, Cradawgh's Body (0x119), and nothing to slot 15, Map 13 (0x11A): the body revealed the region and
// the map didn't (the decomp's note on Item_Map13). Every other map slot reveals its own region.
//
// S-12, the Charisma Potion's recipe (potionRecipies, ROM 0xD8550): 2 Spices, 1 Herb and 2 Gemstones, where the
// potion's description asks "1 Herb, 1 Gemstone, and 2 Spices" (every other recipe matches its text). Jeremy: it
// costs 1 Gemstone.
//
// S-11 and S-13, texts (Jeremy, 2026-11-02): the three shield spells' descriptions said "add 1 per Rank to their
// Protection"; they give 2 per rank (Jeremy: correct the text, not the spell). The Tap Stamina scroll's said "the Tap
// Strength spell"; Oriana's Scroll's was a placeholder ("It's got a Strength spell on it."); scroll 1105 was named
// "Teleportation" but teaches Wraith Touch (its description says Wraith Touch; the Teleportation scroll is 1158),
// and its mirror, wand 0D15, was named "Wraith Touch" but casts Teleportation (nothing in the game gives either).

#include "port/data_patch.h"

#include <cstring>

#include "gameclasses/itemIDList.h"
#include "data/armordb.h"
#include "data/weapondb.h"
#include "gameclasses/potion.h"
#include "ui/menus/crafting/potion.h"

#include "port/rom_offsets.h"
#include "port/rom.h"

extern ItemID key_item_array_2[31];   // src/gameclasses/PartyInventory.cpp
extern u16 key_item_flags_2[31];

int Port_PatchData() {
    int changed = 0;
    // S-01: slot 14 (Cradawgh's Body) -> no region, slot 15 (Map 13) -> the Eastern Beach
    if (key_item_array_2[14] == Item_CradawghBody && key_item_array_2[15] == Item_Map13 && key_item_flags_2[14] == 799 &&
        key_item_flags_2[15] == 0) {
        key_item_flags_2[14] = 0;
        key_item_flags_2[15] = 799;
        changed += 2;
    }
    // S-12: the Charisma Potion takes 1 Gemstone
    for (potionRecipie& r : potionRecipies)
        if (r.ID == POTION_CHARISMA && r.spice == 2 && r.herb == 1 && r.gemstone == 2) {
            r.gemstone = 1;
            changed++;
        }
    return changed;
}

void Port_PatchArmor(ArmorRam* armor) {
    // sweep 2, S2-07 (Jeremy): the Chaos Shield (Defense 8, Protection 8, no Dexterity loss) was priced 1,000, under
    // the weaker Spirit Shield's 1,750
    if (armor->ID == 0x061B && armor->price == 1000) armor->price = 2500;
}

void Port_PatchWeapon(WeaponRam* weapon) {
    // sweep 2, S2-07 (Jeremy: "set it to 10"): the Throwing Iron (100 gold, damage 4) had range 100, a bow's
    // (unlimited in any battle); the other plain throws (the Throwing Knife, Hatchet, Poison Dart) have 10
    if (weapon->ID == 0x071D && weapon->Range == 100) weapon->Range = 10;
}

void Port_PatchItemName(u16 id, char* name) {
    if (id == 0x1105 && strcmp(name, "Teleportation") == 0) strcpy(name, "Wraith Touch");   // S-13: the scroll (12 of 20)
    if (id == 0x0D15 && strcmp(name, "Wraith Touch") == 0) strcpy(name, "Teleportation");   // S-13: the wand (13 of 20)
}

namespace {

struct TextFix {
    uintptr_t table;     // the table's ROM offset (port/rom_offsets.h)
    u32 index;
    const char* rom;     // the ROM's text, exactly
    const char* fixed;
};

const TextFix kTextFixes[] = {
    // S-11: the shields (Air Shield, Spirit Shield, Starlight Shield) give 2 per rank
    {spelldetails_ROM_START_OFFSET, 0, "All friendly entities within the range of the spell add 1 per Rank to their Protection value.",
     "All friendly entities within the range of the spell add 2 per Rank to their Protection value."},
    {spelldetails_ROM_START_OFFSET, 23, "All friendly entities within the range of the spell add 1 per Rank to their Protection value.",
     "All friendly entities within the range of the spell add 2 per Rank to their Protection value."},
    {spelldetails_ROM_START_OFFSET, 32, "All friendly entities within the range of the spell add 1 per Rank to their Protection value.",
     "All friendly entities within the range of the spell add 2 per Rank to their Protection value."},
    // S-13: Oriana's Scroll (teaches Strength), the Tap Stamina scroll
    {itemdetails_ROM_START_OFFSET, 16, "It's got a Strength spell on it.",
     "A scroll from Oriana. Allows a character of the Elemental school to learn the Strength spell."},
    {itemdetails_ROM_START_OFFSET, 64, "Allows a character of the Necromancy school to learn the Tap Strength spell.",
     "Allows a character of the Necromancy school to learn the Tap Stamina spell."},
    // U13 (sweep 3 A-04, Jeremy: "correct that text that it lowers defense"): the Acid Flask does no damage;
    // it lowers the Protection of everyone near where it lands until the battle ends
    {potiondetails_ROM_START_OFFSET, 3, "This vicious fluid eats into the flesh of any creature it touches, doing continuous damage.  Creating an Acid Flask requires 3 Gemstones, 2 Spices, and an Alchemist rank of at least 5.",
     "This vicious fluid eats into the armor of any creature it touches, lowering its Protection for the rest of the battle.  Creating an Acid Flask requires 3 Gemstones, 2 Spices, and an Alchemist rank of at least 5."},
};

} // namespace

bool sTextFixesOn = true;

void Port_RomStringFixes(bool on) { sTextFixesOn = on; }

void Port_PatchRomStrings(const void* romAddr, char** strings, u32 count) {
    if (!strings || !sTextFixesOn) return;
    for (const TextFix& f : kTextFixes) {
        if (romAddr != ROM_PTR(u8, f.table) || f.index >= count || !strings[f.index]) continue;
        char* s = strings[f.index];
        if (strcmp(s, f.rom) != 0) continue;   // not the ROM's text (another release)
        if (strlen(f.fixed) <= strlen(s)) strcpy(s, f.fixed);
        else if (f.index != 0) strings[f.index] = (char*)f.fixed;   // the table's texts are only read, never freed one by one
    }
}
