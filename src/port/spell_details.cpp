// PORT (stage N5, Q16): SPELL DETAILS. See include/port/spell_details.h.
#include "port/spell_details.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include <cstdio>
#include <cstring>

namespace {
char sText[256];
char sNotes[160];
// the casting chance's parts, from AspectMulti_check
int sInt, sCastLevel, sCharLevel, sChance;
const char* sTimeWord = "day";
float sTimeMult = 1.0f, sSong = 1.0f;

bool On() { return Port_Enhanced(PORT_ENH_SPELL_DETAILS); }

void AddNote(const char* note) {
    size_t have = strlen(sNotes);
    if (have + strlen(note) + 1 >= sizeof(sNotes)) return;
    strcat(sNotes, note);
}
} // namespace

void Port_SpellChanceParts(int intelligence, int castLevel, int charLevel, const char* timeWord, float timeMult, float song, int chance) {
    sInt = intelligence;
    sCastLevel = castLevel;
    sCharLevel = charLevel;
    sTimeWord = timeWord;
    sTimeMult = timeMult;
    sSong = song;
    sChance = chance;
}

const char* Port_SpellFailText(const char* caster, int chance, int roll, int spellLevel, int wizardSkill) {
    char cap[24] = "";
    if (sCastLevel < spellLevel) snprintf(cap, sizeof(cap), " of %d", spellLevel);
    char song[24] = "";
    if (sSong != 1.0f) snprintf(song, sizeof(song), ", song x%.2f", sSong);
    Port_Log("spell: %s fails to cast: rolled %d, chance %d (INT %d x4, cast lv %d%s x6, lv %d, %s x%.2f%s; Wizard %d)",
             caster, roll, chance, sInt, sCastLevel, cap, sCharLevel, sTimeWord, sTimeMult, song, wizardSkill);
    if (!On()) return NULL;
    snprintf(sText, sizeof(sText), "%s fails to cast: rolled %d vs %d (INT %d, spell lv %d%s, %s x%.2f%s)",
             caster, roll, chance, sInt, sCastLevel, cap, sTimeWord, sTimeMult, song);   // (the character level, a small part, stays in the log: the box holds about 66 characters)
    return sText;
}

void Port_SpellCastRoll(const char* caster, int chance, int roll, int power, int wizardSkill) {
    Port_Log("spell: %s casts: rolled %d, chance %d (INT %d x4, cast lv %d x6, lv %d, %s x%.2f, song x%.2f; Wizard %d): power %d",
             caster, roll, chance, sInt, sCastLevel, sCharLevel, sTimeWord, sTimeMult, sSong, wizardSkill, power);
}

void Port_SpellResistMissed(const char* target, int resist, int roll) {
    Port_Log("spell: %s does not resist: will %d vs roll %d", target, resist, roll);
}

const char* Port_SpellNoChargesText(const char* caster) {
    Port_Log("spell: %s has no spell charges left", caster);
    if (!On()) return NULL;
    snprintf(sText, sizeof(sText), "%s has no spell charges left", caster);
    return sText;
}

const char* Port_SpellResistText(const char* target, int resist, int roll, int strength, int power, int vsBonus) {
    Port_Log("spell: %s resists: will %d (Vs +%d) vs roll %d, strength %d >= power %d", target, resist, vsBonus, roll, strength, power);
    if (!On()) return NULL;
    char vs[24] = "";
    if (vsBonus) snprintf(vs, sizeof(vs), " (Vs +%d)", vsBonus);
    snprintf(sText, sizeof(sText), "%s resists: will %d vs roll %d, strength %d holds off power %d%s", target, resist, roll, strength, power, vs);
    return sText;
}

const char* Port_SpellCapText(const char* target, int held) {
    Port_Log("spell: %s: control or petrify refused, %d foes already controlled or stone", target, held);
    if (!On()) return NULL;
    snprintf(sText, sizeof(sText), "%s resists the spell: %d foes already controlled or stone", target, held);
    return sText;
}

void Port_SpellWeakened(int powerBefore, int strength) {
    Port_Log("spell: weakened: power %d - %d", powerBefore, strength);
    if (!On()) return;
    char note[48];
    snprintf(note, sizeof(note), ", power %d - %d", powerBefore, strength);
    AddNote(note);
}

void Port_SpellMultiplier(float multiplier) {
    Port_Log("spell: resistances: damage x%.2f", multiplier);
    if (!On()) return;
    char note[48];
    if (multiplier == 0.0f) snprintf(note, sizeof(note), ", immune: no damage");
    else if (multiplier < 1.0f) snprintf(note, sizeof(note), ", resists: damage x%.2f", multiplier);
    else snprintf(note, sizeof(note), ", vulnerable: damage x%.2f", multiplier);
    AddNote(note);
}

void Port_SpellBegin(const char* caster, const char* spell, const char* target) {
    Port_Log("spell: %s casts %s at %s", caster, spell, target);
    sNotes[0] = 0;
}

void Port_SpellNotesAppend(char* line) {
    if (!sNotes[0] || !line) return;
    size_t have = strlen(line);
    if (have + strlen(sNotes) + 1 > 255) return;   // (the text boxes are 256 bytes)
    strcat(line, sNotes);
    Port_Log("spell: second line: %s", line);
    sNotes[0] = 0;
}

const char* Port_SpellNotes() { return sNotes; }
