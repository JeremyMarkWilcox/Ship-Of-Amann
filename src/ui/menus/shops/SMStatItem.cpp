// =============================================================================
// Menus: one row of the stat list (SMStatItem)
//
// A row of the party menu's stat list: the stat's name, its base value and,
// when gear or effects change it, the difference in brackets (green if up,
// red if down).
//
// Used by: WidgetStatTrain (the stat list).
//
// ROM: 0x3A690-0x3AB10 (Rev 1), yaml piece unk_3a690.
// =============================================================================
// BUILD: unk_3a690 3a690   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "gameclasses/CharStats.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

#define ROW_HEIGHT 11

// The row for stat statInd of these stats.
SMStatItem::SMStatItem(CharStats_s* pStats, u16 statInd) : BaseWidget() {
    char buff[64];
    this->stats = pStats;
    this->icon = NULL;
    this->baseLevel = NULL;
    this->modDiff = NULL;
    this->statName = NULL;
    this->nameX0 = 0;
    this->nameX1 = 0;
    if (pStats == NULL) {
        CRASH("SMStatItem", "pStats is NULL");
        return;
    }
    this->statName = WClipTXTSafe(Stat_labels[statInd]);
    this->statName->SetColor(COLOR_RED1);
    this->Link(this->statName);
    u16 base = CharStats::GetBase2(this->stats, statInd);
    sprintf(buff, "%d", base);
    this->baseLevel = WClipTXTSafe(buff);
    this->baseLevel->varU16 = base;
    this->baseLevel->SetColor(COLOR_RED1);
    this->Link(this->baseLevel);
    s16 diff = CharStats::getBaseModDiff(this->stats, statInd);
    if (diff) {
        // the difference: green if up, red if down
        u8 red = 0;
        u8 green, alpha;
        if (diff < 0) {
            red = 0x80;
            green = 0;
            alpha = 0xFF;
            sprintf(buff, "(%d)", diff);
        } else {
            green = 0x80;
            alpha = 0xFF;
            sprintf(buff, "(+%d)", diff);
        }
        this->modDiff = WClipTXTSafe(buff);
        this->modDiff->SetColor(red, green, 0, alpha);
        this->modDiff->varU16 = diff;
        this->Link(this->modDiff);
    }
    this->varU8 = statInd;
}

// Nothing of its own to free (the base class frees the children).
SMStatItem::~SMStatItem() {}

// Draws the children.
Gfx* SMStatItem::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    RENDERCHILDREN();
}

// Lay out the parts: name, base value, difference.
u8 SMStatItem::Tick() {
    if (this->statName) {
        if (this->icon) {
            this->icon->SetCoords(this->posX, this->posY);
            this->icon->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->icon->col.A = this->col.A;
        }
        if (this->modDiff) {
            this->modDiff->SetCoords(this->posX + 100, this->posY);
            this->modDiff->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->modDiff->col.A = this->col.A;
        }
        this->baseLevel->SetCoords(this->posX + 79, this->posY);
        this->baseLevel->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
        this->baseLevel->col.A = this->col.A;
        this->nameX1 = this->posX + 140;
        this->nameX0 = this->posX;
        this->statName->SetCoords(this->nameX0, this->posY);
        Utilities::SetTextWidgetBoundsX(this->statName, this->nameX0, this->nameX1);
        this->statName->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
        this->statName->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
    }
    return TickChildren();
}

// As wide as the text's bounds (0 without text).
u16 SMStatItem::GetWidth() {
    u16 w;
    if (this->statName) w = this->boundX1 - this->boundX0;
    else w = 0;
    return w;
}

// One list row high.
u16 SMStatItem::GetHeight() {
    return ROW_HEIGHT;
}

// The base value text.
BaseWidget* SMStatItem::AFunc() {
    return this->baseLevel;
}

// The widget kind for the handler: a plain menu part.
u32 SMStatItem::GetNumber() {
    return WidgetN_Other;
}
