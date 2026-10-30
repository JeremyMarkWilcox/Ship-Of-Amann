// PORT (stage N5, Q16): SPELL DETAILS. Code: src/port/spell_details.cpp.
//
// The battle's text box says "X fails to cast the spell" or "Y resists the spell" and never why. With the row
// WITH NUMBERS (PORT_ENH_SPELL_DETAILS) the same messages carry the numbers of the rolls behind them
// (CombatEntity.cpp: AspectMulti_check, SpellIngredientCheck, UseSpellCharge, VSMagic, IsControlSpellBlocked,
// PrintSpellCast, CalcMagicResist), and the second line of a landed spell ("<spell> cast on <target>") says when
// the target weakened it or its resistances changed the damage. Every function returns NULL at ORIGINAL, so the
// game's own text is used; the numbers go to the port's log in every setting ("spell: ...").
// The box shows three lines of about 22 characters (11 px each in a 40 px area): a text stays under 80 characters.
#pragma once
// (plain int and float: no game headers needed)

// AspectMulti_check: the parts of the casting chance (the cast level is the spell's level capped by the Wizard skill;
// `timeWord` the part of the day ("night", ...) or "moon" with its multiplier; `song` the Troubadour's factor, 1 when no song plays).
void Port_SpellChanceParts(int intelligence, int castLevel, int charLevel, const char* timeWord, float timeMult, float song, int chance);
// SpellIngredientCheck: the casting roll failed ("rolled R, needed under C").
const char* Port_SpellFailText(const char* caster, int chance, int roll, int spellLevel, int wizardSkill);
// SpellIngredientCheck: the casting roll succeeded (log only: the power the spell gets).
void Port_SpellCastRoll(const char* caster, int chance, int roll, int power, int wizardSkill);
// VSMagic: the target's roll beat its resist number (log only).
void Port_SpellResistMissed(const char* target, int resist, int roll);
// UseSpellCharge: a wand or scroll with no charges left (the game says "fails to cast").
const char* Port_SpellNoChargesText(const char* caster);
// VSMagic: the target resisted the spell (resist percent and the roll; the strength ladder against the power).
const char* Port_SpellResistText(const char* target, int resist, int roll, int strength, int power, int vsBonus);
// IsControlSpellBlocked: a control or petrify spell refused because `held` foes are already controlled or stone.
const char* Port_SpellCapText(const char* target, int held);
// VSMagic: the spell lands weakened (power before, the strength taken off). Appended to the "cast on" line.
void Port_SpellWeakened(int powerBefore, int strength);
// CalcMagicResist: the target's resistances multiply the damage. Appended to the "cast on" line.
void Port_SpellMultiplier(float multiplier);
// MagicDamageResistCalc: a new cast begins (drops the notes of the last one; logs it).
void Port_SpellBegin(const char* caster, const char* spell, const char* target);
// PrintSpellCast / CalcMagicResist: append the pending notes to the second text box line (a 256-byte buffer).
void Port_SpellNotesAppend(char* line);
// For the data check: the text box's pending notes as one string ("" when none).
const char* Port_SpellNotes();
