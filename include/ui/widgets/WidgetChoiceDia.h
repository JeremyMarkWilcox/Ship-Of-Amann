// The choice dialog (a question with buttons).
// Code: src/ui/widgets/ChoiceDia.cpp

#pragma once
#include "ui/widgets/Utilities.h"


// Widget for Choice lists
class WidgetChoiceDia :public WidgetMenu{
    public:
    WidgetScrollMenu *scrollMenu;
    WidgetBorg8 *borg8WidgetA;
    WidgetBorg8 *borg8WidgetB;
    WidgetBorg8 *borg8WidgetC;
    WidgetBorg8 *borg8WidgetD;
    WidgetBorg8 *borg8WidgetE;
    WidgetBorg8 *borg8WidgetF;
    WidgetBorg8 *borg8WidgetG;
    WidgetBorg8 *borg8WidgetH;
    WidgetBorg8 *borg8WidgetI;
    WidgetText *TextWidget;
    u16 textGap;    // space between the text and the choices
    u16 border;     // margin between the contents and the frame
    u32 canCancel;  // B closes the box (as "no choice")
    // (types from the ROM: the boxes are u16 arrays, all sizes u16)
    WidgetChoiceDia(u16 choices,const char* msg,u16 *frameBox,u16 *textBox,u16 *menuBox,Color32 *textCol,Color32 *menuCol,u32 canCancel);
    WidgetChoiceDia(u16 choices,const char* msg,u16 width,Color32 *textCol,Color32 *menuCol,u32 canCancel,u16 textGap,u16 border);
    WidgetChoiceDia(u16 choices,u16 width,Color32 *menuCol,u32 canCancel,u16 border);
    WidgetChoiceDia(u16 choices,u16 width,u16 height,u32 canCancel,u16 border);
    ~WidgetChoiceDia();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    void AppendScrollMenu(BaseWidget* entry); // void: callers treat $v0 as free afterwards (TrapMenu::InitMenu)
    void SetImages(u16* box, u32 wide);
    void MoveX(s16 x);
    void SetHighlight(u16 h);
    void Update();
    void SetFillColor(Color32 *c);
};

void FreeChoiceWidget(BaseWidget *w);
// freeWidgetFunc as it was before the open choice box replaced it (put back by its destructor)
extern void (*gChoiceDiaPrevFreeFunc)(BaseWidget*);