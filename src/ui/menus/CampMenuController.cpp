// =============================================================================
// Menus: the calendar page's A button and Start (campmenucontroller)
//
// A on the calendar page: "camp" starts camping (if the land here allows it,
// else a message says so); "journal" opens the journal. Start acts like B.
// The original file was ./menus/campmenucontroller.cpp (its name is in the
// debug build's crash message).
//
// Used by: WidgetCalendar (src/ui/menus/Calendar.cpp) sets these as buttons.
//
// ROM: 0x41B50-0x41C80 (Rev 1), yaml piece widget/CampMenuController (a border
// inside widget/CalendarWidget).
// =============================================================================
// BUILD: widget/CampMenuController 41b50   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/Calendar.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/JournalWidget.h"
#include "ui/widgets/handler.h"
#include "world/world.h"
#include "game/game.h"
#include "port/hunt.h"   // PORT (U34, Q37)

// How safe camping is on each terrain (0: the party can't camp there).
extern f32 camp_float_array[];

// A: camp here (varU16 = 1 tells the pause menu), or open the journal.
BaseWidget* campMenuController(BaseWidget* w0, BaseWidget* page) {
    WCSub* sub = (WCSub*)page->substruct;
    if (sub->selected == Port_HuntLabel()) {   // PORT (U34, Q37): HUNT: camping that looks for a fight
        if (!Port_HuntChoose()) return NULL;
        page->varU16 = 1;
    }
    else if (sub->selected == sub->campLabel) {
        Port_HuntChooseCamp();   // PORT (U34)
        if (camp_float_array[World::getTerrain(TerrainPointer)] > 0.0f) page->varU16 = 1;
        else {
            ErrPopup("The party cannot camp here.");
            return NULL;
        }
    }
    else {
        WHANDLE->AddWidget(new Journal(newestJournal));
        return NULL;
    }
    return page;
}

// Start: like B.
BaseWidget* Calendar_StartFunc(BaseWidget* w0, BaseWidget* page) {
    return page->BFunc();
}
