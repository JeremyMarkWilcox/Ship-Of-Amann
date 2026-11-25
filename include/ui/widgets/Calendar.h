// The calendar widget.
// Code: src/ui/menus/Calendar.cpp, src/ui/menus/CampMenuController.cpp

#pragma once

#include"ui/widgets/WorldMap.h"

class WidgetCalendar: public WidgetMenu {
    public:
    WidgetMenuWorldMap *map;
    Color32 col0;
    Color32 col1;
    u8 waveTint;
    u8 waveAmmount; /* inverts if waveTint is 0 or 20 */
    u8 dayofMonth;
    u8 weekofMonth;
    u8 monthVal;
    BaseWidget *DayMarker;
    BaseWidget *monthTitle;
    WidgetCalendar();
    ~WidgetCalendar();
    u32 Init();
    Gfx* Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    u32 GetNumber();
};

struct WCSub{
    BaseWidget* selected;
    BaseWidget* journalLabel;
    BaseWidget* campLabel;
    BaseWidget* portArrow;   // PORT (U46d): the background's arrow to the left, drawn in gold over it under the pointer
};

// PORT (U46d): the mouse points at CAMP (0), HUNT (1) or JOURNAL (2): the choice moves there, as Up / Down
void Port_CalendarMouseSelect(class WidgetCalendar* page, int choice);

struct CityMarker {
    u16 borg;
    u16 x;
    u16 y;
};

BaseWidget* Calendar_DownFunc(BaseWidget* w0, BaseWidget* page);
BaseWidget* Calendar_UpFunc(BaseWidget* w0, BaseWidget* page);
BaseWidget* Calendar_LeftFunc(BaseWidget* w0, BaseWidget* page);
BaseWidget* Calendar_RightFunc(BaseWidget* w0, BaseWidget* page);
BaseWidget* Calendar_StartFunc(BaseWidget* w0, BaseWidget* page);
BaseWidget* campMenuController(BaseWidget* w0, BaseWidget* page);
BaseWidget* Calendar_BFunc(BaseWidget* w0, BaseWidget* page);