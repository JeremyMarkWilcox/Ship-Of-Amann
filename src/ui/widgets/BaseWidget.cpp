// =============================================================================
// UI widgets: BaseWidget, the base class of every widget
//
// Every piece of the game's menus (text, pictures, lists, whole menus) is a
// widget. A widget has a position, a size, a colour, a clip box ("bounds"),
// an optional picture (Borg8), and button functions: when the player presses
// a button, Control() calls the matching virtual function (UpFunc, AFunc...),
// which calls the button function the menu set, if any.
// Widgets form a tree: each widget has a list of children (child is the
// first, link4 the last, siblingL/siblingR link them), and is drawn, updated
// and faded together with them.
// Fading: a widget starts in WidgetS_Init; RunFadeIn() runs its fadeIn
// function each frame until that sets WidgetS_FadedIn. Closing works the same
// way with fadeOut (WidgetS_Closing -> WidgetS_Closed).
//
// Used by: every widget and menu, and the WidgetHandler.
//
// ROM: 0xAE100-0xAEC30 (Rev 1)
// Data: BaseWidget's vtable is at 0x800D5C10; the globals widget_control_*,
//   fadeFloatMirror etc. still wait in src/pending_globals/widgets_BaseWidget.cpp.
// =============================================================================
// BUILD: widget/widget ae100   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/BaseWidget.h"
#include "port/picture.h"   // PORT (stage H5): the side scope
#include "port/pad.h"       // PORT (stage I4): rebinding swallows the pad

// Buttons that repeat while held: the D-pad, C-up/C-down and the analog stick.
#define REPEAT_BUTTONS (D_UP | D_DOWN | D_LEFT | D_RIGHT | C_UP | C_DOWN | \
                        ANA_UP | ANA_DOWN | ANA_LEFT | ANA_RIGHT)

// Make an empty white widget covering the whole screen, with no children.
BaseWidget::BaseWidget() {
    substruct = NULL;
    col.R = 0xFF;
    col.G = 0xFF;
    col.B = 0xFF;
    col.A = 0xFF;
    height = 0;
    width = 0;
    posX = 0;
    posY = 0;
    portSide = 0;   // PORT (stage H5)
    borg8 = NULL;
    varU8 = 0;
    varU16 = 0;
    boundY0 = 0;
    boundX0 = 0;
    boundX1 = SCREEN_WIDTH;
    boundY1 = SCREEN_HEIGHT;
    parent = NULL;
    siblingL = NULL;
    siblingR = NULL;
    child = NULL;
    link4 = NULL;
    UpButtonFunc = NULL;
    DownButtonFunc = NULL;
    LeftButtonFunc = NULL;
    RightButtonFunc = NULL;
    AButtonFunc = NULL;
    BButtonFunc = NULL;
    StartButtonFunc = NULL;
    LButtonFunc = NULL;
    RButtonFunc = NULL;
    ZButtonFunc = NULL;
    CUpButtonFunc = NULL;
    CDownButtonFunc = NULL;
    CLeftButtonFunc = NULL;
    CRightButtonFunc = NULL;
    state = WidgetS_Init;
    fadeIn = NULL;
    fadeOut = NULL;
}

// Delete the widget and all its children.
BaseWidget::~BaseWidget() {
    FreeChildren();
}

// Set the screen position.
void BaseWidget::SetCoords(s32 x, s32 y) {
    posX = x;
    posY = y;
}

// Set the width.
void BaseWidget::SetWidth(u16 w) {
    width = w;
}

// Get the width.
u16 BaseWidget::GetWidth() {
    return width;
}

// Set the height.
void BaseWidget::SetHeight(u16 h) {
    height = h;
}

// Get the height.
u16 BaseWidget::GetHeight() {
    return height;
}

// Set the colour.
void BaseWidget::SetColor(s32 r, s32 g, s32 b, s32 a) {
    col.R = r;
    col.G = g;
    col.B = b;
    col.A = a;
}

// Replace the picture (the old one is freed); with `fit`, take its size.
void BaseWidget::SetBorg8(Borg8Header* b8, s32 fit) {
    if (borg8) borg8_free(borg8);
    borg8 = b8;
    if (fit && b8) {
        width = b8->dat.Width;
        height = b8->dat.Height;
    }
}

// Set the clip box.
void BaseWidget::SetBounds(s32 y0, s32 x0, s32 x1, s32 y1) {
    boundY0 = y0;
    boundX0 = x0;
    boundX1 = x1;
    boundY1 = y1;
}

// Get the clip box.
void BaseWidget::GetBounds(s32* y0, s32* x0, s32* x1, s32* y1) {
    *y0 = boundY0;
    *x0 = boundX0;
    *x1 = boundX1;
    *y1 = boundY1;
}

// Handle this frame's buttons: call the button function of the first pressed
// button. Directions repeat while held (after 30 frames, then every 5).
BaseWidget* BaseWidget::Control(controller_aidyn* input) {
    if (Port_PadBinding()) return NULL;   // PORT (stage I4): the Controls page is listening for a press: it is not a command
    u32 buttons = input->pressed;
    if (widget_control_dat == 0) {   // first call: don't repeat what is already held
        widget_control_buttons = input->held;
        widget_control_dat = 1;
    }
    u32 held = input->held;
    if ((held & ~REPEAT_BUTTONS) == 0) {
        if (widget_control_buttons == held) {
            if (--widget_control_timer == 0) {
                buttons |= held;
                widget_control_timer = 5;
            }
        }
        else {
            widget_control_buttons = held;
            widget_control_timer = 30;
        }
    }
    else {
        widget_control_buttons = 0;
        widget_control_timer = 30;
    }
    if (buttons & START_BUTTON) return StartFunc();
    if (buttons & A_BUTTON) return AFunc();
    if (buttons & B_BUTTON) return BFunc();
    if (buttons & D_UP) return UpFunc();
    if (buttons & D_DOWN) return DownFunc();
    if (buttons & D_LEFT) return LeftFunc();
    if (buttons & D_RIGHT) return RightFunc();
    if (buttons & ANA_UP) return UpFunc();
    if (buttons & ANA_DOWN) return DownFunc();
    if (buttons & ANA_LEFT) return LeftFunc();
    if (buttons & ANA_RIGHT) return RightFunc();
    if (buttons & Z_TRIG) return ZFunc();
    if (buttons & L_TRIG) return LFunc();
    if (buttons & R_TRIG) return RFunc();
    if (buttons & U_CBUTTONS) return CUpFunc();
    if (buttons & D_CBUTTONS) return CDownFunc();
    if (buttons & L_CBUTTONS) return CLeftFunc();
    if (buttons & R_CBUTTONS) return CRightFunc();
    return NULL;
}

// Draw all children inside the clip box.
Gfx* BaseWidget::RenderChildren(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    for (BaseWidget* w = child; w != NULL; w = w->siblingR) {
        Port_PictureSideScope side(w->portSide);   // PORT (stage H5): a piece at the window's side when wide
        g = w->Render(g, x0, y0, x1, y1);
    }
    return g;
}

// Delete all children.
void BaseWidget::FreeChildren() {
    for (BaseWidget* w = child; w != NULL; w = child) {
        child = child->siblingR;
        delete w;
    }
    link4 = NULL;
    child = NULL;
}

// Update all children. (The extra test of `child` before a loop, here and
// below, is in the original code too: the ROM tests it twice.)
u8 BaseWidget::TickChildren() {
    if (child == NULL) return false;
    for (BaseWidget* w = child; w != NULL; w = w->siblingR) w->Tick();
    return false;
}

// Run one frame of the fade-in. Returns WidgetS_Init while this widget or a
// child is still fading in.
u32 BaseWidget::RunFadeIn() {
    if (state == WidgetS_Init || state == WidgetS_FadedIn) {
        if (fadeIn != NULL && state == WidgetS_Init) fadeIn(this);
        else state = WidgetS_FadedIn;
    }
    return RunFadeInChildren();
}

// Run the children's fade-in.
u32 BaseWidget::RunFadeInChildren() {
    u32 result = state;
    if (child != NULL) {
        for (BaseWidget* w = child; w != NULL; w = w->siblingR) {
            if (w->RunFadeIn() == WidgetS_Init) result = WidgetS_Init;
        }
    }
    return result;
}

// Run one frame of the fade-out. Returns WidgetS_Closing while this widget or
// a child is still fading out.
u32 BaseWidget::RunFadeOut() {
    if (state == WidgetS_Closing || state == WidgetS_Closed) {
        if (fadeOut != NULL && state == WidgetS_Closing) fadeOut(this);
        else state = WidgetS_Closed;
    }
    return RunFadeOutChildren();
}

// Run the children's fade-out.
u32 BaseWidget::RunFadeOutChildren() {
    u32 result = state;
    if (child != NULL) {
        for (BaseWidget* w = child; w != NULL; w = w->siblingR) {
            if (w->RunFadeOut() == WidgetS_Closing) result = WidgetS_Closing;
        }
    }
    return result;
}

// Set the state of this widget and all its children.
void BaseWidget::SetState(u8 newState) {
    state = newState;
    if (child != NULL) {
        for (BaseWidget* w = child; w != NULL; w = w->siblingR) w->SetState(newState);
    }
}

// Add `other` as the last child.
u8 BaseWidget::Link(BaseWidget* other) {
    if (child == NULL) {
        child = other;
        link4 = other;
        other->parent = this;
        child->siblingL = NULL;
        child->siblingR = NULL;
    }
    else {
        link4->siblingR = other;
        other->siblingL = link4;
        other->siblingR = NULL;
        link4 = other;
        other->parent = this;
    }
    return true;
}

// Remove the child `other` (it isn't deleted). Returns false if it isn't a child.
u8 BaseWidget::Unlink(BaseWidget* other) {
    for (BaseWidget* w = child; w != NULL; w = w->siblingR) {
        if (w == other) {
            if (child == w) child = w->siblingR;
            if (link4 == w) link4 = w->siblingL;
            if (w->siblingL) w->siblingL->siblingR = w->siblingR;
            if (w->siblingR) w->siblingR->siblingL = w->siblingL;
            w->parent = NULL;
            w->siblingL = NULL;
            w->siblingR = NULL;
            return true;
        }
    }
    return false;
}

// The button functions: call the function the menu set for that button (with
// the parent widget and this one), if there is one.
#define CALL_BUTTON_FUNC(func) \
    if (func) return func(parent, this); \
    return NULL;

// D-pad/stick up.
BaseWidget* BaseWidget::UpFunc() { CALL_BUTTON_FUNC(UpButtonFunc) }
// D-pad/stick down.
BaseWidget* BaseWidget::DownFunc() { CALL_BUTTON_FUNC(DownButtonFunc) }
// D-pad/stick left.
BaseWidget* BaseWidget::LeftFunc() { CALL_BUTTON_FUNC(LeftButtonFunc) }
// D-pad/stick right.
BaseWidget* BaseWidget::RightFunc() { CALL_BUTTON_FUNC(RightButtonFunc) }
// A button.
BaseWidget* BaseWidget::AFunc() { CALL_BUTTON_FUNC(AButtonFunc) }
// B button.
BaseWidget* BaseWidget::BFunc() { CALL_BUTTON_FUNC(BButtonFunc) }
// Start button.
BaseWidget* BaseWidget::StartFunc() { CALL_BUTTON_FUNC(StartButtonFunc) }
// Z trigger.
BaseWidget* BaseWidget::ZFunc() { CALL_BUTTON_FUNC(ZButtonFunc) }
// L button.
BaseWidget* BaseWidget::LFunc() { CALL_BUTTON_FUNC(LButtonFunc) }
// R button.
BaseWidget* BaseWidget::RFunc() { CALL_BUTTON_FUNC(RButtonFunc) }
// C-up.
BaseWidget* BaseWidget::CUpFunc() { CALL_BUTTON_FUNC(CUpButtonFunc) }
// C-down.
BaseWidget* BaseWidget::CDownFunc() { CALL_BUTTON_FUNC(CDownButtonFunc) }
// C-left.
BaseWidget* BaseWidget::CLeftFunc() { CALL_BUTTON_FUNC(CLeftButtonFunc) }
// C-right.
BaseWidget* BaseWidget::CRightFunc() { CALL_BUTTON_FUNC(CRightButtonFunc) }
