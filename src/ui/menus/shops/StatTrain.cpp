// =============================================================================
// Menus: the stat list and stat training (WidgetStatTrain)
//
// The party menu's list of the chosen member's stats (rows: SMStatItem), with
// the member's XP to spend, total XP and XP to the next level under it. After
// a battle, A on a stat asks whether to raise it for its XP price; "yes"
// (WST_AButtonFunc) raises it by one.
//
// Used by: DollMenuLists (the party menu).
//
// ROM: 0x3AB10-0x3B880 (Rev 1), yaml piece unk_3ab10.
// =============================================================================
// BUILD: unk_3ab10 3ab10   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "borg/freeQueue.h"
#include "gameclasses/CharStats.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "lib/stringN64.h"

// The XP price of the stat being confirmed (set by Confirm, paid by Purchase).
// (.data: defined in src/pending_globals/StatTrain.cpp until build_rom.sh places .data)
extern u32 stat_EXP_price;

// The list, its title and the XP lines under it.
WidgetStatTrain::WidgetStatTrain() : WidgetTrainShop() {
    this->partyPicker = gPartyPicker;
    this->TitleWidget = WidgetB8(BORG8_TitleStats);
    this->TitleWidget->SetCoords(158, 81);
    this->Link(this->TitleWidget);
    this->SetColor(COLOR_RED1);
    this->scrollMenu = NULL;
    this->expToSpendT = WClipTXT(Cstring(ExpToSpend));
    this->Link(this->expToSpendT);
    Utilities::SetTextWidgetBoundsX(this->expToSpendT, 0, 640);
    this->expSpending = WClipTXT("000000000000");
    this->Link(this->expSpending);
    this->expRemaining = WClipTXT(Cstring(ExpTotal));
    this->Link(this->expRemaining);
    Utilities::SetTextWidgetBoundsX(this->expRemaining, 0, 640);
    this->expTotal = WClipTXT("000000000000");
    this->Link(this->expTotal);
    this->expTNL = WClipTXT(Cstring(ExpTNL));
    this->Link(this->expTNL);
    Utilities::SetTextWidgetBoundsX(this->expTNL, 0, 640);
    this->expPrice = WClipTXT("0000000000000");
    this->Link(this->expPrice);
    InitMenu();
}

// Nothing of its own to free (the base class frees the children).
WidgetStatTrain::~WidgetStatTrain() {}

// (Re)make the list, keeping the highlight and scroll position, and fill in the XP lines.
void WidgetStatTrain::InitMenu() {
    WSMSub* sub;
    u32 highlight = 0;
    this->partyPicker = gPartyPicker;
    CharSheet* chara = PARTY->Members[this->partyPicker];
    CharStats_s* stats = chara->Stats;
    if (this->scrollMenu) {
        // remake it, keeping the highlight and the scroll position
        sub = (WSMSub*)this->scrollMenu->substruct;
        highlight = sub->highlight;
        s16 xOff = sub->XOff;
        s16 yOff = sub->yOff;
        this->Unlink(this->scrollMenu);
        FREEQW(this->scrollMenu);
        this->scrollMenu = new WidgetFastScrollMenu(STAT_TOTAL);
        sub = (WSMSub*)this->scrollMenu->substruct;
        sub->XOff = xOff;
        sub->yOff = yOff;
    } else {
        this->scrollMenu = new WidgetFastScrollMenu(STAT_TOTAL);
        sub = (WSMSub*)this->scrollMenu->substruct;
    }
    this->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PURPLE1, 20);
    this->Link(this->scrollMenu);
    for (s32 i = 0; i < STAT_TOTAL; i++) {
        if (i != STAT_LV) this->scrollMenu->Append(new SMStatItem(stats, i));
    }
    if (sub->numChoices) {
        if (highlight) {
            if (sub->numChoices - 1 < (s32)highlight) sub->highlight = sub->numChoices - 1;
            else sub->highlight = highlight;
        }
        sprintf(Utilities::GetWidgetText(this->expSpending), "%ld", chara->EXP->spending);
        sprintf(Utilities::GetWidgetText(this->expTotal), "%ld", chara->EXP->total);
        s32 nextLevel = Entity::GetEXPTNL(chara);
        if (nextLevel == -1) sprintf(Utilities::GetWidgetText(this->expPrice), Cstring(ExpMax));
        else sprintf(Utilities::GetWidgetText(this->expPrice), "%ld", nextLevel - chara->EXP->total);
        this->Tick();
        this->scrollMenu->Update();
    }
}

// (Not used by this list: always 0.)
u32 WidgetStatTrain::unk() {
    return 0;
}

// Draws the children.
Gfx* WidgetStatTrain::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    RENDERCHILDREN();
}

// Keep the XP lines under the list, in the list's colour and bounds.
u8 WidgetStatTrain::Tick() {
    WidgetTrainShop::Tick();
    this->expSpending->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->expToSpendT->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->expTotal->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->expRemaining->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->expPrice->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->expTNL->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->expToSpendT->SetCoords(this->posX, this->posY + this->scrollMenu->GetHeight() + 4);
    this->expSpending->SetCoords(this->posX + this->expToSpendT->GetWidth() + 4, this->expToSpendT->posY);
    this->expRemaining->SetCoords(this->posX, this->expSpending->posY + this->expSpending->GetHeight());
    this->expTotal->SetCoords(this->expSpending->posX, this->expRemaining->posY);
    this->expTNL->SetCoords(this->posX, this->expTotal->posY + this->expTotal->GetHeight());
    this->expPrice->SetCoords(this->expSpending->posX, this->expTNL->posY);
    Utilities::SetWidgetBounds(this->expSpending, this->boundX0, this->boundY0, this->boundX1, this->boundY1);
    Utilities::SetWidgetBounds(this->expToSpendT, this->boundX0, this->boundY0, this->boundX1, this->boundY1);
    Utilities::SetWidgetBounds(this->expTotal, this->boundX0, this->boundY0, this->boundX1, this->boundY1);
    Utilities::SetWidgetBounds(this->expRemaining, this->boundX0, this->boundY0, this->boundX1, this->boundY1);
    Utilities::SetWidgetBounds(this->expPrice, this->boundX0, this->boundY0, this->boundX1, this->boundY1);
    Utilities::SetWidgetBounds(this->expTNL, this->boundX0, this->boundY0, this->boundX1, this->boundY1);
    return TickChildren();
}

// A: the highlighted stat (the party menu asks to confirm it).
BaseWidget* WidgetStatTrain::AFunc() {
    return this->scrollMenu->AFunc();
}

// C-down: describe the highlighted stat.
BaseWidget* WidgetStatTrain::CDownFunc() {
    BaseWidget* w = this->scrollMenu->AFunc();
    if (w == NULL) return NULL;
    u8 stat = w->varU8;
    CharStats_s* stats = PARTY->Members[this->partyPicker]->Stats;
    WHANDLE->AddWidget(new WidgetItemDetail(stats, stat));
    return NULL;
}

// Stats cost no gold.
u32 WidgetStatTrain::GetGoldPrice(u16 x) {
    return 0;
}

// The XP to raise the highlighted stat (-1: it can't go higher).
s32 WidgetStatTrain::GetExpPrice(u16 x) {
    BaseWidget* w = this->scrollMenu->AFunc();
    if (w == NULL) return 0;
    u8 stat = w->varU8;
    CharStats_s* stats = PARTY->Members[this->partyPicker]->Stats;
    if (CharStats::isStatCapped(stats, stat)) return -1;
    return CharStats::GetTraningPrice(stats, stat);
}

// Raise the stat by one and pay its XP.
void WidgetStatTrain::Purchase(u16 unused, u8 statInd) {
    CharSheet* chara = PARTY->Members[this->partyPicker];
    CharStats_s* stats = chara->Stats;
    u8 before = CharStats::GetBase2(stats, statInd);
    if (CharStats::isStatCapped(stats, statInd)) {
        ErrPopup(Cstring(StatTrainMax));
    } else {
        CharStats::AddBase(stats, statInd, 1);
        if (CharStats::GetBase2(stats, statInd) == before) {
            ErrPopup(Cstring(StatTrainMax));
        } else {
            chara->EXP->spending -= stat_EXP_price;
            pause_Substruct* pause = PauseSub;
            pause->dollmenu->lists->UpdateMenus(this->partyPicker);
            pause->dollmenu->lists->ShowEXPCosts();
            pause->dollmenu->charStats_widget->Update(chara);
        }
    }
}

// A on a stat: check it can be raised and paid for, then ask.
void WidgetStatTrain::Confirm(u16 x, u16 y) {
    CharSheet* chara = PARTY->Members[this->partyPicker];
    BaseWidget* w = this->scrollMenu->AFunc();
    if (w) {
        CharStats_s* stats = chara->Stats;
        u32 stat = w->varU8;
        stat_EXP_price = CharStats::GetTraningPrice(stats, stat);
        if (CharStats::isStatCapped(stats, stat)) {
            ErrPopup(Cstring(StatTrainMax));
        } else if (chara->EXP->spending < stat_EXP_price) {
            Gsprintf(Cstring(StatTrainCost), stat_EXP_price);
            ErrPopup(gGlobals.text);
        } else {
            Color32 textColor;
            char textColorPad[64 - 8];   // the original's 64-byte stack slots
            Color32 backColor;
            char backColorPad[64 - 8];
            Color32_Set(&textColor, COLOR_WHITE);
            Color32_Set(&backColor, COLOR_TAN);
            Gsprintf(Cstring(StatTrainConfirm), stat_EXP_price);
            WidgetChoiceDia* dia = new WidgetChoiceDia(2, gGlobals.text, 150, &textColor, &backColor, 0, 0, 0);
            BaseWidget* yes = WClipTXT(Cstring(Yes00));
            yes->AButtonFunc = WST_AButtonFunc;
            yes->varU8 = stat;
            yes->varU16 = this->partyPicker;
            dia->AppendScrollMenu(yes);
            dia->AppendScrollMenu(WClipTXT(Cstring(No00)));
            dia->Update();
            WHANDLE->AddWidget(dia);
        }
    }
}

// The widget kind for the handler: a plain menu part.
u32 WidgetStatTrain::GetNumber() {
    return WidgetN_Other;
}
