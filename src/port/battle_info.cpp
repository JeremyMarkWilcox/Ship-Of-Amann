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

bool Port_BattleInfoOn() { return Port_Enhanced(PORT_ENH_BATTLE_INFO); }

void Port_BattleInfoStaminaColor(Color32* out) {
    out->R = 0xE6;
    out->G = 0xC8;
    out->B = 0x28;
    out->A = 0xFF;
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
