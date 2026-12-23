// =============================================================================
// Menus: the calendar and world map page (WidgetCalendar)
//
// The pause menu's calendar page: the month's name, a marker on today's day,
// the world map with the city markers, and two choices, "camp" and
// "journal". The chosen one pulses between two colours. A on "camp" starts
// camping (if the land here allows it); A on "journal" opens the journal.
//
// Used by: the pause menu.
//
// ROM: 0x41130-0x41B50 (Rev 1), yaml piece widget/CalendarWidget (a border
// inside widget/Calendar: the options buttons come first; the camp/journal A
// button is ./menus/campmenucontroller.cpp, src/ui/menus/CampMenuController.cpp).
// Every function here is C++.
// =============================================================================
// BUILD: widget/CalendarWidget 41130   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/Calendar.h"
#include "ui/widgets/WorldMap.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/JournalWidget.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/handler.h"
#include "world/world.h"
#include "game/game.h"
#include "lib/stringN64.h"
#include "engine/Controller.h"
#include "port/hunt.h"   // PORT (U34, Q37)
#include "port/mouse_menu.h"   // PORT (U46d)

#define DAY_SIZE 14                // a day's square on the calendar picture
#define DAYS_PER_MONTH 28          // a season has two months of 4 weeks
#define PULSE_STEPS 20             // steps of the chosen label's colour pulse


// The world map page's constructor (inline in the original).
// PORT: removed this file's inline copy of WidgetMenuWorldMap's constructor (the original compiled one into
// Calendar and one into WorldMap); the definition in WorldMap.cpp is identical and is the one kept.

// Builds the page (see Init).
WidgetCalendar::WidgetCalendar() : WidgetMenu() {
    Init();
}

// Frees the label list (the base class frees the widgets).
WidgetCalendar::~WidgetCalendar() {
    WCSub* sub = (WCSub*)this->substruct;
    if (sub->portArrow) delete sub->portArrow;   // PORT (U46d): not linked, so not freed with the children
    sub->portArrow = NULL;
    sub->selected = NULL;
    sub->campLabel = NULL;
    sub->journalLabel = NULL;
    delete sub;
    this->substruct = NULL;
}

// Builds the page for today's date.
u32 WidgetCalendar::Init() {
    WCSub* sub = new WCSub;
    // The month names. (Written as a list filled one by one and then copied, because
    // the original compiler built an array initializer in its own 64-byte temporary
    // and copied it; GCC 2.95 would put that temporary in the wrong stack slot.)
    struct MonthList { char* names[12]; };
    MonthList monthNames;
    STACK_PAD(monthNames);
    MonthList list;
    list.names[0] = Cstring(Month00);
    list.names[1] = Cstring(Month01);
    list.names[2] = Cstring(Month02);
    list.names[3] = Cstring(Month03);
    list.names[4] = Cstring(Month04);
    list.names[5] = Cstring(Month05);
    list.names[6] = Cstring(Month06);
    list.names[7] = Cstring(Month07);
    list.names[8] = Cstring(Month08);
    list.names[9] = Cstring(Month09);
    list.names[10] = Cstring(Month10);
    list.names[11] = Cstring(Month11);
    STACK_PAD(list);
    this->substruct = sub;
    monthNames = list;
    Calendar date;
    STACK_PAD(date);
    World::GetCalendarDate(TerrainPointer, &date);
    // a season is two months
    u32 day = date.day + date.week * 7;
    this->dayofMonth = day;
    u32 month = date.season * 2;
    this->monthVal = month;
    if ((u8)day >= DAYS_PER_MONTH) {   // (u32 day, u8 test: the ROM's registers)
        this->monthVal = month + 1;
        this->dayofMonth = day - DAYS_PER_MONTH;
    }
    // the month's first day is a Thursday (column 3)
    this->dayofMonth += 3;   // (updated in place: the ROM divides twice)
    this->weekofMonth = this->dayofMonth / 7;
    this->dayofMonth = this->dayofMonth % 7;
    // PORT FIX: + 1 for the text's end (the original's buffer was a byte short: the end was written past it)
    this->monthTitle = new WidgetClipText(monthNames.names[this->monthVal], strlen(monthNames.names[this->monthVal]) + 1);
    this->DayMarker = WidgetB8(BORG8_CurrDayMarker);
    this->monthTitle->SetCoords(SCREEN_CENTERW, 40);
    Utilities::SetTextWidgetBoundsX(this->monthTitle, SCREEN_CENTERW, 260);
    this->monthTitle->SetColor(COLOR_RED1);
    this->Link(this->monthTitle);
    this->monthTitle->GetHeight();
    this->DayMarker->SetWidth(this->DayMarker->GetWidth() + 1);
    this->DayMarker->SetHeight(this->DayMarker->GetHeight() + 1);
    // the calendar picture's squares are one pixel off on some days
    s16 xOff;
    switch (this->weekofMonth * 7 + this->dayofMonth) {
        case 4: case 8: case 9: case 11: case 12: case 13: case 14: case 15:
        case 16: case 17: case 18: case 21: case 23: case 26: case 28: case 29:
            xOff = -1;
            break;
        default:
            xOff = -2;
    }
    this->DayMarker->SetCoords(this->dayofMonth * DAY_SIZE + (s16)(xOff + SCREEN_CENTERW),   // (s16: keeps the ROM's add order)
                               this->weekofMonth * DAY_SIZE + 65);
    this->Link(this->DayMarker);
    sub->campLabel = WidgetB8(BORG8_TitleCamp);
    sub->campLabel->SetCoords(215, 155);
    sub->campLabel->SetColor(COLOR_RED1);
    this->Link(sub->campLabel);
    sub->journalLabel = WidgetB8(BORG8_TitleJournal);
    sub->journalLabel->SetCoords(192, 174);
    sub->journalLabel->SetColor(COLOR_RED1);
    this->Link(sub->journalLabel);
    Port_HuntAddLabel(this, sub->campLabel, sub->journalLabel);   // PORT (U34, Q37): HUNT under CAMP
    // PORT (U46d): the page's background has an arrow to the left beside JOURNAL; the mouse's target over it, and the
    // game's same arrow picture drawn over it in gold while the pointer is on it (not linked: drawn only then, in Render)
    sub->portArrow = WidgetB8(BORG8_SliderArrowL);
    sub->portArrow->SetColor(COLOR_RED1);
    sub->portArrow->SetCoords(142, 196);
    this->map = new WidgetMenuWorldMap();
    this->map->SetCoords(0, 0);
    this->Link(this->map);
    sub->selected = sub->campLabel;
    CityMarker cityMarkers[] = {
        {BORG8_CityMarkerErromon, 27, 60}, {BORG8_CityMarkerGwernia, 116, 41},
        {BORG8_CityMarkerSaiid, 23, 99}, {BORG8_CityMarkerTalewok, 64, 86},
        {BORG8_CityMarkerTerminor, 41, 128}, {BORG8_CityMarkerUgairt, 125, 178},
        {0, 0, 0}};
    STACK_PAD(cityMarkers);
    for (u8 i = 0; cityMarkers[i].borg != 0; i++) {
        WidgetBorg8* marker = WidgetB8(cityMarkers[i].borg);
        marker->posX = cityMarkers[i].x;
        marker->posY = cityMarkers[i].y;
        this->Link(marker);
    }
    this->UpButtonFunc = Calendar_UpFunc;
    this->DownButtonFunc = Calendar_DownFunc;
    this->StartButtonFunc = Calendar_StartFunc;
    this->LeftButtonFunc = Calendar_LeftFunc;
    this->RightButtonFunc = Calendar_RightFunc;
    this->AButtonFunc = campMenuController;
    this->BButtonFunc = Calendar_BFunc;
    // (field by field: Color32_Set made GCC keep both addresses in registers)
    this->col0.R = 0x44; this->col0.G = 0x2a; this->col0.B = 0x22; this->col0.A = 0xff;   // COLOR_BROWN2
    this->col1.R = 0x6e; this->col1.G = 0x3c; this->col1.B = 0xaa; this->col1.A = 0xff;   // PORT (Q47): COLOR_PORT_SELECT (was COLOR_PURPLE1)
    this->waveTint = 0;
    this->waveAmmount = 1;
    this->Tick();
    return Controller::GetDelay(0);
}

// Draws the page (not while the Controller Pak page is open).
Gfx* WidgetCalendar::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (gOptionsMenuContPak) return g;
    // PORT (U46d): CAMP, HUNT, JOURNAL and the page arrow for the mouse
    WCSub* sub = (WCSub*)this->substruct;
    BaseWidget* choices[3] = {sub->campLabel, Port_HuntLabel(), sub->journalLabel};
    for (int i = 0; i < 3; i++)
        if (BaseWidget* w = choices[i])
            Port_MouseTarget(PORT_MOUSE_CALENDAR, this, i, w->posX - 2, w->posY - 2, w->posX + w->GetWidth() + 2, w->posY + w->GetHeight() + 2);
    if (BaseWidget* a = sub->portArrow)
        Port_MouseTarget(PORT_MOUSE_PAGE_ARROW, a, -1, a->posX - 3, a->posY - 3, a->posX + a->GetWidth() + 3, a->posY + a->GetHeight() + 3);
    g = RenderChildren(g, x0, y0, x1, y1);
    if (sub->portArrow && Port_MouseIsLit(sub->portArrow)) g = sub->portArrow->Render(g, x0, y0, x1, y1);   // (gold, over the background's)
    return g;
}

// The colour value step steps (of PULSE_STEPS) from from towards to.
static inline u8 PulseStep(u8 to, u8 from, u8 step) {
    return from + ((to - from) / PULSE_STEPS) * step;
}

// Pulses the chosen label's colour between col0 and col1.
u8 WidgetCalendar::Tick() {
    if (gOptionsMenuContPak) return WidgetS_Running;
    this->col.R = PulseStep(this->col1.R, this->col0.R, this->waveTint);
    this->col.G = PulseStep(this->col1.G, this->col0.G, this->waveTint);
    this->col.B = PulseStep(this->col1.B, this->col0.B, this->waveTint);
    this->col.A = PulseStep(this->col1.A, this->col0.A, this->waveTint);
    this->waveTint += this->waveAmmount;
    WCSub* sub = (WCSub*)this->substruct;
    if (this->waveTint == 0 || this->waveTint == PULSE_STEPS) this->waveAmmount = -this->waveAmmount;
    sub->selected->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    return TickChildren();
}

// The widget kind for the handler: a plain menu part.
u32 WidgetCalendar::GetNumber() {
    return WidgetN_Other;
}

// PORT (U34, Q37): move the choice to `to` (the old one back to the labels' red).
static void Port_CalendarSelect(WCSub* sub, BaseWidget* to) {
    if (!to || to == sub->selected) return;
    sub->selected->SetColor(COLOR_RED1);
    sub->selected = to;
}

// PORT (U46d)
void Port_CalendarMouseSelect(WidgetCalendar* page, int choice) {
    WCSub* sub = (WCSub*)page->substruct;
    BaseWidget* to = choice == 0 ? sub->campLabel : choice == 1 ? Port_HuntLabel() : sub->journalLabel;
    Port_CalendarSelect(sub, to);
}

// Left: nothing on this page.
BaseWidget* Calendar_LeftFunc(BaseWidget* w0, BaseWidget* page) {
    return NULL;
}

// Right: nothing on this page.
BaseWidget* Calendar_RightFunc(BaseWidget* w0, BaseWidget* page) {
    return NULL;
}

// Up: from "journal" to "camp". PORT (U34, Q37): "journal" -> "hunt" -> "camp".
BaseWidget* Calendar_UpFunc(BaseWidget* w0, BaseWidget* page) {
    WCSub* sub = (WCSub*)page->substruct;
    BaseWidget* hunt = Port_HuntLabel();
    if (sub->selected == sub->journalLabel) Port_CalendarSelect(sub, hunt ? hunt : sub->campLabel);
    else if (hunt && sub->selected == hunt) Port_CalendarSelect(sub, sub->campLabel);
    return NULL;
}

// Down: from "camp" to "journal". PORT (U34, Q37): "camp" -> "hunt" -> "journal".
BaseWidget* Calendar_DownFunc(BaseWidget* w0, BaseWidget* page) {
    WCSub* sub = (WCSub*)page->substruct;
    BaseWidget* hunt = Port_HuntLabel();
    if (sub->selected == sub->campLabel) Port_CalendarSelect(sub, hunt ? hunt : sub->journalLabel);
    else if (hunt && sub->selected == hunt) Port_CalendarSelect(sub, sub->journalLabel);
    return NULL;
}

// B: leave.
BaseWidget* Calendar_BFunc(BaseWidget* w0, BaseWidget* page) {
    return page;
}
