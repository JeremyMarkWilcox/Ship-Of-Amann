// PORT (stage N6, Q06): BATTLE INFO. Code: src/port/battle_info.cpp.
//
// Hit points are Endurance + Stamina + level, and damage drains Stamina first (Entity::DecreaseHP), so the health
// bars already hold the stamina as their first-lost slice: the game just never marks it, and shows the number only in
// the stats list. Spells cost stamina (the spell's stamina - the cast level, at least 1) and an ingredient, told to the
// player only after the cast fails. With the row SHOWN (PORT_ENH_BATTLE_INFO):
//  - the battle's health bars (CombatDrawHealthbar, Gui.cpp) and the party menu's bar (WidgetHealthGold) draw the
//    stamina slice in its own colour (yellow): no yellow left = tired (hits x0.8, hit x1.15 easier, no spells);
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
