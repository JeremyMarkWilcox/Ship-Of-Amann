// =============================================================================
// Menus: one row of the spell list (WidgetSpellEntry)
//
// A row of the party menu's spell list: the spell's aspect, school and own
// icons, its rank and its name.
//
// Used by: WidgetSpellTrain (the spell list and the trainer).
//
// ROM: 0x39190-0x39610 (Rev 1), yaml piece widget/SpellEntry (the third
// original file in unk_37940).
// =============================================================================
// BUILD: widget/SpellEntry 39190   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "ui/menuImages.h"
#include "gameclasses/spells.h"
#include "lib/stringN64.h"

#define ROW_HEIGHT 13

// A list entry for spell: its name and rank.
WidgetSpellEntry::WidgetSpellEntry(SpellInstance* spell) : BaseWidget() {
    this->nameX0 = 0;
    this->nameX1 = 0;
    this->spell = spell;
    this->aspectIcon = NULL;
    this->SchoolIcon = NULL;
    this->SpellIcon = NULL;
    this->SpelllRank = NULL;
    this->SpellName = NULL;
    u32 aspect = 0;
    u32 school = 0;
    u32 icon = 0;
    GetSpellIcons(spell->base.id, &aspect, &school, &icon);
    if (aspect) {
        this->aspectIcon = WidgetB8(aspect);
        this->Link(this->aspectIcon);
    }
    if (school) {
        this->SchoolIcon = WidgetB8(school);
        this->Link(this->SchoolIcon);
    }
    if (icon) {
        this->SpellIcon = WidgetB8(icon);
        this->Link(this->SpellIcon);
    }
    this->SpellName = WClipTXTSafe(this->spell->base.name);
    this->SpellName->SetColor(COLOR_RED1);
    this->Link(this->SpellName);
    char buff[64];
    sprintf(buff, "%d", this->spell->level);
    this->SpelllRank = WClipTXTSafe(buff);
    this->SpelllRank->SetColor(COLOR_RED1);
    this->SpelllRank->varU16 = this->spell->level;
    this->Link(this->SpelllRank);
}

// Nothing of its own to free (the base class frees the children).
WidgetSpellEntry::~WidgetSpellEntry() {}

// Draws the children.
Gfx* WidgetSpellEntry::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    RENDERCHILDREN();
}

// Lay out the parts: three icons, the rank, then the name.
u8 WidgetSpellEntry::Tick() {
    if (this->SpellName) {
        if (this->aspectIcon) {
            this->aspectIcon->SetCoords(this->posX, this->posY);
            this->aspectIcon->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->aspectIcon->col.A = this->col.A;
        }
        if (this->SchoolIcon) {
            this->SchoolIcon->SetCoords(this->posX + 12, this->posY);
            this->SchoolIcon->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->SchoolIcon->col.A = this->col.A;
        }
        if (this->SpellIcon) {
            this->SpellIcon->SetCoords(this->posX + 24, this->posY);
            this->SpellIcon->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->SpellIcon->col.A = this->col.A;
        }
        this->SpelllRank->SetCoords(this->posX + 36, this->posY);
        this->SpelllRank->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
        this->SpelllRank->col.A = this->col.A;
        this->nameX1 = this->posX + 140;
        this->nameX0 = this->posX + 50;
        this->SpellName->SetCoords(this->nameX0, this->posY);
        Utilities::SetTextWidgetBoundsX(this->SpellName, this->nameX0, this->nameX1);
        this->SpellName->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
        this->SpellName->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
    }
    return TickChildren();
}

// As wide as the text's bounds (0 without text).
u16 WidgetSpellEntry::GetWidth() {
    u16 w;
    if (this->SpellName) w = this->boundX1 - this->boundX0;
    else w = 0;
    return w;
}

// One list row high.
u16 WidgetSpellEntry::GetHeight() {
    return ROW_HEIGHT;
}

// The rank text.
BaseWidget* WidgetSpellEntry::AFunc() {
    return this->SpelllRank;
}

// The widget kind for the handler: a plain menu part.
u32 WidgetSpellEntry::GetNumber() {
    return WidgetN_Other;
}
