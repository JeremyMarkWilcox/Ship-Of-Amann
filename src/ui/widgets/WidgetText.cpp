// =============================================================================
// UI widgets: WidgetText, a block of text that wraps inside its clip box
//
// Draws its text with the global font (font_pointer) at its position, in its
// colour (faded with fadeFloatMirror), clipped to the clip box; lines wrap
// at the clip box's right edge. Its height is the height of the last drawn
// text.
//
// Used by: text boxes and menus (WText, WTextSafe).
//
// ROM: 0xAFB80-0xB0160 (Rev 1)
// Data: "", " ", 1.0 and float conversion constants (0x800D5EE0-0x800D5EFC),
//   then WidgetText's vtable (0x800D5F00).
// =============================================================================
// BUILD: widget/Text afb80   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"
#include "ui/font.h"
#include "ui/widgets/WidgetText.h"

#define FILENAME "./src/widgettext.cpp"

// Set the font's colour (the u8 parameters turn the float values into bytes).
static inline void SetFontColor(FontStruct* font, u8 r, u8 g, u8 b, u8 a) {
    font->col.R = r;
    font->col.G = g;
    font->col.B = b;
    font->col.A = a;
}

// Make a text widget with a copy of `str` (NULL: a space) in a buffer of
// `len` bytes (at least 2).
WidgetText::WidgetText(const char* str, u16 len) : BaseWidget() {
    widgetTextSubstruct* sub = new widgetTextSubstruct;
    sub->scale.x = 1.0f;
    sub->scale.y = 1.0f;
    if (len < 2) len = 2;
    ALLOCS(sub->str, len, 36);
    if (str) sprintf(sub->str, str);
    else sprintf(sub->str, " ");
    substruct = sub;
    SetState(WidgetS_Init);
    width = 0;
    height = 0;
    SetCoords(80, 30);
    SetColor(COLOR_OFFWHITE);
}

// Free the text.
WidgetText::~WidgetText() {
    widgetTextSubstruct* sub = (widgetTextSubstruct*)substruct;
    if (sub) {
        if (sub->str) HFREE(sub->str, 65);
        delete sub;
        substruct = NULL;
    }
}

// Draw the text inside both clip boxes, then the children.
Gfx* WidgetText::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (font_pointer == NULL) return RenderChildren(g, x0, y0, x1, y1);
    s32 left = boundX0;
    s32 right = boundX1;
    s32 top = boundY0;
    s32 bottom = boundY1;
    if (left < x0) left = x0;
    if (x1 < right) right = x1;
    if (top < y0) top = y0;
    if (y1 < bottom) bottom = y1;
    int h = 0;
    widgetTextSubstruct* sub = (widgetTextSubstruct*)substruct;
    SetFontColor(font_pointer, col.R * fadeFloatMirror, col.G * fadeFloatMirror,
                 col.B * fadeFloatMirror, col.A * fadeFloatMirror);
    if (0.0f < col.A * fadeFloatMirror) {
        h = Font::PrintWapperA(font_pointer, &g, sub->str, posX, posY, left, top, right, bottom,
                               sub->scale.x, sub->scale.y);
    }
    SetHeight(h);
    g = RenderChildren(g, x0, y0, x1, y1);
    return g;
}

// Width: the text's width, at most the clip box's width.
u16 WidgetText::GetWidth() {
    widgetTextSubstruct* sub = (widgetTextSubstruct*)substruct;
    u32 w = Font::GetWidthScaled(font_pointer, sub->str, sub->scale.x);
    if (boundX1 < boundX0) {
        width = 0;
        return 0;
    }
    u32 space = boundX1 - boundX0;
    if (space < w) w = space;
    width = w;
    return w;
}

// Height of the text, wrapped between the widget's x and the clip box's right edge.
u16 WidgetText::GetHeight() {
    widgetTextSubstruct* sub = (widgetTextSubstruct*)substruct;
    height = Font::GetHeightScaled(font_pointer, sub->str, posX, boundX1, sub->scale.x, sub->scale.y);
    return height;
}

// Update the children.
u8 WidgetText::Tick() {
    return TickChildren();
}

// Change the text. A text longer than the buffer is only allowed with `grow`
// (the buffer is made bigger); otherwise nothing changes and false comes back.
u8 WidgetText::Modify(char* newStr, s32 grow) {
    widgetTextSubstruct* sub = (widgetTextSubstruct*)substruct;
    s32 needed = strlen(newStr) + 1;
    if (needed <= sub->len) {
        sprintf(sub->str, newStr);
        return true;
    }
    if (grow) {
        HFREE(sub->str, 173);
        sub->len = strlen(newStr) + 1;
        ALLOCS(sub->str, sub->len, 176);
        N64strcpy(sub->str, newStr);
        return true;
    }
    return false;
}

// Widget type number.
u32 WidgetText::GetNumber() {
    return WidgetN_Text;
}
