// =============================================================================
// UI widgets: WidgetBorg8, a picture (a Borg8 image)
//
// Shows a Borg8 image stretched to the widget's size, cut off at the clip
// box (the cut-off part is skipped in the image's own pixels), tinted with
// the widget's colour and faded with fadeFloatMirror. Without an image it
// is a 32x32 empty widget. It starts centered on the screen.
//
// Used by: icons, portraits, backgrounds, cursors (WidgetB8, WigetB8Blank).
//
// ROM: 0xB0160-0xB0660 (Rev 1); yaml name "widget/Borg8Menu"
// Data: float conversion constants (0x800D5FD0-0x800D5FDC), then
//   WidgetBorg8's vtable (0x800D5FE0).
// =============================================================================
// BUILD: widget/Borg8Menu b0160   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetBorg8.h"
#include "port/image2d.h"   // PORT: the 2D filter toggle's kinds (stage F)

// Show the image `b8` (NULL: an empty 32x32 widget), centered on the screen.
WidgetBorg8::WidgetBorg8(Borg8Header* b8) : BaseWidget() {
    borg8 = b8;
    if (b8 == NULL) {
        width = 32;
        height = 32;
    }
    else {
        width = b8->dat.Width;
        height = b8->dat.Height;
    }
    state = WidgetS_Init;
    substruct = NULL;
    posX = (SCREEN_WIDTH - width) / 2;
    posY = (SCREEN_HEIGHT - height) / 2;
}

// Free the image.
WidgetBorg8::~WidgetBorg8() {
    if (borg8) {
        borg8_free(borg8);
        borg8 = NULL;
    }
}

// Draw the part of the image inside both clip boxes, then the children.
Gfx* WidgetBorg8::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (borg8 == NULL) return RenderChildren(g, x0, y0, x1, y1);
    s16 skipX = 0;   // image pixels cut off on the left
    s16 skipY = 0;   // and at the top
    s32 x = posX;
    s32 y = posY;
    s16 imageW = borg8->dat.Width;
    s16 imageH = borg8->dat.Height;
    s16 endX = width + x;
    s16 endY = height + y;
    s32 left = boundX0;
    s32 right = boundX1;
    s32 top = boundY0;
    s32 bottom = boundY1;
    float scaleX = (float)width / imageW;
    float scaleY = (float)height / imageH;
    if (left < x0) left = x0;
    if (x1 < right) right = x1;
    if (top < y0) top = y0;
    if (y1 < bottom) bottom = y1;
    if (left <= endX && top <= endY && x <= right && y <= bottom) {
        if (x < left) {
            skipX = (left - x) / scaleX;
            x = left;
        }
        if (right < endX) imageW -= (int)((endX - right) / scaleX);
        if (y < top) {
            skipY = (top - y) / scaleY;
            y = top;
        }
        if (bottom < endY) imageH -= (int)((endY - bottom) / scaleY);
        if (skipX < imageW && skipY < imageH && 0.0f < col.A * fadeFloatMirror) {
            // PORT (stage F): a menu image, or a picture when big (the pause background, the intro and item
            // pictures), unless an outer scope said what it is (combat, the splash logos)
            Port_Image2DScope port2d(Port_Image2DCurrentKind() != PORT_2D_OTHER ? Port_Image2DCurrentKind()
                                     : (borg8->dat.Width >= 128 && borg8->dat.Height >= 128) ? PORT_2D_PICTURE
                                                                                            : PORT_2D_MENU);
            g = N64BorgImageDraw(g, borg8, x, y, skipX, skipY, imageW, imageH, scaleX, scaleY,
                                 col.R * fadeFloatMirror, col.G * fadeFloatMirror,
                                 col.B * fadeFloatMirror, col.A * fadeFloatMirror);
        }
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Update the children.
u8 WidgetBorg8::Tick() {
    return TickChildren();
}

// Widget type number.
u32 WidgetBorg8::GetNumber() {
    return WidgetN_Borg8;
}
