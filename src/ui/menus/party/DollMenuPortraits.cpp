// =============================================================================
// Menus: the party menu's portraits (DollMenuPortraits)
//
// The party's portraits at the top of the party menu: the chosen member's big
// and the others small, with the chosen member's name and aspect/school icons.
// C-left/C-right slide the portraits round to the next member.
//
// Used by: WidgetDollMenu (the party menu).
//
// ROM: 0x3B880-0x3C650 (Rev 1), yaml piece widget/HealthGold (its first original
// file; WidgetHealthGold, src/ui/menus/HealthGold.cpp, starts at 0x3C650: its
// constants come after this file's vtable in .rodata).
// The constructor: matched in patch mode, from an earlier closer attempt.
// SchoolAspectIcons: support's patch-mode win. The animators' goals are const
// references (temporaries on the stack).
// =============================================================================
// BUILD: widget/HealthGold 3b880   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "include_rom.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/GuiAnimation.h"
#include "ui/menuImages.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "ui/font.h"
#include "lib/stringN64.h"

#define BIG_PORTRAIT 40            // the chosen member's portrait size
#define SMALL_PORTRAIT 24          // the others'
#define HP_BAR_WIDTH 80
#define FADE_TIME 15

// The portraits, starting with the selected member.
DollMenuPortraits::DollMenuPortraits(Party* party, u8 size, u8 selected)
    : WidgetMenu(), partySize(size), selectedMember(selected), aniManage(22) {
    u32 icon;
    CharSheet** members = party->Members;
    u32* iconP = &icon;
    for (u8 i = this->selectedMember, j = i; i < this->selectedMember + this->partySize;
         j = (u32)(++i) % this->partySize) {
        WidgetBorg8** portrait = &this->portraits[j];
        WidgetClipText** name = &this->names[j];
        CharSheet* chara = members[j];
        *name = WClipTXTSafe(members[j]->name);
        (*name)->SetCoords(69, 28);
        (*name)->SetColor(130, 80, 80, 0);
        this->Link(*name);
        *portrait = WidgetB8Port(chara->ID);
        u16 portraitSize = SMALL_PORTRAIT;
        // (written this way to match the original: the byte offset first, then the
        // height array's start in a pointer of its own, cleared after use so it isn't
        // moved out of the loop; the width pointer is the start plus the index)
        u32 off = j * 2;
        u16* base = (u16*)this->Hs;   // PORT: explicit cast (C++ won't convert between these pointer types; same reads as before)
        u16* h = (u16*)((u8*)base + off);
        base = 0;
        if (j == this->selectedMember) portraitSize = BIG_PORTRAIT;
        u16* w = (u16*)this->Ws;   // PORT: explicit cast (C++ won't convert between these pointer types; same reads as before)
        w += j;
        *h = portraitSize;
        *w = portraitSize;
        (*portrait)->SetHeight(*h);
        (*portrait)->SetWidth(*w);
        u16 index = GETINDEX(chara->ID);
        WidgetBorg8* p = *portrait;
        p->varU8 = j;
        p->varU16 = index;
        this->Link(*portrait);
    }
    // the others to the right of the selected one (the cases fall through)
    switch (this->partySize) {
    case 4:
        this->portraits[(this->selectedMember + 3) % this->partySize]->SetCoords(123, 37);
        this->portraits[(this->selectedMember + 3) % this->partySize]->posX += 2;
        this->portraits[(this->selectedMember + 3) % this->partySize]->posY += 2;
    case 3:
        this->portraits[(this->selectedMember + 2) % this->partySize]->SetCoords(94, 37);
        this->portraits[(this->selectedMember + 2) % this->partySize]->posX += 2;
        this->portraits[(this->selectedMember + 2) % this->partySize]->posY += 2;
    case 2:
        this->portraits[(this->selectedMember + 1) % this->partySize]->SetCoords(65, 37);
        this->portraits[(this->selectedMember + 1) % this->partySize]->posX += 2;
        this->portraits[(this->selectedMember + 1) % this->partySize]->posY += 2;
    case 1:
        this->portraits[this->selectedMember]->SetCoords(20, 24);
        this->portraits[this->selectedMember]->posX += 2;
        this->portraits[this->selectedMember]->posY += 2;
    }
    this->names[this->selectedMember]->col.A = 0xFF;
    this->aspectIcon = NULL;
    this->schoolIcon = NULL;
    WidgetBorg8* portrait = this->portraits[this->selectedMember];
    getAspectIcon(members[this->selectedMember]->EXP->GetAspect(), iconP);
    this->aspectIcon = WidgetB8(icon);
    this->aspectIcon->SetCoords(portrait->posX, portrait->posY + portrait->GetHeight() + 4);
    this->aspectIcon->varU16 = members[this->selectedMember]->EXP->GetAspect();
    this->Link(this->aspectIcon);
    getSchoolIcon(members[this->selectedMember]->EXP->school, iconP);
    if (icon) {
        this->schoolIcon = WidgetB8(icon);
        this->schoolIcon->SetCoords(this->aspectIcon->posX + this->aspectIcon->GetWidth() + 2, this->aspectIcon->posY);
        this->schoolIcon->varU16 = members[this->selectedMember]->EXP->school;
        this->Link(this->schoolIcon);
    }
}

// Nothing of its own to free (the base class frees the children).
DollMenuPortraits::~DollMenuPortraits() {}

// Are the portraits still sliding?
u32 DollMenuPortraits::AnimationCount() {
    return this->aniManage.present;
}

// C-right (dir 0) / C-left (dir 1): slide the portraits to the next / previous
// member and fade the name and icons over.
void DollMenuPortraits::SchoolAspectIcons(u8 dir) {
    u8 i;   // (one counter for both loops, as in the ROM)
    u16 oldSel;
    u16 newSel;
    u32 icon;
    u16* keep;
    s32 step;
    if (AnimationCount() || this->partySize < 2) return;
    if (dir == 0) {
        s32 next = this->partySize + 1;
        newSel = (this->selectedMember + next) % this->partySize;
        keep = &oldSel;
        step = -1;
        oldSel = this->selectedMember;
    } else {
        s32 prev = this->partySize - 1;
        newSel = (this->selectedMember + prev) % this->partySize;
        keep = &newSel;
        step = 1;
    }
    // every portrait slides into the place of its neighbour
    for (i = 0; i < this->partySize; i++) {
        u8 to = (s32)(i + step + this->partySize) % (s32)this->partySize;
        this->aniManage.AddItem(new GuiAnimatorS16(&this->portraits[i]->posX, this->portraits[to]->posX, FADE_TIME, &double_array_0));
        this->aniManage.AddItem(new GuiAnimatorS16(&this->portraits[i]->posY, this->portraits[to]->posY, FADE_TIME, &double_array_0));
        this->aniManage.AddItem(new GuiAnimatorS16(&this->Ws[i], this->Ws[to], FADE_TIME, &double_array_0));
        this->aniManage.AddItem(new GuiAnimatorS16(&this->Hs[i], this->Hs[to], FADE_TIME, &double_array_0));
    }
    this->aniManage.AddItem(new GuiAnimatorU8(&this->names[this->selectedMember]->col.A, 0, FADE_TIME, &double_array_0));
    this->aniManage.AddItem(new GuiAnimatorU8(&this->names[newSel]->col.A, 0xFF, FADE_TIME, &double_array_0));
    // draw order: all but one portrait to the front again
    for (i = 0; i < this->partySize; i++) {
        if (i != *keep) {
            this->Unlink(this->portraits[i]);
            this->Link(this->portraits[i]);
        }
    }
    this->selectedMember = newSel;
    CharSheet* chara = PARTY->Members[this->selectedMember];
    u8 aspect = chara->EXP->GetAspect();
    WidgetBorg8* old = this->aspectIcon;
    if (old->varU16 != aspect) {
        // fade the old aspect icon out and the new one in
        GuiAnimator* fadeOut = new GuiAnimatorU8(&old->col.A, 0, FADE_TIME, &double_array_0);
        this->aniManage.AddItem(new GuiAnimatorL(fadeOut, old));
        getAspectIcon(aspect, &icon);
        this->aspectIcon = WidgetB8(icon);
        this->aspectIcon->SetCoords(old->posX, old->posY);
        WidgetBorg8* fresh = this->aspectIcon;
        fresh->col.A = 0;
        fresh->varU16 = aspect;
        this->Link(this->aspectIcon);
        this->aniManage.AddItem(new GuiAnimatorU8(&this->aspectIcon->col.A, 0xFF, FADE_TIME, &double_array_0));
    }
    WidgetBorg8* oldSchool = this->schoolIcon;
    u8 school = chara->EXP->school;
    if (oldSchool) {
        if (oldSchool->varU16 == school) return;
        GuiAnimator* fadeOut = new GuiAnimatorU8(&oldSchool->col.A, 0, FADE_TIME, &double_array_0);
        this->aniManage.AddItem(new GuiAnimatorL(fadeOut, oldSchool));
    }
    getSchoolIcon(school, &icon);
    if (icon) {
        this->schoolIcon = WidgetB8(icon);
        this->schoolIcon->SetCoords(this->aspectIcon->posX + this->aspectIcon->GetWidth() + 2, this->aspectIcon->posY);
        this->schoolIcon->col.A = 0;
        this->schoolIcon->varU16 = school;
        this->Link(this->schoolIcon);
        this->aniManage.AddItem(new GuiAnimatorU8(&this->schoolIcon->col.A, 0xFF, FADE_TIME, &double_array_0));
    } else this->schoolIcon = NULL;
}

// PORT (Jeremy, 2026-12-14): straight to `member`: each portrait slides once to its new place (the big one's or a
// small one's, the constructor's layout), not a slide per member between; the name and icons fade as a step's do
void DollMenuPortraits::PortJumpTo(u8 member) {
    if (AnimationCount() || this->partySize < 2 || member >= this->partySize || member == this->selectedMember) return;
    // the places as they are now (slot 0 the big one's, then to its right), read from the portraits in them: the
    // page may sit moved (a pause section's offset)
    s16 slotX[4], slotY[4], slotW[4], slotH[4];
    for (u8 j = 0; j < this->partySize; j++) {
        u8 slot = (u8)((j - this->selectedMember + this->partySize) % this->partySize);
        slotX[slot] = this->portraits[j]->posX;
        slotY[slot] = this->portraits[j]->posY;
        slotW[slot] = this->Ws[j];
        slotH[slot] = this->Hs[j];
    }
    for (u8 i = 0; i < this->partySize; i++) {
        u8 slot = (u8)((i - member + this->partySize) % this->partySize);
        this->aniManage.AddItem(new GuiAnimatorS16(&this->portraits[i]->posX, slotX[slot], FADE_TIME, &double_array_0));
        this->aniManage.AddItem(new GuiAnimatorS16(&this->portraits[i]->posY, slotY[slot], FADE_TIME, &double_array_0));
        this->aniManage.AddItem(new GuiAnimatorS16(&this->Ws[i], slotW[slot], FADE_TIME, &double_array_0));
        this->aniManage.AddItem(new GuiAnimatorS16(&this->Hs[i], slotH[slot], FADE_TIME, &double_array_0));
    }
    this->aniManage.AddItem(new GuiAnimatorU8(&this->names[this->selectedMember]->col.A, 0, FADE_TIME, &double_array_0));
    this->aniManage.AddItem(new GuiAnimatorU8(&this->names[member]->col.A, 0xFF, FADE_TIME, &double_array_0));
    this->Unlink(this->portraits[member]);   // (the big one in front)
    this->Link(this->portraits[member]);
    this->selectedMember = member;
    CharSheet* chara = PARTY->Members[member];
    u32 icon;
    u8 aspect = chara->EXP->GetAspect();
    WidgetBorg8* old = this->aspectIcon;
    if (old->varU16 != aspect) {
        GuiAnimator* fadeOut = new GuiAnimatorU8(&old->col.A, 0, FADE_TIME, &double_array_0);
        this->aniManage.AddItem(new GuiAnimatorL(fadeOut, old));
        getAspectIcon(aspect, &icon);
        this->aspectIcon = WidgetB8(icon);
        this->aspectIcon->SetCoords(old->posX, old->posY);
        this->aspectIcon->col.A = 0;
        this->aspectIcon->varU16 = aspect;
        this->Link(this->aspectIcon);
        this->aniManage.AddItem(new GuiAnimatorU8(&this->aspectIcon->col.A, 0xFF, FADE_TIME, &double_array_0));
    }
    WidgetBorg8* oldSchool = this->schoolIcon;
    u8 school = chara->EXP->school;
    if (oldSchool) {
        if (oldSchool->varU16 == school) return;
        GuiAnimator* fadeOut = new GuiAnimatorU8(&oldSchool->col.A, 0, FADE_TIME, &double_array_0);
        this->aniManage.AddItem(new GuiAnimatorL(fadeOut, oldSchool));
    }
    getSchoolIcon(school, &icon);
    if (icon) {
        this->schoolIcon = WidgetB8(icon);
        this->schoolIcon->SetCoords(this->aspectIcon->posX + this->aspectIcon->GetWidth() + 2, this->aspectIcon->posY);
        this->schoolIcon->col.A = 0;
        this->schoolIcon->varU16 = school;
        this->Link(this->schoolIcon);
        this->aniManage.AddItem(new GuiAnimatorU8(&this->schoolIcon->col.A, 0xFF, FADE_TIME, &double_array_0));
    } else this->schoolIcon = NULL;
}

// Drawn in the narrow font.
Gfx* DollMenuPortraits::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    Gfx* ret = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return ret;
}

// Run the slide and size the portraits.
u8 DollMenuPortraits::Tick() {
    this->aniManage.Tick(1);
    for (u8 i = 0; i < this->partySize; i++) {
        this->portraits[i]->SetHeight(this->Hs[i]);
        this->portraits[i]->SetWidth(this->Ws[i]);
    }
    return TickChildren();
}
