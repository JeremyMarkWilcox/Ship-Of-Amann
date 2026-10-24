// Text pop-ups.
// Code: src/ui/widgets/TextPopup.cpp

#pragma once
#include "ui/widgets/BaseWidget.h"
class WidgetMenu;
extern u8 textbox_alpha;    // the popup text's alpha (0x800DEB30)
extern u8 textbox_bgAlpha;  // the popup box's alpha (0x800DEB31; set, but nothing reads it)

u8 TextPopup_FadeIn(BaseWidget *w);
u8 TextPopup_FadeOut(BaseWidget *w);
BaseWidget* TextPopup_Close(BaseWidget* caller, BaseWidget* popup);
WidgetMenu *TextPopup_New(const char* txt,u16 x,u16 y,u8 red0,u8 green0,u8 blue0,u8 alpha0,u8 red1,u8 green1,u8 blue1,u8 alpha1,u32 addToHandler); // text colour, then background colour (TrapMenu::TakeDamage passes all 8)
WidgetMenu * TextBox_Centered(const char* txt,u16 lenMax,Color32 *txtCol,Color32 *bgCol,u32 addToHandler);


// Fill in a colour byte by byte (the ROM stores the four bytes; a {r,g,b,a}
// initializer would copy them from .rodata instead).
static inline void Color32_Set(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
}

// An error message box. (PORT: each colour was followed by a pad, because the original
// compiler gave each local colour its own 64-byte stack slot; gone on PC.)
#define ErrPopup(str){\
Color32 col1;\
Color32 col2;\
Color32_Set(&col1, COLOR_OFFWHITE);\
Color32_Set(&col2, COLOR_DARKGRAY_T);\
TextBox_Centered(str,150,&col1,&col2,true);}