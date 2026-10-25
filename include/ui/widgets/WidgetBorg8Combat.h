// A Borg 8 picture widget for combat.
// Code: Render is in this header; ConstructWidgetBorg8Combat is in src/combat/ui/Gui.cpp.

#pragma once

#include "ui/widgets/WidgetBorg8.h"
#include "port/image2d.h"   // PORT (stage F)

//used for combat portraits and radar blips
// (No user destructor: the ROM's ~WidgetBorg8Combat is the compiler-made one.
// Render is defined in the class: the ROM has it right after that destructor.)
class WidgetBorg8Combat: public WidgetBorg8 {
  public:
  u32 visible;
  inline WidgetBorg8Combat(Borg8Header *img,u32 vis):WidgetBorg8(img){this->visible=vis;}
  Gfx* Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1){
    if (!this->visible) return g;
    Port_Image2DScope port2d(PORT_2D_COMBAT);   // PORT (stage F): the 2D filter's kind
    return WidgetBorg8::Render(g,x0,y0,x1,y1);
  }
};
