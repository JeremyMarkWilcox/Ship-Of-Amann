// =============================================================================
// Menus: the trainer section's buttons (WidgetMenuSpells control)
//
// The button handlers of WidgetMenuSpells, kept in their own file: up/down
// move in the shown training list, left/right slide to the other list, A
// trains the highlighted lesson, B shows its details.
//
// Used by: WidgetMenuSpells (its virtual button functions).
//
// ROM: 0x33190-0x33370 (Rev 1), yaml piece unk_33190.
// =============================================================================
// BUILD: unk_33190 33190   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"

// Up: move in the shown list and highlight the lesson.
BaseWidget* WidgetMenuSpells::UpFunc() {
    this->SpellSkills[this->selected]->UpFunc();
    SetHighlight();
    GetPrices();
    return NULL;
}

// Down: move in the shown list and highlight the lesson.
BaseWidget* WidgetMenuSpells::DownFunc() {
    this->SpellSkills[this->selected]->DownFunc();
    SetHighlight();
    GetPrices();
    return NULL;
}

// Left: slide to the other list.
BaseWidget* WidgetMenuSpells::LeftFunc() {
    DHorizontal(0);
    return NULL;
}

// Right: slide to the other list.
BaseWidget* WidgetMenuSpells::RightFunc() {
    DHorizontal(1);
    return NULL;
}

// A: train the highlighted lesson; the party member's list does the work.
BaseWidget* WidgetMenuSpells::AFunc() {
    pause_Substruct* pause = PauseSub;
    BaseWidget* lesson = this->SpellSkills[this->selected]->AFunc();
    if (lesson == NULL) return NULL;
    BaseWidget* choice = lesson->AFunc();
    DollMenuLists* lists = pause->dollmenu->lists;
    lists->menus[lists->menuIndex]->Confirm(lesson->varU16, choice->varU16);
    return NULL;
}

// C-down: show the lesson's details.
BaseWidget* WidgetMenuSpells::CDownFunc() {
    this->SpellSkills[this->selected]->CDownFunc();
    return NULL;
}
