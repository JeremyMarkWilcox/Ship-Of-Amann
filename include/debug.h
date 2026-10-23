// Debug-build menus and widgets (map labels, character changer, item and camera debug menus); the retail game has almost none of this code.
// Code: none in C++ yet.

#pragma once

#include "ui/widgets/Utilities.h"
#include "gameclasses/itemInstances.h"

struct DebugMapLabel {
    u16 a;
    u16 b;
    u16 c;
    char *label;
};

extern DebugMapLabel debugMapLabels[];

struct DebugCharChanger {
    u32 borg7;
    float f;
    char *label;
};

extern DebugCharChanger debugCharacters[];

class WidgetDebugBig: public WidgetMenu {
    public:
    WidgetScrollMenu *scrollMenu;
    void ExecOption();
    WidgetDebugBig();
    ~WidgetDebugBig();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    void AddEntry(u16);
    void ExecOption(BaseWidget*);
};

extern u32 gZoneEngineHide;
extern WidgetDebugBig* WidgetDebugBigPointer;
extern void(*debug_menu_funcs[])(void);
void init_big_debug_menu();
void WDBBigExecOption(BaseWidget *w0);
void debug_gamestatefunnel();
void debug_clear_inventory();
void toggle_enemies_hostile();
void toggle_only_tp_active();
void bad_ref_obj_hunt();
void load_credits_instead();
void debug_accessDB();
void debug_freeDBMenu(BaseWidget *w0);

void debug_add_party_member();
void FUN_8005eae4(BaseWidget *w);

class WidgetDebugParty:public WidgetMenu{
    public:
    WidgetScrollMenu* scroll;
    void AddEntName(u16);
    WidgetDebugParty();
    ~WidgetDebugParty();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
};


//only vTable ,control methods and destructor remaining.
class UnkWidget: public WidgetMenu{
    public:
    WidgetScrollMenu* scrollMenu;
    ~UnkWidget();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
};

class WidgetItemDBItem :public UnkWidget{
    public:
    WidgetItemDBItem(u16);
    ~WidgetItemDBItem();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    void Append(char*,ItemID);
};
class WidgetItemDB: public UnkWidget{
    public:
    u32 unk80;
    WidgetItemDB();
    ~WidgetItemDB();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
};

struct WidgetCameraDebugSub{
    u16 stringIndex;
    u8 unk2;
    u8 unk3;
    u8 unk4;
    u8 unk5;
};

class WidgetCameraDebug: public WidgetMenu {
    public:
    WidgetScrollMenu *scrollMenu;
    u16 currRefpoint;
    WidgetCameraDebugSub Arr[14];
    u8 unk0xd6;
    u8 unk0xd7;
    WidgetCameraDebug(u16);
    ~WidgetCameraDebug();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* CUpFunc();
    BaseWidget* CDownFunc();
    void AddEntry(u8 ind,u16 strInd,u8 unk2,u8 unk3,u8 unk4); // the last three go to Arr[ind].unk2/3/4
};

class WidgetCDMenuB: public WidgetMenu{
    public:
    WidgetText* txt;
    u16 val;
    u8 cmd;
    u8 b;
    WidgetCDMenuB(u8 C, u8 B,u16 V);
    ~WidgetCDMenuB();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* CUpFunc();
    BaseWidget* CDownFunc();
};
class WidgetCDMenuActor: public WidgetMenu{
    public:
    WidgetScrollMenu* scrollMenu;
    u8 val;
    u8 cmd;
    WidgetCDMenuActor(u8 CMD, u8 VAL);
    ~WidgetCDMenuActor();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* CUpFunc();
    BaseWidget* CDownFunc();
};

void build_camera_debug(u16 refPoint);

//debug Small menu options

BaseWidget * SmallerDebugWidgetUpFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * SmallerDebugWidgetLeftFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * SmallerDebugWidgetDownFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * SmallerDebugWidgetRightFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * SmallerDebugWidgetAFunc(BaseWidget *w0, BaseWidget *w1);
BaseWidget * SmallerDebugWidget_ret_a1(BaseWidget *w0, BaseWidget *w1);
BaseWidget * DebugTerrainChangePlus(BaseWidget *w0, BaseWidget *w1);
BaseWidget * DebugTerrainChangeMinus(BaseWidget *w0, BaseWidget *w1);

void smaller_debug_menu();
void debug_combat_options(BaseWidget *w0);
bool create_enemy_list();
void DebugSingleEnemyFight(BaseWidget *w0);
bool DebugCombatSelectArena();
void set_debug_combat_battlefeild(BaseWidget *w0);
bool change_actor_menu();
void DebugChangeForm(BaseWidget *w0);
bool DebugTeleportMenu();
void DebugTeleport(BaseWidget *w0);
