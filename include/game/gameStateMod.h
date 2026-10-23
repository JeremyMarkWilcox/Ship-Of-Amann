// The buffered menu and other widgets used by game states.
// Code: src/ui/widgets/BufferedMenu.cpp

#pragma once

#include "game/eventFlag.h"
#include "ui/widgets/WidgetText.h"

//Debug feature to view and change event flags.

//class for getting strings for flags. Not sure why it needed to be a class...
class GSMClass{
    public:
    GSMClass(){}
    virtual void vMethA(u16 i, char* str);
    virtual void vMethB(u16 i, char* str);
    virtual void vMethC(u16 i, char* str);
};

//only used for child showing event flags in debug version
// The menu's own fields. They sit together in one struct right after the BaseWidget part
// (substruct points at it); the original was laid out this way: its constructor builds
// this block as one piece, which decides the registers.
struct BufferedMenuData {
    GSMClass* txtGetter;
    u8 scrollSpeed; // how far the list slides per frame
    u8 blendSign;   // +1 or -1: the highlight colour pulses back and forth
    u8 reds[2];
    u8 greens[2];  // (at 0x84: the ROM keeps green here, then blue)
    u8 blues[2];
    u8 alphas[2];
    u8 blendSteps;  // steps from one pulse colour to the other
    u8 blendStep;   // current step
    Color32 col8C;
    s16 xOff;       // current scroll offset of the lines
    s16 yOff;
    s16 xTarget;    // the offsets slide towards these
    s16 yTarget;
    WidgetText textWidgets[20];
    WidgetText* textWidgetsP[20];
    u16 listBottom;
    u16 total;      // number of entries
    u16 top;        // entry shown on the first line
    u8 highlight;   // highlighted line (0..listBottom-1)
    u8 vSpace;      // extra space between lines
    WidgetText titleWidget;
    char* txtIn;
};

class WidgetBufferedMenu:public BaseWidget{
    public:
    BufferedMenuData data;
    WidgetBufferedMenu(GSMClass *texts,u16 visible,u16 total,u16 *bounds,u16 *titleBounds,
          Color32 *titleColor,Color32 *lineColor,Color32 *pulseA,Color32 *pulseB);
    ~WidgetBufferedMenu();
    u8 Tick();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    BaseWidget* Control(controller_aidyn* input);
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* CLeftFunc();
    BaseWidget* CRightFunc();
    BaseWidget* CUpFunc();
    BaseWidget* CDownFunc();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    virtual BaseWidget* LCUp();
    virtual BaseWidget* LCDown();
    void UpdateTexts();
    u32 GetNumber();
};
//largely unchanged child of WidgetBufferedMenu. only used for showing event flags in debug version
class WBMGSM:public WidgetBufferedMenu{
    public:
    WBMGSM(GSMClass *texts,u16 visible,u16 total,u16 *bounds,u16 *titleBounds,
          Color32 *titleColor,Color32 *lineColor,Color32 *pulseA,Color32 *pulseB);
    ~WBMGSM();
};
typedef u16 EventFlagPair[2];
extern char** debug_switch_labels;
extern char**boolean_labels;
extern char**cheatStatus_labels;
extern u8 gamestatemod_byte;
extern void*gGSMRomCopy; // the debug flag menu's data, read from the ROM (was PTR_800e61c0)
extern EventFlagPair* gamestatemod_pointer;
extern WBMGSM* gBufferedMenuP;
extern u8 gGSMWaitFrames; // frames to wait after a menu choice (set to 6; was DAT_800e61cc)
extern GSMClass* gGSMClassP;

u8 debug_gamestatefunnel_sub();
u8 GSM_GameState(Gfx **GG);
s32 FUN_80005500(EventFlag *a,EventFlag *b); // quicksort compare: by each pair's second value
void quicksort_gamestatemod(EventFlagPair **toSort,u32 arraySize);
void load_gamestatemod_dat();
void FUN_80005610();
void gamestatemod_free();

