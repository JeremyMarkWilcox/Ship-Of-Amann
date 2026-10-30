// PORT (stage N4, Q14): SKILL DETAILS. See include/port/skill_details.h and docs/SKILLS.md.
#include "port/skill_details.h"
#include "port/enhance.h"
#include <cstddef>

namespace {
const char* const kTexts[18] = {
    // 0 Alchemist
    "Brews potions. A recipe needs your Alchemist at its level. The brew works on Intelligence x 3 + skill x 6 percent, and the ingredients are spent either way.",
    // 1 Diplomat
    "In talks: the party's Diplomat levels (everyone's) x 10 + the best Intelligence x 3 + 50 percent of a good outcome. The margin sets how good. A diplomat never gets the worst outcomes.",
    // 2 Healer
    "Lay on hands: heals skill x 2 + 5 for 3 Stamina. Herbs: Intelligence x 4 + skill x 11 percent to heal 4 per level of success, for 5 - skill Stamina. The herb is spent either way. Herbs also restore drained stats, 2 per level, for 15 - skill Stamina.",
    // 3 Loremaster
    "In talks and at old writings: the party's Loremaster levels (everyone's) x 6 + the best Intelligence x 3 percent of a good outcome. The margin sets how good.",
    // 4 Mechanic
    "Disarms traps: Intelligence x 4 + skill x 10 percent, the result must reach the trap's level, for 10 - skill Stamina. Failing sets it off. Makes armour and shields from hides and shells: the recipe needs your level, then (skill x 5 + Intelligence + Dexterity) x 2 percent.",
    // 5 Merchant
    "Shops: prices move by (the shopkeeper's Merchant minus yours) x 5 percent, at most 30 off. Haggling costs the best Merchant 15 - skill Stamina when the shop opens. Appraising gets closer with Intelligence + skill x 6.",
    // 6 Ranger: the harvest part depends on RANGER HARVEST (below)
    NULL,
    // 7 Stealth
    "Sneaking (Z held) or standing still, monsters see you from (1 - skill x 0.08) of their range: Stealth 10 cuts it to a fifth. Walking and running: no effect. Armour with a stealth penalty lowers it.",
    // 8 Thief: the hit part depends on THIEF HIT BONUS (below)
    NULL,
    // 9 Troubadour
    "Play Music in combat: (skill x 5 + Intelligence) x 2 percent to start, 3 Stamina. While the song lasts the party's hit and casting chances rise by 5 + its level percent and the enemies' fall as much. It ends when the singer is hit or acts. In talks: skill + Dexterity x 3 percent.",
    // 10 Warrior
    "+2 to hit per level, +1 protection per 5 levels, +1 to block per level. A roll at or under your level (or a fifth of the hit chance, if less) is a critical hit: it rolls again for extra damage.",
    // 11 Wizard
    "Book spells are cast at your Wizard level at most, and learnt only up to it. Casting: (Intelligence x 4 + the cast level x 6 + your level) percent, by the moon or the hour. A roll at or under your Wizard level is a critical.",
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
    "Camping: the ambush chance is the land's risk x (15 - skill) / 15. If ambushed, Intelligence x 3 + skill x 10 percent to come out well. Wandering packs come in exact sizes with a good Ranger. Harvest: as shipped the skill changes nothing (a bug: see RANGER HARVEST).";
const char* kRangerScaled =
    "Camping: the ambush chance is the land's risk x (15 - skill) / 15. If ambushed, Intelligence x 3 + skill x 10 percent to come out well. Wandering packs come in exact sizes with a good Ranger. Harvest: a plant gives its amount x (1 + skill / 10).";
const char* kThiefOriginal =
    "Picks locks below your level for 10 - skill Stamina (locks of 10 never). Finds secret doors: Intelligence x 3 + skill x 10 percent. Melee: +10 to hit per level from any side (as shipped, a bug. See THIEF HIT BONUS) and +2 x skill damage from behind.";
const char* kThiefFixed =
    "Picks locks below your level for 10 - skill Stamina (locks of 10 never). Finds secret doors: Intelligence x 3 + skill x 10 percent. Melee, from behind only: +10 to hit per level and +2 x skill damage.";
}   // namespace

const char* Port_SkillDetailsText(int line) {
    if (!Port_Enhanced(PORT_ENH_SKILL_DETAILS) || line < 0 || line > 17) return NULL;
    if (line == 6) return Port_Enhanced(PORT_ENH_RANGER_HARVEST) ? kRangerScaled : kRangerOriginal;
    if (line == 8) return Port_Enhanced(PORT_ENH_THIEF_HIT) ? kThiefFixed : kThiefOriginal;
    return kTexts[line];
}
