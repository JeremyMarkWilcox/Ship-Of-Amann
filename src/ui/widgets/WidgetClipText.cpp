// =============================================================================
// UI widgets: WidgetClipText, a line of text cut off at a left and right edge
//
// Draws its text with the global font (font_pointer) at its position, in its
// colour (faded with fadeFloatMirror), clipped to its clip box and to the
// text's own clipLeft/clipRight edges. Its height is the height of the last
// drawn text. Menus keep the key or item a line stands for in varU16.
//
// Used by: almost every menu (lists, labels, the name entry keys).
//
// ROM: 0xAEC30-0xAF280 (Rev 1)
// Data: "", " ", 1.0 and float conversion constants (0x800D5CC0-0x800D5CF8),
//   then WidgetClipText's vtable (0x800D5D00).
// =============================================================================
// BUILD: widget/ClipText aec30   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"
#include "engine/crash.h"
#include "ui/font.h"
#include "ui/widgets/WidgetClipText.h"

#define FILENAME "./src/widgetcliptext.cpp"

// Set the font's colour (the u8 parameters turn the float values into bytes).
static inline void SetFontColor(FontStruct* font, u8 r, u8 g, u8 b, u8 a) {
    font->col.R = r;
    font->col.G = g;
    font->col.B = b;
    font->col.A = a;
}

// Make a text widget with a copy of `str` (NULL: a space). `len` is the
// buffer size; 400 means "as long as str" (20 for no text).
WidgetClipText::WidgetClipText(const char* str, u16 len) : BaseWidget() {
    WidgetSubstruct_ClipText* sub = new WidgetSubstruct_ClipText;
    sub->clipRight = SCREEN_WIDTH;
    sub->clipLeft = 0;
    sub->scale.x = 1.0f;
    sub->scale.y = 1.0f;
    if (len == 400) {
        len = 20;
        if (str != NULL) len = strlen(str) + 1;
    }
    if (len < 2) len = 2;
    ALLOCS(sub->str, len, 50);
    if (str) sprintf(sub->str, str);
    else sprintf(sub->str, " ");
    substruct = sub;
    state = WidgetS_Init;
    width = 0;
    height = 0;
    SetCoords(80, 30);
    SetColor(COLOR_OFFWHITE);
}

// Free the text.
WidgetClipText::~WidgetClipText() {
    WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)substruct;
    if (sub) {
        if (sub->str) HFREE(sub->str, 83);
        delete sub;
        substruct = NULL;
    }
}

// Draw the text (if any of it is inside the clip boxes), then the children.
Gfx* WidgetClipText::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    s32 left = boundX0;
    s32 right = boundX1;
    s32 top = boundY0;
    s32 bottom = boundY1;
    if (left < x0) left = x0;
    if (x1 < right) right = x1;
    if (top < y0) top = y0;
    if (y1 < bottom) bottom = y1;
    int h = 0;
    WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)substruct;
    if (right < posX || sub->clipRight < left || bottom < posY) return RenderChildren(g, x0, y0, x1, y1);
    SetFontColor(font_pointer, col.R * fadeFloatMirror, col.G * fadeFloatMirror,
                 col.B * fadeFloatMirror, col.A * fadeFloatMirror);
    if (0.0f < col.A * fadeFloatMirror) {
        h = Font::PrintMain(font_pointer, &g, sub->str, posX, posY, sub->clipLeft, sub->clipRight,
                            left, top, right, bottom, sub->scale.x, sub->scale.y);
    }
    SetHeight(h);
    g = RenderChildren(g, x0, y0, x1, y1);
    return g;
}

// Width: the text's width, at most the space between the clip edges.
u16 WidgetClipText::GetWidth() {
    WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)substruct;
    u32 w = Font::GetWidthScaled(font_pointer, sub->str, sub->scale.x);
    if (sub->clipRight < sub->clipLeft) {
        width = 0;
        return 0;
    }
    u32 space = sub->clipRight - sub->clipLeft;
    if (space < w) w = space;
    width = w;
    return w;
}

// Height of the text.
u16 WidgetClipText::GetHeight() {
    WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)substruct;
    height = Font::GetHeightScaled(font_pointer, sub->str, sub->clipLeft, sub->clipRight,
                                   sub->scale.x, sub->scale.y);
    return height;
}

// Update the children.
u8 WidgetClipText::Tick() {
    return TickChildren();
}

// Change the text. A text longer than the buffer is only allowed with `grow`
// (the buffer is made bigger); without it the game stops with an error.
u8 WidgetClipText::SetText(char* str, s32 grow) {
    WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)substruct;
    s32 needed = strlen(str) + 1;
    if (needed <= sub->maxLen) {
        sprintf(sub->str, str);
        return true;
    }
    if (grow) {
        HFREE(sub->str, 195);
        sub->maxLen = strlen(str) + 1;
        ALLOCS(sub->str, sub->maxLen, 198);
        N64strcpy(sub->str, str);
        return true;
    }
    CRASH("WidgetClipText::SetText()", "Unable to set text.  String is too long.");
    return false;
}

// Widget type number.
u32 WidgetClipText::GetNumber() {
    return WidgetN_ClipText;
}
