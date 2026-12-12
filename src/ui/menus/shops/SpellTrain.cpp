// =============================================================================
// Menus: the spell list and the spell trainer (WidgetSpellTrain)
//
// The party menu's list of the chosen member's spells (rows:
// WidgetSpellEntry), or, at a trainer, the spells the trainer teaches. A on a
// lesson checks that the member can learn it (a wizard of high enough rank
// and of the right school, not past the trainer's or the spell's highest
// rank), then asks for confirmation with the price in XP (and gold, except at
// Lady Oriana's and after a battle); "yes" (WST_AButtonFunc) buys it. The
// first spell ever learned shows a hint.
//
// Used by: DollMenuLists (the party menu), WidgetMenuSpells (the trainer).
//
// ROM: 0x39610-0x3A690 (Rev 1), yaml piece widget/SpellTrain (the fourth
// original file in unk_37940).
// =============================================================================
// BUILD: widget/SpellTrain 39610   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/menuPrompt.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "borg/freeQueue.h"
#include "gameclasses/CharSkills.h"
#include "gameclasses/spells.h"
#include "gameclasses/party.h"
#include "game/Flagindecies.h"
#include "lib/stringN64.h"

#define HINT_X 23                  // where the first-spell hint goes
#define HINT_Y 70

// The price of the lesson being confirmed (set by Confirm, paid by Purchase).
// (.data: defined in src/pending_globals/SpellTrain.cpp until build_rom.sh places .data)
extern u32 exp_magic_price;
extern u32 gold_magic_price;

// The member's spells, or the trainer's (hideTitle: at the trainer).
WidgetSpellTrain::WidgetSpellTrain(bool hideTitle) : WidgetTrainShop() {
    this->isTraining = hideTitle;
    this->partyPicker = gPartyPicker;
    if (!hideTitle) {
        this->TitleWidget = WidgetB8(BORG8_TitleSpells);
        this->TitleWidget->SetCoords(158, 81);
        this->Link(this->TitleWidget);
    } else this->TitleWidget = NULL;
    this->SetColor(COLOR_RED1);
    this->scrollMenu = NULL;
    InitMenu();
}

// Nothing of its own to free (the base class frees the children).
WidgetSpellTrain::~WidgetSpellTrain() {}

// (Re)make the list, keeping the highlight and scroll position.
void WidgetSpellTrain::InitMenu() {
    WSMSub* sub;
    SpellBook* spells;
    s32 count = 0;
    this->partyPicker = gPartyPicker;
    if (this->isTraining) spells = gGlobals.pause.ShopSpells;
    else spells = PARTY->Members[this->partyPicker]->spellbook;
    if (spells) count = spells->count;
    u32 highlight = 0;
    if (this->scrollMenu) {
        // remake it, keeping the highlight and the scroll position
        sub = (WSMSub*)this->scrollMenu->substruct;
        highlight = sub->highlight;
        s16 xOff = sub->XOff;
        s16 yOff = sub->yOff;
        this->Unlink(this->scrollMenu);
        FREEQW(this->scrollMenu);
        this->scrollMenu = new WidgetFastScrollMenu(count);
        sub = (WSMSub*)this->scrollMenu->substruct;
        sub->XOff = xOff;
        sub->yOff = yOff;
    } else {
        this->scrollMenu = new WidgetFastScrollMenu(count);
        sub = (WSMSub*)this->scrollMenu->substruct;
    }
    this->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    this->Link(this->scrollMenu);
    SetArrows();
    for (s32 i = 0; i < count; i++) {
        SpellInstance* spell = spells->spells[i];
        if (spell) {
            WidgetSpellEntry* entry = new WidgetSpellEntry(spell);
            this->scrollMenu->Append(entry);
            entry->varU16 = spell->base.id;
            entry->varU8 = i;
        }
    }
    if (sub->numChoices) {
        if (highlight) {
            if (sub->numChoices - 1 < (s32)highlight) {
                sub->highlight = 0;
                sub->yOff = 0;
                sub->yTarget = 0;
            } else sub->highlight = highlight;
        }
        this->Tick();
        this->scrollMenu->Update();
    }
}

// (Not used by this list: always 0.)
u32 WidgetSpellTrain::unk() {
    return 0;
}

// Draws the children.
Gfx* WidgetSpellTrain::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    RENDERCHILDREN();
}

// Runs the list part, then the children.
u8 WidgetSpellTrain::Tick() {
    WidgetTrainShop::Tick();
    return TickChildren();
}

// A: the highlighted lesson (the party menu asks to confirm it).
BaseWidget* WidgetSpellTrain::AFunc() {
    return this->scrollMenu->AFunc();
}

// C-down: describe the highlighted spell.
BaseWidget* WidgetSpellTrain::CDownFunc() {
    u8 slot;
    SpellInstance* spell;
    CharSheet* chara = PARTY->Members[this->partyPicker];
    BaseWidget* w = this->scrollMenu->AFunc();
    if (w == NULL) return NULL;
    if (this->isTraining) {
        gGlobals.pause.ShopSpells->HaveSpell(w->varU16, &slot);
        spell = gGlobals.pause.ShopSpells->spells[slot];
    } else {
        chara->spellbook->HaveSpell(w->varU16, &slot);
        spell = chara->spellbook->spells[slot];
    }
    if (spell == NULL) return NULL;
    WHANDLE->AddWidget(new WidgetItemDetail(spell));
    return NULL;
}

// The gold a lesson costs: 200 for a new spell.
u32 WidgetSpellTrain::GetGoldPrice(u16 id) {
    u8 slot;
    CharSheet* chara = PARTY->Members[this->partyPicker];
    if (chara->spellbook->HaveSpell(id, &slot)) return TempSpell::GetGoldPrice(chara->spellbook->spells[slot]);
    return 200;
}

// The XP a lesson costs (-1: the spell's highest rank); after a battle full
// price, at a trainer 80%. A new spell costs what rank 0 -> 1 costs.
s32 WidgetSpellTrain::GetExpPrice(u16 id) {
    u8 slot;
    u32 price;
    SpellInstance* spell;
    CharSheet* chara = PARTY->Members[this->partyPicker];
    float discount = 0.8f;
    if (BattleResultsState) discount = 1.0f;
    if (chara->spellbook->HaveSpell(id, &slot)) {
        spell = chara->spellbook->spells[slot];
        price = (u32)TempSpell::GetExpPrice(spell) * discount;
        if (TempSpell::IsMaxRank(spell)) price = -1;
    } else {
        gGlobals.pause.ShopSpells->HaveSpell(id, &slot);
        spell = gGlobals.pause.ShopSpells->spells[slot];
        u8 level = spell->level;
        spell->level = 0;
        price = (u32)TempSpell::GetExpPrice(spell) * discount;
        spell->level = level;
    }
    return price;
}

// Is the trainer someone other than Lady Oriana (who trains for free)?
bool shopkeepNotOriana(void) {
    return gGlobals.playerCharStruct.current_shopkeep != entityList[EntInd_Oriana] + (DB_ENTITY << 8);
}

// Learn the spell (or its next rank) and pay for it.
void WidgetSpellTrain::Purchase(u16 id, u8 slotIndex) {
    u8 slot[8];
    bool newSpell = false;
    CharSheet* chara = PARTY->Members[this->partyPicker];
    SpellBook* book = chara->spellbook;
    slot[0] = 0;
    u32 afterBattle = BattleResultsState;
    if (book->HaveSpell(id, slot)) {
        SpellInstance* spell = book->spells[slot[0]];
        if (TempSpell::IsMaxRank(spell)) {
            ErrPopup(Cstring(SpellTrainMax));
            return;
        }
        spell->level++;
    } else {
        newSpell = true;
        book->NewSpell(id, 1);
    }
    chara->EXP->spending -= exp_magic_price;
    if (!afterBattle) PARTY->Gold -= gold_magic_price;   // after a battle training costs only XP
    pause_Substruct* pause = PauseSub;
    pause->dollmenu->lists->UpdateMenus(this->partyPicker);
    if (pause->dollmenu->spells_widget) {
        pause->dollmenu->spells_widget->SetHighlight();
        pause->dollmenu->spells_widget->GetPrices();
    } else pause->dollmenu->lists->ShowEXPCosts();
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->GoldText), "%d", PARTY->Gold);
    pause->dollmenu->charStats_widget->Update(chara);
    if (newSpell && !getEventFlag(FLAG_LearnedFirstSpell)) {
        // the first spell ever: explain how to cast in combat
        setEventFlag(FLAG_LearnedFirstSpell, true);
        WHANDLE->AddWidget(new WidgetMenuPrompt(Cstring(NewSpellPrompt), HINT_X, HINT_Y, COLOR_RED1));
    }
}

// A on a lesson: check it can be learned here and paid for, then ask.
// teacherLV: the highest rank the trainer teaches.
void WidgetSpellTrain::Confirm(u16 id, u16 teacherLV) {
    CharSheet* chara = PARTY->Members[this->partyPicker];
    gold_magic_price = 0;
    exp_magic_price = 0;
    u32 notOriana = shopkeepNotOriana();
    s8 wizard = chara->Skills->capSkillBaseMax(SKILL_Wizard);
    if (wizard == -1) {
        ErrPopup(Cstring(SpellWizardOnly));
        return;
    }
    u8 slot;
    u32 afterBattle = BattleResultsState;
    float discount = 0.8f;
    if (afterBattle) discount = 1.0f;
    if (chara->spellbook->HaveSpell(id, &slot)) {
        // the next rank of a known spell
        SpellInstance* spell = chara->spellbook->spells[slot];
        if (teacherLV <= spell->level) {
            ErrPopup(Cstring(SpellTeacherMax));
            return;
        }
        if (TempSpell::IsMaxRank(spell)) {
            ErrPopup(Cstring(SpellTrainMax));
            return;
        }
        gold_magic_price = TempSpell::GetGoldPrice(spell);
        exp_magic_price = (u32)TempSpell::GetExpPrice(spell) * discount;
    } else {
        // a new spell
        gGlobals.pause.ShopSpells->HaveSpell(id, &slot);
        SpellInstance* spell = gGlobals.pause.ShopSpells->spells[slot];
        if (wizard < spell->wizard) {
            ErrPopup(Cstring(SpellWizardLow));
            return;
        }
        u8 school = chara->EXP->school;
        if (school != SCHOOL_Chaos && spell->school != SCHOOL_NONE && school != spell->school) {
            ErrPopup(Cstring(SpellWrongSchool));
            return;
        }
        gold_magic_price = 200;
        u8 level = spell->level;   // the price of rank 0 -> 1
        spell->level = 0;
        exp_magic_price = (u32)TempSpell::GetExpPrice(spell) * discount;
        spell->level = level;
    }
    if (!notOriana) gold_magic_price = 0;   // Lady Oriana trains for free
    if (!afterBattle) {
        if (chara->EXP->spending < exp_magic_price || gold_magic_price > PARTY->Gold) {
            // (the message with the gold part whenever it isn't Lady Oriana, as in the ROM)
            if (notOriana) Gsprintf(Cstring(SpellExpGCost), exp_magic_price, gold_magic_price);
            else Gsprintf(Cstring(SpellExpCost), exp_magic_price);
            ErrPopup(gGlobals.text);
            return;
        }
    } else {
        // after a battle training costs only XP
        if (chara->EXP->spending < exp_magic_price) {
            Gsprintf(Cstring(SpellExpCost), exp_magic_price);
            ErrPopup(gGlobals.text);
            return;
        }
        gold_magic_price = 0;
    }
    if (gold_magic_price) Gsprintf(Cstring(SpellExpGCostConfirm), exp_magic_price, gold_magic_price);
    else Gsprintf(Cstring(SpellExpCostConfirm), exp_magic_price);
    Color32 textColor;
    Color32 backColor;
    Color32_Set(&textColor, COLOR_WHITE);
    Color32_Set(&backColor, COLOR_TAN);
    WidgetChoiceDia* dia = new WidgetChoiceDia(2, gGlobals.text, 150, &textColor, &backColor, 0, 0, 0);
    WidgetClipText* yes = WClipTXT(Cstring(Yes00));
    yes->AButtonFunc = WST_AButtonFunc;
    yes->varU16 = id;
    yes->varU8 = slot;
    dia->AppendScrollMenu(yes);
    dia->AppendScrollMenu(WClipTXT(Cstring(No00)));
    dia->Update();
    WHANDLE->AddWidget(dia);
}

// Replace every ch0 in str by ch1. (Not called.)
void ReplaceChar(char* str, char ch0, char ch1) {
    while (*str) {
        if (*str == ch0) *str = ch1;
        str++;
    }
}

// The widget kind for the handler: a plain menu part.
u32 WidgetSpellTrain::GetNumber() {
    return WidgetN_Other;
}

// PORT (U113, Q95): Confirm's refusals, in Confirm's order, for the trainer's cost lines (WidgetMenuSpells::GetPrices).
const char* WidgetSpellTrain::PortWhyNot(u16 id, u16 teacherLV) {
    static char buf[32];
    CharSheet* chara = PARTY->Members[this->partyPicker];
    s8 wizard = chara->Skills->capSkillBaseMax(SKILL_Wizard);
    if (wizard == -1) return "Needs the Wizard skill";
    u8 slot;
    if (chara->spellbook->HaveSpell(id, &slot)) {
        SpellInstance* spell = chara->spellbook->spells[slot];
        if (teacherLV <= spell->level) return "Can't train you further";
        if (TempSpell::IsMaxRank(spell)) return "Already mastered";
        return NULL;
    }
    if (!gGlobals.pause.ShopSpells || !gGlobals.pause.ShopSpells->HaveSpell(id, &slot)) return NULL;
    SpellInstance* spell = gGlobals.pause.ShopSpells->spells[slot];
    if (wizard < spell->wizard) {
        snprintf(buf, sizeof buf, "Needs Wizard %d", (int)spell->wizard);
        return buf;
    }
    u8 school = chara->EXP->school;
    if (school != SCHOOL_Chaos && spell->school != SCHOOL_NONE && school != spell->school) return "Not of your school";
    return NULL;
}
