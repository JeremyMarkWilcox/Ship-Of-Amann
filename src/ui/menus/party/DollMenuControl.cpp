// =============================================================================
// Menus: the party menu's buttons (WidgetDollMenu control)
//
// The button handlers of WidgetDollMenu, kept in their own file. Most buttons
// go to the part that is in charge: the trainer section (spells_widget) or
// the barter screen when there is one, else the lists. C-left/C-right switch
// the party member (not while bartering); B and Start leave.
//
// Used by: WidgetDollMenu (its virtual button functions).
//
// ROM: 0x3EA60-0x3ED50 (Rev 1), yaml piece unk_3ea60.
// =============================================================================
// BUILD: unk_3ea60 3ea60   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "port/inv_sections.h"   // PORT (U98d)
#include "port/shop_switch.h"   // PORT (U114)
#include "audio/SFX.h"
#define SFX_PORT_INV_SECTION 0x73D   // (the lists' slide, DollMenuLists.cpp)

// Up: the trainer section, the barter screen or the lists, whichever is in charge.
BaseWidget* WidgetDollMenu::UpFunc() {
    if (this->spells_widget) return this->spells_widget->UpFunc();
    if (this->barter_widget) return this->barter_widget->UpFunc();
    return this->lists->UpFunc();
}

// Down: like Up.
BaseWidget* WidgetDollMenu::DownFunc() {
    if (this->spells_widget) return this->spells_widget->DownFunc();
    if (this->barter_widget) return this->barter_widget->DownFunc();
    return this->lists->DownFunc();
}

// Left: the barter screen's lists, or the party menu's lists and the trainer section.
BaseWidget* WidgetDollMenu::LeftFunc() {
    if (this->barter_widget) this->barter_widget->LeftFunc();
    else {
        this->lists->LeftFunc();
        if (this->spells_widget) this->spells_widget->LeftFunc();
    }
    return NULL;
}

// Right: like Left.
BaseWidget* WidgetDollMenu::RightFunc() {
    if (this->barter_widget) this->barter_widget->RightFunc();
    else {
        this->lists->RightFunc();
        if (this->spells_widget) this->spells_widget->RightFunc();
    }
    return NULL;
}

// A: like Up.
BaseWidget* WidgetDollMenu::AFunc() {
    if (this->spells_widget) return this->spells_widget->AFunc();
    if (this->barter_widget) return this->barter_widget->AFunc();
    return this->lists->AFunc();
}

// B: the barter screen decides (it may ask first); otherwise leave (this).
BaseWidget* WidgetDollMenu::BFunc() {
    if (this->barter_widget) return this->barter_widget->BFunc();
    // PORT (U114, Q96): leaving a trainer whose conversation also sells: "Shop with ...?" (port/shop_switch.h)
    if (gGlobals.pause.pauseMenuState == PauseMenuState_Train && Port_ShopSwitchAsk()) return NULL;
    return this;
}

// C-up: appraise (barter screen only).
BaseWidget* WidgetDollMenu::CUpFunc() {
    if (this->barter_widget) return this->barter_widget->CUpFunc();
    // PORT (U98d, Q89; U102, Q93): INVENTORY SECTIONS: on a list with tabs (the inventory, the skills), the next section
    if (this->lists && !this->lists->m80038bc0()) {
        WidgetTrainShop* shown = this->lists->menus[this->lists->menuIndex];
        if (shown && shown->portTabs[0]) {
            shown->PortSetSection((u8)((shown->portSection + 1) % shown->portTabsCount));
            PLAYSFX(SFX_PORT_INV_SECTION, 0, 1.0f, 30, 0);
        }
    }
    return NULL;
}

// C-down: details of the highlighted entry.
BaseWidget* WidgetDollMenu::CDownFunc() {
    if (this->barter_widget) return this->barter_widget->CDownFunc();
    if (this->spells_widget) return this->spells_widget->CDownFunc();
    return this->lists->CDownFunc();
}

// Start: like B.
BaseWidget* WidgetDollMenu::StartFunc() {
    return this->BFunc();
}

// C-left: the other party member, direction 0. The ROM's vtable puts this
// function (CHorizontal(0), the first of the two) in the C-left slot; the two names were swapped
// here before, which the byte compare could not see (same code, only the names differ).
// PORT (U97, Jeremy's report 2026-12-02-173102: "Can't switch through party members when at shop so I can look at
// each party member"): in a shop too (the ROM: not while bartering); CHorizontal leaves the shop's lists alone.
BaseWidget* WidgetDollMenu::CLeftFunc() {
    CHorizontal(0);
    return NULL;
}

// C-right: the other party member, direction 1 (PORT U97: in a shop too).
BaseWidget* WidgetDollMenu::CRightFunc() {
    CHorizontal(1);
    return NULL;
}
