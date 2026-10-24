// =============================================================================
// UI widgets: utility functions
//
// Small helpers that work on any widget: read or replace a text widget's
// text, set bounds, colours and positions on a widget and all its children,
// read the highlighted entry of a menu, and create common widgets (text,
// images, menus) already linked to a parent.
//
// Used by: nearly every menu (combat, inventory, shops, options, dialogue).
//
// ROM: 0xB27F0-0xB3EF0 (Rev 1); yaml name "widget/utilities"
// Status: all 36 functions match.
// =============================================================================
// BUILD: widget/utilities b27f0

#include "ui/widgets/Utilities.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "include_rom.h"

#define FILENAME "./src/utilities.cpp"

//Get string from Text Widget
//@param w widget to retrieve text
//@returns string of text widget
char * Utilities::GetWidgetText(BaseWidget *w){
  // (each of these widgets' substruct starts with its text)
  if (w->GetNumber() != WidgetN_Text && w->GetNumber() != WidgetN_ClipText &&
      w->GetNumber() != WidgetN_ShadText)
    return NULL;
  return *(char**)w->substruct;
}
//replace the text in a text Widget. Could be optimized.
//@param w widget to replace text
//@param txt new text
//@param reallocate if the memory for the text should be reallocated.
// (Text and ClipText get the same code in two branches: written this way to
// match the original, where GCC merges the two.)
void Utilities::ChangeWidgetText(BaseWidget *w,char *txt,u32 reallocate){
  if ((w->GetNumber() != WidgetN_Text) && (w->GetNumber() != WidgetN_ClipText) &&
      (w->GetNumber() != WidgetN_ShadText))
    return;
  if (w->GetNumber() == WidgetN_Text) {
    WSTSub *sub = (WSTSub *)w->substruct;
    if (reallocate) {
      HFREE(sub->txt,159);
      sub->len = strlen(txt) + 1;
      ALLOCS(sub->txt,sub->len,162);
    }
    sprintf(sub->txt,txt);
  }
  else if (w->GetNumber() == WidgetN_ClipText) {
    WSTSub *sub = (WSTSub *)w->substruct;
    if (reallocate) {
      HFREE(sub->txt,159);
      sub->len = strlen(txt) + 1;
      ALLOCS(sub->txt,sub->len,162);
    }
    sprintf(sub->txt,txt);
  }
  else if (w->GetNumber() == WidgetN_ShadText) {
    WSTSub *sub = (WSTSub *)w->substruct;
    if (reallocate) {
      HFREE(sub->txt,189);
      sub->len = strlen(txt) + 1;
      ALLOCS(sub->txt,sub->len,192);
    }
    sprintf(sub->txt,txt);
  }
}

//set x-axis bounds for text widgets
//@param w widget to change
//@param x boundx0
//@param y boundx1
// (ClipText and ShadText get the same code in two branches: written this way
// to match the original, where GCC merges the two.)
void Utilities::SetTextWidgetBoundsX(BaseWidget *w,s16 x,s16 y){
  if (w->GetNumber() == WidgetN_Text) {
    w->boundX0 = x;
    w->boundX1 = y;
  } else if (w->GetNumber() == WidgetN_ClipText) {
    WSTSub* sub = (WSTSub *)w->substruct;
    sub->clipLeft = x;
    sub->clipRight = y;
  } else if (w->GetNumber() == WidgetN_ShadText) {
    WSTSub* sub = (WSTSub *)w->substruct;
    sub->clipLeft = x;
    sub->clipRight = y;
  }
}

//set x-axis bound for text widgets
//@param w widget to change
//@param x boundx0
void Utilities::SetTextWidgetBoundsX0(BaseWidget *w,s16 x){
  if (w->GetNumber() == WidgetN_Text) w->boundX0 = x;
  else if (w->GetNumber() == WidgetN_ClipText || w->GetNumber() == WidgetN_ShadText)
    ((WSTSub *)w->substruct)->clipLeft = x;
}

//set x-axis bounds for text widgets
//@param w widget to change
//@param y boundx1
void Utilities::SetTextWidgetBoundsX1(BaseWidget *w,s16 y){
  if (w->GetNumber() == WidgetN_Text) w->boundX1 = y;
  else if (w->GetNumber() == WidgetN_ClipText || w->GetNumber() == WidgetN_ShadText)
    ((WSTSub *)w->substruct)->clipRight = y;
}

//set scale of widget text
//@param w widget to change
//@param x x-Scale
//@param y y-Scale
// (the same code in three branches: written this way to match the original,
// where GCC merges them.)
void Utilities::SetTextWidgetScale(BaseWidget *w,float x,float y){
  if (w->GetNumber() == WidgetN_Text) {
    WSTSub* sub = (WSTSub *)w->substruct;
    sub->scale.x=x;
    sub->scale.y=y;
  } else if (w->GetNumber() == WidgetN_ClipText) {
    WSTSub* sub = (WSTSub *)w->substruct;
    sub->scale.x=x;
    sub->scale.y=y;
  } else if (w->GetNumber() == WidgetN_ShadText) {
    WSTSub* sub = (WSTSub *)w->substruct;
    sub->scale.x=x;
    sub->scale.y=y;
  }
}

//set vertical spacing for array/list widget
//@param w array/list/scroll widget.
//@param v new vertical spacing
void Utilities::SetArrayVSpace(BaseWidget *w,u16 v){
  switch ((int)w->GetNumber()){
    case WidgetN_ScrollMenu:
    ((WSMSub*)w->substruct)->vSpace = (u8)v;
    break;
    case WidgetN_ArrayMenu:
    ((WAMSub*)w->substruct)->vSpace=v;
    break;
    case WidgetN_ScrollList:
    ((WSLSub*)w->substruct)->vSpace = (u8)v;
    break;
  }
}

// Sets how fast a scroll menu or scroll list scrolls.
void Utilities::SetScrollSpeed(BaseWidget *w,u16 speed){
  switch (w->GetNumber()){
    case WidgetN_ScrollMenu:
    case WidgetN_ScrollList:
      ((WSMSub*)w->substruct)->scrollSpeed = speed;
      break;
  }
}
//Get Highlighted entry of an array Widget
//@param w: widget
BaseWidget * Utilities::GetHighlightedEntry(BaseWidget *w){
  if (w->GetNumber() == WidgetN_ArrayMenu)
    return ((WAMSub*)w->substruct)->entries[((WAMSub*)w->substruct)->entryPos];
  if (w->GetNumber() == WidgetN_ScrollMenu)
    return ((WSMSub*)w->substruct)->items[((WSMSub*)w->substruct)->highlight];
  if (w->GetNumber() == WidgetN_ScrollList)
    return ((WSLSub*)w->substruct)->items[((WSLSub*)w->substruct)->itemHighlight];
  return NULL;
}

// The number of the highlighted entry of a menu or list (0 for other widgets).
u16 Utilities::GetHighlightIndex(BaseWidget *w){
  u16 highlight = 0;
  switch ((int)w->GetNumber()){
    case WidgetN_ScrollMenu:
    highlight = ((WSMSub*)w->substruct)->highlight;
    break;
    case WidgetN_ArrayMenu:
    highlight = ((WAMSub*)w->substruct)->entryPos;
    break;
    case WidgetN_ScrollList:
    highlight = ((WSLSub*)w->substruct)->itemHighlight;
    break;
  }
  return highlight;
}

// Sets the two colours a scroll menu's highlight blends between, and the
// blend speed w0.
void Utilities::SetScrollMenuColors(BaseWidget *w,u8 r0,u8 g0,u8 b0,u8 a0,u8 r1,u8 g1,u8 b1,u8 a1,u16 w0){
  if (w->GetNumber() == WidgetN_ScrollMenu) {
    WSMSub *sub = (WSMSub *)w->substruct;
    sub->blendSign = 1;
    (sub->col).R = r0;
    sub->reds[0] = r0;
    (sub->col).G = g0;
    sub->greens[0] = g0;
    (sub->col).B = b0;
    sub->blues[0] = b0;
    (sub->col).A = a0;
    sub->alphas[0] = a0;
    sub->reds[1] = r1;
    sub->greens[1] = g1;
    sub->blues[1] = b1;
    sub->alphas[1] = a1;
    sub->blendA = w0;
    sub->blendB = 0;
  }
}

// Takes entry `index` out of a scroll menu (the entries after it move up).
void Utilities::RemoveScrollMenuEntry(BaseWidget *w,u16 index){
  if (w->GetNumber() == WidgetN_ScrollMenu) {
    WSMSub *sub = (WSMSub *)w->substruct;
    if (index < sub->numChoices) {
      for (; index < sub->numChoices - 1; index++) sub->items[index] = sub->items[index + 1];
      sub->items[index] = NULL;
      sub->numChoices--;
      if (sub->highlight >= sub->numChoices) sub->highlight = sub->numChoices - 1;
    }
  }
}

//remove all widgets in Scroll menu without destroying then
//@param w Scroll Menu Widget
void Utilities::ClearScrollMenu(BaseWidget *w){
  WSMSub *sub = (WSMSub *)w->substruct;
  for (u16 i = 0; i < sub->numChoices; i++) sub->items[i] = NULL;
  sub->numChoices = 0;
  sub->highlight = 0;
}


//destruct and remove all widgets in Scroll menu
//@param w Scroll Menu Widget
void Utilities::ClearScrollMenu2(BaseWidget *w){
  WSMSub *sub = (WSMSub *)w->substruct;
  for (u16 i = 0; i < sub->numChoices; i++) {
    if (sub->items[i]) {
      delete sub->items[i];
      sub->items[i] = NULL;
    }
  }
  sub->numChoices = 0;
  sub->highlight = 0;
}

//add or or replace image in widget and size widget to image
//@param w widget to change
//@param image Borg8 to set
//@param replace free original borg8
void Utilities::SetBorg8Dims(BaseWidget *w,Borg8Header *image,bool replace){ 
  if ((image) && (w)) {
    if (replace) borg8_free(w->borg8);
    w->borg8 = image;
    w->SetWidth((image->dat).Width);
    w->SetHeight((image->dat).Height);
  }
}

// Sets the clip rectangle of a widget and all its children.
void Utilities::SetWidgetBounds
               (BaseWidget *w,u16 x0,u16 y0,u16 x1,u16 y1){
  if (w) {
    BaseWidget *link = w->child;
    w->boundX0 = x0;
    w->boundX1 = x1;
    w->boundY0 = y0;
    w->boundY1 = y1;
    for (; link != NULL; link = link->siblingR) {
      SetWidgetBounds(link,x0,y0,x1,y1);
    }
  }
}


// Sets the left edge of the clip rectangle of a widget and all its children.
void Utilities::SetTextWidgetBoundsX02(BaseWidget *w,u16 left){
  if (w) {
    BaseWidget *w0 = w->child;
    w->boundX0 = left;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetTextWidgetBoundsX02(w0,left);
    }
  }
}

// Sets the right edge of the clip rectangle of a widget and all its children.
void Utilities::SetTextWidgetBoundsX12(BaseWidget *w,u16 right){
  if (w) {
    BaseWidget *w0 = w->child;
    w->boundX1 = right;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetTextWidgetBoundsX12(w0,right);
    }
  }
}

// Sets the top edge of the clip rectangle of a widget and all its children.
void Utilities::SetWidgetBoundsY02(BaseWidget *w,u16 top){
  if (w) {
    BaseWidget *w0 = w->child;
    w->boundY0 = top;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetWidgetBoundsY02(w0,top);
    }
  }
}

// Sets the bottom edge of the clip rectangle of a widget and all its children.
void Utilities::SetWidgetBoundsY12(BaseWidget *w,u16 bottom){  
  if (w) {
    BaseWidget *w0 = w->child;
    w->boundY1 = bottom;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetWidgetBoundsY12(w0,bottom);
    }
  }
}

// Sets the colour of a widget and all its children.
void Utilities::SetWidgetColor(BaseWidget *w,u8 r,u8 g,u8 b,u8 a){
  if (w) {
    BaseWidget *next = w->child;
    (w->col).R = r;
    (w->col).G = g;
    (w->col).B = b;
    (w->col).A = a;
    for (; next != NULL; next = next->siblingR) {
      SetWidgetColor(next,r,g,b,a);
    }
  }
}

// Sets the red of a widget and all its children.
void Utilities::SetRed(BaseWidget *w,u8 r){
  if (w) {
    BaseWidget *w0 = w->child;
    (w->col).R = r;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetRed(w0,r);
    }
  }
}

// Sets the green of a widget and all its children.
void Utilities::SetGreen(BaseWidget *w,u8 g){
  if (w) {
    BaseWidget *w0 = w->child;
    (w->col).G = g;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetGreen(w0,g);
    }
  }
}

// Sets the blue of a widget and all its children.
void Utilities::SetBlue(BaseWidget *w,u8 b){
  if (w) {
    BaseWidget *w0 = w->child;
    (w->col).B = b;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetBlue(w0,b);
    }
  }
}

// Sets the alpha (opacity) of a widget and all its children.
void Utilities::SetAlpha(BaseWidget *w,u8 a){
  if (w) {
    BaseWidget *w0 = w->child;
    (w->col).A = a;
    for (; w0 != NULL; w0 = w0->siblingR) {
      SetAlpha(w0,a);
    }
  }
}

// Moves a widget, its clip rectangle and all its children by (x, y).
void Utilities::MoveWidget(BaseWidget *w,s16 x,s16 y){
  if (!w) return;
  w->posX = x + w->posX;
  w->posY = y + w->posY;
  w->boundX0 = x + w->boundX0;
  w->boundX1 = x + w->boundX1;
  w->boundY0 = y + w->boundY0;
  w->boundY1 = y + w->boundY1;
  if ((w->GetNumber() == WidgetN_ClipText)||(w->GetNumber() == WidgetN_ShadText)) {
     WSTSub* sub = (WSTSub*)w->substruct;
     sub->clipLeft= x+sub->clipLeft;
     sub->clipRight= x+sub->clipRight;
  }
  BaseWidget *child = w->child;
  for (; child != NULL; child = child->siblingR) {
    MoveWidget(child,x,y);
  }
}

// Moves a widget (and its children) to position (x, y).
void Utilities::MoveWidget2(BaseWidget *w,int x,int y){
  MoveWidget(w,x - w->posX,y - w->posY);
}

// A new plain coloured rectangle at (x, y), linked to parent wP if given.
WidgetDebugBG * Utilities::DebugBackground(BaseWidget *wP,u16 x,u16 y,u16 width,u16 height,u8 r,u8 g,u8 b,u8 a){
  WidgetDebugBG* BG = new WidgetDebugBG();
  BG->SetCoords(x,y);
  BG->SetWidth(width);
  BG->SetHeight(height);
  BG->SetColor(r,g,b,a);
  if (wP) wP->Link(BG);
  return BG;
}

// A new text widget at (x, y) in colour (r, g, b, a), linked to w if given.
WidgetText * Utilities::AddTextWidget(BaseWidget *w,const char* str,u16 x,u16 y,u8 r,u8 g,u8 b,u8 a){
  WidgetText*ret = WText(str);
  ret->SetCoords(x,y);
  ret->SetColor(r,g,b,a);
  if (w) w->Link(ret);
  return ret;
}

// A new text widget in the rectangle (x0, y0)-(x1, y1), linked to w if given.
WidgetText * Utilities::AddTextWidget2(BaseWidget *w,char *str,u16 x0,u16 y0,u16 x1,u16 y1){
  WidgetText*ret = WText(str);
  ret->boundX0 = x0;
  ret->boundY0 = y0;
  ret->boundX1 = x1;
  ret->boundY1 = y1;
  ret->SetCoords(x0,y0);
  if (w) w->Link(ret);
  return ret;
}

// The same, with a colour.
WidgetText * Utilities::AddTextWidget3(BaseWidget *w,const char* str,u16 x0,u16 y0,u16 x1,u16 y1,u8 r,u8 g, u8 b, u8 a){
    WidgetText*ret = WText(str);
    ret->SetCoords(x0,y0);
    ret->boundX0 = x0;
    ret->boundY0 = y0;
    ret->boundX1 = x1;
    ret->boundY1 = y1;
    ret->SetColor(r,g,b,a);
    if (w) w->Link(ret);
    return ret;
}

// A new clipped text widget (room for len characters) in the rectangle
// (bX0, bY0)-(bX1, bY1), linked to w if given.
WidgetClipText *
Utilities::AddClipTextWidget(BaseWidget *w,const char* txt,u16 bX0,u16 bY0,u16 bX1,u16 bY1,u16 len){
  WidgetClipText* ret = new WidgetClipText(txt,len);
  ret->SetCoords(bX0,bY0);
  ret->boundX0 = bX0;
  ret->boundY0 = bY0;
  ret->boundX1 = bX1;
  ret->boundY1 = bY1;
  SetTextWidgetBoundsX(ret,bX0,bX1);
  if (w) w->Link(ret);
  return ret;
}

// A new array menu (len entries, rowSize per row) at (x, y), clipped to
// (bx0, by0)-(bx1, by1), in colour (r, g, b, a), linked to w if given.
WidgetArrayMenu *Utilities::AddWidgetArrayMenu(BaseWidget *w,u16 len,u8 rowSize,u16 x,u16 y,u16 bx0,u16 by0,u16 bx1,u16 by1,u8 r,u8 g,u8 b,u8 a){
  WidgetArrayMenu *ret = new WidgetArrayMenu(len);
  ((WAMSub*)ret->substruct)->rowSize=rowSize;
  ret->SetCoords(x,y);
  ret->boundX0 = bx0;
  ret->boundX1 = bx1;
  ret->boundY0 = by0;
  ret->boundY1 = by1;
  ret->SetColor(r,g,b,a);
  if (w) w->Link(ret);
  return ret;
}

//Creates and returns a parented WidgetBorg8 at a given screenspace position
//@param w: parent widget
//@param b8: borg8header to use
//@param x: x position
//@param y: y position
//@returns WidgetBorg8 pointer
WidgetBorg8 * Utilities::AddBorg8Widget(BaseWidget *w,Borg8Header *b8,u16 x,u16 y){
  WidgetBorg8 *ret = new WidgetBorg8(b8);
  if (ret == NULL) return NULL;
  ret->SetCoords(x,y);
  if (w) w->Link(ret);
  return ret;
}

//Creates and returns a parented WidgetBorg8 at a given screenspace position and size
//@param w: parent widget
//@param b8: borg8header to use
//@param x0: top-left position
//@param y0: top-right position
//@param x0: bottom-left position
//@param y0: bottom-right position
//@returns WidgetBorg8 pointer
WidgetBorg8 * Utilities::AddBorg8Widget2(BaseWidget *w,Borg8Header *b8,u16 x0,u16 y0,u16 x1,u16 y1){
  WidgetBorg8 *ret = AddBorg8Widget(w,b8,x0,y0);
  if (ret == NULL) return NULL;
  u16 width = (x1 - x0) + 1;
  u16 height = (y1 - y0) + 1;
  ret->SetWidth(width);
  ret->SetHeight(height);
  return ret;
}

//Creates and Returns a parented Scroll menu widget with given paramaters
//@param w: widget to parent.
//@param length: max expected entries
//@param x: x position
//@param y: y position
//@param bx0: boundX0
//@param by0: boundY0
//@param bx1: boundX1
//@param by1: boundY1
//@param r: red
//@param g: green
//@param b: blue
//@param a: alpha
//@param setColors: use colors for subtruct
//@returns scroll menu
WidgetScrollMenu* Utilities::AddScrollMenu(BaseWidget *w,u16 length,u16 x,u16 y,u16 bx0,u16 by0,u16 bx1,u16 by1,u8 r,u8 g,u8 b,u8 a,s32 setColors){
  WidgetScrollMenu* ret = new WidgetScrollMenu(length);
  ret->SetCoords(x,y);
  ret->boundX0 = bx0;
  ret->boundX1 = bx1;
  ret->boundY0 = by0;
  ret->boundY1 = by1;
  ret->SetColor(r,g,b,a);
  if (w) w->Link(ret);
  if (setColors == 0) return ret;   // (an early return: the ROM keeps ret in $v0 from here)
  WSMSub *sub = (WSMSub *)ret->substruct;
  sub->reds[1] = r;
  sub->reds[0] = r;
  sub->greens[1] = g;
  sub->greens[0] = g;
  sub->blues[1] = b;
  sub->blues[0] = b;
  sub->alphas[1] = a;
  sub->alphas[0] = a;
  return ret;
}
