// Q38 (U36): BATTLE TEXT. The second line of an attack (the one shown when the blow lands) says why it missed or
// what the hit did, from numbers the game already worked out: the chance and the roll, the defender's dodge, parry
// and shield, the damage before and after armour and resistance, the enchantment. The rolls stay as shipped (nothing
// here calls the game's dice; the variant is picked with a generator of its own). Settings: ORIGINAL (as shipped),
// DESCRIBED, WITH NUMBERS (and the roll against the chance). The lines: src/port/battle_text_lines.inc.
// Code: src/port/battle_text.cpp; hooks in src/combat/CombatEntity.cpp (the attacks, STRTheifCheck, the prints) and
// src/combat/GameCombat.cpp (CombatStateFunc_4: the reading time), src/combat/Encounter.cpp (copy_to_textbox_1).

#pragma once
#include "typedefs.h"

class CombatEntity;

enum PortBattleKind { PORT_BT_MELEE, PORT_BT_RANGED, PORT_BT_FLASK };

// An attack was rolled (before anything is printed): who, how, the chance, the raw roll and the result (a critical
// lowers the result), whether it was a critical and a backstab.
void Port_BattleTextAttack(CombatEntity* attacker, CombatEntity* target, int kind, s16 chance, s16 roll, s16 result,
                           bool critical, bool backstab);
// STRTheifCheck's parts: the damage before Protection, the Protection, the damage before and after the resistance,
// and the enchantment's damage.
void Port_BattleTextDamage(s16 beforeArmor, s16 protection, s16 beforeResist, s16 afterResist, u16 enchantment);
// The second line: a miss (PrintEvade, PrintSwingAndMiss, PrintFlaskMiss) or the damage on `target` (PrintDamage, the
// immunity's "is immune: no damage"). With BATTLE TEXT on and this attack's record waiting, writes the line into `text` (256
// bytes: the description, on a hit "N damage.", WITH NUMBERS "(62 vs 48)") and returns true. A line is used only if it
// fits the box's three lines with these names (another variant if not; if none fits, the game's own line, with the
// numbers): false then.
bool Port_BattleTextMiss(char* text);
bool Port_BattleTextHit(CombatEntity* target, s16 damage, char* text);
// The second line is shown (copy_to_textbox_1): its reading time starts.
void Port_BattleTextShown(const char* text);
// State 4 (the hit animations): true while a described line still needs reading time (`delta`: this frame's time,
// ENEMY TURNS' speed included).
bool Port_BattleTextHold(u16 delta);

// U43 (B94): " N damage." and " (roll vs chance)" added to `text` (256 bytes), each kept on one row by the box's wrap
// (joined by character 0x8A, which the font draws as a space and the wrap doesn't break at).
void Port_BattleTextAddDamage(char* text, int damage);
void Port_BattleTextAddNumbers(char* text, int roll, int chance);
// A line as it reads (0x8A as a space), for the log and the scripts: a buffer of its own, until the next call.
const char* Port_BattleTextReadable(const char* text);

// For the data check: the outcomes and lines.
int Port_BattleTextOutcomeCount();
const char* Port_BattleTextOutcomeName(int outcome);
int Port_BattleTextLineCount();
// Line `i` filled with these names (the weapon word by the line's family, or `weapon`): `out` 256 bytes; its outcome.
int Port_BattleTextFill(int i, const char* attacker, const char* target, int weaponType, char* out);
// The weapon words (one per WeaponClassEnum, then the flask); a line's weapon family (-1: any).
const char* Port_BattleTextWeaponWord(int weaponType);
int Port_BattleTextLineFamily(int i);
