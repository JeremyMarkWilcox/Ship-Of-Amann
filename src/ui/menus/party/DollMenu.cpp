// =============================================================================
// Menus: the party ("doll") menu
//
// The middle section of the pause menu: the party's portraits, the chosen
// member's health and gold, their equipment slots (on the normal and combat
// pause menu), the lists of items, skills and spells, plus the spell trainer
// (training) or the barter widget (shopping). C-left/C-right switch the
// party member.
//
// Used by: PauseWidget (widget/bigAssMenu), the trainer and the shops.
//
// ROM: 0x30B60-0x31200 (Rev 1), the first of three original files in the
// yaml piece widget/DollMenu.
// =============================================================================
// BUILD: widget/DollMenu 30b60   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/optionsMenu.h"
#include "engine/Controller.h"
#include "engine/crash.h"
#include "audio/SFX.h"
#include "port/mouse_menu.h"   // PORT (U46c)
#include "port/mods.h"   // PORT: the arrows' halves

#define SFX_SWITCH_MEMBER 0x739

// Build the menu for the given state.
WidgetDollMenu::WidgetDollMenu(u8 unused, u8 list) : WidgetMenu() {
    InitMenu(unused, list);
}

// Nothing of its own to free (the base class frees the children).
WidgetDollMenu::~WidgetDollMenu() {}

// Add the parts of the menu (which ones depends on why the pause menu is open).
u32 WidgetDollMenu::InitMenu(u8 unused, u8 list) {
    // (written this way to match the original: the trainer and barter tests read the
    // state through `pause`, the others straight from gGlobals.pause)
    PauseVars* pause = &gGlobals.pause;
    this->spells_widget = NULL;
    this->itemslots_widget = NULL;
    this->barter_widget = NULL;
    // the chosen member may have left the party: go back to one that is there
    while (PARTY->Members[gPartyPicker] == NULL) {
        if (gPartyPicker) gPartyPicker--;
        else CRASH("DollMenu::InitMenu", "Party member not found.");
    }
    this->portraits = new DollMenuPortraits(PARTY, PARTY->PartySize, gPartyPicker);
    this->Link(this->portraits);
    this->charStats_widget = new WidgetHealthGold(PARTY->Members[gPartyPicker]);
    this->Link(this->charStats_widget);
    if (gGlobals.pause.pauseMenuState == PauseMenuState_DefaultOpen || gGlobals.pause.pauseMenuState == PauseMenuState_Combat) {
        this->itemslots_widget = new DollEquipmentMenu(PARTY->Members[gPartyPicker]);
        this->Link(this->itemslots_widget);
    }
    this->lists = new DollMenuLists(this->itemslots_widget, list);
    this->Link(this->lists);
    if (pause->pauseMenuState == PauseMenuState_Train) {
        this->spells_widget = new WidgetMenuSpells(this->lists, 1);
        this->Link(this->spells_widget);
    }
    if (pause->pauseMenuState == PauseMenuState_Barter) {
        this->barter_widget = new WidgetBarter(this->lists->invMenu, pause->Shopkeep);
        this->Link(this->barter_widget);
    }
    if (this->spells_widget) this->spells_widget->SetHighlight();
    if (gGlobals.pause.pauseMenuState == PauseMenuState_DefaultOpen) {   // arrows: the sections left and right can be reached
        // PORT (Jeremy, 2026-12-15): with a mod's two halves, two pictures (the mouse lights the one it points at),
        // where the halves of the game's one sit (its columns 0-22 and 24-46)
        if (Port_ModHasPicture(PORT_PICTURE_PAGE_ARROW_L) && Port_ModHasPicture(PORT_PICTURE_PAGE_ARROW_R)) {
            WidgetBorg8* left = WidgetB8(PORT_PICTURE_PAGE_ARROW_L);
            WidgetBorg8* right = WidgetB8(PORT_PICTURE_PAGE_ARROW_R);
            left->SetColor(COLOR_RED1);
            right->SetColor(COLOR_RED1);
            left->SetCoords(126, 207);
            right->SetCoords(126 + 24, 207);
            this->Link(left);
            this->Link(right);
            this->portPageArrows = left;
            this->portPageArrowR = right;
            this->portPageArrowsBoth = true;
        } else {
        WidgetBorg8* arrows = WidgetB8(BORG8_SliderArrowLR);
        arrows->SetColor(COLOR_RED1);
        arrows->SetCoords(126, 207);
        this->Link(arrows);
        this->portPageArrows = arrows;   // PORT (U46c)
        this->portPageArrowsBoth = true;
        }
    } else if (gGlobals.pause.pauseMenuState == PauseMenuState_Combat) {   // in combat only the left one
        WidgetBorg8* arrows = WidgetB8(BORG8_SliderArrowL);
        arrows->SetColor(COLOR_RED1);
        arrows->SetCoords(126, 207);
        this->Link(arrows);
        this->portPageArrows = arrows;   // PORT (U46c)
    }
    return Controller::GetDelay(0);
}

// Draw the parts (not while the Controller Pak menu of the options is open).
Gfx* WidgetDollMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    Gfx* ret;
    if (gOptionsMenuContPak == 0) {
        Port_MouseTargetDollMenu(this);   // PORT (U46c): the portraits, the doll, the list's title, the page arrows
        ret = RenderChildren(g, x0, y0, x1, y1);
    }
    else ret = g;
    return ret;
}

// Run the parts (not while the Controller Pak menu of the options is open).
u8 WidgetDollMenu::Tick() {
    u8 state;
    if (gOptionsMenuContPak == 0) state = TickChildren();
    else state = WidgetS_Running;
    return state;
}

// Is any part still moving?
bool WidgetDollMenu::IsAnimated() {
    u8 animated = false;
    if (this->portraits->AnimationCount() || this->charStats_widget->aniManage.present ||
        (this->itemslots_widget && this->itemslots_widget->aniManage.present) ||
        (this->spells_widget && this->spells_widget->isAnimating()) || this->lists->m80038bc0())
        animated = true;
    return animated;
}

// C-left (dir 1) / C-right (dir 0): show the previous / next party member.
void WidgetDollMenu::CHorizontal(u8 dir) {
    if (IsAnimated()) return;
    if (PARTY->PartySize < 2) return;
    if (dir != 0) {
        if (dir == 1) {
            s32 last = PARTY->PartySize - 1;   // one back = size - 1 forward
            gPartyPicker = (gPartyPicker + last) % PARTY->PartySize;
        }
    } else {
        gPartyPicker = (gPartyPicker + 1) % PARTY->PartySize;
    }
    this->portraits->SchoolAspectIcons(dir);
    PortMemberChanged();
}

// PORT (Jeremy, 2026-12-14: a clicked portrait stepped through the members between, one slide each): straight to it
void WidgetDollMenu::PortSelectMember(u8 member) {
    if (IsAnimated() || PARTY->PartySize < 2 || member >= PARTY->PartySize || member == gPartyPicker) return;
    if (!PARTY->Members[member]) return;
    gPartyPicker = member;
    this->portraits->PortJumpTo(member);
    PortMemberChanged();
}

// The page after the chosen member changed (the portraits already moving).
void WidgetDollMenu::PortMemberChanged() {
    this->charStats_widget->Update(PARTY->Members[gPartyPicker]);
    if (this->barter_widget) {   // PORT (U97): in a shop only the portraits and the member's numbers change (the
        // sell list already shows everyone's gear, and the shop holds the party list's inventory widget: its lists
        // aren't rebuilt); an item's details then compare it with this member's gear (GEAR COMPARE)
        PLAYSFX(SFX_SWITCH_MEMBER, 0, 1.0f, 60, 0);
        return;
    }
    this->lists->UpdateMenus(gPartyPicker);
    if (this->lists->invMenu) this->lists->invMenu->SortA();
    if (this->itemslots_widget) this->itemslots_widget->GetSlotIcons(PARTY->Members[gPartyPicker]);
    if (this->spells_widget) {
        this->spells_widget->SetHighlight();
        this->spells_widget->GetPrices();
    }
    this->lists->ShowEXPCosts();
    PLAYSFX(SFX_SWITCH_MEMBER, 0, 1.0f, 60, 0);
}

// The widget kind for the handler: a plain menu part.
u32 WidgetDollMenu::GetNumber() {
    return WidgetN_Other;
}
