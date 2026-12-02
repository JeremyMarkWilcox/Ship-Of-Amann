// The pause menu.
// Code: src/ui/menus/party/BigAssMenuOpen.cpp, src/ui/menus/party/BigAssMenu.cpp, src/game/PauseMenu.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/Calendar.h"
class GenericInventory;

extern u16 pause_menu_borg8[];
extern float scroll_floats[];


enum PauseMenuState{
 PauseMenuState_0,
 PauseMenuState_1, //unknown/unused?
 PauseMenuState_2, //unknown/unused?
 PauseMenuState_Combat,
 PauseMenuState_Train, //skill trainer
 PauseMenuState_AfterBattle,
 PauseMenuState_Barter,
 PauseMenuState_DefaultOpen,
 PauseMenuState_8,
 PauseMenuState_9,
 PauseMenuState_10,
 PauseMenuState_11,
 PauseMenuState_12,
 PauseMenuState_13, //start cinematic?
 PauseMenuState_14, //take FB screenshot and start tint for BG
};

//Pause menu state of battle results. aka "isCombatLevelup"
#define BattleResultsState (gGlobals.pause.pauseMenuState==PauseMenuState_AfterBattle)
//Pause menu opened from "Trek"
#define DefaultPauseState (gGlobals.pause.pauseMenuState==PauseMenuState_DefaultOpen)
//Pause menu opened during combat
#define CombatPauseState (gGlobals.pause.pauseMenuState==PauseMenuState_Combat)
//Pause menu opened during shopping
#define BarterPauseState (gGlobals.pause.pauseMenuState==PauseMenuState_Barter)

//Widget showing pause menu aka "BigAssMenu"
class PauseWidget: public WidgetMenu{
    public:
    u32 handlerBool;
    WidgetHandler* Handler;
    PauseWidget(WidgetHandler* handler, u8 section);
    ~PauseWidget();
    u32 BigAssMenu(WidgetHandler* handler, u8 section);
    void bigAssOpenCallback_2();
    void InitOptionsMenu();
    void BuildDollMenu(u8 mode);
    void BuildCalendarMenu();
    void FreeFromHandler();
    void AddToHandler();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    BaseWidget* Control(controller_aidyn* input);
    u32 GetNumber();
};

//PauseWidget->substruct
struct pause_Substruct {
    WidgetOptionsMenu *optionsMenu;
    WidgetDollMenu *dollmenu;
    WidgetCalendar *calendar;
    BaseWidget *pauseMenuSections[3];
    BaseWidget *backgroundWidget;
    WidgetBorg8 *backgroundImage;
    u8 PauseMenuSection;
    s16 scrollX;        // where the menu pages are scrolled to (was unk22)
    s16 scrollTargetX;  // where they are scrolling to (was unk24)
    s16 scrollStep;     // pixels per frame (was unk26)
    SceneData *sceneDat;
    float scrollSpeed;
    Borg7Header *borg7;
    vec3f camPos;
    float scrollfloat;
    u8 unk44[8];
    u32 isScrolling;
};

#define PauseSub ((pause_Substruct*)gGlobals.pause.BigAssMenu->substruct)

u8 bigAssOpenCallback_1(BaseWidget* w);
u8 PauseMenuClose1(BaseWidget* w);
u8 bigAssOpenCallback(BaseWidget* w);
u8 PauseMenuClose2(BaseWidget* w);

BaseWidget * bigAssMenu_LZFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_PortZFunc(BaseWidget *w0, BaseWidget *w1);   // PORT (U99)
BaseWidget * bigAssMenu_RFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_LeftFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_RightFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_UpFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_DownFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_CLeftFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_CRightFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_CUpFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_CDownFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_BFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_AFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * bigAssMenu_StartFunc(BaseWidget *w0, BaseWidget *w1);

void InitPauseMenu(void);
bool set_screenshot_tint(void);
Gfx * draw_screenshot_background(Gfx *g,u8 state);
u8 Pause_GameState(Gfx **GG);
s16 PauseMenu_HandleInput();
void func_clearing_shopkeep(void);
void PauseMenu_LeaveAfterLoad(void);
void PauseMenu_MapChoice(u16 x);
void setGlobalsPointer(BaseWidget* w);
void passto_getSnapshot();
void set_shopkeep_skills(CharSkills *sk,SpellBook *sp);
void build_loot_menu(GenericInventory *loot,int gold,ItemID keep);