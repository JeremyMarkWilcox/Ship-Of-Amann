// =============================================================================
// UI: curved animators (GuiAnimatorS16, GuiAnimatorU16, GuiAnimatorU8)
//
// Animators that move one value (an s16 position, a u16 size or a byte such
// as a colour's alpha) from its start to a goal along a curve: a sine shape
// from a GuiAnimatorStruct (double_array_0 eases in and out). When one is
// deleted, its value is set to the goal, so an animation cut short still
// ends in the right place.
// The vMethB functions are inline; since this file has the classes' vtables,
// the compiler adds its own copies of them (and of GuiAnimator's inline
// functions) after the rest.
//
// Used by: the combat GUI and the party menus (portraits sliding, names and
// icons fading), through GuiAnimationManager.
//
// ROM: 0xCD470-0xCDAB0 (Rev 1), yaml piece GuiAnimationU234.
// =============================================================================
// BUILD: GuiAnimationU234 cd470   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/GuiAnimation.h"
#include "engine/mathN64.h"

// The sine part of the curve at <progress> (0 to 1).
#define CURVE_SINE(curve, progress) \
    __sinf((curve).freq * (((curve).from + progress * ((curve).to - (curve).from)) - (curve).phase))

// Move *p from its value now to <target> in <speed> frames along <shape>.
GuiAnimatorS16::GuiAnimatorS16(s16* p, const s16& target, s32 speed, GuiAnimatorStruct* shape)
    : GuiAnimatorU1<s16>(p, speed) {
    curve = *shape;
    range[0] = *p;
    range[1] = target;
}

// Puts the value at its goal.
GuiAnimatorS16::~GuiAnimatorS16() {
    *value = range[1];
}

// The value at <progress> (0 to 1).
s16 GuiAnimatorS16::vMethC(f32 progress) {
    f64 share = curve.scale * CURVE_SINE(curve, progress) + curve.offset;   // of the way to the goal
    return range[0] + (range[1] - range[0]) * share;
}

// Move *p from its value now to *target in <speed> frames along <shape>.
GuiAnimatorU16::GuiAnimatorU16(u16* p, u16* target, s32 speed, GuiAnimatorStruct* shape)
    : GuiAnimatorU1<u16>(p, speed) {
    curve = *shape;
    range[0] = *p;
    range[1] = *target;
}

// Puts the value at its goal.
GuiAnimatorU16::~GuiAnimatorU16() {
    *value = range[1];
}

// The value at <progress> (0 to 1).
u16 GuiAnimatorU16::vMethC(f32 progress) {
    f64 share = curve.scale * CURVE_SINE(curve, progress) + curve.offset;   // of the way to the goal
    return range[0] + (range[1] - range[0]) * share;
}

// Move *p from its value now to <target> in <speed> frames along <shape>.
GuiAnimatorU8::GuiAnimatorU8(u8* p, const u8& target, s32 speed, GuiAnimatorStruct* shape)
    : GuiAnimatorU1<u8>(p, speed) {
    curve = *shape;
    range[0] = *p;
    range[1] = target;
}

// Puts the value at its goal.
GuiAnimatorU8::~GuiAnimatorU8() {
    *value = range[1];
}

// The value at <progress> (0 to 1).
u8 GuiAnimatorU8::vMethC(f32 progress) {
    f64 share = curve.scale * CURVE_SINE(curve, progress) + curve.offset;   // of the way to the goal
    return range[0] + (range[1] - range[0]) * share;
}

// Set the value to its value at <progress>. (Written this way to match the
// original: no return statement, so the result is what vMethC left in $v0,
// like GuiAnimatorL::vMethB.)
inline u32 GuiAnimatorU8::vMethB(f32 progress) {
    *value = vMethC(progress);
    return *value;   // PORT: an explicit return (none before: the ROM returned vMethC's result, still in $v0; no caller reads it)
}

// The same for GuiAnimatorU16.
inline u32 GuiAnimatorU16::vMethB(f32 progress) {
    *value = vMethC(progress);
    return *value;   // PORT: an explicit return (none before: the ROM returned vMethC's result, still in $v0; no caller reads it)
}

// The same for GuiAnimatorS16.
inline u32 GuiAnimatorS16::vMethB(f32 progress) {
    *value = vMethC(progress);
    return *value;   // PORT: an explicit return (none before: the ROM returned vMethC's result, still in $v0; no caller reads it)
}
