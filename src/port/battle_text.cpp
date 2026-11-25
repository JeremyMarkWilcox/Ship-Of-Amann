// Q38 (U36): BATTLE TEXT (port/battle_text.h).
#include "port/battle_text.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "gameclasses/CharStats.h"
#include "gameclasses/CharSkills.h"
#include "world/world.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include "ui/font.h"
#include <string.h>
#include <stdio.h>

namespace {

enum Outcome {
    MISS_DODGE, MISS_PARRY, MISS_SHIELD, MISS_NEAR, MISS_WILD, MISS_NIGHT, MISS_WEATHER, MISS_MOVING, MISS_FAR,
    HIT_IMMUNE, HIT_CRIT, HIT_BACKSTAB, HIT_WEAK, HIT_RESIST, HIT_ARMOR, HIT_ENCHANT, HIT_LIGHT, HIT_SOLID, HIT_HEAVY,
    FLASK_MISS, FLASK_HIT, OUTCOME_COUNT
};
const char* const kOutcomeNames[OUTCOME_COUNT] = {
    "MISS_DODGE", "MISS_PARRY", "MISS_SHIELD", "MISS_NEAR", "MISS_WILD", "MISS_NIGHT", "MISS_WEATHER", "MISS_MOVING",
    "MISS_FAR", "HIT_IMMUNE", "HIT_CRIT", "HIT_BACKSTAB", "HIT_WEAK", "HIT_RESIST", "HIT_ARMOR", "HIT_ENCHANT",
    "HIT_LIGHT", "HIT_SOLID", "HIT_HEAVY", "FLASK_MISS", "FLASK_HIT"};

// the weapon families: WeaponClassEnum's order, then the flask; ANY: every family
enum Family { SWORD = WEAPON_Sword, HAFTED = WEAPON_Hafted, POLE = WEAPON_Pole, MISSILE = WEAPON_Missle,
              THROWN = WEAPON_Thrown, BITE = WEAPON_Bite, CLAW = WEAPON_Claw, STING = WEAPON_Sting, TUSK = WEAPON_Tusk,
              BREATH = WEAPON_Breath, SPIT = WEAPON_Spit, FLASK = WEAPON_Total, ANY = -1 };
const int kFamilies = WEAPON_Total + 1;

struct Line { int outcome, family; const char* text; };
const char* sWords[kFamilies] = {};
#define BT_WORD(f, t) {f, t},
struct Word { int family; const char* text; };
const Word kWords[] = {
#define BT_LINE(o, f, t)
#include "port/battle_text_lines.inc"
#undef BT_LINE
};
#undef BT_WORD
#define BT_WORD(f, t)
#define BT_LINE(o, f, t) {o, f, t},
const Line kLines[] = {
#include "port/battle_text_lines.inc"
};
#undef BT_LINE
#undef BT_WORD
const int kLineCount = sizeof(kLines) / sizeof(kLines[0]);

// U43 (B94): the numbers and the damage kept on one row. The box wraps at a space only (Font::PrintMain, and
// GetHeightScaled measuring the same way); the game's font table (struct_unk_.textIndexies, ROM data) draws character
// 0x8A with the space's own cell (its last but one entry, 0x10: blank, as wide as a space). So 0x8A is a space the
// wrap doesn't break at: "(62 vs 48)" and "33 damage." are written with it, and a group that doesn't fit the row goes
// to the next one whole ("(100 vs" / "77)" before). The log and the scripts' `expect text` read it as a space.
const char kNoBreak = (char)0x8A;

// the line as it reads: the no-break spaces as spaces
const char* Readable(const char* text) {
    static char out[256];
    size_t o = 0;
    for (; text[o] && o + 1 < sizeof out; o++) out[o] = text[o] == kNoBreak ? ' ' : text[o];
    out[o] = 0;
    return out;
}

const char* Word(int family) {
    if (!sWords[0])
        for (const auto& w : kWords) sWords[w.family] = w.text;
    if (family < 0 || family >= kFamilies || !sWords[family]) return "the attack";
    return sWords[family];
}

// the variant: a generator of its own (the battle's rolls stay the game's), never the same line twice in a row
u32 sSeed = 0x2545F491u;
int sLast[OUTCOME_COUNT];
bool sLastInit = false;
u32 Next() {
    sSeed ^= sSeed << 13;
    sSeed ^= sSeed >> 17;
    sSeed ^= sSeed << 5;
    return sSeed;
}
// the lines for an outcome and a family, starting at a random one (never the line used last time first)
int Candidates(int outcome, int family, int* out) {
    if (!sLastInit) {
        for (int& l : sLast) l = -1;
        sLastInit = true;
    }
    int found[64], n = 0;
    for (int i = 0; i < kLineCount && n < 64; i++)
        if (kLines[i].outcome == outcome && (kLines[i].family == ANY || kLines[i].family == family)) found[n++] = i;
    if (n == 0) return 0;
    int k = Next() % n;
    if (n > 1 && found[k] == sLast[outcome]) k = (k + 1 + Next() % (n - 1)) % n;   // (never the same twice running)
    for (int j = 0; j < n; j++) out[j] = found[(k + j) % n];
    if (n > 1) {   // (the one used last time goes to the end)
        for (int j = 0; j < n - 1; j++)
            if (out[j] == sLast[outcome]) {
                int keep = out[j];
                for (int m = j; m < n - 1; m++) out[m] = out[m + 1];
                out[n - 1] = keep;
                break;
            }
    }
    return n;
}

// Does `text` fit the battle's box (three lines between x 76 and 241, as WidgetCinematicText wraps)?
bool Fits(const char* text) {
    FontStruct* font = gGlobals.scene.font;
    if (!font || !font->currFont) return true;   // (no font: nothing to measure by)
    int lineH = (int)(font->charH * font->scale + 2.0f);
    return Font::GetHeight(font, text, 76, 241) <= 3 * lineH;
}

// {A} {T} {W} filled, the first letter a capital
void Fill(const char* text, const char* a, const char* t, const char* w, char* out, size_t size) {
    size_t o = 0;
    for (const char* p = text; *p && o + 1 < size; p++) {
        const char* put = NULL;
        if (p[0] == '{' && p[1] && p[2] == '}') {
            if (p[1] == 'A') put = a;
            else if (p[1] == 'T') put = t;
            else if (p[1] == 'W') put = w;
        }
        if (put) {
            for (; *put && o + 1 < size; put++) out[o++] = *put;
            p += 2;
        } else out[o++] = *p;
    }
    out[o] = 0;
    if (out[0] >= 'a' && out[0] <= 'z') out[0] -= 'a' - 'A';
}

// the attack being described
struct Record {
    bool pending;
    CombatEntity* attacker;
    CombatEntity* target;
    int kind, family;
    s16 chance, roll, result;
    bool critical, backstab;
    bool haveDamage;
    s16 beforeArmor, protection, beforeResist, afterResist;
    u16 enchantment;
    // the reasons, worked out when the attack is rolled (before anything changes)
    int missReason;
};
Record sRec;
bool sHolding = false;
int sHoldNeed = 0, sHoldHad = 0;
char sLastLine[256];

int MissReason(CombatEntity* a, CombatEntity* t, int kind) {
    s16 margin = sRec.result - sRec.chance;   // >= 0 on a miss
    if (sRec.chance <= 5 || margin > 50) return MISS_WILD;
    if (margin <= 10) return MISS_NEAR;
    if (kind == PORT_BT_RANGED) {
        // a big penalty named (CalculateAttackAccuracy: night x0.7, rain/snow to x0.7, a moving target x0.8 against
        // x1.2 still, far: minus (distance - 5) from 7 cells)
        float precip = TerrainPointer ? TerrainPointer->PrecipScale : 0.0f;
        bool night = TerrainPointer && TerrainPointer->partOfDay == TIME_NIGHT;
        u8 dist = (u8)a->Get2DProximity(t);
        if (night) return MISS_NIGHT;
        if (precip >= 0.5f) return MISS_WEATHER;
        if (dist >= 12) return MISS_FAR;
        if (t->numMoves) return MISS_MOVING;
    }
    if (t->HasPetrifyEffect()) return MISS_WILD;
    CharSheet* ts = t->charSheetP;
    int dodge = CharStats::getModded(ts->Stats, STAT_DEX) * 2;
    int parry = ts->Skills->getModdedSkill(SKILL_Warrior);
    int shield = 0;
    if (ts->armor[1]) shield = ts->armor[1]->DEF * ts->Skills->getModdedSheild();
    if (shield > 0 && shield >= dodge && shield >= parry) return MISS_SHIELD;
    if (parry > dodge && kind == PORT_BT_MELEE) return MISS_PARRY;
    return MISS_DODGE;
}

int HitOutcome(CombatEntity* t, s16 damage) {
    if (damage <= 0) return HIT_IMMUNE;
    if (sRec.critical) return HIT_CRIT;
    if (sRec.backstab) return HIT_BACKSTAB;
    if (sRec.haveDamage) {
        // (a resistance or weakness named only when it is a big one: x1.33 and up, x0.67 and down; a small one, as
        // armor often carries, would name nearly every hit)
        if (sRec.afterResist * 3 >= sRec.beforeResist * 4) return HIT_WEAK;
        if (sRec.afterResist * 3 <= sRec.beforeResist * 2) return HIT_RESIST;
        if (sRec.protection > 0 && sRec.beforeArmor > 0 && sRec.protection * 2 >= sRec.beforeArmor) return HIT_ARMOR;
        if (sRec.enchantment > 0) return HIT_ENCHANT;
    }
    int max = Entity::getHPMax(t->charSheetP);
    if (max < 1) max = 1;
    int share = damage * 100 / max;
    if (share < 10) return HIT_LIGHT;
    if (share >= 30) return HIT_HEAVY;
    return HIT_SOLID;
}

void Numbers(char* text) {
    if (Port_EnhanceLevel(PORT_ENH_BATTLE_TEXT) < 2) return;
    Port_BattleTextAddNumbers(text, sRec.roll, sRec.chance);
}

}  // namespace

void Port_BattleTextAttack(CombatEntity* attacker, CombatEntity* target, int kind, s16 chance, s16 roll, s16 result,
                           bool critical, bool backstab) {
    sRec = Record{};
    if (!Port_Enhanced(PORT_ENH_BATTLE_TEXT) || !attacker || !target) return;
    sRec.pending = true;
    sRec.attacker = attacker;
    sRec.target = target;
    sRec.kind = kind;
    sRec.family = kind == PORT_BT_FLASK ? FLASK
                  : attacker->charSheetP->weapons ? attacker->charSheetP->weapons->weaponType : ANY;
    sRec.chance = chance;
    sRec.roll = roll;
    sRec.result = result;
    sRec.critical = critical;
    sRec.backstab = backstab;
    sRec.missReason = result >= chance ? MissReason(attacker, target, kind) : -1;
}

void Port_BattleTextDamage(s16 beforeArmor, s16 protection, s16 beforeResist, s16 afterResist, u16 enchantment) {
    if (!sRec.pending) return;
    sRec.haveDamage = true;
    sRec.beforeArmor = beforeArmor;
    sRec.protection = protection;
    sRec.beforeResist = beforeResist;
    sRec.afterResist = afterResist;
    sRec.enchantment = enchantment;
}

bool Port_BattleTextMiss(char* text) {
    if (!sRec.pending || !Port_Enhanced(PORT_ENH_BATTLE_TEXT)) return false;
    sRec.pending = false;
    int outcome = sRec.kind == PORT_BT_FLASK ? FLASK_MISS : sRec.missReason;
    int list[64], n = Candidates(outcome, sRec.family, list);
    for (int j = 0; j < n; j++) {
        char line[256];
        Fill(kLines[list[j]].text, sRec.attacker->charSheetP->name, sRec.target->charSheetP->name, Word(sRec.family),
             line, sizeof line);
        Numbers(line);
        if (!Fits(line)) continue;
        sLast[outcome] = list[j];
        strcpy(text, line);
        Port_Log("battle text: %s: %s", kOutcomeNames[outcome], Readable(text));
        strcpy(sLastLine, text);
        return true;
    }
    Port_Log("battle text: %s: no line fits these names; the game's own", kOutcomeNames[outcome]);
    Numbers(text);
    return false;
}

bool Port_BattleTextHit(CombatEntity* target, s16 damage, char* text) {
    if (!sRec.pending || target != sRec.target || !Port_Enhanced(PORT_ENH_BATTLE_TEXT)) return false;
    sRec.pending = false;
    int outcome = HitOutcome(target, damage);
    Port_Log("battle text: hit parts: damage %d, before armor %d, protection %d, before resist %d, after %d, enchantment %u",
             damage, sRec.beforeArmor, sRec.protection, sRec.beforeResist, sRec.afterResist, sRec.enchantment);
    if (sRec.kind == PORT_BT_FLASK && (outcome == HIT_LIGHT || outcome == HIT_SOLID || outcome == HIT_HEAVY))
        outcome = FLASK_HIT;
    int list[64], n = Candidates(outcome, sRec.family, list);
    for (int j = 0; j < n; j++) {
        char line[256];
        Fill(kLines[list[j]].text, sRec.attacker->charSheetP->name, target->charSheetP->name, Word(sRec.family), line,
             sizeof line);
        // then the damage (not for an immunity: nothing was lost). The box holds three short lines, so not the
        // game's whole "<target> loses N hit points": the line has named the target already.
        if (damage > 0) Port_BattleTextAddDamage(line, damage);
        Numbers(line);
        if (!Fits(line)) continue;
        sLast[outcome] = list[j];
        strcpy(text, line);
        Port_Log("battle text: %s: %s", kOutcomeNames[outcome], Readable(text));
        strcpy(sLastLine, text);
        return true;
    }
    Port_Log("battle text: %s: no line fits these names; the game's own", kOutcomeNames[outcome]);
    Numbers(text);
    return false;
}

void Port_BattleTextShown(const char* text) {
    sHolding = false;
    if (!Port_Enhanced(PORT_ENH_BATTLE_TEXT) || !text || !sLastLine[0] || strcmp(text, sLastLine) != 0) return;
    // the reading time: 40 frames and 5 a word (the game's own wait is at least 60)
    int words = 1;
    for (const char* p = text; *p; p++)
        if (*p == ' ' || *p == kNoBreak) words++;   // (U43: the numbers' words count as before)
    sHoldNeed = 40 + words * 5;
    sHoldHad = 0;
    sHolding = true;
    sLastLine[0] = 0;
}

bool Port_BattleTextHold(u16 delta) {
    if (!sHolding) return false;
    sHoldHad += delta;
    if (sHoldHad >= sHoldNeed) {
        sHolding = false;
        Port_Log("battle text: shown %d frames", sHoldHad);
        return false;
    }
    return true;
}

void Port_BattleTextAddDamage(char* text, int damage) {
    size_t have = strlen(text);
    snprintf(text + have, 256 - have, " %d%cdamage.", damage, kNoBreak);
}
void Port_BattleTextAddNumbers(char* text, int roll, int chance) {
    size_t have = strlen(text);
    snprintf(text + have, 255 - have, " (%d%cvs%c%d)", roll, kNoBreak, kNoBreak, chance);
}
const char* Port_BattleTextReadable(const char* text) { return Readable(text); }

int Port_BattleTextOutcomeCount() { return OUTCOME_COUNT; }
const char* Port_BattleTextOutcomeName(int outcome) {
    return outcome >= 0 && outcome < OUTCOME_COUNT ? kOutcomeNames[outcome] : "?";
}
int Port_BattleTextLineCount() { return kLineCount; }
int Port_BattleTextFill(int i, const char* attacker, const char* target, int weaponType, char* out) {
    if (i < 0 || i >= kLineCount) return -1;
    int family = kLines[i].family == ANY ? weaponType : kLines[i].family;
    Fill(kLines[i].text, attacker, target, Word(family), out, 256);
    return kLines[i].outcome;
}
const char* Port_BattleTextWeaponWord(int weaponType) { return Word(weaponType); }
int Port_BattleTextLineFamily(int i) { return i >= 0 && i < kLineCount ? kLines[i].family : -1; }
