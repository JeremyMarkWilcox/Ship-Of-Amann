// The world map.
// Code: src/ui/menus/WorldMap.cpp, src/ui/menus/Calendar.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/WidgetBorg8.h"


typedef struct MapPieceWidget{
    WidgetBorg8* img;
    u16 x,y;
};

void set_map_event_flag(s32 a,s32 b);

class WidgetMenuWorldMap : public WidgetMenu{
    public:
    Color32 col1;
    Color32 col2;
    u8 blinkStep; // marker blink: 0..10 between col1 and col2
    u8 alphaSign;
    u8 pieceAlpha;
    WidgetBorg8 *Marker;
    MapPieceWidget *mappiceptr;
    u16 mappieceCount;
    void ShowMap();
    bool Init();
    bool FreePieces();
    Gfx* Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    WidgetMenuWorldMap();
    ~WidgetMenuWorldMap();
    u32 GetNumber();

};