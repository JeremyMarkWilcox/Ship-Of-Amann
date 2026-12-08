// PORT (stage N4, Q14): SKILL DETAILS. See include/port/skill_details.h and docs/SKILLS.md.
#include "port/skill_details.h"
#include "port/enhance.h"
#include <cstddef>
#include <cstdio>

namespace {
const char* const kTexts[18] = {
    // 0 Alchemist
    "Brews potions. A recipe needs your Alchemist at its level. The brew works on Intelligence x 3 + skill x 6 percent, and the ingredients are spent either way.",
    // 1 Diplomat
    "In talks: the party's Diplomat levels (everyone's) x 10 + the best Intelligence x 3 + 50 percent of a good outcome. The margin sets how good. A diplomat never gets the worst outcomes.",
    // 2 Healer
    "Lay on hands: heals skill x 2 + 5 for 3 Stamina. Herbs: Intelligence x 4 + skill x 11 percent to heal 4 per level of success, for 5 - skill Stamina. The herb and the Stamina are spent either way. Herbs also restore drained stats, 2 per level, for 15 - skill Stamina.",
    // 3 Loremaster
    "In talks and at old writings: the party's Loremaster levels (everyone's) x 6 + the best Intelligence x 3 percent of a good outcome. The margin sets how good.",
    // 4 Mechanic
    "Disarms traps: Intelligence x 4 + skill x 10 percent, reaching the trap's level, for 10 - skill Stamina if it works; failing sets it off. Armour from hides and shells: your level, then (skill x 5 + Intelligence + Dexterity) x 2 percent, 5 - skill Stamina if the roll works.",
    // 5 Merchant
    "Shops: prices move by (the shopkeeper's Merchant minus yours) x 5 percent, at most 30 off. Haggling costs the best Merchant 15 - skill Stamina each time a shop opens, buying or not. Appraising gets closer with Intelligence + skill x 6.",
    // 6 Ranger: the harvest part depends on RANGER HARVEST (below)
    NULL,
    // 7 Stealth
    "Sneaking (Z held) or standing still, monsters see you from (1 - skill x 0.08) of their range: Stealth 10 cuts it to a fifth. Walking and running: no effect. Armour with a stealth penalty lowers it.",
    // 8 Thief: the hit part depends on THIEF HIT BONUS (below)
    NULL,
    // 9 Troubadour
    "Play Music: (skill x 5 + Intelligence) x 2 percent to start, for 3 Stamina, then 1 a round. While it lasts the party's hit and casting chances rise by 5 + its level percent, the enemies' fall as much. It ends when the singer is hit or acts. Talks: skill + Dexterity x 3 percent.",
    // 10 Warrior
    "+2 to hit per level, +1 protection per 5 levels, +1 to block per level. A roll at or under your level (or a fifth of the hit chance, if less) is a critical hit: it rolls again for extra damage.",
    // 11 Wizard
    "Book spells are cast and learnt up to your Wizard level. Casting: (Intelligence x 4 + the cast level x 6 + your level) percent, by the moon or the hour, for the spell's Stamina - the cast level (at least 1), even if it fails. A roll at or under your Wizard level is a critical.",
    // 12-16 weapon classes
    "+6 to hit per level with Hafted weapons (axes, clubs, maces and the like). Practice raises it: a chance each swing, more for beginners.",
    "+6 to hit per level with Missile weapons (bows). Practice raises it: a chance each shot, more for beginners.",
    "+6 to hit per level with Pole weapons (spears, staves, pikes, halberds). Practice raises it: a chance each swing, more for beginners.",
    "+6 to hit per level with swords and daggers. Practice raises it: a chance each swing, more for beginners.",
    "+6 to hit per level with Thrown weapons. Practice raises it: a chance each throw, more for beginners.",
    // 17 Shield
    "Blocking: + the shield's defence x your Shield level, added to your Warrior level.",
};
const char* kRangerOriginal =
    "Camping: the ambush chance is the land's risk x (15 - skill) / 15. Ambushed: Intelligence x 3 + skill x 10 percent to come out well, for 5 - skill Stamina. A good Ranger counts wandering packs exactly. Harvest: as shipped the skill changes nothing (a bug: see RANGER HARVEST).";
const char* kRangerScaled =
    "Camping: the ambush chance is the land's risk x (15 - skill) / 15. Ambushed: Intelligence x 3 + skill x 10 percent to come out well, for 5 - skill Stamina. A good Ranger counts wandering packs exactly. Harvest: a plant gives its amount x (1 + skill / 10).";
const char* kThiefOriginal =
    "Picks locks below your level for 10 - skill Stamina (locks of 10 never). Finds secret doors: Intelligence x 3 + skill x 10 percent. Melee: +10 to hit per level from any side (as shipped, a bug. See THIEF HIT BONUS) and +2 x skill damage from behind.";
const char* kThiefFixed =
    "Picks locks below your level for 10 - skill Stamina (locks of 10 never). Finds secret doors: Intelligence x 3 + skill x 10 percent. Melee, from behind only: +10 to hit per level and +2 x skill damage.";
}   // namespace

// (U104) The sentence added to the game's own description of a skill that costs Stamina (always, whatever SKILL
// DETAILS is), with the game's two spaces before it.
const char* const kStaminaNotes[18] = {
    NULL, NULL,
    "  Laying on hands, herbs and restoring stats cost the healer Stamina, even when a herb fails.",   // 2 Healer
    NULL,
    "  Disarming a trap or crafting armor costs Stamina.",                                               // 4 Mechanic
    "  Haggling costs your best Merchant Stamina each time you open a shop, buying or not.",             // 5 Merchant
    "  Fending off a camp ambush costs your best Ranger Stamina.",                                       // 6 Ranger
    NULL,
    "  Picking a lock costs Stamina.",                                                                   // 8 Thief
    "  Starting a song costs Stamina, and each round it plays costs more.",                             // 9 Troubadour
    NULL,
    "  Every cast costs Stamina, less at higher ranks, even when the spell fails.",                      // 11 Wizard
    NULL, NULL, NULL, NULL, NULL, NULL,
};

const char* Port_SkillStaminaNote(int line) {
    if (line < 0 || line > 17) return NULL;
    return kStaminaNotes[line];
}

const char* Port_SkillDescription(int line, const char* original) {
    const char* port = Port_SkillDetailsText(line);
    if (port) return port;
    const char* note = Port_SkillStaminaNote(line);
    if (!note || !original) return original;
    static char text[400];
    snprintf(text, sizeof text, "%s%s", original, note);
    return text;
}

const char* Port_SkillDetailsText(int line) {
    if (!Port_Enhanced(PORT_ENH_SKILL_DETAILS) || line < 0 || line > 17) return NULL;
    if (line == 6) return Port_Enhanced(PORT_ENH_RANGER_HARVEST) ? kRangerScaled : kRangerOriginal;
    if (line == 8) return Port_Enhanced(PORT_ENH_THIEF_HIT) ? kThiefFixed : kThiefOriginal;
    return kTexts[line];
}
