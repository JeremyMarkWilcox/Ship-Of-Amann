// PORT (stage N6, Q06): BATTLE INFO. See include/port/battle_info.h.
#include "globals.h"
#include "port/battle_info.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "gameclasses/spells.h"
#include "gameclasses/CharStats.h"
#include "gameclasses/itemIDList.h"
#include "gameclasses/itemID.h"
#include "data/itemDB.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include "borg/borg8.h"
#include "port/image2d.h"   // (U72) the rope's pixels

bool Port_BattleInfoOn() { return Port_Enhanced(PORT_ENH_BATTLE_INFO); }

void Port_BattleInfoStaminaColor(Color32* out) {
    // (U72, Jeremy 2026-11-28: one stamina colour everywhere, pale blue: the yellow was lost in the party page's rope)
    out->R = 0x96;
    out->G = 0xC8;
    out->B = 0xF5;
    out->A = 0xFF;
}

namespace {
struct GreyRope {
    const Borg8Header* from = nullptr;
    Borg8Header header;
    std::vector<u8> pixels;
};
std::vector<GreyRope*> sRopes;   // (U72b) every one made, kept: a page fading out may still draw the one before
}

Borg8Header* Port_BattleInfoStaminaRope(Borg8Header* bar) {   // (U72)
    if (!bar) return nullptr;
    for (GreyRope* r : sRopes)
        if (r->from == bar && r->header.dat.Width == bar->dat.Width && r->header.dat.Height == bar->dat.Height)
            return &r->header;
    std::vector<u8> rgba;
    int w = 0, h = 0;
    if (!Port_Image2DDecode(bar, &rgba, &w, &h) || w <= 0 || h <= 0) return nullptr;
    int brightest = 1;
    for (size_t i = 0; i < (size_t)w * h; i++) {
        const u8* p = &rgba[i * 4];
        int lum = (p[0] * 30 + p[1] * 59 + p[2] * 11) / 100;
        if (p[3] && lum > brightest) brightest = lum;
    }
    GreyRope* r = new GreyRope;
    r->from = bar;
    r->pixels.resize((size_t)w * h * 2);
    for (size_t i = 0; i < (size_t)w * h; i++) {
        const u8* p = &rgba[i * 4];
        int lum = (p[0] * 30 + p[1] * 59 + p[2] * 11) / 100 * 255 / brightest;
        r->pixels[i * 2] = (u8)(lum > 255 ? 255 : lum);
        r->pixels[i * 2 + 1] = p[3];
    }
    memset(&r->header, 0, sizeof r->header);
    r->header.head.index = -1;
    r->header.dat.format = BORG8_IA16;
    r->header.dat.Width = bar->dat.Width;
    r->header.dat.Height = bar->dat.Height;
    int k = Borg8_PortScale(&bar->dat);
    r->header.dat.unk06 = k > 1 ? (u16)k : 0;
    r->header.dat.offset = r->pixels.data();
    sRopes.push_back(r);   // (a few hundred bytes each; one per health-rope picture the game has loaded)
    Port_Log("battle info: the stamina rope made from the health rope (%d x %d, factor %d)", w, h, k);
    return &r->header;
}

int Port_BattleInfoSpellCost(CharSheet* chara, SpellInstance* spell) {
    if (!chara || !spell || !chara->Skills) return 0;
    int level = spell->level;
    int wizard = chara->Skills->getModdedSkill(SKILL_Wizard);
    if (wizard < level) level = wizard;   // Entity::CheckSpellWizard for a book spell
    return Entity::SpellStaminaSubtract(chara, spell, (u8)level);
}

const char* Port_BattleInfoIngredient(SpellInstance* spell, int* carried) {
    *carried = 0;
    if (!spell || spell->cost == SPELLUSE_NONE) return NULL;
    ItemID id = TempSpell::GetIngredient(spell);
    if (PARTY && PARTY->Inventory) {
        s32 index = PARTY->Inventory->GetItemIndex(id);
        if (index >= 0) *carried = PARTY->Inventory->GetItemQuantity(index);
    }
    u16 slot = search_item_array(id);
    return slot != 0xFFFF ? gItemDBp->Gear[slot].name : "ingredient";
}

bool Port_BattleInfoEntry(CharSheet* chara, SpellInstance* spell, char* out, size_t size) {
    int cost = Port_BattleInfoSpellCost(chara, spell);
    int carried = 0;
    const char* ingredient = Port_BattleInfoIngredient(spell, &carried);
    bool canPay = Entity::EquipStamina(chara, (s16)cost, false) == 0 && (!ingredient || carried > 0);
    if (ingredient) snprintf(out, size, "%s  %d ST  %s x%d", spell->base.name, cost, ingredient, carried);
    else snprintf(out, size, "%s  %d ST", spell->base.name, cost);
    Port_Log("battle info: %s: %s (stamina %d)%s", chara->name, out, CharStats::getModded(chara->Stats, STAT_STAM),
             canPay ? "" : ": can't pay");
    return canPay;
}

void Port_BattleInfoPanelLine(SpellInstance* spell, char* out, size_t size) {
    CharSheet* owner = NULL;
    if (PARTY) {
        for (u32 m = 0; m < MAXPARTY && !owner; m++) {
            CharSheet* member = PARTY->Members[m];
            if (!member || !member->spellbook) continue;
            for (u32 i = 0; i < member->spellbook->count; i++)
                if (member->spellbook->spells[i] == spell) { owner = member; break; }
        }
    }
    int cost = owner ? Port_BattleInfoSpellCost(owner, spell) : spell->stamina;
    int carried = 0;
    const char* ingredient = Port_BattleInfoIngredient(spell, &carried);
    if (ingredient) snprintf(out, size, "%s x%d, %d ST", ingredient, carried, cost);
    else snprintf(out, size, "%d ST", cost);
}

// ---- (U103) the other Stamina costs ----
int gPortBarterCost = 0;
int gPortStaminaPaid = 0;

bool Port_StaminaCostsOn() { return Port_Enhanced(PORT_ENH_STAMINA_COSTS); }

bool Port_StaminaShownHere() {
    return gGlobals.gameStateA == GameStateA_Combat ? Port_BattleInfoOn() : Port_StaminaCostsOn();
}

// Put `add` before the message's last '.' or '!' (or at its end), keeping that mark after it.
static void Port_StaminaAddText(char* text, size_t size, const char* add) {
    size_t n = strlen(text);
    while (n && (text[n - 1] == '\n' || text[n - 1] == ' ')) text[--n] = 0;
    char end = 0;
    if (n && (text[n - 1] == '.' || text[n - 1] == '!')) { end = text[n - 1]; text[--n] = 0; }
    if (n + 1 >= size) return;
    snprintf(text + n, size - n, "%s%c", add, end ? end : '.');
}

void Port_StaminaPaidText(char* text, size_t size) {
    if (gPortStaminaPaid <= 0) return;
    char add[32];
    snprintf(add, sizeof add, " (-%d Stamina)", gPortStaminaPaid);
    Port_StaminaAddText(text, size, add);
    Port_Log("stamina costs: \"%s\"", text);
}

void Port_StaminaNeedsText(char* text, size_t size, int cost) {
    char add[32];
    snprintf(add, sizeof add, " (needs %d Stamina)", cost);
    Port_StaminaAddText(text, size, add);
    Port_Log("stamina costs: \"%s\"", text);
}

int Port_BattleInfoHandsCost() { return 3; }   // Party::PrintHeal

int Port_BattleInfoHerbsCost(CharSheet* chara) {   // Party::HerbHeal
    int c = 5 - (chara && chara->Skills ? chara->Skills->getModdedSkill(SKILL_Healer) : 0);
    return c < 1 ? 1 : c;
}

int Port_BattleInfoRestoreCost(CharSheet* chara) {   // Party::HealingFunc2
    int c = 15 - (chara && chara->Skills ? chara->Skills->getModdedSkill(SKILL_Healer) : 0);
    return c < 0 ? 0 : c;
}

int Port_BattleInfoSongCost() { return 3; }   // CombatEntity's Play Music (Entity::DecreaseHP(3))

int Port_BattleInfoHerbsCarried() {
    if (!PARTY || !PARTY->Inventory) return 0;
    s32 index = PARTY->Inventory->GetItemIndex(itemID_array[ItemInd_Herb]);
    return index >= 0 ? PARTY->Inventory->GetItemQuantity(index) : 0;
}

void Port_BattleInfoSkillEntry(const char* name, int cost, int herbs, char* out, size_t size) {
    if (herbs >= 0) snprintf(out, size, "%s  %d ST  Herb x%d", name, cost, herbs);
    else snprintf(out, size, "%s  %d ST", name, cost);
}

void Port_BattleInfoDisarmLine(char* out, size_t size) {
    // as Party::DisarmSkill picks: the best Mechanic who can pay 10 - skill (at least 1); nobody: the trap goes off
    u8 slot = PARTY ? PARTY->DisarmCheck(SKILL_Mechanic, 10) : 0xFF;
    if (slot != 0xFF && PARTY->Members[slot]) {
        int c = 10 - PARTY->Members[slot]->Skills->getModdedSkill(SKILL_Mechanic);
        snprintf(out, size, "Disarm  %s %d ST", PARTY->Members[slot]->name, c < 1 ? 1 : c);
        Port_Log("battle info: trap menu: \"%s\"", out);
        return;
    }
    bool mechanic = false;
    for (u32 i = 0; PARTY && i < MAXPARTY; i++)
        if (PARTY->Members[i] && PARTY->Members[i]->Skills->getModdedSkill(SKILL_Mechanic) > 0) mechanic = true;
    snprintf(out, size, mechanic ? "Disarm  too tired" : "Disarm  no Mechanic");
    Port_Log("battle info: trap menu: \"%s\"", out);
}

const char* Port_BattleInfoStaminaText() {
    return "Stamina is part of your hit points: damage takes it first. It powers spells, laying on hands, herbs, "
           "songs, picking locks, disarming traps, crafting armor and haggling. At 0 you hit worse, are hit more "
           "easily and can't cast or sing. Camping, inns and Stamina potions restore it.";
}
