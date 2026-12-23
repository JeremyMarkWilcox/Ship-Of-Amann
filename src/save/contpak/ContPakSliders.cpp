// =============================================================================
// UI widgets: the save file "sliders" of the Controller Pak menu
//
// In the save/load menu each save slot is one panel that slides left and
// right. ControllerPakSliders shows a used slot: the screenshot taken when
// saving, the player's name, the time played and the party's portraits.
// WidgetBlankFile shows an empty slot with one line of text. Both draw small
// arrows above themselves when there are more slots to the left or right.
// A panel only creates its child widgets when it is shown (SetEntry) and
// frees them again when it slides away (Free).
// (The original file name was ./src/controllerpaksliders.cpp.)
//
// Used by: the Controller Pak menu (ContPakData.cpp, WidgetMenuChild).
//
// ROM: 0x81DD0-0x82DB0 (Rev 1)
//
// All 16 functions match.
// =============================================================================
// BUILD: controllerPakSliders 81dd0

#include "globals.h"
#include "ui/widgets/WidgetChild6.h"
#include "ui/widgets/Utilities.h"
#include "port/save_picture.h"   // PORT (U58): the save's sharp picture
#include "port/tex_cache.h"
#include "save/QuestData.h"
#include <cstdlib>
#include "port/image2d.h"   // PORT (stage G): the save picture is a photo, always smooth
#include "ui/widgets/optionsMenu.h"   // PORT (N10c): OPTIONS_ACCENT
#include "port/mouse_menu.h"   // PORT (U65): More Files for the mouse

// the slider arrows: left only, both, right only
#define ARROW_LEFT BORG8_SliderArrowL
#define ARROW_BOTH BORG8_SliderArrowLR
#define ARROW_RIGHT BORG8_SliderArrowR

// A save slot panel starts with no neighbours.
// (Inline here: the ROM's constructors below call WidgetMenu() directly and
// clear prev/next themselves. WidgetGroup.cpp has the out-of-line copy.)
inline WidgetSaveFile::WidgetSaveFile() {
    prev = NULL;
    next = NULL;
}

// ---- ControllerPakSliders: a used save slot ----

// Make the panel for one save file (`dat`), inside `bounds`, drawn in `color`.
ControllerPakSliders::ControllerPakSliders(SaveDatPointers* dat, s16* bounds, Color32* color) {
    saveDat = dat;
    screenshotWidget = NULL;
    screenshotBorg8 = NULL;
    PlayerName = NULL;
    TimePlayed = NULL;
    kept = false;       // PORT
    keptLabel = NULL;   // PORT
    isEntrySet = false;
    PartyPortraits[0] = NULL;
    PartyPortraits[1] = NULL;
    PartyPortraits[2] = NULL;
    PartyPortraits[3] = NULL;
    // (the original copies the bounds and the colour through locals:
    // all four loads first, then the stores)
    u16 x0 = bounds[0];
    u16 y0 = bounds[1];
    u16 x1 = bounds[2];
    u16 y1 = bounds[3];
    u16* myBounds = fileBounds;
    myBounds[0] = x0;
    myBounds[1] = y0;
    myBounds[2] = x1;
    myBounds[3] = y1;
    u8 r = color->R;
    u8 g = color->G;
    u8 b = color->B;
    u8 a = color->A;
    Color32* myColor = &childCol;
    myColor->R = r;
    myColor->G = g;
    myColor->B = b;
    myColor->A = a;
    arrows = NULL;
    moreFiles = NULL;
    SetWidgetBounds(this, fileBounds[0], fileBounds[1], fileBounds[2], fileBounds[3]);
    SetCoords(fileBounds[0], fileBounds[1]);
}

// PORT (N10c/d, Jeremy): the arrow to the other save files with a "More Files" label on its left, in the panel's
// text colour (U57, Jeremy 2026-11-26: white on the title's dark panel, as the name; was the menus' purple), right of
// the picture above the name (the panel's top band holds the page's
// title: "Load Game"; the empty space is beside the picture). Shared by both panel kinds.
static void PlaceMoreFiles(BaseWidget* panel, WidgetBorg8** arrows, WidgetClipText** label, u32 index, s16 x0, s16 y0,
                           const Color32& c) {
    if (*arrows) return;
    *label = Utilities::AddClipTextWidget(panel, "More Files", x0, y0, x0 + 120, y0 + 20, 16);
    (*label)->SetColor(c.R, c.G, c.B, panel->col.A);
    (*label)->Tick();
    // (Jeremy, 2026-12-12: beside the label the arrow ran off the panel's right edge) under the label, centred on it
    WidgetBorg8* arrow = Utilities::AddBorg8Widget(panel, loadBorg8(index), x0, y0 + (*label)->GetHeight() + 2);
    arrow->SetCoords(x0 + ((s16)(*label)->GetWidth() - (s16)arrow->GetWidth()) / 2, arrow->posY);
    *arrows = arrow;
    (*arrows)->varU16 = (u16)index;   // PORT (U65): which arrows, for the mouse (MoreFilesTargets)
    (*arrows)->SetColor(c.R, c.G, c.B, panel->col.A);
    SetWidgetBounds(*arrows, (*arrows)->posX, (*arrows)->posY, (*arrows)->posX + (*arrows)->GetWidth(),
                    (*arrows)->posY + (*arrows)->GetHeight());
}

// PORT (U65, B100, Jeremy: "I cannot click on more files to save in a new file"): MORE FILES and its arrows for the
// mouse: a click is Left or Right as the arrows show (both: the arrow's left half Left, the rest Right)
static void MoreFilesTargets(BaseWidget* panel, WidgetBorg8* arrows, WidgetClipText* label) {
    if (!arrows || !label) return;
    u32 kind = arrows->varU16;   // (PlaceMoreFiles keeps the picture's number there: the loaded picture's own is -1)
    const u16 kLeft = 0x0200, kRight = 0x0100;
    // (2026-12-12: the arrows under the label, PlaceMoreFiles) the label's line, then the arrows' own line under it
    float y0 = label->posY - 2, y1 = label->posY + label->GetHeight();
    float ay0 = y1, ay1 = arrows->posY + arrows->GetHeight() + 3;
    float lx0 = label->posX - 3, lx1 = label->posX + label->GetWidth() + 3;
    float ax0 = arrows->posX - 4, ax1 = arrows->posX + arrows->GetWidth() + 4;
    u16 one = kind == ARROW_LEFT ? kLeft : kRight;
    Port_MouseTarget(PORT_MOUSE_BUTTON, panel, one, lx0, y0, lx1, y1);   // (the label: Right, or Left when that's all)
    if (kind == ARROW_BOTH) {
        float mid = arrows->posX + arrows->GetWidth() / 2.0f;
        Port_MouseTarget(PORT_MOUSE_BUTTON, panel, kLeft, ax0, ay0, mid, ay1);
        Port_MouseTarget(PORT_MOUSE_BUTTON, panel, kRight, mid, ay0, ax1, ay1);
    } else {
        Port_MouseTarget(PORT_MOUSE_BUTTON, panel, one, ax0, ay0, ax1, ay1);
    }
}

// Free the panel and its child widgets.
ControllerPakSliders::~ControllerPakSliders() {
    Free();
}

// Draw the panel (the screenshot widget borrows the screenshot picture).
Gfx* ControllerPakSliders::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    Gfx* result;
    MoreFilesTargets(this, arrows, moreFiles);   // PORT (U65, B100)
    if (isEntrySet) {
        screenshotWidget->borg8 = screenshotBorg8;
        result = WidgetMenu::Render(g, x0, y0, x1, y1);
        screenshotWidget->borg8 = NULL;
    } else {
        result = WidgetMenu::Render(g, x0, y0, x1, y1);
    }
    return result;
}

// The panel is shown: create its widgets and the arrows.
void ControllerPakSliders::OnShown() {
    SetEntry();
    if (next) {
        if (prev) {
            SetArrow(ARROW_BOTH, 116, 77);
        } else {
            SetArrow(ARROW_RIGHT, 116, 77);
        }
    } else if (prev) {
        SetArrow(ARROW_LEFT, 116, 77);
    }
}

// Does nothing.
void ControllerPakSliders::UpdateArrows() {
}

// One portrait's box (40x40) from its left edge and the row's top and bottom.
static inline void SetBoundsRow(u16* row, int left, u16 top, u16 bottom) {
    row[0] = left;
    row[1] = top;
    u16 right = left + 40;
    row[2] = right;
    row[3] = bottom;
}

// Make the portrait widget of party member `index` (NULL for an empty place).
WidgetBorg8* ControllerPakSliders::GetPortrait(int index) {
    ItemID id = saveDat->savePartyHead->party[index];
    if (!id) return NULL;
    u16 x = boundX0;
    u16 y = boundY0;
    // x0, y0, x1, y1 of the four portraits (40x40 each)
    u16 bounds[4][4];
    STACK_PAD(bounds);
    u16 top = y + 109;
    u16 bottom = y + 149;
    u16* row = bounds[0];
    u16* table = row;
    SetBoundsRow(row, x + 6, top, bottom);
    row = bounds[1];
    SetBoundsRow(row, x + 61, top, bottom);
    row = bounds[2];
    SetBoundsRow(row, x + 116, top, bottom);
    row = bounds[3];
    SetBoundsRow(row, x + 171, top, bottom);
    Borg8Header* picture = loadBorg8(gEntityDB->GetPortrait(id));
    WidgetBorg8* portrait = new WidgetBorg8(picture);
    portrait->SetWidth(40);
    portrait->SetHeight(40);
    u16* box = &table[index * 4];
    SetWidgetBounds(portrait, box[0], box[1], box[2], box[3]);
    portrait->SetCoords(box[0], box[1]);
    Link(portrait);
    return portrait;
}

// Create the panel's widgets: screenshot, name, time played and portraits.
void ControllerPakSliders::SetEntry() {
    if (isEntrySet) return;
    // the screenshot: a 64x32 RGBA16 picture inside the save data
    ALLOC(screenshotBorg8, 131);
    CLEAR(screenshotBorg8);
    screenshotBorg8->dat.Width = 64;
    screenshotBorg8->dat.Height = 32;
    screenshotBorg8->dat.format = BORG8_RGBA16;
    screenshotBorg8->dat.offset = saveDat->screenshot;
    // PORT (U58): the sharp picture saved beside it, when there is one: an HD picture (borg8.h: the box's 104x78 at 4
    // times, the whole 4:3 screen), its pixels the panel's own (freed with it; the port's memory, not the game's
    // heap: 253 KB a panel)
    {
        u16* sharp = (u16*)malloc(kSavePictureW * kSavePictureH * 2);
        if (sharp && Port_SavePictureFind(saveDat->screenshot, SNAPSHOT_SIZE, sharp)) {
            screenshotBorg8->dat.Width = kSavePictureW / 4;
            screenshotBorg8->dat.Height = kSavePictureH / 4;
            screenshotBorg8->dat.unk06 = 4;
            screenshotBorg8->dat.offset = sharp;
        } else {
            free(sharp);
        }
    }
    Port_Image2DMarkPhoto(screenshotBorg8, true);   // PORT (stage G)
    screenshotWidget = WigetB8Blank;
    screenshotWidget->SetWidth(104);
    screenshotWidget->SetHeight(78);
    SetWidgetBounds(screenshotWidget, boundX0 + 6, boundY0 + 28, boundX1, boundY1);
    screenshotWidget->SetCoords(boundX0 + 6, boundY0 + 28);
    Link(screenshotWidget);
    PlayerName = Utilities::AddClipTextWidget(this, saveDat->savePartyHead->name, boundX0 + 116,
                                              boundY0 + 87, boundX1, boundY1, 256);
    PlayerName->SetColor(childCol.R, childCol.G, childCol.B, childCol.A);
    if (kept) {   // PORT: which autosave this is (two lines above the name)
        keptLabel = Utilities::AddClipTextWidget(this, "Before the last battle", boundX0 + 116, boundY0 + 60, boundX1,
                                                 boundY1, 32);
        keptLabel->SetColor(childCol.R, childCol.G, childCol.B, childCol.A);
    }
    // the time played, as hours:minutes:seconds
    u32 time = saveDat->savePartyHead->time;
    u16 hours = time / HOURS(1);
    u16 minutes = (time % HOURS(1)) / MINUTES(1);
    u16 seconds = (time % MINUTES(1)) / SECONDS(1);
    Gsprintf(Cstring(HoursXYZ), hours, minutes, seconds);
    TimePlayed = Utilities::AddClipTextWidget(this, gGlobals.text, boundX0 + 116, boundY0 + 98,
                                              boundX1, boundY1, 256);
    TimePlayed->SetColor(childCol.R, childCol.G, childCol.B, childCol.A);
    PartyPortraits[0] = GetPortrait(0);
    PartyPortraits[1] = GetPortrait(1);
    PartyPortraits[2] = GetPortrait(2);
    PartyPortraits[3] = GetPortrait(3);
    isEntrySet = true;
}

// Free the panel's widgets (when it slides away).
void ControllerPakSliders::Free() {
    if (!isEntrySet) return;
    Port_Image2DMarkPhoto(screenshotBorg8, false);   // PORT (stage G)
    if (Borg8_PortScale(&screenshotBorg8->dat) > 1) {   // PORT (U58): the sharp picture's pixels (the texture cache told)
        Port_TexMemFreed(screenshotBorg8->dat.offset, kSavePictureW * kSavePictureH * 2);
        free(screenshotBorg8->dat.offset);
    }
    HFREE(screenshotBorg8, 174);
    screenshotBorg8 = NULL;
    Unlink(screenshotWidget);
    delete screenshotWidget;
    screenshotWidget = NULL;
    Unlink(PlayerName);
    delete PlayerName;
    PlayerName = NULL;
    Unlink(TimePlayed);
    delete TimePlayed;
    TimePlayed = NULL;
    if (keptLabel) {   // PORT
        Unlink(keptLabel);
        delete keptLabel;
        keptLabel = NULL;
    }
    if (PartyPortraits[0]) {
        Unlink(PartyPortraits[0]);
        FREEQB8(PartyPortraits[0]->borg8);
        delete PartyPortraits[0];
        PartyPortraits[0] = NULL;
    }
    if (PartyPortraits[1]) {
        Unlink(PartyPortraits[1]);
        FREEQB8(PartyPortraits[1]->borg8);
        delete PartyPortraits[1];
        PartyPortraits[1] = NULL;
    }
    if (PartyPortraits[2]) {
        Unlink(PartyPortraits[2]);
        FREEQB8(PartyPortraits[2]->borg8);
        delete PartyPortraits[2];
        PartyPortraits[2] = NULL;
    }
    if (PartyPortraits[3]) {
        Unlink(PartyPortraits[3]);
        FREEQB8(PartyPortraits[3]->borg8);
        delete PartyPortraits[3];
        PartyPortraits[0] = NULL;  // (sic: the original clears [0] here)
    }
    if (arrows) {
        Unlink(arrows);
        free_borg8_widget(arrows);
        delete arrows;
        arrows = NULL;
    }
    if (moreFiles) {   // (N10c)
        Unlink(moreFiles);
        delete moreFiles;
        moreFiles = NULL;
    }
    isEntrySet = false;
}

// Add the arrows picture `index` (once): above the picture with its "More Files" label (N10c; the ROM put it at
// (x, y) = (116, 77), right of the picture under the name, in the panel's colour).
void ControllerPakSliders::SetArrow(u32 index, s16 x, s16 y) {
    PlaceMoreFiles(this, &arrows, &moreFiles, index, boundX0 + 116, boundY0 + 36, childCol);
}

// ---- WidgetBlankFile: an empty save slot ----

// Make the panel for an empty slot with the text `text`, inside `bounds`,
// drawn in `color`; (offsetX, offsetY) moves the centered text.
WidgetBlankFile::WidgetBlankFile(const char* text, u16 (*bounds)[4], Color32* color, u16 offsetX, u16 offsetY) {
    clipTxt = NULL;
    str = text;
    // (copied through locals, like ControllerPakSliders)
    u16 x0 = (*bounds)[0];
    u16 y0 = (*bounds)[1];
    u16 x1 = (*bounds)[2];
    u16 y1 = (*bounds)[3];
    u16* myBounds = &newBoundX0;
    myBounds[0] = x0;
    myBounds[1] = y0;
    myBounds[2] = x1;
    myBounds[3] = y1;
    u8 r = color->R;
    u8 g = color->G;
    u8 b = color->B;
    u8 a = color->A;
    Color32* myColor = &col94;
    myColor->R = r;
    myColor->G = g;
    myColor->B = b;
    myColor->A = a;
    this->offsetX = offsetX;
    this->offsetY = offsetY;
    arrows = NULL;
    moreFiles = NULL;
    SetWidgetBounds(this, newBoundX0, newBoundY0, newBoundX1, newBoundY1);
    SetCoords(newBoundX0, newBoundY0);
}

// Free the panel and its child widgets.
WidgetBlankFile::~WidgetBlankFile() {
    Free();
}

// The panel is shown: create the text and the arrows.
void WidgetBlankFile::OnShown() {
    SetEntry();
    if (next) {
        if (prev) {
            SetArrow(ARROW_BOTH);
        } else {
            SetArrow(ARROW_RIGHT);
        }
    } else if (prev) {
        SetArrow(ARROW_LEFT);
    }
}

// Add the arrows.
void WidgetBlankFile::UpdateArrows() {
    if (next) {
        if (prev) {
            SetArrow(ARROW_BOTH);
        } else {
            SetArrow(ARROW_RIGHT);
        }
    } else if (prev) {
        SetArrow(ARROW_LEFT);
    }
}

// Create the text widget, centered in the panel.
void WidgetBlankFile::SetEntry() {
    if (clipTxt || !str) return;
    clipTxt = Utilities::AddClipTextWidget(this, str, 0, 0, 150, 1000, strlen(str) + 1);
    clipTxt->SetColor(col94.R, col94.G, col94.B, col94.A);
    clipTxt->Tick();
    u16 halfHeight = (clipTxt->GetHeight() + 1) >> 1;
    u16 halfWidth = (clipTxt->GetWidth() + 1) >> 1;
    // how far the text's top left corner sits from the panel's, to center it
    s32 dx = (u16)((boundX1 - boundX0 + 1) >> 1) - halfWidth;
    s32 dy = (u16)((boundY1 - boundY0 + 1) >> 1) - halfHeight;
    // then move it by (offsetX, offsetY)
    s32 x = this->offsetX + ((u16)boundX0 + dx);
    clipTxt->posX = x;
    clipTxt->boundX0 = x;
    s32 y = this->offsetY + ((u16)boundY0 + dy);
    clipTxt->posY = y;
    clipTxt->boundY0 = y;
    s32 right = (u16)boundX1 - dx;
    clipTxt->boundX1 = right;
    Utilities::SetTextWidgetBoundsX(clipTxt, x, right);
}

// PORT (U65, B100): the panel with its More Files for the mouse
Gfx* WidgetBlankFile::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    MoreFilesTargets(this, arrows, moreFiles);
    return WidgetMenu::Render(g, x0, y0, x1, y1);
}

// Free the text and the arrows.
void WidgetBlankFile::Free() {
    if (clipTxt) {
        Unlink(clipTxt);
        delete clipTxt;
        clipTxt = NULL;
    }
    if (arrows) {
        Unlink(arrows);
        free_borg8_widget(arrows);
        delete arrows;
        arrows = NULL;
    }
    if (moreFiles) {   // (N10c)
        Unlink(moreFiles);
        delete moreFiles;
        moreFiles = NULL;
    }
}

// Add the arrows picture `index` (once): at the panel's top with its "More Files" label (N10c; the ROM centred it
// above the text).
void WidgetBlankFile::SetArrow(u32 index) {
    PlaceMoreFiles(this, &arrows, &moreFiles, index, boundX0 + 116, boundY0 + 36, col94);
}
