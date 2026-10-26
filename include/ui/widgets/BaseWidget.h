// BaseWidget, the class every widget (menus, text, pictures) is built from.
// Code: src/ui/widgets/BaseWidget.cpp

#pragma once

#include "engine/Controller.h"
#include "ui/font.h"

// Base Class for almost all UI Elements
class BaseWidget{
public:
    typedef BaseWidget* (*buttonFunc)(BaseWidget*,BaseWidget*);
    typedef u8 (*fadeFunc)(BaseWidget*);
    fadeFunc fadeIn; 
    fadeFunc fadeOut;
    buttonFunc UpButtonFunc;
    buttonFunc DownButtonFunc;
    buttonFunc LeftButtonFunc;
    buttonFunc RightButtonFunc;
    buttonFunc AButtonFunc;
    buttonFunc BButtonFunc;
    buttonFunc StartButtonFunc;
    buttonFunc LButtonFunc;
    buttonFunc RButtonFunc;
    buttonFunc ZButtonFunc;
    buttonFunc CUpButtonFunc;
    buttonFunc CDownButtonFunc;
    buttonFunc CLeftButtonFunc;
    buttonFunc CRightButtonFunc;
    void *substruct; /* changes for each widget type */
    BaseWidget *parent; //parent widget
    BaseWidget *siblingL; //left sibling(?)
    BaseWidget *siblingR; //right sibling(?)
    BaseWidget *child; //child widget
    BaseWidget *link4; //other child widget?
    Color32 col;
    u8 varU8; //changes for each widget type
    u16 varU16; //changes for each widget type.
    s16 posX; //screenspace x position
    s16 posY; //screenspace y position
    s16 boundX0;
    s16 boundX1;
    s16 boundY0;
    s16 boundY1;
    Borg8Header *borg8;
    u8 state;
    u16 height;
    u16 width;
    s8 portSide;   // PORT (stage H5): the window side this widget (and its children) belongs at when wide: -1 left, +1 right, 0 none (port/picture.h)
    BaseWidget();
    // The virtual functions are in the ROM's vtable order (BaseWidget's vtable at
    // 0x800D5C10 in Rev 1); GetNumber, Tick and Render are pure (__pure_virtual).
    virtual ~BaseWidget();
    virtual u32 GetNumber() = 0;
    virtual u16 GetWidth();
    virtual u16 GetHeight();
    virtual u8 Tick() = 0;
    virtual u8 Link(BaseWidget* other);
    virtual u8 Unlink(BaseWidget* other);
    virtual Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) = 0;
    virtual void SetColor(s32 r, s32 g, s32 b, s32 a);   // (ints: the ROM reads the stacked alpha as a word)
    virtual BaseWidget* Control(controller_aidyn* input);
    virtual BaseWidget* UpFunc();
    virtual BaseWidget* DownFunc();
    virtual BaseWidget* LeftFunc();
    virtual BaseWidget* RightFunc();
    virtual BaseWidget* AFunc();
    virtual BaseWidget* BFunc();
    virtual BaseWidget* ZFunc();
    virtual BaseWidget* LFunc();
    virtual BaseWidget* RFunc();
    virtual BaseWidget* StartFunc();
    virtual BaseWidget* CUpFunc();
    virtual BaseWidget* CDownFunc();
    virtual BaseWidget* CLeftFunc();
    virtual BaseWidget* CRightFunc();
    void SetCoords(s32 x,s32 y);   // (ints: callers pass sums without narrowing them)
    void SetWidth(u16 w);
    void SetHeight(u16 h);
    void SetBorg8(Borg8Header* b8,s32 fit);
    void SetBounds(s32 Y0,s32 X0, s32 X1, s32 Y1);   // (ints, like SetColor)
    void GetBounds(s32* Y0,s32* X0, s32* X1, s32* Y1);
    Gfx* RenderChildren(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    void FreeChildren();
    u8 TickChildren();
    u32 RunFadeIn();
    u32 RunFadeInChildren();
    u32 RunFadeOut();
    u32 RunFadeOutChildren();
    void SetState(u8 state);
};
//Render() methods usually end (or sometimes only contain) this call.
#define RENDERCHILDREN() return this->RenderChildren(g, x0, y0, x1, y1) 

//destructors sometimes use this check for widgets in arrays and substructs
#define DestructWidget(w) \
if(w){\
((BaseWidget*)w)->~BaseWidget();\
w=NULL;\
}\


extern FontStruct* font_pointer;
extern u16 HresMirror;
extern u16 VresMirror;
extern float fadeFloatMirror;
extern u32 widget_control_dat;
extern u8 widget_control_timer;
extern u32 widget_control_buttons;

enum WidgetState{
    WidgetS_Inactive,
    WidgetS_Init,
    WidgetS_FadedIn,
    WidgetS_Running,
    WidgetS_Closing=5,
    WidgetS_Closed
};

//return for GetNumber()
enum WidgetNumber{
    WidgetN_Text,
    WidgetN_ClipText,
    WidgetN_ShadText,
    WidgetN_Menu,
    WidgetN_Borg8,
    WidgetN_DebugBG,
    WidgetN_ScrollArrows=7,
    WidgetN_ScrollMenu,
    WidgetN_ArrayMenu,
    WidgetN_ScrollList=11,
    WidgetN_Other,
    WidgetN_BufferedMenu
};