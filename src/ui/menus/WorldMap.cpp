// =============================================================================
// UI widgets: the world map page of the pause menu
//
// The map of Gwernia is built from pieces (worldMapPieces): each piece shows
// once its event flag is set, which happens when the party walks into the map
// parts it covers (set_map_event_flag, a table of map numbers and flags).
// A blinking marker shows where the party is (only outdoors, and not while the
// mini map is open). The pieces fade in when the page opens.
//
// Used by: the pause menu (WidgetMenuWorldMap), the zone engine (set_map_event_flag).
//
// ROM: 0x49BB0-0x4A290 (Rev 1); yaml name "widget/WorldMap"
// Data: worldMapPieces (0x800DF080), the map flag table (0x800D125C) and the
//   vtable belong to this file.
// BUILD: widget/WorldMap 49bb0
// All 9 functions match.
// =============================================================================

#include "globals.h"
#include "ui/widgets/WorldMap.h"
#include "ui/widgets/PauseWidget.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "borg/Borgindecies.h"
#include "engine/heapN64.h"
#include "port/guide.h"   // PORT (V3): the quest guide's marks
#include "port/mods.h"    // PORT (2026-12-13): Jeremy's quest icons, when a mod has them

#define FILENAME "./maps/worldmap.cpp"

// One map piece: shown once eventFlag is set
struct WorldMapPiece {
    u16 eventFlag;
    u16 mapBorg8;
    u16 x;
    u16 y;
};
WorldMapPiece worldMapPieces[20];   // ends with an all-zero entry  // PORT: was extern (N64 data block). initial values from ROM 0xDFC80, filled at start-up (port/data_image.h) (size from the N64 layout)

// Which map piece a map part (map numbers a, b) uncovers
struct MapEventFlag {
    u32 mapA;
    u32 mapB;
    u32 flag;
};

// Make a widget for each map piece the party has found.
void WidgetMenuWorldMap::ShowMap() {
    for (mappieceCount = 0; worldMapPieces[mappieceCount].eventFlag || worldMapPieces[mappieceCount].mapBorg8 ||
                            worldMapPieces[mappieceCount].x || worldMapPieces[mappieceCount].y;
         mappieceCount++);
    ALLOCS(mappiceptr, mappieceCount * sizeof(MapPieceWidget), 132);
    for (int i = 0; i < mappieceCount; i++) {
        if (getEventFlag(worldMapPieces[i].eventFlag)) {
            mappiceptr[i].x = worldMapPieces[i].x;
            mappiceptr[i].y = worldMapPieces[i].y;
            mappiceptr[i].img = WidgetB8(worldMapPieces[i].mapBorg8);
            mappiceptr[i].img->SetCoords(mappiceptr[i].x, mappiceptr[i].y);
            mappiceptr[i].img->SetColor(130, 80, 80, 0);
            Link(mappiceptr[i].img);
        }
        else mappiceptr[i].img = NULL;
    }
}

// Set up the colours, the pieces and the party's marker.
bool WidgetMenuWorldMap::Init() {
    col1.A = 255;
    col2.R = 165;
    col2.G = 158;
    col2.B = 255;
    col2.A = 255;
    pieceAlpha = 0;
    col1.R = 0;
    col1.G = 0;
    col1.B = 0;
    blinkStep = 0;
    alphaSign = 1;
    // where the party is (the overworld's map numbers start at 1 and 4)
    u16 mapX = gGlobals.gameVars.mapShort1 - 1;
    u16 mapY = gGlobals.gameVars.mapShort2 - 4;
    ShowMap();
    Marker = WidgetB8(BORG8_WorldMapMarker);
    Marker->SetColor(0, 0, 0, 0);
    Link(Marker);
    Marker->posX = (s16)(mapX * 6.15f) + 35;
    Marker->posY = (s16)(mapY * 6.68f) + 29;
    // PORT (V3, Q34): the quest guide's marks (+ MAPS): each current step where it is, or where its way leaves the
    // Overworld; main steps gold, optional blue (the party's own marker blinks; these stay). Children: freed with it.
    if (Port_GuideMapsOn()) {
        int cur[12];
        int n = Port_GuideCurrent(cur, 12);
        for (int i = n - 1; i >= 0; i--) {   // (optional ones first: the main path's drawn over them)
            const PortGuideStep* s = Port_GuideStep(cur[i]);
            int cx, cy;
            float px, pz;
            if (!Port_GuideMapPlace(cur[i], &cx, &cy, &px, &pz)) continue;
            // (U74, Jeremy 2026-11-28: half the party's marker and a shape each, so the party's own reads first: a main
            // step the marker's star at half size in gold, an optional one a small blue square; stand-ins until
            // Jeremy's two icons)
            // (U76c, Jeremy's report 2026-11-28-134835: smaller, they need colours that show: a dark amber and a deep
            // blue, each on a black outline a pixel wider all round, drawn first)
            WidgetBorg8* marks[2] = { WidgetB8(s->main ? BORG8_WorldMapMarker : BORG8_Pixel),
                                      WidgetB8(s->main ? BORG8_WorldMapMarker : BORG8_Pixel) };
            s16 size = 3;
            if (s->main && marks[0]->borg8) {
                size = (s16)((marks[0]->borg8->dat.Width + 1) / 2);
                if (size < 3) size = 3;
            }
            s16 x = (s16)((cx - 1 + px / 100.0f) * 6.15f) + 35, y = (s16)((cy - 4 + pz / 100.0f) * 6.68f) + 29;
            // (2026-12-13) a mod's icon for it (Jeremy's crown or sealed scroll): drawn once, as drawn, 6 game px
            // (9 at first: Jeremy, "maybe half the size?"; two thirds keeps the drawing readable at 1080p)
            s32 icon = s->main ? PORT_PICTURE_QUEST_MAIN : PORT_PICTURE_QUEST_SIDE;
            if (Port_ModHasPicture(icon)) {
                delete marks[0];
                delete marks[1];
                WidgetBorg8* mark = WidgetB8(icon);
                // (the main quest's crown a little bigger, its own shape: Jeremy, 2026-12-13)
                const s16 w = s->main ? 8 : 6, h = 6;
                mark->SetWidth(w);
                mark->SetHeight(h);
                mark->SetColor(255, 255, 255, 255);
                Link(mark);
                mark->posX = x - w / 2;
                mark->posY = y - h / 2;
                mark->boundX0 = mark->posX, mark->boundX1 = mark->posX + w;
                mark->boundY0 = mark->posY, mark->boundY1 = mark->posY + h;
                continue;
            }
            for (int layer = 0; layer < 2; layer++) {
                WidgetBorg8* mark = marks[layer];
                s16 sz = layer == 0 ? size + 2 : size;
                mark->SetWidth(sz);
                mark->SetHeight(sz);
                if (layer == 0) mark->SetColor(0, 0, 0, 255);
                else if (s->main) mark->SetColor(215, 150, 30, 255);   // (U76d: "a darker yellow ... a tad to the orange")
                else mark->SetColor(30, 80, 230, 255);
                Link(mark);
                // (centred where the full-size mark was: its corner 3 up and left of the place)
                mark->posX = x - sz / 2;
                mark->posY = y - sz / 2;
                mark->boundX0 = mark->posX, mark->boundX1 = mark->posX + sz;
                mark->boundY0 = mark->posY, mark->boundY1 = mark->posY + sz;
            }
        }
    }
    return true;
}

// Free the list of pieces (their widgets are children, freed with the menu).
bool WidgetMenuWorldMap::FreePieces() {
    if (mappiceptr == NULL) return true;
    MapPieceWidget* piece = mappiceptr;
    for (u32 n = mappieceCount; n != 0; n--, piece++) {
        if (piece->img) piece->img = NULL;
    }
    FREE(mappiceptr, 235);
    return true;
}

// Draw the children (the pieces and the marker).
Gfx* WidgetMenuWorldMap::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    return RenderChildren(g, x0, y0, x1, y1);
}

// Blink the marker and fade the pieces in.
u8 WidgetMenuWorldMap::Tick() {
    PauseWidget* pause = gGlobals.pause.BigAssMenu;
    if (pause == NULL) return TickChildren();
    u8 step = blinkStep;
    u8 red = col1.R + ((col2.R - col1.R) / 10) * step;
    u8 green = col1.G + ((col2.G - col1.G) / 10) * step;
    u8 blue = col1.B + ((col2.B - col1.B) / 10) * step;
    u8 alpha = col1.A + ((col2.A - col1.A) / 10) * step;
    pause_Substruct* sub = (pause_Substruct*)pause->substruct;
    // no marker away from the overworld
    if (gGlobals.sky.Type != SkyTypeOutdoor || gGlobals.minimap.active) alpha = 0;
    if (!sub->isScrolling) {
        blinkStep += alphaSign;
        if (blinkStep == 0 || blinkStep == 10) alphaSign = -alphaSign;
        pieceAlpha = (pieceAlpha < 250) ? pieceAlpha + 5 : 255;
    }
    Marker->SetColor(red, green, blue, alpha);
    for (int i = 0; i < mappieceCount; i++) {
        if (mappiceptr[i].img) mappiceptr[i].img->col.A = pieceAlpha;
    }
    return TickChildren();
}

// The party walked into map part (a, b): set the flag of the map piece that covers it.
void set_map_event_flag(s32 a, s32 b) {
    MapEventFlag mapEventFlags[] = {
        /*  0*/ {1, 4, FLAG_Map4}, {1, 5, FLAG_Map4}, {1, 6, FLAG_Map4}, {1, 15, FLAG_Map7}, {1, 22, FLAG_Map9},
        /*  5*/ {2, 4, FLAG_Map4}, {2, 5, FLAG_Map4}, {2, 6, FLAG_Map4}, {2, 7, FLAG_Map4}, {2, 8, FLAG_Map2},
        /* 10*/ {2, 9, FLAG_Map2}, {2, 14, FLAG_Map7}, {2, 15, FLAG_Map7}, {2, 22, FLAG_Map9}, {3, 7, FLAG_Map4},
        /* 15*/ {3, 8, FLAG_Map2}, {3, 9, FLAG_Map2}, {3, 10, FLAG_Map2}, {3, 14, FLAG_Map7}, {3, 15, FLAG_Map7},
        /* 20*/ {3, 16, FLAG_Map7}, {4, 8, FLAG_Map2}, {4, 9, FLAG_Map2}, {4, 10, FLAG_Map2}, {4, 13, FLAG_Map7},
        /* 25*/ {4, 14, FLAG_Map7}, {4, 15, FLAG_Map7}, {4, 22, FLAG_Map8}, {4, 23, FLAG_Map8}, {5, 8, FLAG_Map2},
        /* 30*/ {5, 9, FLAG_Map2}, {5, 13, FLAG_Map7}, {5, 14, FLAG_Map7}, {5, 15, FLAG_Map7}, {5, 22, FLAG_Map8},
        /* 35*/ {5, 23, FLAG_Map8}, {6, 8, FLAG_Map2}, {6, 9, FLAG_Map2}, {6, 13, FLAG_Map7}, {6, 14, FLAG_Map7},
        /* 40*/ {6, 15, FLAG_Map7}, {6, 23, FLAG_Map8}, {7, 8, FLAG_Map2}, {7, 9, FLAG_Map2}, {7, 10, FLAG_Map5},
        /* 45*/ {7, 12, FLAG_Map6}, {7, 13, FLAG_Map7}, {7, 14, FLAG_Map7}, {7, 15, FLAG_Map7}, {7, 18, FLAG_Map10},
        /* 50*/ {7, 19, FLAG_Map10}, {8, 8, FLAG_Map1}, {8, 9, FLAG_Map1}, {8, 10, FLAG_Map5}, {8, 11, FLAG_Map5},
        /* 55*/ {8, 12, FLAG_Map5}, {8, 13, FLAG_Map5}, {8, 14, FLAG_Map10}, {8, 15, FLAG_Map10}, {8, 18, FLAG_Map10},
        /* 60*/ {8, 19, FLAG_Map10}, {9, 8, FLAG_Map1}, {9, 9, FLAG_Map1}, {9, 10, FLAG_Map5}, {9, 11, FLAG_Map5},
        /* 65*/ {9, 12, FLAG_Map5}, {9, 13, FLAG_Map5}, {9, 14, FLAG_Map10}, {9, 15, FLAG_Map10}, {9, 18, FLAG_Map10},
        /* 70*/ {9, 19, FLAG_Map10}, {10, 8, FLAG_Map1}, {10, 9, FLAG_Map1}, {10, 11, FLAG_Map5}, {10, 12, FLAG_Map5},
        /* 75*/ {10, 13, FLAG_Map5}, {10, 14, FLAG_Map10}, {10, 15, FLAG_Map10}, {10, 16, FLAG_Map10}, {10, 17, FLAG_Map10},
        /* 80*/ {10, 18, FLAG_Map10}, {10, 19, FLAG_Map10}, {11, 8, FLAG_Map1}, {11, 9, FLAG_Map1}, {11, 15, FLAG_Map10},
        /* 85*/ {11, 16, FLAG_Map10}, {11, 17, FLAG_Map10}, {11, 18, FLAG_Map10}, {11, 19, FLAG_Map10}, {11, 20, FLAG_Map10},
        /* 90*/ {12, 7, FLAG_Map1}, {12, 8, FLAG_Map1}, {12, 16, FLAG_Map11}, {12, 17, FLAG_Map11}, {12, 19, FLAG_Map15},
        /* 95*/ {12, 20, FLAG_Map15}, {13, 6, FLAG_Map1}, {13, 7, FLAG_Map1}, {13, 8, FLAG_Map1}, {13, 16, FLAG_Map11},
        /*100*/ {13, 17, FLAG_Map11}, {13, 20, FLAG_Map15}, {13, 21, FLAG_Map15}, {13, 22, FLAG_Map15}, {13, 23, FLAG_Map15},
        /*105*/ {14, 6, FLAG_Map1}, {14, 8, FLAG_Map1}, {14, 16, FLAG_Map11}, {14, 17, FLAG_Map11}, {14, 21, FLAG_Map15},
        /*110*/ {14, 22, FLAG_Map15}, {14, 23, FLAG_Map15}, {14, 25, FLAG_Map17}, {14, 26, FLAG_Map17}, {14, 27, FLAG_Map17},
        /*115*/ {14, 28, FLAG_Map17}, {15, 16, FLAG_Map11}, {15, 17, FLAG_Map11}, {15, 22, FLAG_Map14}, {15, 23, FLAG_Map14},
        /*120*/ {15, 24, FLAG_Map14}, {15, 25, FLAG_Map18}, {15, 26, FLAG_Map17}, {15, 27, FLAG_Map17}, {15, 28, FLAG_Map17},
        /*125*/ {16, 16, FLAG_Map12}, {16, 17, FLAG_Map12}, {16, 18, FLAG_Map13}, {16, 19, FLAG_Map13}, {16, 21, FLAG_Map14},
        /*130*/ {16, 22, FLAG_Map14}, {16, 23, FLAG_Map14}, {16, 24, FLAG_Map14}, {16, 25, FLAG_Map17}, {16, 26, FLAG_Map17},
        /*135*/ {16, 27, FLAG_Map17}, {17, 16, FLAG_Map12}, {17, 17, FLAG_Map12}, {17, 18, FLAG_Map13}, {17, 19, FLAG_Map13},
        /*140*/ {17, 20, FLAG_Map13}, {17, 21, FLAG_Map14}, {17, 25, FLAG_Map16}, {17, 26, FLAG_Map16}, {17, 27, FLAG_Map16},
        /*145*/ {18, 16, FLAG_Map13}, {18, 17, FLAG_Map13}, {18, 18, FLAG_Map13}, {18, 19, FLAG_Map13}, {18, 20, FLAG_Map14},
        /*150*/ {18, 21, FLAG_Map14}, {18, 25, FLAG_Map16}, {18, 26, FLAG_Map16}, {18, 27, FLAG_Map16}, {18, 29, FLAG_Map16},
        /*155*/ {19, 16, FLAG_Map13}, {19, 26, FLAG_MapGoblin}, {19, 27, FLAG_MapGoblin}, {19, 28, FLAG_MapGoblin}, {20, 26, FLAG_MapGoblin},
        /*160*/ {20, 27, FLAG_MapGoblin}, {20, 28, FLAG_MapGoblin},
        {0, 0, 0},
    };
    STACK_PAD(mapEventFlags);
    for (int i = 0; mapEventFlags[i].mapA && mapEventFlags[i].mapB && mapEventFlags[i].flag; i++) {
        if (mapEventFlags[i].mapA == a && mapEventFlags[i].mapB == b) {
            setEventFlag(mapEventFlags[i].flag, true);
            return;
        }
    }
}

// Make the world map page.
WidgetMenuWorldMap::WidgetMenuWorldMap() : WidgetMenu() {
    Init();
}

// Free the list of pieces.
WidgetMenuWorldMap::~WidgetMenuWorldMap() {
    FreePieces();
}

// Widget type number.
u32 WidgetMenuWorldMap::GetNumber() {
    return WidgetN_Other;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/ui_menus_WorldMap.inc"
