// PORT (U48, Q56, the art audit's pick 5): AIM INFO (port/aim_info.h).
#include "port/aim_info.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/substructB.h"
#include "gameclasses/entity.h"
#include "ui/widgets/WidgetCombatTextbox.h"
#include "ui/widgets/Utilities.h"
#include "ui/font.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include <stdio.h>
#include <string.h>

extern u32 CombatPlayerTurnFlag;   // (src/combat/Controls.cpp: the player's turn)

namespace {

char sText[256];       // what the box shows for the aim (the box copies it)
bool sShown = false;   // the box shows sText (as far as this file knows)

CombatEntity* Ent(u32 i) {
    return gCombatP && i < gCombatP->EntCount ? ((CombatEntity**)&gCombatP->combatEnts)[i] : nullptr;
}

// Does `text` fit the battle's box (three lines between x 76 and 241, as BATTLE TEXT measures)?
bool Fits(const char* text) {
    FontStruct* font = gGlobals.scene.font;
    if (!font || !font->currFont) return true;
    int lineH = (int)(font->charH * font->scale + 2.0f);
    return Font::GetHeight(font, text, 76, 241) <= 3 * lineH;
}

// The chance to hit `t` with the attack being aimed (the attack's own calculation), or -1 (a spell; a flask or a
// potion for the player's own side)
int Chance(CombatEntity* me, CombatEntity* t, u8 state) {
    if (state == CombatState_10 || !me->charSheetP) return -1;
    if (me->AtkType != ATKT_Potion && !me->charSheetP->weapons) return -1;
    u8 x = t->GetCoordXU8(), y = t->GetCoordYU8();
    switch (me->AtkType) {
        case ATKT_1:
            return me->AttackCalc1(t, x, y, me->CheckBackstab(t));
        case ATKT_2:
            return me->CalculateAttackAccuracy(t, x, y, me->CheckBackstab(t));
        case ATKT_4: {   // (melee if the target can be reached, else ranged: as SelectAttack decides)
            u8 keep = me->AtkType;
            me->AtkType = ATKT_1;
            bool melee = me->CanBeTargeted(t, false);
            me->AtkType = keep;
            return melee ? me->AttackCalc1(t, x, y, me->CheckBackstab(t))
                         : me->CalculateAttackAccuracy(t, x, y, me->CheckBackstab(t));
        }
        case ATKT_Potion:
            if (me->Flag4() == t->Flag4()) return -1;   // (a potion for a friend: no roll)
            return me->PotionAccuracy(t, x, y, (u8)me->Get2DProximity(t));
    }
    return -1;
}

// The box's text for this frame (empty: not aiming, or nothing to say)
void Compose(u8 level, char* out, size_t size) {
    out[0] = '\0';
    CombatEntity* me = gCombatP->current_Ent;
    u8 state = gGlobals.combatBytes[0];
    if (state == CombatState_9 || state == CombatState_10 || state == CombatState_18) {
        CombatSubstructB* list = state == CombatState_10 ? gCombatP->substruct2 + 1 : gCombatP->substruct2;
        if (state == CombatState_10 && list->maxChosen >= 2) return;   // (a spell for several: it chooses by itself)
        if (!list->targetCount || list->cursor >= 18 || !list->canTarget[list->cursor]) return;
        CombatEntity* t = Ent(list->cursor);
        if (!t || !t->charSheetP) return;
        int max = Entity::getHPMax(t->charSheetP), hp = Entity::getHPCurrent(t->charSheetP);
        int n = snprintf(out, size, "Aiming at %s: %s", t->charSheetP->name, Port_AimInfoHealthWord(hp, max));
        if (level >= 2 && n > 0 && (size_t)n < size) {
            n += snprintf(out + n, size - n, ", %d of %d HP", hp, max);
            int chance = Chance(me, t, state);
            // (the attack's own sum can pass 100, which always hits: shown as 100)
            if (chance >= 0 && n > 0 && (size_t)n < size) n += snprintf(out + n, size - n, ". Chance %d", chance > 100 ? 100 : chance);
        }
        if (n > 0 && (size_t)n + 1 < size) strcat(out, ".");
        return;
    }
    if (state == CombatState_11) {   // an area spell: who the marker would hit
        SpellInstance* spell = me->charSheetP ? Entity::GetSpell(me->charSheetP) : nullptr;
        const char* name = spell && spell->base.name ? spell->base.name : "The spell";
        CombatSubstructB* list = gCombatP->substruct2 + 1;
        int hit[18], count = 0;
        for (u32 i = 0; i < gCombatP->EntCount && i < 18; i++)
            if (list->chosen[i] && Ent(i) && Ent(i)->charSheetP) hit[count++] = (int)i;
        if (!count) {
            snprintf(out, size, "%s would hit no one.", name);
            return;
        }
        for (int shown = count; shown >= 1; shown--) {   // (as many names as fit the box, then "and N more")
            int n = snprintf(out, size, "%s would hit: ", name);
            for (int k = 0; k < shown && n > 0 && (size_t)n < size; k++) {
                CombatEntity* t = Ent((u32)hit[k]);
                bool ours = t->Flag4() == me->Flag4();
                n += snprintf(out + n, size - n, "%s%s%s", k ? ", " : "", t->charSheetP->name, ours ? " (your side)" : "");
            }
            if (shown < count && n > 0 && (size_t)n < size) n += snprintf(out + n, size - n, " and %d more", count - shown);
            if (n > 0 && (size_t)n + 1 < size) strcat(out, ".");
            if (Fits(out)) return;
        }
        return;
    }
}

}  // namespace

const char* Port_AimInfoHealthWord(int hp, int max) {
    if (max <= 0 || hp >= max) return "unhurt";
    if (hp * 2 > max) return "hurt";
    if (hp * 4 > max) return "badly hurt";
    return "near death";
}

void Port_AimInfoFrame() {
    char text[256];
    text[0] = '\0';
    u8 level = Port_EnhanceLevel(PORT_ENH_AIM_INFO);
    if (level && gCombatP && gCombatP->current_Ent && CombatPlayerTurnFlag && !gCombatP->current_Ent->aiP &&
        gWidgetCombatTextboxP)
        Compose(level, text, sizeof text);
    if (text[0]) {
        if (!sShown || strcmp(text, sText) != 0) {
            strcpy(sText, text);
            CombatTextboxWidget_SetText(sText);
            Port_Log("aim info: %s", sText);
            sShown = true;
        }
        return;
    }
    if (sShown) {   // the choice is over: the box's own line again, unless something else was printed meanwhile
        sShown = false;
        const char* now = gWidgetCombatTextboxP && gWidgetCombatTextboxP->textW ? Utilities::GetWidgetText(gWidgetCombatTextboxP->textW) : nullptr;
        if (gCombatP && now && strcmp(now, sText) == 0) passto_combat_widget_print_func(gCombatP);
    }
}
