// =============================================================================
// UI widgets: WidgetBufferedMenu, a list too long to make all at once
//
// Shows `listBottom` text lines out of `total` entries. The texts come from a
// GSMClass object (txtGetter): vMethA writes entry j's text, vMethB is called
// when an entry is picked, vMethC writes the title. Scrolling past the top or
// the bottom asks for new texts instead of keeping every entry; C left/right
// jump to the start or the end, C up/down by a page, L + C up/down by 500.
// The highlighted line pulses between two colours.
// In the debug build it lists the event flags (gamestatemod); the retail game
// keeps the code.
//
// Used by: the debug event flag menu (WBMGSM).
//
// ROM: 0x2AF50-0x2BC40 (Rev 1); yaml name "widget/BufferedMenu"
// Data: WidgetBufferedMenu's vtable (0x800CECD0).
// BUILD: widget/BufferedMenu 2af50
// All 17 functions match.
// =============================================================================

#include "include_rom.h"
#include "globals.h"
#include "engine/crash.h"
#include "game/gameStateMod.h"
#include "ui/widgets/Utilities.h"

#define FILENAME "./menus/widgetbufferedmenu.cpp"

// Make the menu: `visible` lines out of `total` entries, inside `bounds`
// (x0, y0, x1, y1), with a title in `titleBounds`. The colours are the title's,
// the lines', and the highlight's two pulse colours.
WidgetBufferedMenu::WidgetBufferedMenu(GSMClass* texts, u16 visible, u16 total, u16* bounds, u16* titleBounds,
                                       Color32* titleColor, Color32* lineColor, Color32* pulseA,
                                       Color32* pulseB)
    : BaseWidget() {
    if (!visible || !total)
        CRASH("Can't create a buffered menu with nothing visible or nothing in it!", FILENAME);
    if (total < visible)
        CRASH("Use a widgetscrollmenu if the number of visible items is less than the total number!", FILENAME);
    WidgetText* title = &data.titleWidget;
    title->boundX0 = titleBounds[0];
    title->boundY0 = titleBounds[1];
    title->boundX1 = titleBounds[2];
    title->boundY1 = titleBounds[3];
    title->SetCoords(titleBounds[0], titleBounds[1]);
    title->SetColor(titleColor->R, titleColor->G, titleColor->B, titleColor->A);
    data.txtIn = Utilities::GetWidgetText(title);
    posX = bounds[0];
    posY = bounds[1];
    boundX0 = bounds[0];
    boundY0 = bounds[1];
    boundX1 = bounds[2];
    boundY1 = bounds[3];
    width = bounds[2] - bounds[0];
    height = bounds[3] - bounds[1];
    data.txtGetter = texts;
    data.scrollSpeed = 10;
    data.yOff = 0;
    data.yTarget = 0;
    data.blendSign = 1;
    data.reds[0] = pulseA->R;
    data.reds[1] = pulseB->R;
    data.greens[0] = pulseA->G;
    data.greens[1] = pulseB->G;
    data.blues[0] = pulseA->B;
    data.blues[1] = pulseB->B;
    data.alphas[0] = pulseA->A;
    data.alphas[1] = pulseB->A;
    data.blendStep = 0;
    data.blendSteps = 20;
    data.col8C.R = 0;
    data.col8C.G = 0;
    data.col8C.B = 0;
    data.col8C.A = 0;
    BaseWidget::SetColor(lineColor->R, lineColor->G, lineColor->B, lineColor->A);
    data.highlight = 0;
    data.vSpace = 0;
    substruct = &data;
    data.listBottom = visible;
    data.total = total;
    data.top = 0;
    for (u8 i = 0; i < data.listBottom; i++) data.textWidgetsP[i] = &data.textWidgets[i];
    UpdateTexts();
}

// (The text widgets are members; the compiler destroys them.)
WidgetBufferedMenu::~WidgetBufferedMenu() {}

// Write the title, pulse the highlight, place and colour the lines (keeping the
// highlight in view), and slide the list towards its target position.
u8 WidgetBufferedMenu::Tick() {
    int entry = data.top + data.highlight;
    if (entry >= data.total) entry -= data.total;
    data.txtGetter->vMethC(entry, data.txtIn);
    data.blendStep += data.blendSign;
    entry = 0;   // (the same variable now counts the lines' height)
    if (data.blendStep == 0 || data.blendSteps - 1 <= data.blendStep) data.blendSign = -data.blendSign;
    // each channel: start + (end - start) / steps * step
    // (written this way to match the original: the start colour read first and as
    // volatile, because the ROM reads it again for the sum after the subtraction's read)
    s32 r = *(volatile u8*)&data.reds[0] + ((data.reds[1] - data.reds[0]) / data.blendSteps) * data.blendStep;
    s32 g = *(volatile u8*)&data.greens[0] + ((data.greens[1] - data.greens[0]) / data.blendSteps) * data.blendStep;
    s32 b = *(volatile u8*)&data.blues[0] + ((data.blues[1] - data.blues[0]) / data.blendSteps) * data.blendStep;
    s32 a = *(volatile u8*)&data.alphas[0] + ((data.alphas[1] - data.alphas[0]) / data.blendSteps) * data.blendStep;
    data.col8C.R = r;
    data.col8C.G = g;
    data.col8C.B = b;
    data.col8C.A = a;
    for (u8 i = 0; i < data.listBottom; i++) {
        WidgetText* line = data.textWidgetsP[i];
        line->boundX0 = boundX0;
        line->boundX1 = boundX1;
        line->boundY0 = boundY0;
        line->boundY1 = boundY1;
        line->SetCoords(posX, posY + entry + data.yOff);
        line->SetColor(col.R, col.G, col.B, col.A);
        int h = line->GetHeight();
        entry += line->GetHeight() + data.vSpace;
        if (i == data.highlight) {
            s16 lineY = line->posY;
            if (boundY1 < lineY + h && data.yOff == data.yTarget) {
                s16 over = lineY + h - boundY1;
                data.yTarget -= over;
            }
            if (lineY < boundY0 && data.yOff == data.yTarget) {
                s16 under = boundY0 - lineY;
                data.yTarget += under;
            }
            line->SetColor(data.col8C.R, data.col8C.G, data.col8C.B, data.col8C.A);
        }
    }
    SetHeight(entry);
    // slide towards the targets (data.xTarget, data.yTarget) by data.scrollSpeed per frame
    if (data.xOff > data.xTarget) {
        data.xOff -= data.scrollSpeed;
        if (data.xOff < data.xTarget) data.xOff = data.xTarget;
    }
    else if (data.xOff < data.xTarget) {
        data.xOff += data.scrollSpeed;
        if (data.xOff > data.xTarget) data.xOff = data.xTarget;
    }
    if (data.yOff > data.yTarget) {
        data.yOff -= data.scrollSpeed;
        if (data.yOff < data.yTarget) data.yOff = data.yTarget;
    }
    else if (data.yOff < data.yTarget) {
        data.yOff += data.scrollSpeed;
        if (data.yOff > data.yTarget) data.yOff = data.yTarget;
    }
    return TickChildren();
}

// Draw the children, the lines, then the title.
Gfx* WidgetBufferedMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    g = RenderChildren(g, x0, y0, x1, y1);
    for (u8 i = 0; i < data.listBottom; i++) g = data.textWidgetsP[i]->Render(g, x0, y0, x1, y1);
    return data.titleWidget.Render(g, x0, y0, x1, y1);
}

// L + C up/down jump by 500 entries; everything else as usual.
BaseWidget* WidgetBufferedMenu::Control(controller_aidyn* input) {
    if (input->held & L_BUTTON) {
        if (input->pressed & C_UP) return LCUp();
        if (input->pressed & C_DOWN) return LCDown();
    }
    return BaseWidget::Control(input);
}

// Up: move the highlight up, or scroll the list when it is on the top line.
BaseWidget* WidgetBufferedMenu::UpFunc() {
    data.textWidgetsP[data.highlight]->SetColor(col.R, col.G, col.B, col.A);
    if (data.highlight != 0) {
        data.highlight--;
        data.textWidgetsP[data.highlight]->SetColor(data.col8C.R, data.col8C.G, data.col8C.B, data.col8C.A);
        return NULL;
    }
    if (data.top == 0) data.top = data.total;
    data.top--;
    UpdateTexts();
    return NULL;
}

// Down: move the highlight down, or scroll the list when it is on the last line.
BaseWidget* WidgetBufferedMenu::DownFunc() {
    data.textWidgetsP[data.highlight]->SetColor(col.R, col.G, col.B, col.A);
    u8 next = ++data.highlight;
    if (next < data.listBottom) {
        data.textWidgetsP[next]->SetColor(data.col8C.R, data.col8C.G, data.col8C.B, data.col8C.A);
        return NULL;
    }
    data.highlight = data.listBottom - 1;
    data.top++;
    if (data.top == data.total) data.top = 0;
    UpdateTexts();
    return NULL;
}

// C left: go to the first entry.
BaseWidget* WidgetBufferedMenu::CLeftFunc() {
    data.top = 0;
    UpdateTexts();
    return NULL;
}

// C right: go to the last page.
BaseWidget* WidgetBufferedMenu::CRightFunc() {
    data.top = data.total - data.listBottom;
    UpdateTexts();
    return NULL;
}

// C up: one page up (wrapping around).
BaseWidget* WidgetBufferedMenu::CUpFunc() {
    if (data.top < data.listBottom) data.top = data.total - (data.listBottom - data.top);
    else data.top -= data.listBottom;
    UpdateTexts();
    return NULL;
}

// C down: one page down (wrapping around).
BaseWidget* WidgetBufferedMenu::CDownFunc() {
    data.top += data.listBottom;
    if (data.total < data.top) data.top -= data.total;
    UpdateTexts();
    return NULL;
}

// A: pick the highlighted entry.
BaseWidget* WidgetBufferedMenu::AFunc() {
    WidgetText* line = data.textWidgetsP[data.highlight];
    data.txtGetter->vMethB(line->varU16, Utilities::GetWidgetText(line));
    UpdateTexts();
    return NULL;
}

// B: close (the handler closes the widget it gets back).
BaseWidget* WidgetBufferedMenu::BFunc() {
    return this;
}

// L + C up: 500 entries up (stops at the first).
BaseWidget* WidgetBufferedMenu::LCUp() {
    if (data.top < 500) data.top = 0;
    else data.top -= 500;
    UpdateTexts();
    return NULL;
}

// L + C down: 500 entries down.
BaseWidget* WidgetBufferedMenu::LCDown() {
    data.top += 500;
    return NULL;
}

// Get the texts of the visible lines (wrapping around the end of the list).
void WidgetBufferedMenu::UpdateTexts() {
    u16 entry = data.top;
    for (u8 i = 0; i < data.listBottom; i++, entry++) {
        if (entry >= data.total) entry -= data.total;
        data.txtGetter->vMethA(entry, Utilities::GetWidgetText(data.textWidgetsP[i]));
        data.textWidgetsP[i]->varU16 = entry;
    }
}

// Widget type number.
u32 WidgetBufferedMenu::GetNumber() {
    return WidgetN_BufferedMenu;
}
