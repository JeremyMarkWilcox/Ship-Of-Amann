// =============================================================================
// UI widgets: WidgetDebugBG, a plain coloured rectangle
//
// Fills its box with its colour (faded with fadeFloatMirror), cut off at the
// clip box. New ones are 32x32 near the middle of the screen.
//
// Used by: Utilities::DebugBackground (boxes behind menus and debug text).
//
// ROM: 0xB3EF0-0xB4320 (Rev 1); yaml name "unk_b3ef0"
// Data: float conversion constants (0x800D6500-0x800D650C), then
//   WidgetDebugBG's vtable (0x800D6510).
// =============================================================================
// BUILD: unk_b3ef0 b3ef0

#include "globals.h"
#include "ui/widgets/debugBG.h"
#include "borg/borg8.h"

// A black rectangle. (The original also makes a temporary WidgetDebugBG with
// the other constructor and throws it away; that changes nothing.)
WidgetDebugBG::WidgetDebugBG() : BaseWidget() {
    WidgetDebugBG(0, 0, 0, 250);
}

// A rectangle in the colour (r, g, b, a).
WidgetDebugBG::WidgetDebugBG(s32 r, s32 g, s32 b, s32 a) : BaseWidget() {
    width = 32;
    height = 32;
    posX = 144;
    posY = 104;
    SetColor(r, g, b, a);
}

// Nothing of its own to free.
WidgetDebugBG::~WidgetDebugBG() {}

// Fill the part of the box inside both clip boxes, then draw the children.
Gfx* WidgetDebugBG::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    s16 left = posX;
    s16 top = posY;
    s16 right = width + left;
    s16 bottom = height + top;
    s16 clipLeft = boundX0;
    s16 clipRight = boundX1;
    s16 clipTop = boundY0;
    s16 clipBottom = boundY1;
    if (clipLeft < x0) clipLeft = x0;
    if (x1 < clipRight) clipRight = x1;
    if (clipTop < y0) clipTop = y0;
    if (y1 < clipBottom) clipBottom = y1;
    // nothing of the box is inside the clip box: just the children
    if (!(clipLeft <= right && clipTop <= bottom && left <= clipRight && top <= clipBottom))
        return RenderChildren(g, x0, y0, x1, y1);
    if (left < clipLeft) left = clipLeft;
    if (top < clipTop) top = clipTop;
    if (clipRight < right) right = clipRight;
    if (clipBottom < bottom) bottom = clipBottom;
    if (left == right) right++;
    if (top == bottom) bottom++;
    // written this way to match the original (last resort, no code): the visibility test's zero is
    // kept in $f2 until the red multiply
    register float zero asm("$f2") = 0.0f;
    if (zero < col.A * fadeFloatMirror) {
        // written this way to match the original (last resort, no code): g goes into its own
        // register early, so it reaches $a0 before the colour conversions like in the ROM
        Gfx* gfx = g;
        __asm__("" : "+r"(gfx));
        float red = col.R * fadeFloatMirror;
        // (last resort, no code: keeps the zero live through the red multiply)
        __asm__("" : "+f"(red) : "f"(zero));
        float limit = 2147483648.0f;
        // (last resort, no code: masks `bottom` only after red and the 2^31 limit are ready)
        g = DrawRectangle(gfx, left, top, right,
                          ({
                              int b = bottom;
                              __asm__("" : "+r"(b) : "f"(red), "f"(limit));
                              b;
                          }),
                          red, col.G * fadeFloatMirror, col.B * fadeFloatMirror, col.A * fadeFloatMirror);
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Update the children.
u8 WidgetDebugBG::Tick() {
    return TickChildren();
}

// Widget type number.
u32 WidgetDebugBG::GetNumber() {
    return WidgetN_DebugBG;
}
