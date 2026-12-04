// =============================================================================
// Menus: the party menu's lists (DollMenuLists)
//
// The lists in the party ("doll") menu: the inventory, the spells, the skills
// and the stats. One list is shown at a time; L/R slide to the next one. After
// a battle (and at the trainer) the lists show what training costs, and after
// a battle a header tells how much experience everyone earned and who gained a
// level.
//
// Used by: WidgetDollMenu (the party menu), the pause menu.
//
// ROM: 0x31630-0x32480 (Rev 1): yaml pieces widget/DollMenuLists and
// unk_32150 together are this one original file.
// =============================================================================
// BUILD: widget/DollMenuLists 31630   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/Utilities.h"
#include "ui/GuiAnimation.h"
#include "gameclasses/entity.h"
#include "ui/font.h"
#include "lib/stringN64.h"
#include "audio/SFX.h"
#include "port/inv_sections.h"   // PORT (U98)

#define LIST_X 160                 // where the shown list sits
#define LIST_Y 101
#define LIST_SLIDE 140             // how far a list slides on L/R
#define SFX_LIST_SLIDE 0x73D

// Builds the lists (see InitMenu).
DollMenuLists::DollMenuLists(DollEquipmentMenu* menu, u8 sel) : WidgetMenu(), slides(8) {
    InitMenu(menu, sel);
}

// Unlinks the shown lists (the party menu frees them).
DollMenuLists::~DollMenuLists() {
    if (this->oldList) {
        this->Unlink(this->oldList);
        this->oldList = NULL;
    }
    this->Unlink(this->menus[this->menuIndex]);
    for (u8 i = 0; i < this->menuCount; i++) {
        if (this->menus[i]) delete this->menus[i];
    }
}

// Make the lists (which ones depends on why the pause menu is open) and, after
// a battle, the experience header.
void DollMenuLists::InitMenu(DollEquipmentMenu* menu, u8 sel) {
    this->menuIndex = sel;
    u8 picker = gPartyPicker;
    this->menuCount = 0;
    this->invMenu = NULL;
    this->skillMenu = NULL;
    this->spellMenu = NULL;
    this->statMenu = NULL;
    this->oldList = NULL;
    this->portInvMask = 0;   // PORT (U98)
    this->partyPicker = picker;
    CLEAR(&this->menus);
    if (DefaultPauseState || CombatPauseState || BarterPauseState) {
        this->invMenu = new WidgetInvShop(PARTY->Inventory, menu);
        this->menus[this->menuCount++] = this->invMenu;
        if (BarterPauseState) goto lists_made;   // shopping: only the inventory
    }
    this->spellMenu = new WidgetSpellTrain(false);
    this->menus[this->menuCount++] = this->spellMenu;
    this->skillMenu = new WidgetSkillTrain(false);
    this->menus[this->menuCount++] = this->skillMenu;
    if (gGlobals.pause.pauseMenuState != PauseMenuState_Train) {
        this->statMenu = new WidgetStatTrain();
        this->menus[this->menuCount++] = this->statMenu;
    }
    // PORT (U98, Q89): INVENTORY SECTIONS: four more pages (port/inv_sections.h), last and backwards (KEY ITEMS, ITEMS,
    // ARMOR, WEAPONS), so Right from ALL slides to WEAPONS, ARMOR, ITEMS, KEY ITEMS (U98b, Jeremy 2026-12-03: "it
    // should go Inventory -> Weapons -> Armor -> Items -> Key items"; Right goes back round the lists, Left on to the
    // spells as the ROM). invMenu is the page last shown (LRToggle): the equipment, a potion, crafting and the mouse
    // work on it.
    if (this->invMenu && (DefaultPauseState || CombatPauseState) && Port_InvSectionsOn()) {
        this->portInvMask = 1;
        for (u8 s = PORT_INV_SECTIONS - 1; s >= PORT_INV_WEAPONS; s--) {
            this->portInvMask |= (u8)(1 << this->menuCount);
            this->menus[this->menuCount++] = new WidgetInvShop(PARTY->Inventory, menu, s);
        }
    }
lists_made:
    if (this->menuIndex >= this->menuCount) this->menuIndex = this->menuCount - 1;
    this->menus[this->menuIndex]->SetCoords(LIST_X, LIST_Y);
    this->Link(this->menus[this->menuIndex]);
    for (s32 i = 0; i < this->menuCount; i++) {
        if (this->menus[i]) {
            if (i != this->menuIndex) this->menus[i]->SetCoords(20, LIST_Y);
            this->menus[i]->boundX0 = LIST_X;
            this->menus[i]->boundX1 = SCREEN_WIDTH - 20;
            this->menus[i]->boundY0 = LIST_Y;
            this->menus[i]->boundY1 = 205;
            this->menus[i]->Tick();
            this->menus[i]->scrollMenu->Update();
        }
    }
    this->background = NULL;
    this->expCost = NULL;
    this->expRemain = NULL;
    if (BattleResultsState) {
        BaseWidget* shadow = WidgetB8(BORG8_BarterBGShadow);
        shadow->SetCoords(5, 60);
        this->Link(shadow);
        this->background = WidgetB8(BORG8_BarterBG);
        this->background->SetCoords(0, 58);
        this->Link(this->background);
        BaseWidget* title = WidgetB8(BORG8_TitleTrain);
        title->SetCoords(90 - (title->GetWidth() >> 1), 88 - title->GetHeight());
        this->Link(title);
        u16 y = title->posY + title->GetHeight() + 4;
        Gsprintf(Cstring(EarnedExp), (s32)(gGlobals.expGained * 1.5f));
        BaseWidget* text = WClipTXT(gGlobals.text);
        text->SetColor(COLOR_RED1);
        text->SetCoords(20, y);
        Utilities::SetTextWidgetBoundsX(text, 20, 150);
        this->Link(text);
        u32 below = y + 4;
        y = text->GetHeight() + below;
        SlimFont;
        u8 leveled = false;
        for (u8 i = 0; i < PARTY->PartySize; i++) {
            if (PARTY->Members[i]) {
                // the experience was added already: compare the level without and with it
                Entity::ModExpTotal(PARTY->Members[i], -gGlobals.expGained);
                u32 before = Entity::GetLevel(PARTY->Members[i]);
                Entity::ModExpTotal(PARTY->Members[i], gGlobals.expGained);
                u32 after = Entity::GetLevel(PARTY->Members[i]);
                if (before < after) {
                    Gsprintf(Cstring(LevelUp), PARTY->Members[i]->name);
                    BaseWidget* levelUp = WClipTXT(gGlobals.text);
                    levelUp->SetColor(COLOR_RED1);
                    levelUp->SetCoords(20, y);
                    Utilities::SetTextWidgetBoundsX(levelUp, 20, 155);
                    this->Link(levelUp);
                    leveled = true;
                    y += levelUp->GetHeight();
                }
            }
        }
        if (leveled) PLAYSFX(BORG12_LevelUp, 0, gGlobals.VolSFX, 300, 60);
        NormalFont;
        this->expCost = new WidgetClipText(NULL, 20);
        this->expCost->SetColor(COLOR_RED1);
        this->expCost->SetCoords(20, 197 - this->expCost->GetHeight());
        this->Link(this->expCost);
        this->expRemain = new WidgetClipText(NULL, 20);
        this->expRemain->SetColor(COLOR_RED1);
        this->expRemain->SetCoords(20, this->expCost->posY + this->expCost->GetHeight());
        this->Link(this->expRemain);
        ShowEXPCosts();
    }
}

// The lists are drawn in the narrow font.
Gfx* DollMenuLists::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    Gfx* ret = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return ret;
}

// Run the slide animation; drop the list that slid away once it stops.
u8 DollMenuLists::Tick() {
    SlimFont;
    GuiAnimationManager* slider = &this->slides;
    slider->Tick(1);
    if (slider->present == 0 && this->oldList) {
        this->Unlink(this->oldList);
        this->oldList = NULL;
    }
    u8 state = TickChildren();
    NormalFont;
    return state;
}

// Is a list still sliding?
u32 DollMenuLists::m80038bc0() {
    if (this->oldList != NULL) return true;
    return this->slides.present;
}

// Another party member was chosen: refill every list.
void DollMenuLists::UpdateMenus(u8 member) {
    this->partyPicker = member;
    for (u8 i = 0; i < this->menuCount; i++) {
        if (this->menus[i]) this->menus[i]->InitMenu();
    }
}

// L (dir 1) / R (dir 0): slide to the previous / next list.
void DollMenuLists::LRToggle(u8 dir) {
    if (m80038bc0()) return;
    s16 slide = LIST_SLIDE;
    u8 next;
    if (dir == 0) {
        next = (this->menuIndex + this->menuCount + 1) % this->menuCount;
    } else {
        slide = -LIST_SLIDE;
        next = (this->menuIndex + this->menuCount - 1) % this->menuCount;
    }
    if (next != this->menuIndex) {
        // PORT (U98, Q89): an inventory page slides in made again from the party (what was done on another shows),
        // and becomes the one the equipment and the rest work on
        if (this->portInvMask & (1 << next)) {
            WidgetInvShop* page = (WidgetInvShop*)this->menus[next];
            page->PortRebuild();
            this->invMenu = page;
        }
        this->menus[next]->posX = LIST_X - slide;
        this->slides.AddItem(new GuiAnimatorS16(&this->menus[next]->posX,
                                               this->menus[this->menuIndex]->posX, 20,
                                               &double_array_0));
        this->slides.AddItem(new GuiAnimatorS16(&this->menus[this->menuIndex]->posX,
                                               slide + this->menus[this->menuIndex]->posX, 20,
                                               &double_array_0));
        this->Link(this->menus[next]);
        this->oldList = this->menus[this->menuIndex];
        this->menuIndex = next;
    }
    ShowEXPCosts();
    PLAYSFX(SFX_LIST_SLIDE, 0, 1.0f, 30, 0);
}

// After a battle: show what training the highlighted entry costs, and the XP left.
void DollMenuLists::ShowEXPCosts() {
    if (BattleResultsState) {
        BaseWidget* entry = this->menus[this->menuIndex]->AFunc();
        if (entry) {
            s32 price = this->menus[this->menuIndex]->GetExpPrice(entry->varU16);
            if (price == -1) N64strcpy(Utilities::GetWidgetText(this->expCost), Cstring(ExpCostMax));
            else sprintf(Utilities::GetWidgetText(this->expCost), Cstring(ExpCost), price);
        } else {
            N64strcpy(Utilities::GetWidgetText(this->expCost), " ");
        }
        this->partyPicker = gPartyPicker;
        sprintf(Utilities::GetWidgetText(this->expRemain), Cstring(ExpRemain),
                PARTY->Members[this->partyPicker]->EXP->spending);
    }
}

// The widget kind for the handler: a plain menu part.
u32 DollMenuLists::GetNumber() {
    return WidgetN_Other;
}
