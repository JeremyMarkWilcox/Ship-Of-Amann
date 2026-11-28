// A Borg 8 picture widget for combat.
// Code: Render is in this header; ConstructWidgetBorg8Combat is in src/combat/ui/Gui.cpp.

#pragma once

#include "ui/widgets/WidgetBorg8.h"
#include "port/image2d.h"   // PORT (stage F)
#include "port/picture.h"   // PORT (stage H5)
#include "port/turn_order.h"   // PORT (U76f)

//used for combat portraits and radar blips
// (No user destructor: the ROM's ~WidgetBorg8Combat is the compiler-made one.
// Render is defined in the class: the ROM has it right after that destructor.)
class WidgetBorg8Combat: public WidgetBorg8 {
  public:
  u32 visible;
  inline WidgetBorg8Combat(Borg8Header *img,u32 vis):WidgetBorg8(img){this->visible=vis;}
  Gfx* Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1){
    if (!this->visible) return g;
    // PORT (U76f, Jeremy 2026-11-28: the side portraits came back in the battle's pause menu): with TURN ORDER on the
    // side portraits, their crossbones and blips are never drawn (the battle screen and the pause alike; the only users)
    if (Port_TurnOrderHidesSides()) return g;
    Port_Image2DScope port2d(PORT_2D_COMBAT);   // PORT (stage F): the 2D filter's kind
    // PORT (stage H5): the blips and portraits sit at the window's sides when wide (a portrait sliding out from the
    // centre moves out in step with its position)
    Port_PictureSideScope side(Port_PictureSideOf((float)this->posX + (float)this->width * 0.5f));
    return WidgetBorg8::Render(g,x0,y0,x1,y1);
  }
};
