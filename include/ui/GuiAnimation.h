// Small UI animations (blinking, moving, fading) and their manager.
// Code: src/ui/GuiAnimationL.cpp, src/ui/GuiAniManager.cpp, src/ui/GuiAnimationU1.cpp,
// src/ui/GuiAnimationU234.cpp

#pragma once

#include "ui/widgets/BaseWidget.h"

//these seem to be used for animating parts of the menus.

// The base of all animators: elapsed is the time so far, spd the whole time.
// Its functions are inline, so each file that needs its vtable gets its own
// copy of them (the ROM has GuiAnimator::vMethA 3 times: 0x3FEA8, 0xCD238,
// 0xCD960).
class GuiAnimator{
    public:
    f32 elapsed;
    f32 spd;
    inline GuiAnimator() {elapsed = 0;}
    inline virtual ~GuiAnimator() {}
    inline virtual void vMethA(s32 time);
    virtual u32 vMethB(f32) = 0;
    // Whether it has run its whole time.
    inline bool Finished() {return elapsed >= spd;}
};

// One step: moves the time forward by time (no further than spd) and shows
// the progress (0 to 1) with vMethB.
inline void GuiAnimator::vMethA(s32 time) {
    if (!Finished()) {
        elapsed += (u32)time;
        if (spd < elapsed) elapsed = spd;
        vMethB(elapsed / spd);
    }
}

// The base of the animators that move one value: its address and the time.
// (A template, one per value type. Written this way to match the original:
// the address is set in this base's constructor, so it is stored before the
// vtable pointer.)
template <class T> class GuiAnimatorU1: public GuiAnimator{
  public:
  T* value;   // the value being animated
  inline GuiAnimatorU1(){}
  inline GuiAnimatorU1(T* p, s32 speed){spd = speed; value = p;}
};

// Moves an s16 from its value to a goal in a straight line (a combat
// portrait sliding to its blip). Its vMethC is its only non-inline function,
// so GuiAnimationU1.cpp has the vtable and the out-of-line copies of the rest.
class GuiAnimatorBlip : public GuiAnimatorU1<s16>{
  public:
  f32 start;    // its value at the start
  f32 goal;     // its value at the end
  // Move *p from its value now to *target in <speed> frames.
  inline GuiAnimatorBlip(s16* p, s16* target, s32 speed);
  inline ~GuiAnimatorBlip();
  virtual u32 vMethB(f32 progress);   // PORT: not inline, so the vtable has a definition to point at
  virtual s16 vMethC(f32);
};

// The same for a byte (the crossbones fading in over a portrait).
class GuiAnimatorCB: public GuiAnimatorU1<u8>{
    public:
  f32 start;    // its value at the start
  f32 goal;     // its value at the end
  // Move *p from its value now to *target in <speed> frames.
  inline GuiAnimatorCB(u8* p, u8* target, s32 speed);
  // Two more forms with a goal number, defined (inline) in combat/ui/Gui.cpp.
  GuiAnimatorCB(u8* p, f32 target, f32 speed);
  GuiAnimatorCB(u8* p, f32 target, f32 speed, int);
  inline ~GuiAnimatorCB();
  virtual u32 vMethB(f32 progress);   // PORT: not inline, as above
  virtual u8 vMethC(f32);
};

// (The inline functions below are written in the order the compiler puts
// GuiAnimationU1.cpp's copies of them: the destructors first.)
// Nothing of its own to free.
inline GuiAnimatorBlip::~GuiAnimatorBlip() {}

// Nothing of its own to free.
inline GuiAnimatorCB::~GuiAnimatorCB() {}

// Move *p from its value now to *target in <speed> frames.
inline GuiAnimatorBlip::GuiAnimatorBlip(s16* p, s16* target, s32 speed) : GuiAnimatorU1<s16>(p, speed) {
    start = *p;
    goal = *target;
}

// Move *p from its value now to *target in <speed> frames.
inline GuiAnimatorCB::GuiAnimatorCB(u8* p, u8* target, s32 speed) : GuiAnimatorU1<u8>(p, speed) {
    start = *p;
    goal = *target;
}

// (Ghidra's GuiAnimatorF was GuiAnimator itself: the ROM's GuiAnimatorL
// destructor stores GuiAnimator's vtable.)
class GuiAnimatorL: public GuiAnimator{
  public:
  GuiAnimator* link;
  BaseWidget* w;
  GuiAnimatorL(GuiAnimator* fade, BaseWidget* widget);
  ~GuiAnimatorL();
  void FreeLinked();
  void vMethA(s32 time);
  virtual u32 vMethB(f32 progress);
};

class GuiAnimatorA: public GuiAnimator{
  virtual u8 vMethC();
};
// The shape of a curved animation: at progress t (0 to 1) the share of the
// way done is scale * sin(freq * (from + t * (to - from) - phase)) + offset.
// (double_array_0 eases in and out, double_array_1 slows down at the end.)
struct GuiAnimatorStruct{
  f64 scale;
  f64 freq;
  f64 phase;
  f64 offset;
  f64 from;
  f64 to;
};

// Moves an s16 from its value to a goal along a curve (GuiAnimatorStruct);
// at the end (or when deleted early) it is set to the goal.
// Code: GuiAnimationU234.cpp.
class GuiAnimatorS16:public GuiAnimatorU1<s16>{
  public:
  GuiAnimatorStruct curve;   // the shape of the movement
  f64 range[2];              // the start value and the goal
  GuiAnimatorS16(s16*, const s16&, s32, GuiAnimatorStruct*);
  ~GuiAnimatorS16();
  inline virtual u32 vMethB(f32 progress);
  virtual s16 vMethC(f32);
};

// The same for a u16 (sizes).
class GuiAnimatorU16:public GuiAnimatorU1<u16>{
  public:
  GuiAnimatorStruct curve;   // the shape of the movement
  f64 range[2];              // the start value and the goal
  GuiAnimatorU16(u16*, u16*, s32, GuiAnimatorStruct*);
  ~GuiAnimatorU16();
  inline virtual u32 vMethB(f32 progress);
  virtual u16 vMethC(f32);
};

// The same for a byte (fading colours in and out).
class GuiAnimatorU8:public GuiAnimatorU1<u8>{
  public:
  GuiAnimatorStruct curve;   // the shape of the movement
  f64 range[2];              // the start value and the goal
  GuiAnimatorU8(u8*, const u8&, s32, GuiAnimatorStruct*);
  ~GuiAnimatorU8();
  inline virtual u32 vMethB(f32 progress);
  virtual u8 vMethC(f32);
};

#define PiOver2 1.570796012878418
extern GuiAnimatorStruct double_array_0;
extern GuiAnimatorStruct double_array_1;
extern GuiAnimatorStruct double_array_2;

class GuiAnimationManager{
    public:
    u32 unk0;
    GuiAnimator** ptr;
    u32 present;
    u32 max;
    GuiAnimationManager(u32 size);
    ~GuiAnimationManager();
    void AddItem(GuiAnimator* animator);
    void Tick(u32 delta);
    void Clear();
};

//used in GuiAnimationManager contructor to alloc GuiAnimationManager->ptr
void* passto_new(u32 s);
