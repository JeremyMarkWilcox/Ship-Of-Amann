// =============================================================================
// UI widgets: WidgetTimed, a message that closes itself after a while
//
// A WidgetMenu that ignores the controller, counts down `timer` frames, then
// closes. When it is destroyed it runs its A button function, so the menu
// that opened it can go on.
//
// Used by: the Controller Pak menus (short "please wait" style messages).
//
// ROM: 0x29E20-0x29F10 (Rev 1); yaml name "widget/Timed"
// Data: WidgetTimed's vtable (0x800CEB80).
// BUILD: widget/Timed 29e20
// =============================================================================

#include "globals.h"
#include "ui/widgets/ContPakData.h"

// Make a message that stays `frames` frames, then calls `whenDone`.
WidgetTimed::WidgetTimed(u32 frames, buttonFunc whenDone) : WidgetMenu() {
    timer = frames;
    AButtonFunc = whenDone;
}

// Run the A button function as the message goes away.
WidgetTimed::~WidgetTimed() {
    AFunc();
}

// Count down, then close.
u8 WidgetTimed::Tick() {
    if (timer == 0) SetState(WidgetS_Closing);
    else timer--;
    return WidgetMenu::Tick();
}

// The controller does nothing here.
BaseWidget* WidgetTimed::Control(controller_aidyn* input) {
    return NULL;
}
