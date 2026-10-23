// =============================================================================
// Menus: the base of the crafting menus (WidgetCrafting)
//
// What the potion, armour and healer menus share: a popup window in the
// slim font, a scrolling list moved by Up/Down, B to close, and a message
// box for the result (TextPopup), after which the party menu's gold/health
// box and lists are refreshed.
//
// Used by: WidgetPotionCraft, WidgetArmorCraft and WidgetMenuHealer.
//
// ROM: 0x56780-0x56B90 (Rev 1), yaml piece widget/Crafting.
// =============================================================================
// BUILD: widget/Crafting 56780   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetCrafting.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/font.h"
#include "gameclasses/party.h"

#define POPUP_MAX_WIDTH 150

// A or B on the result message: let the menu react (its B), then close the
// message.
BaseWidget* WidgetCrafting_ClosePopup(BaseWidget* w0, BaseWidget* popup) {
    BaseWidget* menu = (BaseWidget*)popup->substruct;
    menu->BFunc();
    popup->SetState(WidgetS_Closing);
    return NULL;
}

// The popup for party member partyind; the subclass adds the list.
WidgetCrafting::WidgetCrafting(u32 partyind) : WidgetMenu() {
    this->partyIndex = partyind;
    this->scrollMenu = NULL;
    WidgetMenuPopup(this);
}

// Runs the menu in the slim font.
u8 WidgetCrafting::Tick() {
    SlimFont;
    u8 ret = TickChildren();
    NormalFont;
    return ret;
}

// Draws the menu in the slim font.
Gfx* WidgetCrafting::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    g = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return g;
}

// B: close the menu.
BaseWidget* WidgetCrafting::BFunc() {
    PLAYSFX(0x74E, 0, 1.0, 60, 0);
    SetState(WidgetS_Closing);
    return NULL;
}

// Up: move in the list.
BaseWidget* WidgetCrafting::UpFunc() {
    if (this->scrollMenu) this->scrollMenu->UpFunc();
    return NULL;
}

// Down: move in the list.
BaseWidget* WidgetCrafting::DownFunc() {
    if (this->scrollMenu) this->scrollMenu->DownFunc();
    return NULL;
}

// Shows txt in a message box, then refreshes the party menu (gold, health,
// inventory and stats changed).
void WidgetCrafting::TextPopup(char* txt) {
    u16 width;
    if (Font::GetWidth(gGlobals.scene.font, txt) <= POPUP_MAX_WIDTH) width = Font::GetWidth(gGlobals.scene.font, txt);
    else width = POPUP_MAX_WIDTH;
    BaseWidget* popup = TextPopup_New(txt, width + 16, Font::GetHeight(gGlobals.scene.font, txt, 0, width) + 10,
                                      COLOR_OFFWHITE, COLOR_BLACK, true);
    popup->substruct = this;
    pause_Substruct* pause = PauseSub;
    popup->AButtonFunc = WidgetCrafting_ClosePopup;
    popup->BButtonFunc = WidgetCrafting_ClosePopup;
    if (pause) {
        WidgetDollMenu* doll = pause->dollmenu;
        if (doll) {
            if (doll->charStats_widget) doll->charStats_widget->Update(PARTY->Members[this->partyIndex]);
            DollMenuLists* lists = doll->lists;
            if (lists) {
                lists->invMenu->InitMenu();
                lists->statMenu->InitMenu();
            }
        }
    }
}
