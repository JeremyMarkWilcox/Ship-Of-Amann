// =============================================================================
// UI widgets: WidgetShadowText, text with a drop shadow
//
// Like WidgetClipText (a line of text cut off at clipLeft/clipRight and at
// the clip box), but first draws the text again, shifted by
// (shadowX, shadowY), in the shadow colour (its alpha is scaled by the
// widget's). The size includes the shadow's offset.
//
// Used by: the dialogue and cinematic text boxes.
//
// ROM: 0xAF280-0xAFB80 (Rev 1)
// Data: "", " " and float constants (0x800D5DD0-0x800D5E04), then
//   WidgetShadowText's vtable (0x800D5E08).
// =============================================================================
// BUILD: widget/ShadowText af280   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"
#include "ui/font.h"
#include "ui/widgets/ShadowText.h"

#define FILENAME "./src/widgetshadowtext.cpp"

// Set the font's colour (the u8 parameters turn the float values into bytes).
static inline void SetFontColor(FontStruct* font, u8 r, u8 g, u8 b, u8 a) {
    font->col.R = r;
    font->col.G = g;
    font->col.B = b;
    font->col.A = a;
}

// Make a text widget with a copy of `str` (NULL: a space) and a black shadow
// (no offset yet). `len` is the buffer size; 400 means "as long as str".
WidgetShadowText::WidgetShadowText(const char* str, u16 len) : BaseWidget() {
    WSTSub* sub = new WSTSub;
    sub->clipRight = SCREEN_WIDTH;
    sub->clipLeft = 0;
    sub->shadowX = 0;
    sub->shadowY = 0;
    sub->shadowCol.A = 0xFF;
    sub->shadowCol.R = 0;
    sub->shadowCol.G = 0;
    sub->shadowCol.B = 0;
    sub->hasShadow = true;
    sub->scale.x = 1.0f;
    sub->scale.y = 1.0f;
    if (len == 400) {
        len = 20;
        if (str != NULL) len = strlen(str) + 1;
    }
    if (len < 2) len = 2;
    ALLOCS(sub->txt, len, 60);
    if (str) sprintf(sub->txt, str);
    else sprintf(sub->txt, " ");
    substruct = sub;
    SetState(WidgetS_Init);
    width = 0;
    height = 0;
    SetCoords(80, 30);
    SetColor(COLOR_OFFWHITE);
}

// Free the text.
WidgetShadowText::~WidgetShadowText() {
    WSTSub* sub = (WSTSub*)substruct;
    if (sub) {
        if (sub->txt) HFREE(sub->txt, 91);
        delete sub;
        substruct = NULL;
    }
}

// Draw the shadow, then the text, then the children.
Gfx* WidgetShadowText::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (font_pointer == NULL) return RenderChildren(g, x0, y0, x1, y1);
    s32 left = boundX0;
    s32 right = boundX1;
    s32 top = boundY0;
    s32 bottom = boundY1;
    if (left < x0) left = x0;
    if (x1 < right) right = x1;
    if (top < y0) top = y0;
    if (y1 < bottom) bottom = y1;
    WSTSub* sub = (WSTSub*)substruct;
    int h = 0;
    // (written this way to match the original: both shadow offsets tested at once, as one word)
    if (sub->hasShadow && *(u32*)&sub->shadowX != 0) {
        if (0.0f < ((sub->shadowCol.A * col.A) / 255) * fadeFloatMirror) {
            SetFontColor(font_pointer, sub->shadowCol.R * fadeFloatMirror, sub->shadowCol.G * fadeFloatMirror,
                         sub->shadowCol.B * fadeFloatMirror,
                         ((sub->shadowCol.A * col.A) / 255) * fadeFloatMirror);
            h = Font::PrintMain(font_pointer, &g, sub->txt, posX + sub->shadowX, posY + sub->shadowY,
                                sub->clipLeft + sub->shadowX, sub->clipRight + sub->shadowX,
                                left + sub->shadowX, top + sub->shadowY, right + sub->shadowX,
                                bottom + sub->shadowY, sub->scale.x, sub->scale.y);
        }
    }
    if (0.0f < fadeFloatMirror * 255.0f) {
        SetFontColor(font_pointer, col.R * fadeFloatMirror, col.G * fadeFloatMirror,
                     col.B * fadeFloatMirror, fadeFloatMirror * 255.0f);
        h = Font::PrintMain(font_pointer, &g, sub->txt, posX, posY, sub->clipLeft, sub->clipRight,
                            left, top, right, bottom, sub->scale.x, sub->scale.y);
    }
    SetHeight(h);
    g = RenderChildren(g, x0, y0, x1, y1);
    return g;
}

// Width: the text's width (at most the space between the clip edges) plus
// the shadow's offset.
u16 WidgetShadowText::GetWidth() {
    WSTSub* sub = (WSTSub*)substruct;
    u32 w = Font::GetWidthScaled(font_pointer, sub->txt, sub->scale.x);
    if (sub->clipRight < sub->clipLeft) {
        width = 0;
        return 0;
    }
    u32 space = sub->clipRight - sub->clipLeft;
    if (space < w) w = space;
    width = w + (sub->shadowX < 0 ? -sub->shadowX : sub->shadowX);
    return width;
}

// Height: the text's height plus the shadow's offset.
u16 WidgetShadowText::GetHeight() {
    WSTSub* sub = (WSTSub*)substruct;
    int h = Font::GetHeightScaled(font_pointer, sub->txt, sub->clipLeft, sub->clipRight,
                                  sub->scale.x, sub->scale.y);
    height = h + (sub->shadowY < 0 ? -sub->shadowY : sub->shadowY);
    return height;
}

// Update the children.
u8 WidgetShadowText::Tick() {
    return TickChildren();
}

// Change the text. A text longer than the buffer is only allowed with `grow`
// (the buffer is made bigger); otherwise nothing changes and false comes back.
u8 WidgetShadowText::ChangeText(char* txt, s32 grow) {
    WSTSub* sub = (WSTSub*)substruct;
    s32 needed = strlen(txt) + 1;
    if (needed <= sub->len) {
        sprintf(sub->txt, txt);
        return true;
    }
    if (grow) {
        HFREE(sub->txt, 238);
        sub->len = strlen(txt) + 1;
        ALLOCS(sub->txt, sub->len, 241);
        N64strcpy(sub->txt, txt);
        return true;
    }
    return false;
}

// Widget type number.
u32 WidgetShadowText::GetNumber() {
    return WidgetN_ShadText;
}
