// =============================================================================
// Menus: the party menu lists' buttons (DollMenuLists control)
//
// The button handlers of DollMenuLists, kept in their own file: up/down move
// in the shown list, left/right slide to the other lists, A uses the entry
// (after a battle: trains it), C-down shows details.
//
// Used by: DollMenuLists (its virtual button functions).
//
// ROM: 0x32480-0x32640 (Rev 1)
// =============================================================================
// BUILD: unk_32480 32480   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"

// Up: move in the shown list and update the XP lines.
BaseWidget* DollMenuLists::UpFunc() {
    this->menus[this->menuIndex]->UpFunc();
    ShowEXPCosts();
    return NULL;
}

// Down: move in the shown list and update the XP lines.
BaseWidget* DollMenuLists::DownFunc() {
    this->menus[this->menuIndex]->DownFunc();
    ShowEXPCosts();
    return NULL;
}

// Left: slide to the next list.
BaseWidget* DollMenuLists::LeftFunc() {
    LRToggle(0);
    return NULL;
}

// Right: slide to the previous list.
BaseWidget* DollMenuLists::RightFunc() {
    LRToggle(1);
    return NULL;
}

// A: use the highlighted entry; after a battle this trains it.
BaseWidget* DollMenuLists::AFunc() {
    BaseWidget* entry = this->menus[this->menuIndex]->AFunc();
    if (entry && BattleResultsState) {
        this->menus[this->menuIndex]->Confirm(entry->varU16, 0xFF);
        return NULL;
    }
    return NULL;
}

// C-down: details of the highlighted entry.
BaseWidget* DollMenuLists::CDownFunc() {
    this->menus[this->menuIndex]->CDownFunc();
    return NULL;
}
