// Widget helpers used by many menus.
// Code: src/ui/widgets/Utilities.cpp, src/ui/widgets/ChoiceDia.cpp

#pragma once

#include "ui/widgets/WidgetText.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetScrollList.h"
#include "ui/widgets/WidgetArrayMenu.h"
#include "ui/widgets/ShadowText.h"
#include "ui/widgets/debugBG.h"


// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Utilities {
    static char * GetWidgetText(BaseWidget* w);
    static void ChangeWidgetText(BaseWidget *w, char *txt, u32 reallocate); // u32: the ROM never masks it
    static void SetTextWidgetBoundsX(BaseWidget *w, s16 x, s16 y); // (s16: the ROM's callers sign-extend x0 and x1)
    static void SetTextWidgetBoundsX0(BaseWidget *w, s16 x);
    static void SetTextWidgetBoundsX1(BaseWidget *w, s16 y);
    static void SetTextWidgetScale(BaseWidget *w,float x,float y);
    static void SetArrayVSpace(BaseWidget *w, u16 v);
    static void SetScrollSpeed(BaseWidget *w, u16 speed);
    static BaseWidget * GetHighlightedEntry(BaseWidget *w);
    static u16 GetHighlightIndex(BaseWidget* w);
    static void SetScrollMenuColors(BaseWidget *w, u8 r0, u8 g0, u8 b0, u8 a0, u8 r1, u8 g1, u8 b1, u8 a1, u16 w0);
    static void RemoveScrollMenuEntry(BaseWidget *w, u16 index);
    static void ClearScrollMenu(BaseWidget *w);
    static void ClearScrollMenu2(BaseWidget *w);
    static void SetBorg8Dims(BaseWidget *w, Borg8Header *image, bool replace); // bool: the ROM does not mask it
    static void SetWidgetBounds(BaseWidget *w, u16 x0, u16 y0, u16 x1, u16 y1);
    static void SetTextWidgetBoundsX02(BaseWidget *w, u16 left);
    static void SetTextWidgetBoundsX12(BaseWidget *w, u16 right);
    static void SetWidgetBoundsY02(BaseWidget *w, u16 top);
    static void SetWidgetBoundsY12(BaseWidget *w, u16 bottom);
    static void SetWidgetColor(BaseWidget *w, u8 r, u8 g, u8 b, u8 a);
    static void SetRed(BaseWidget *w, u8 r);
    static void SetGreen(BaseWidget *w, u8 g);
    static void SetBlue(BaseWidget *w, u8 b);
    static void SetAlpha(BaseWidget *w, u8 a);
    static void MoveWidget(BaseWidget *w, s16 x, s16 y);
    static void MoveWidget2(BaseWidget *w, int x, int y); // ints: the ROM narrows only the differences (callers pass them unnarrowed)
    static WidgetDebugBG* DebugBackground(BaseWidget *wP, u16 x, u16 y, u16 width, u16 height, u8 r, u8 g, u8 b, u8 a);
    static WidgetText* AddTextWidget(BaseWidget* w, const char* str, u16 x, u16 y, u8 r, u8 g, u8 b, u8 a); // x and y are u16: callers mask them (ContPakWidget::LoadWindow)
    static WidgetText* AddTextWidget2(BaseWidget* w, char* str, u16 x0, u16 y0, u16 x1, u16 y1);
    static WidgetText* AddTextWidget3(BaseWidget* w, const char* str, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a);
    static WidgetClipText* AddClipTextWidget(BaseWidget* w, const char* txt, u16 bX0, u16 bY0, u16 bX1, u16 bY1, u16 len);
    static WidgetArrayMenu* AddWidgetArrayMenu(BaseWidget *w,u16 len,u8 rowSize,u16 x,u16 y,u16 bx0,u16 by0,u16 bx1,u16 by1,u8 r,u8 g,u8 b,u8 a);
    static WidgetBorg8* AddBorg8Widget(BaseWidget* w, Borg8Header *b8, u16 x, u16 y); // (u16: the ROM's callers mask x and y with andi 0xFFFF)
    static WidgetBorg8* AddBorg8Widget2(BaseWidget *w,Borg8Header *b8,u16 x0,u16 y0,u16 x1,u16 y1); // u16: callers mask them (ContPakWidget::LoadWindow)
    static WidgetScrollMenu* AddScrollMenu(BaseWidget* w, u16 length, u16 x, u16 y, u16 bx0, u16 by0, u16 bx1, u16 by1, u8 r, u8 g, u8 b, u8 a, s32 setColors); // x and y are u16: callers mask them (WidgetArmorCraft, WidgetContPakData)
};

//helper funcs in seperate script.

BaseWidget * ofunc_icon_or_portrait(BaseWidget *parent,ItemID ID,u16 H,u16 W,u8 type);
WidgetBorg8 * WidgetBorg8At(BaseWidget *parent,u16 Index,u16 x0,u16 y0,u16 x1,u16 y1); // (u16: the ROM masks them with 0xFFFF)
BaseWidget * AddColorBackground(BaseWidget *parent,u16 x0,u16 y0,u16 x1,u16 y1,u8 r,u8 g,u8 b,u8 a);
void Ofunc_SetScrollMenuPulse(BaseWidget *w,Color32 *from,Color32 *to,u16 steps); // (u16: the ROM masks it with 0xFFFF)
void free_borg8_widget(BaseWidget * w);