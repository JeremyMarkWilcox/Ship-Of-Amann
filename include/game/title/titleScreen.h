// The title screen: its fly-by camera and the intro menu.
// Code: src/ui/menus/title/IntroMenu.cpp, src/ui/menus/title/IntroMenuControl.cpp, src/game/title/TitleFlycam.cpp

#pragma once

#include "ui/widgets/ContPakData.h"
#include "ui/widgets/InputMenu.h"

// Forward declarations: these types are used below before their definitions.
class WidgetOptionsConfig;
//struct and protos relevant to title screen.

struct Flycam_entry { /* data entry for titlescreen flycam */
    u32  borg6;
    u16 unk4;
    u16 a;
    u16 unk8;
    u16 b;
    u16 unkc;
    u16 Deimos;
    u16 unk10;
    u16 Phobos;
};

struct flycamStruct {
    vec3f posTarget;
    vec3f aimTarget;
    vec3f pos;
    vec3f aim;
    s16 shortA;
    s16 shortB;
    s16 shortC;
    s16 ShortD;
};

class IntroMenu: public WidgetMenu{
    public:
    u8 alphaDelta;
    u8 blinkTimer;
    u8 alpha0;
    u8 alpha1;
    WidgetBorg8 *oldShadow; // the old page's shadow box, fading out
    WidgetBorg8 *shadow; // the shadow box of the page now shown
    u8 pressStartVisible;
    IntroMenu();
    ~IntroMenu();
    void InitMenu();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    void BlinkTimer();
    void InitTitleCard();
    void ShowStartGameMenu();
    void InitOptionsMenu();
    void ShowNewGameSettings();   // PORT (N10)
    void NamePlayer();
    void ShowContPakMenu(bool autosaves = false);   // PORT (O2)
    WidgetScrollMenu* StartGameMenu();
    void ProcessIntroMenu(BaseWidget* entry);
    void ConfirmName(BaseWidget* entry);
    void CloseConfig(BaseWidget* w);
    BaseWidget* Control(controller_aidyn* input);
    u32 GetNumber();
};

WidgetBorg8 * IntroMenu_ShadowBG(s16 x0,s16 y0,s16 x1,s16 y1);

BaseWidget* IntroMenu_LeftFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_RightFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_UpFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_CUpFunc(BaseWidget* w0, BaseWidget* w1);   // PORT (Q65): Up, or the options page's ALL switch
BaseWidget* IntroMenu_DownFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_AFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_BFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_StartFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_CLeftFunc(BaseWidget* w0, BaseWidget* w1);    // PORT (stage I3)
BaseWidget* IntroMenu_CRightFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* IntroMenu_LFunc(BaseWidget* w0, BaseWidget* w1);        // PORT (stage I4)
BaseWidget* IntroMenu_RFunc(BaseWidget* w0, BaseWidget* w1);


enum IntroMenuStates{
    IntroM_StartGameMenu,
    IntroM_processIntoMenu,
    IntroM_NameEntry,
    IntroM_ContPakMenu,
    IntroM_ConfigMenu,
    IntroM_State5,
    IntroM_NewGame,
    IntroM_IntermediateGame, //debug only, start in Erromon
    IntroM_AdvancedGame, //Earlier Debug, start outside Goblin camp
    IntroM_StartGame, //debug only, start in forest, skip cinematics.
    IntroM_State10,
    IntroM_LoadGame,
    IntroM_NewGameSettings,   // PORT (N10, Q20): the "FOR THIS GAME" page after the hero's name (12)
    IntroM_Autosaves,         // PORT (O2): the Autosaves entry chosen (13): the Load page over the autosaves' pak
};

struct IntroMenuSub {
    BaseWidget *StartMenu;
    u32 unused4;
    InputMenu *inputMenu;
    WidgetOptionsConfig* config;
    WidgetOptionsConfig* newGameConfig;   // PORT (N10): the "FOR THIS GAME" page
    WidgetContPakData *pakDat;
    BaseWidget *titleShadow;
    BaseWidget *PressStart;
    BaseWidget *page; // the page now shown (fading in)
    BaseWidget *oldPage; // the page before it (fading out)
    u8 menuState; //uses IntroMenuStates
};
#define IntroSub ((IntroMenuSub*)this->substruct)

void flycam_func(void);
void set_title_screen(void);
Gfx * RenderFlycam(Gfx *gfx);
u8 gameStart(Gfx**GG);
void TitleScreenInput(void);
void FlyCamClear(void);
