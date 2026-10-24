// =============================================================================
// World: the minimap
//
// The small map in the corner of the screen (or a bigger one, switched with
// the B button). An area with a minimap (Gwernia castle, Ehud, Erromon, the
// mage school, Roog, the Barrows...) has a table of "sections": one Borg8
// image per map cell and floor. A section is shown once the player has been
// there ("checked"). The section the player stands in is drawn brighter, and
// the map scrolls smoothly to keep it in the middle.
// Some cells hold more than one image (stairs, towers, doors that open): the
// "special section" functions pick the right one from the player's position
// or from event flags.
// The checked bits are saved with the game (MiniMap_Save / MiniMap_Load).
//
// Used by: the zone engine (Update, UpdateSection), the HUD (Render), the
// pause and B-button controls (Toggle, ToggleShowAll), save files.
//
// The section tables live in the ROM's data block; they are declared here and
// in MiniMap.h, not defined.
//
// All 26 functions match. Matching notes: free loops keep the widget in a
// register and copy it to `dead` just before FREEQW; "if (...) return true;
// return false;" is not the same as "return ...;" here.
//
// ROM: 0x4A290-0x4CE80 (Rev 1); yaml name "maps/minimap"
// =============================================================================
// BUILD: maps/minimap 4a290   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "game/eventFlag.h"

// The table of section tables, one per area, ending with NULL.
MinimapSec_dat* minimap_sec_pointers[9];  // PORT: was extern (N64 data block). initial values from ROM 0xE07E4, filled at start-up (port/data_image.h) (size from the N64 layout)

// A section picked by an event flag (doors and gates that open).
struct minimap_dat_2 {
    u32 flag;
    u32 borg8;
};
minimap_dat_2 minimap_dats_2_Ehud[12];  // PORT: was extern (N64 data block). initial values from ROM 0xE0808, filled at start-up (port/data_image.h) (size from the N64 layout)
minimap_dat_2 minimap_dats_2_Roog[6];  // PORT: was extern (N64 data block). initial values from ROM 0xE0868, filled at start-up (port/data_image.h) (size from the N64 layout)
minimap_dat_2 minimap_dats_2_Barrows[12];  // PORT: was extern (N64 data block). initial values from ROM 0xE0898, filled at start-up (port/data_image.h) (size from the N64 layout)

// Unused, but cleared by Render.
u16 gMinimapUnkVal;  // PORT: was extern (N64 data block). zero in the ROM too (0xE08FA)

// The player's map cell, as one number: (x << 16) | y.
#define CELL(x, y) (((x) << 16) | (y))
#define CURRENT_CELL (*(u32*)mapshorts)

// Write the "checked" bit of every section of every area into `dat` (24 bytes).
void MiniMap_Save(u8* dat) {
    u16 bit = 0;
    u16 j = 0;   // section
    u16 i = 0;   // area
    N64memset(dat, 0, 24);
    for (; minimap_sec_pointers[i] != NULL; i++) {
        for (; minimap_sec_pointers[i][j].flagIndex != 0; bit++, j++)
            dat[bit >> 3] |= minimap_sec_pointers[i][j].checked << (bit & 7);
        j = 0;
    }
}

// Read the "checked" bits back from a save file.
void MiniMap_Load(u8* dat) {
    u16 bit = 0;
    u16 j = 0;   // section
    u16 i = 0;   // area
    for (; minimap_sec_pointers[i] != NULL; i++) {
        for (; minimap_sec_pointers[i][j].flagIndex != 0; j++, bit++) {
            if ((dat[bit >> 3] >> (bit & 7)) & 1) minimap_sec_pointers[i][j].checked = true;
            else minimap_sec_pointers[i][j].checked = false;
        }
        j = 0;
    }
}

// Start empty: no map loaded, nothing to free.
void MiniMap::Init() {
    border = NULL;
    frame = NULL;
    spare2c = NULL;
    spare30 = NULL;
    spare34 = NULL;
    spare38 = NULL;
    sections = NULL;
    oldSections = NULL;
    current = NULL;
    mapdat = NULL;
    mapshorts[0] = 0;
    mapshorts[1] = 0;
    offsetX = 0.0f;
    offsetY = 0.0f;
    offsetXTarget = 0.0f;
    offsetYTarget = 0.0f;
    floatX = 0.0f;
    floatY = 0.0f;
    savedPlayerPos.x = 0.0f;
    savedPlayerPos.y = 0.0f;
    savedPlayerPos.z = 0.0f;
    floor = 0;
    B_buttonToggle = false;
    showAllVar = 0;
    specialFlag = 0;
    active = 0;
    ShowMinimap = 1;
    offsetXStep = 1.0f;
    offsetYStep = 1.0f;
}

// Free everything (returns true).
bool MiniMap::Free2() {
    Free();
    return true;
}

// Load the minimap of an area (its section table) and make the map box.
void MiniMap::LoadData(MinimapSec_dat* secDat) {
    if (mapdat == secDat) return;
    Free();
    switch (B_buttonToggle) {
        case false:  // small map in the corner
            boxW = 60;
            boxH = 60;
            boxX = 237;
            boxY = 163;
            mapScale = 1.0f;
            mapScaleTarget = 1.0f;
            mapBottom = 223.0f;
            mapBottomTarget = 223.0f;
            break;
        case true:  // big map
            boxW = 120;
            boxH = 120;
            boxX = 177;
            boxY = 52;
            mapScale = 2.0f;
            mapScaleTarget = 2.0f;
            mapBottom = 172.0f;
            mapBottomTarget = 172.0f;
            break;
    }
    mapScaleStep = 0.0f;
    mapXStep = 0.0f;
    mapYStep = 0.0f;
    mapRightStep = 0.0f;
    mapBottomStep = 0.0f;
    mapX = boxX;
    mapXTarget = boxX;
    mapRight = 297.0f;
    mapRightTarget = 297.0f;
    mapY = boxY;
    mapYTarget = boxY;
    border = WidgetB8(BORG8_WhiteBorderGraySquare);
    border->SetCoords(mapX - mapScale * 8.0f, mapY - mapScale * 8.0f);
    border->SetWidth((mapRight - mapX) + mapScale * 16.0f);
    border->SetHeight((mapBottom - mapY) + mapScale * 16.0f);
    border->SetColor(0, 0, 0, 255);
    frame = WidgetB8(BORG8_WhiteBorderAlphaSquare);
    frame->SetCoords(mapX, mapY);
    frame->SetWidth((mapRight - mapX) + 1.0f);
    frame->SetHeight((mapBottom - mapY) + 1.0f);
    frame->SetColor(0, 0, 0, 255);
    mapdat = secDat;
    active = 1;
}

// Unload the map and free all its widgets.
void MiniMap::Free() {
    mapdat = NULL;
    floor = 0;
    active = 0;
    if (border) {
        FREEQW(border);
        border = NULL;
    }
    if (frame) {
        FREEQW(frame);
        frame = NULL;
    }
    if (spare2c) {
        FREEQW(spare2c);
        spare2c = NULL;
    }
    if (spare30) {
        FREEQW(spare30);
        spare30 = NULL;
    }
    if (spare34) {
        FREEQW(spare34);
        spare34 = NULL;
    }
    if (spare38) {
        FREEQW(spare38);
        spare38 = NULL;
    }
    FreeLinked();
}

// Should the shown section change, now that the player moved from
// savedPlayerPos to (x, y, z) inside the same map cell? (Cells with stairs
// or several rooms.)
bool MiniMap::SpecialSections(float x, float y, float z) {
    minimap_dat_2* entry;
    if (mapdat == minimaps_Gwernia) {
        if (CURRENT_CELL == CELL(9, 7)) {  // castle courtyard: floors 4 high
            if ((u32)(savedPlayerPos.y * 0.25f) != (u32)(y * 0.25f)) return true;
            if (floor != 8) return false;
            if ((u32)(savedPlayerPos.z / 26.0f) == (u32)(z / 26.0f)) goto same;
            return true;
        }
        if (CURRENT_CELL == CELL(1, 1)) {  // castle walls
            if ((u32)(savedPlayerPos.x / 35.0f) != (u32)(x / 35.0f)) return true;
            if ((u32)(savedPlayerPos.z / 25.0f) == (u32)(z / 25.0f)) goto same;
            return true;
        }
        if (CURRENT_CELL == CELL(15, 9)) {  // tower lobby
            if ((u32)(savedPlayerPos.y * 0.25f) == (u32)(y * 0.25f)) goto same;
            return true;
        }
        return false;
    }
    if (mapdat == minimap_sec_mageschool) {
        if (CURRENT_CELL != CELL(1, 1)) return false;  // the stairs
        if ((u32)(savedPlayerPos.y * 0.25f) == (u32)(y * 0.25f)) goto same;
        return true;
    }
    if (mapdat == MinimapSec_ehud) {
        if (CURRENT_CELL == CELL(15, 5)) {
            if (minimap_dats_2_Ehud->borg8 != 0) {
                for (entry = minimap_dats_2_Ehud; entry->borg8 != 0; entry++) {
                    if (getEventFlag(entry->flag)) {
                    flagFound:   // (the Roog entrance below shares this test)
                        if (specialFlag != entry->flag) goto setFlag;
                        return false;
                    }
                }
            }
            return false;
        }
        if (CURRENT_CELL == CELL(3, 11)) {
            if ((u32)(savedPlayerPos.x / 48.0f) != (u32)(x / 48.0f)) return true;
            if ((u32)(savedPlayerPos.z / 48.0f) == (u32)(z / 48.0f)) goto same;
            return true;
        }
        if (CURRENT_CELL == CELL(9, 9)) {
            if (!((savedPlayerPos.x - 16.0f) * (x - 16.0f) < 0.0f)) goto same;
            return true;
        }
        return false;
    }
    if (mapdat == minimap_sec_Barrows) return CaseBarrows(x, y, z);
    if (false) {
    setFlag:   // (the original has this block here, after the Barrows test: written this way to match)
        specialFlag = entry->flag;
        return true;
    }
    if (mapdat == MinimapSec_dat_ARRAY_800ee508) {  // Roog entrance
        if (CURRENT_CELL != CELL(11, 3)) return false;
        if (minimap_dats_2_Roog->borg8 != 0) {
            for (entry = minimap_dats_2_Roog; entry->borg8 != 0; entry++) {
                if (getEventFlag(entry->flag)) goto flagFound;
            }
        }
        return false;
    }
same:
    return false;
}

// SpecialSections for the Barrows: doors opened by event flags, and the
// x = 1.3 line in cell (5, 1).
bool MiniMap::CaseBarrows(float x, float y, float z) {
    for (u32 i = 0; minimap_dats_2_Barrows[i].borg8 != 0; i++) {
        if (getEventFlag(minimap_dats_2_Barrows[i].flag)) {
            if (specialFlag != minimap_dats_2_Barrows[i].flag) {
                specialFlag = minimap_dats_2_Barrows[i].flag;
                return true;
            }
            return false;
        }
    }
    if (specialFlag != 0) {
        specialFlag = 0;
        return true;
    }
    if (CURRENT_CELL == CELL(5, 1) && (savedPlayerPos.x - 1.3f) * (x - 1.3f) < 0.0f) return true;
    return false;
}

// Move member `v` one step (`s`, may be negative) toward `t`; stop on the target when the step
// would overshoot it.
// (written this way to match the original, last resort, no code: the target pinned to $f2; the
// empty asms keep `now` and `move` as copies of their own, apart from the loaded member and step;
// the empty volatile asm after the step makes its skip branch's delay slot take the step's own
// copy instead of the next step's load. `dist` is shared by all MOVE_TOWARD steps.)
#define MOVE_TOWARD(v, t, s) \
    { \
        float loaded = v; \
        if (loaded != t) { \
            float target = t; \
            float now = loaded; \
            float move; \
            dist = target - now; \
            dist = (dist > 0.0f) ? dist : -dist; \
            float step = s; \
            if (step > 0.0f) { \
                move = step; \
                if (dist < move) v = target; \
                else v = now + move; \
            } \
            else { \
                move = step; \
                if (dist < -move) v = target; \
                else v = now + move; \
            } \
        } \
    }

// A copy of `value` of its own.
// (written this way to match the original, last resort, no code: the empty asm keeps the copy
// apart from `value`; as a function returning the float, the compares that use it stay plain
// branches)
static inline float CopyOf(float value) {
    float copy = value;
    return copy;
}

// The same for the map box: the target is copied into `goal`, and one `+=` serves both directions.
// (written this way to match the original, last resort, no code: the empty asm keeps `goal` a
// copy of its own, and `move` is pinned to $f4)
#define MOVE_TOWARD2(v, t, s) \
    { \
        float target = t; \
        if (v != target) { \
            float goal = target; \
            float distance = goal - v; \
            distance = (distance > 0.0f) ? distance : -distance; \
            float step = s; \
            float move; \
            if (step > 0.0f ? distance < (move = CopyOf(step)) : distance < -(move = CopyOf(step))) \
                v = goal; \
            else v += move; \
        } \
    }

// Every frame: follow the player to (x, y, z), slide the map toward its
// targets and fade the sections in and out.
void MiniMap::Update(float x, float y, float z) {
    if (!active) return;
    bool changed = SpecialSections(x, y, z);
    savedPlayerPos.x = x;
    savedPlayerPos.y = y;
    savedPlayerPos.z = z;
    if (changed) UpdateSection(mapshorts[0], mapshorts[1]);
    float dist;   // (shared by the MOVE_TOWARD steps below)
    MOVE_TOWARD(offsetX, offsetXTarget, offsetXStep);
    MOVE_TOWARD(offsetY, offsetYTarget, offsetYStep);
    MOVE_TOWARD2(mapX, mapXTarget, mapXStep);
    // (written this way to match the original, last resort, no code: like the one in MOVE_TOWARD,
    // for this step's skip branch; the last MOVE_TOWARD2 has none)
    MOVE_TOWARD(mapRight, mapRightTarget, mapRightStep);
    MOVE_TOWARD2(mapY, mapYTarget, mapYStep);
    MOVE_TOWARD(mapBottom, mapBottomTarget, mapBottomStep);
    MOVE_TOWARD2(mapScale, mapScaleTarget, mapScaleStep);
    border->SetCoords(mapX - mapScale * 8.0f, mapY - mapScale * 8.0f);
    border->SetWidth((mapRight - mapX) + mapScale * 16.0f);
    border->SetHeight((mapBottom - mapY) + mapScale * 16.0f);
    frame->SetCoords(mapX, mapY);
    frame->SetWidth((mapRight - mapX) + 1.0f);
    frame->SetHeight((mapBottom - mapY) + 1.0f);
    // (written this way to match the original: one `w` for the three loops, and the first two
    // check their list before the loop does)
    BaseWidget* w;
    // the old floor fades out
    if (oldSections != NULL)
        for (w = oldSections; w != NULL; w = w->siblingR) {
            u8 alpha = w->col.A;
            if (alpha > 10) alpha -= 10;
            else alpha = 0;
            w->col.A = alpha;
        }
    // the current section pulses, the others fade in to gray
    if (sections != NULL)
        for (w = sections; w != NULL; w = w->siblingR) {
            s16 alpha = w->col.A;
            s16 gray = w->col.R;
            if (w != current) {
                if (gray >= 107) gray -= 10;
                else if (gray < 86) gray += 10;
                else gray = 96;
                if (alpha >= 139) alpha -= 10;
                else if (alpha < 118) alpha += 10;
                else alpha = 128;
            }
            else {
                if (gray >= 166) gray -= 10;
                else if (alpha < 145) gray += 10;
                else gray = 155;
                if (alpha >= 266) alpha -= 10;
                else if (alpha < 245) alpha += 10;
                else alpha = 255;
            }
            w->SetColor(gray, gray, gray, alpha);
        }
    for (w = sections; w != NULL; w = w->siblingR)
        w->SetCoords((s16)(offsetX + mapdat[w->varU8].x), (s16)(offsetY + mapdat[w->varU8].y));
}

// Draw the map: border, old sections, sections, frame.
Gfx* MiniMap::Render(Gfx* g) {
    if (!active || !current) return g;
    if (gMinimapUnkVal) gMinimapUnkVal = 0;
    RSPFUNC6(g);
    g = border->Render(g, FULL_SCREENSPACE);
    for (BaseWidget* w = oldSections; w != NULL; w = w->siblingR)
        g = w->Render(g, mapX, mapY, mapRight, mapBottom);
    for (BaseWidget* w = sections; w != NULL; w = w->siblingR)
        g = w->Render(g, mapX, mapY, mapRight, mapBottom);
    return frame->Render(g, FULL_SCREENSPACE);
}

// Aim the map so the current section sits in the middle of the box (the
// big map just starts at the box's corner).
static inline void CenterOnCurrent(MiniMap* m) {
    if (!m->B_buttonToggle) {
        m->offsetXTarget = (m->boxX + m->boxW / 2) - m->floatX - (m->current->GetWidth() >> 1);
        m->offsetYTarget = (m->boxY + m->boxH / 2) - m->floatY - (m->current->GetHeight() >> 1);
    }
    else {
        m->offsetXTarget = m->boxX;
        m->offsetYTarget = m->boxY;
    }
}

// The player entered map cell (x, y): find its section, add it to the map
// if it is new, and switch floors if needed.
void MiniMap::UpdateSection(s32 x, s32 y) {
    BaseWidget* dead;
    if (!active) return;
    mapshorts[0] = x;
    mapshorts[1] = y;
    for (u16 i = 0; mapdat[i].borg8 != 0; i++) {
        if (!((mapdat[i].mapshort1 == x && mapdat[i].mapshort2 == y) ||
              mapdat == minimap_sec_Barrows))
            continue;
        if (!ShowingSpecialSection(i)) continue;
        u16 sectionFloor = mapdat[i].flagIndex;
        floatX = mapdat[i].x;
        floatY = mapdat[i].y;
        if (floor == sectionFloor) {
            if (mapdat[i].checked || showAllVar) {
                // already on the map: find its widget
                for (BaseWidget* w = sections; w != NULL; w = w->siblingR) {
                    if (w->varU8 == i) {
                        if (current && current == w) return;
                        current = w;
                        if (showAllVar) mapdat[i].checked = true;
                        break;
                    }
                }
            }
            else {
                // a new section: add it
                WidgetBorg8* w = WidgetB8(mapdat[i].borg8);
                w->varU16 = mapdat[i].borg8;
                w->varU8 = i;
                w->SetColor(155, 155, 155, 0);
                current = w;
                mapdat[i].checked = true;
                if (sections) {
                    w->siblingR = sections;
                    sections->siblingL = w;
                }
                sections = w;
            }
            CenterOnCurrent(this);
        }
        else {
            // another floor: the shown one fades out, the new one is loaded
            floor = sectionFloor;
            BaseWidget* section = oldSections;   // (shared with the found section, see ShowAll)
            if (section != NULL) {
                BaseWidget* w = section;
                while (w != NULL) {
                    oldSections = oldSections->siblingR;
                    dead = w;
                    // written this way to match the original (last resort): the free call's
                    // argument is formed in $a1 each time
                    void** deadSlot = (void**)&dead;
                    AllocFreeQueueItem(&gGlobals.QueueA, deadSlot, QueueType_Widget, 0);
                    w = oldSections;
                }
            }
            oldSections = sections;
            sections = NULL;
            mapdat[i].checked = true;
            LoadSections();
            for (BaseWidget* w = sections; w != NULL; w = w->siblingR) {
                if (w->varU8 == i) {
                    section = w;
                    current = section;
                    break;
                }
            }
            CenterOnCurrent(this);
            offsetX = offsetXTarget;
            offsetY = offsetYTarget;
        }
        if (current) current->SetColor(155, 155, 155, 0);
        ShowMinimap = 1;
        offsetXStep = (offsetXTarget - offsetX) / 14.0f;
        offsetYStep = (offsetYTarget - offsetY) / 14.0f;
        return;
    }
    current = NULL;
    ShowMinimap = 0;
}

// Make widgets for the visited sections of the current floor (only when
// there are none yet). Returns true if it did.
bool MiniMap::LoadSections() {
    s32 i = 0;
    if (sections != NULL) return false;
    for (; mapdat[i].borg8 != 0; i++) {
        if ((showAllVar || mapdat[i].checked) && mapdat[i].flagIndex == floor) {
            WidgetBorg8* w = WidgetB8(mapdat[i].borg8);
            w->varU16 = mapdat[i].borg8;
            w->varU8 = i;
            w->SetColor(96, 96, 96, 0);
            if (sections == NULL) sections = w;
            else {
                w->siblingR = sections;
                sections->siblingL = w;
                sections = w;
            }
        }
    }
    return true;
}

// Free the section widgets of both floors.
bool MiniMap::FreeLinked() {
    BaseWidget* dead;
    BaseWidget* w = sections;
    while (w != NULL) {
        sections = sections->siblingR;
        dead = w;
        FREEQW(dead);
        w = sections;
    }
    w = oldSections;
    while (w != NULL) {
        oldSections = oldSections->siblingR;
        dead = w;
        FREEQW(dead);
        w = oldSections;
    }
    current = NULL;
    return true;
}

// Switch between showing all sections and only the visited ones.
void MiniMap::ToggleShowAll() {
    showAllVar ^= 1;
    ShowAll();
    if (current) current->SetColor(155, 155, 155, 255);
}

// Rebuild the section widgets (after showAllVar changed), keeping the
// current section.
s32 MiniMap::ShowAll() {
    BaseWidget* dead;
    s32 currentIndex = -1;
    if (current) currentIndex = current->varU8;
    BaseWidget* section = oldSections;   // (one variable for the old list and the found section, as in the ROM)
    BaseWidget* w = section;
    while (w != NULL) {
        oldSections = oldSections->siblingR;
        dead = w;
        FREEQW(dead);
        w = oldSections;
    }
    oldSections = sections;
    sections = NULL;
    s32 ret = LoadSections();
    if (currentIndex >= 0) {
        for (BaseWidget* w = sections; w != NULL; w = w->siblingR) {
            ret = w->varU8;
            if (ret == currentIndex) {
                section = w;
                current = section;
                break;
            }
        }
    }
    return ret;
}

// Switch the big map off (0), on (1), or over (2), and slide the map box to
// its new place.
void MiniMap::Toggle(u8 mode) {
    switch (mode) {
        case 2:
            B_buttonToggle ^= 1;
            break;
        case 0:
            if (B_buttonToggle == false) return;
            B_buttonToggle = false;
            break;
        case 1:
            if (B_buttonToggle == true) return;
            B_buttonToggle = true;
            break;
    }
    if (!B_buttonToggle) {
        boxW = 60;
        boxH = 60;
        boxX = 237;
        boxY = 163;
        mapScaleTarget = 1.0f;
        if (current != NULL) CenterOnCurrent(this);
        else {
            offsetXTarget = 237.0f;
            offsetYTarget = 163.0f;
        }
    }
    else {
        boxW = 120;
        boxH = 120;
        boxX = 177;
        boxY = 52;
        offsetXTarget = 177.0f;
        offsetYTarget = 52.0f;
        mapScaleTarget = 2.0f;
    }
    mapXTarget = boxX;
    mapYTarget = boxY;
    mapBottomTarget = boxY + boxH;
    mapXStep = (boxX - mapX) / 14.0f;
    mapYStep = (boxY - mapY) / 14.0f;
    mapBottomStep = (mapBottomTarget - mapBottom) / 14.0f;
    mapScaleStep = (mapScaleTarget - mapScale) / 14.0f;
    offsetXStep = (offsetXTarget - offsetX) / 14.0f;
    offsetYStep = (offsetYTarget - offsetY) / 14.0f;
}

// May section `index` be shown where the player stands? Asks the special
// section function of the area and cell, if there is one.
bool MiniMap::ShowingSpecialSection(u16 index) {
    if (mapdat == minimaps_Gwernia) {
        if (CURRENT_CELL == CELL(9, 7)) return GwernCourt(index);
        if (CURRENT_CELL == CELL(1, 1)) return GwernWalls(index);
        if (CURRENT_CELL == CELL(15, 9)) return GwernTower(index);
        specialFlag = 0;
    }
    else if (mapdat == MinimapSec_ehud) {
        if (CURRENT_CELL == CELL(15, 5)) return EhudO05(index);
        if (CURRENT_CELL == CELL(3, 11)) return EhudC11(index);
        if (CURRENT_CELL == CELL(9, 9)) return EhudI09(index);
        specialFlag = 0;
    }
    else if (mapdat == MinimapSec_dat_ARRAY_800ee508) {
        if (CURRENT_CELL == CELL(11, 3)) return RoogEntrance(index);
        specialFlag = 0;
    }
    else if (mapdat == minimap_sec_mageschool) {
        if (CURRENT_CELL == CELL(1, 1)) return MageschoolStairs(index);
        specialFlag = 0;
    }
    else if (mapdat == minimap_sec_Barrows) return BarrowsFlags(index);
    else specialFlag = 0;
    return true;
}

// Ehud I09: two halves, split at x = 16.
bool MiniMap::EhudI09(u16 index) {
    if (savedPlayerPos.x < 16.0f) {
        if (mapdat[index].borg8 == BORG8_MiniMapEhudI09A) return true;
    }
    else if (mapdat[index].borg8 == BORG8_MiniMapEhudI09B) return true;
    return false;
}

// Ehud C11: four quarters, split at x = 48 and z = 48.
bool MiniMap::EhudC11(u16 index) {
    s16 borg8;
    if (savedPlayerPos.x < 48.0f) {
        borg8 = BORG8_MiniMapEhudC11C;
        if (savedPlayerPos.z < 48.0f) borg8 = BORG8_MiniMapEhudC11A;
    }
    else {
        borg8 = BORG8_MiniMapEhudC11D;
        if (savedPlayerPos.z < 48.0f) borg8 = BORG8_MiniMapEhudC11B;
    }
    return mapdat[index].borg8 == borg8;
}

// Gwernia castle walls: four quarters, split at x = 35 and z = 25.
bool MiniMap::GwernWalls(u16 index) {
    s16 borg8;
    if (savedPlayerPos.x < 35.0f) {
        borg8 = BORG8_MiniMapGwerniaA01C;
        if (savedPlayerPos.z < 25.0f) borg8 = BORG8_MiniMapGwerniaA01A;
    }
    else {
        borg8 = BORG8_MiniMapGwerniaA01D;
        if (savedPlayerPos.z < 25.0f) borg8 = BORG8_MiniMapGwerniaA01B;
    }
    return mapdat[index].borg8 == borg8;
}

// Gwernia castle courtyard: ground floor (two parts, split at z = 26),
// first floor and second floor.
bool MiniMap::GwernCourt(u16 index) {
    if (savedPlayerPos.y < 4.0f) {
        if (savedPlayerPos.z > 26.0f) {
            if (mapdat[index].borg8 == 0x2a && mapdat[index].flagIndex == 8)
                return true;
        }
        else if (mapdat[index].borg8 == 0x2b && mapdat[index].flagIndex == 8)
            return true;
    }
    else if (savedPlayerPos.y < 8.0f) {
        if (mapdat[index].borg8 == 0x37) return true;
    }
    else if (mapdat[index].borg8 == 0x38) return true;
    return false;
}

// Gwernia tower lobby: ground floor or upstairs.
bool MiniMap::GwernTower(u16 index) {
    if (savedPlayerPos.y < 4.0f) {
        if (mapdat[index].borg8 == 0x98) return true;
    }
    else if (mapdat[index].borg8 == 0x9d) return true;
    return false;
}

// Mage school stairs: the map changes as you climb.
bool MiniMap::MageschoolStairs(u16 index) {
    if (savedPlayerPos.y < 4.0f) {
        if (mapdat[index].borg8 == 0xa2) return true;
    }
    else if (savedPlayerPos.y < 8.0f) {
        if (mapdat[index].borg8 == 0xa7) return true;
    }
    else if (mapdat[index].borg8 == 0xaa) return true;
    return false;
}

// Ehud O05: the first section whose event flag is set.
bool MiniMap::EhudO05(u16 index) {
    for (u32 i = 0; minimap_dats_2_Ehud[i].borg8 != 0; i++) {
        if (getEventFlag(minimap_dats_2_Ehud[i].flag)) {
            if (mapdat[index].borg8 != minimap_dats_2_Ehud[i].borg8) return false;
            specialFlag = minimap_dats_2_Ehud[i].flag;
            return true;
        }
    }
    return false;
}

// Roog entrance: the first section whose event flag is set.
bool MiniMap::RoogEntrance(u16 index) {
    for (u32 i = 0; minimap_dats_2_Roog[i].borg8 != 0; i++) {
        if (getEventFlag(minimap_dats_2_Roog[i].flag)) {
            if (mapdat[index].borg8 != minimap_dats_2_Roog[i].borg8) return false;
            specialFlag = minimap_dats_2_Roog[i].flag;
            return true;
        }
    }
    return false;
}

// The Barrows: sections that change when doors (event flags) open.
bool MiniMap::BarrowsFlags(u16 index) {
    if (mapshorts[0] == 1) {
        if (mapshorts[1] == 2) {
            if (getEventFlag(0x10c5)) return mapdat[index].borg8 == 0xc1;
        }
        else if (mapshorts[1] == 3 && getEventFlag(0x10c5)) return mapdat[index].borg8 == 0xc4;
    }
    else if (mapshorts[0] == 2) {
        if (mapshorts[1] == 2) {
            if (getEventFlag(0x10c4)) return mapdat[index].borg8 == 0xc2;
            if (getEventFlag(0x10c6)) return mapdat[index].borg8 == 0xc3;
        }
        else if (mapshorts[1] == 3 && getEventFlag(0x10c6)) return mapdat[index].borg8 == 0xc5;
    }
    else if (mapshorts[0] == 5) {
        if (getEventFlag(0x10c3)) {
            if (mapdat[index].borg8 == 0xc9) return true;
        }
        else if (mapshorts[1] == 2) {
            if (mapdat[index].borg8 == 200) return true;
        }
        else if (mapshorts[1] == 1) {
            if (savedPlayerPos.x < 1.3f) {
                if (mapdat[index].borg8 == 0xc6) return true;
            }
            else if (mapdat[index].borg8 == 199) return true;
        }
        return false;
    }
    else if (mapshorts[0] == 7) {
        if (mapshorts[1] == 1) {
            if (getEventFlag(0x10be)) return mapdat[index].borg8 == 0xcc;
            goto door2;   // (the original goes on with door 2's test here)
        }
        if (mapshorts[1] == 2) {
        door2:
            if (getEventFlag(0x10bf)) return mapdat[index].borg8 == 0xcd;
        }
        else if (mapshorts[1] == 3) {
            if (getEventFlag(0x10c0)) return mapdat[index].borg8 == 0xd0;
            if (getEventFlag(0x10c1)) return mapdat[index].borg8 == 0xd4;
        }
    }
    else if (CURRENT_CELL == CELL(8, 3) && getEventFlag(0x10c2))
        return mapdat[index].borg8 == 0xd3;
    // otherwise: the section of the player's cell
    if (mapdat[index].mapshort1 == mapshorts[0] && mapdat[index].mapshort2 == mapshorts[1])
        return true;
    return false;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/world_MiniMap.inc"
