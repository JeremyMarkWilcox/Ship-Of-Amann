// PORT (stage N6, Q06): BATTLE INFO. Code: src/port/battle_info.cpp.
//
// Hit points are Endurance + Stamina + level, and damage drains Stamina first (Entity::DecreaseHP), so the health
// bars already hold the stamina as their first-lost slice: the game just never marks it, and shows the number only in
// the stats list. Spells cost stamina (the spell's stamina - the cast level, at least 1) and an ingredient, told to the
// player only after the cast fails. With the row SHOWN (PORT_ENH_BATTLE_INFO):
//  - the battle's health bars (CombatDrawHealthbar, Gui.cpp) and the party menu's bar (WidgetHealthGold) draw the
//    stamina slice in its own colour (a pale mint, 2026-12-14; pale blue before), with a mod's ring at the split (broken: none left) : none left = tired (hits x0.8, hit x1.15 easier, no spells);
//  - the battle's spell menu (WidgetCombatSkills) lists every spell with its cost ("Fireball  14 ST  spice x3"),
//    the ones the caster can't pay dimmed (the stamina, or an ingredient the pack lacks: those are listed too);
//  - the spell panel (WidgetItemDetail(SpellInstance*)) says the stamina cost and how many of the ingredient the
//    party carries.
// The log notes each spell menu entry's cost against the caster's stamina ("battle info: ...").
#pragma once
#include "typedefs.h"

struct CharSheet;
struct SpellInstance;
struct Color32;

bool Port_BattleInfoOn();
// The stamina slice's colour.
void Port_BattleInfoStaminaColor(Color32* out);
// (U105) The party page's notch in the health rope (where the Stamina part begins): the rope's braid, dark.
void Port_BattleInfoNotchColor(Color32* out);
// (2026-12-14) A mod's iron ring across a battle health bar at the Stamina split (`broken`: none left, at the HP's
// top), centred at (cx, cy), tinted (r, g, b) for the screen's brightness. Nothing without the mod's pictures.
Gfx* Port_BattleInfoRingDraw(Gfx* g, float cx, float cy, bool broken, u8 r, u8 gr, u8 b, u8 a = 255);
// (U72) The party page's health rope (`bar`, BORG8_HealthBar, a mod's painted one too) in grey, its brightest at
// white (an IA16 picture of the same size and HD factor, made once per picture and kept): drawn tinted in the stamina
// colour over the rope's stamina part, the rope's braid kept. nullptr if it can't be read.
struct Borg8Header;
Borg8Header* Port_BattleInfoStaminaRope(Borg8Header* bar);
// The stamina cost of `spell` for `chara` cast from the book (the cast level is the spell's level capped by the
// Wizard skill).
int Port_BattleInfoSpellCost(CharSheet* chara, SpellInstance* spell);
// The ingredient's name (NULL when the spell needs none) and how many the party carries.
const char* Port_BattleInfoIngredient(SpellInstance* spell, int* carried);
// The battle spell menu's entry text for `spell` ("Fireball  14 ST  spice x3"; a 64-byte buffer) and whether the
// caster can pay it now (stamina through the equipment's bonuses, the ingredient in the pack).
bool Port_BattleInfoEntry(CharSheet* chara, SpellInstance* spell, char* out, size_t size);
// The spell panel's cost line: "Spice x3, 14 ST" / "14 ST" (a 48-byte buffer; the member whose book holds the spell).
void Port_BattleInfoPanelLine(SpellInstance* spell, char* out, size_t size);

// (U103) The other things that spend Stamina, at the cost the game takes (Party.cpp, CombatEntity.cpp):
//  lay on hands 3; herbs 5 - Healer (at least 1); restoring a stat 15 - Healer; a song 3 to start (then 1 a round);
//  a lock 10 - Thief (at least 1); a trap 10 - Mechanic (at least 1); haggling 15 - Merchant, when a shop opens.
// BATTLE INFO SHOWN: the battle's C-down menu lists Lay On Hands and Heal With Herbs whenever the member has the
// Healer skill, says each cost, and dims (and refuses) any entry the member can't pay now; a heal or a song started
// in battle says "(-N Stamina)". (U104) STAMINA COSTS SHOWN (PORT_ENH_STAMINA_COSTS) does the same outside battle:
// the Healer menu, armour crafting, the trap menu, a lock's message and the shop's value line. Always (U104): the
// skills' descriptions say which cost Stamina, and the Stamina stat's description says what Stamina is.
int Port_BattleInfoHandsCost();
int Port_BattleInfoHerbsCost(CharSheet* chara);
int Port_BattleInfoRestoreCost(CharSheet* chara);
int Port_BattleInfoSongCost();
int Port_BattleInfoHerbsCarried();
// "Lay On Hands  3 ST" / "Heal With Herbs  4 ST  Herb x5" (`herbs` < 0: no herb part).
void Port_BattleInfoSkillEntry(const char* name, int cost, int herbs, char* out, size_t size);
// The trap menu's Disarm line: "Disarm  Brenna 3 ST" / "Disarm  too tired" / "Disarm  no Mechanic".
void Port_BattleInfoDisarmLine(char* out, size_t size);
// The Stamina stat's description (the stats page's DETAILS).
const char* Port_BattleInfoStaminaText();
// The Stamina the last haggle cost (Party::Barter; 0 when none was paid).
extern int gPortBarterCost;
// (U104) STAMINA COSTS SHOWN.
bool Port_StaminaCostsOn();
// (U104) Is the cost of an action shown here: BATTLE INFO in a battle, STAMINA COSTS elsewhere.
bool Port_StaminaShownHere();
// (U104) What the last paying action took (the paying functions in Party.cpp and the song set it; callers zero it
// first), and " (-N Stamina)" added to the message in `text` (before its last '.' or '!') when it is above 0.
extern int gPortStaminaPaid;
void Port_StaminaPaidText(char* text, size_t size);
// (U104) " (needs N Stamina)" added the same way.
void Port_StaminaNeedsText(char* text, size_t size, int cost);
// (U105, Jeremy 2026-12-08: the best member tries; when they're too tired the player picks another) The cost of a lock
// or a trap for a member with `level` in the skill: 10 - level (the level capped at 10), at least 1.
int Port_StaminaPickCost(int level);
// The living members other than `except` whose `skill` (capped at 10) is above `above` and who can pay its cost now,
// best first (up to 4, in `slots`). Returns how many.
int Port_StaminaOthers(u8 skill, u8 except, int above, u8* slots);
