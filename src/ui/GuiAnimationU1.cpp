// =============================================================================
// UI: straight-line animators (GuiAnimatorBlip, GuiAnimatorCB)
//
// Two animators that move a value from its start to its goal in a straight
// line: GuiAnimatorBlip an s16 (a combat portrait sliding to its blip on the
// radar), GuiAnimatorCB a byte (the crossbones fading in over a dead
// fighter's portrait). Both come from GuiAnimatorU1, which adds nothing to
// GuiAnimator.
// Only the two vMethC functions are written here; the rest is inline in
// GuiAnimation.h. Since this file has the classes' vtables, the compiler adds
// its own copies of the inline functions they need (also GuiAnimator's).
//
// Used by: the combat GUI (combat/ui/Gui.cpp), through GuiAnimationManager.
//
// ROM: 0xCD1B0-0xCD470 (Rev 1), yaml piece GuiAnimationU1.
// =============================================================================
// BUILD: GuiAnimationU1 cd1b0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/GuiAnimation.h"

// The value at <progress> (0 to 1), as an s16.
s16 GuiAnimatorBlip::vMethC(f32 progress) {
    return start + (goal - start) * progress;
}

// The value at <progress> (0 to 1), as a byte.
u8 GuiAnimatorCB::vMethC(f32 progress) {
    return start + (goal - start) * progress;
}

// Set the byte to its value at <progress>. (Written this way to match the
// original: no return statement, so the result is what vMethC left in $v0,
// like GuiAnimatorL::vMethB; returning a copy schedules differently.)
u32 GuiAnimatorCB::vMethB(f32 progress) {   // PORT: not inline (the vtable needs a definition)
    u8 v = vMethC(progress);
    *value = v;
    return v;   // PORT: the value vMethC left in $v0, which the N64 returned (no return statement)
}

// Set the number to its value at <progress>. (No return statement, as above.)
u32 GuiAnimatorBlip::vMethB(f32 progress) {   // PORT: not inline, as above
    s16 v = vMethC(progress);
    *value = v;
    return (u32)v;   // PORT: as above ($v0 held the sign-extended s16)
}
