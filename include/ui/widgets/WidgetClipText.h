// Text clipped to a box.
// Code: src/ui/widgets/WidgetClipText.cpp

#pragma once
#include "ui/widgets/BaseWidget.h"

//Text widget
class WidgetClipText : public BaseWidget {
public:
  WidgetClipText(const char* str, u16 len);
  ~WidgetClipText();
  Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
  u16 GetWidth();
  u16 GetHeight();
  u8 Tick();
  u8 SetText(char* str, s32 grow);   // (grow is an int in the ROM: not masked)
  u32 GetNumber();
};

typedef struct WidgetSubstruct_ClipText {
  char* str;
  u16 maxLen;
  vec2f scale;
  s16 clipLeft;    // the text is cut off left of this x (was unk10)
  s16 clipRight;   // and right of this x (was unk12)
};
//New widgetClipText with default length
#define WClipTXT(txt) new WidgetClipText(txt,400)
//New widgetClipText with calculated length
#define WClipTXTSafe(txt) new WidgetClipText(txt,strlen(txt)+1)