// Dialogue: running Borg 13 scripts, the actors in a conversation and the dialogue menus.
// Code: src/dialogue/DialogueMode.cpp, src/dialogue/DialogNode.cpp, src/dialogue/DialogueFuncs.cpp, src/dialogue/DialogueActors.cpp, src/dialogue/DialogueButtons.cpp, src/ui/menus/party/SuperMenuClasses.cpp

#pragma once

#include "borg/n64Borg.h"
#include "ui/widgets/ShadowText.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/handler.h"
#include "gameclasses/PlayerData.h"
struct CharSheet;
struct Wanderer;

struct SuperMenuClass{
  Borg8Header* img;
  u32 index;
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct SuperMenuClasses {
  static void Init(s32 size);
  static void Set();
  static void Free();
  static Borg8Header* Add(u32 index);
};
extern SuperMenuClass* supermenuclasses_pointer; // the loaded images, ended by an empty entry
extern u32 supermenuclasses_count;               // room in the table

class DiaMenuSub{
  public:
  WidgetBorg8* PortraitBorder;
  BaseWidget* unused4;
  WidgetBorg8* Portrait;
  WidgetBorg8* Background;
  u32 unused10;   // (no code reads or writes it)
  u32 unused14;   // (no code reads or writes it)
  WidgetBorg8* Gradient;
  u32 unused1c;   // (no code reads or writes it)
  WidgetText* text;
  WidgetShadowText* shadText;
  WidgetScrollMenu* scrollMenu;
  DiaMenuSub(WidgetHandler* handler, u8 type, u8 bg);
  ~DiaMenuSub();
  void InitDefault(u8 type);
  void Init24(u8 bg);
  void NOOP_8004e97c();
};

// a line to show in the dialogue box
struct struct_3{
  ItemID ent_ID; // who says it
  char* txt;
  u8 next;       // its line number in the script (0xFF: no line here)
};

struct ActorAndID{
  playerData* pPlayer;
  u16 id;
};

struct dialougeInstance {
  u32 unused0;   // (no code reads or writes it)
  struct_3 diags[9]; // [0]: the line spoken now; then the answers to pick from
  ActorAndID actors[16];
  u16 encounterEnemies[12];
  u16 cameraTime; // frames a script camera move takes (60 by default; set by script command 15)
  ItemID Entid;
  u16 RefpointID;
  u16 checkValue; // a value from an earlier "case" check, kept to pick a child next time (0xFFFF: none; was unk10e)
  u8 nextNode; // the line a script command jumps to (0xFF: none; was unk110)
  u8 borg13End; //set by commands ending borg13
  u8 collisionByte;
  u8 aniByte;
  u8 battlefeild;
  u8 actorsLoaded;
  u8 treeLine;    // the "tree" line to come back to when a branch ends (0xFF: none; was unk116)
};

struct dialougemode_struct {
    void (*funcs0[5])(void);
    void (*funcs1[5])(void);
    void (*funcs2[5])(BaseWidget*);
    void (*funcs3[5])(void);
    void (*funcs4[5])(void);
    void (*funcs5[5])(void); // the "leave" step
    Wanderer *Wanderers;
    u16 voxIndex;
    u16 pad7e;   // (alignment padding before the pointer)
    u8 *partySkillLvls; /* one for each skill */
    Borg13Data *borg13_dat;
    playerData *playerDat;
    u32 borg13;
    u32 nextGameState;
    u16 RefPointID;
    u16 mapDatA;
    u16 mapShort1;
    u16 mapShort2;
    u16 timer9c;
    u16 pad9e;   // (alignment padding before controlLock)
    int controlLock;
    u32 timerFlag;
    u8 finished; // set when the conversation ends (member added, scene over)
    u8 unusedA9;   // (no code reads or writes it)
    u8 func_index;
    u8 state; // 0 start, 1 running, 2 fading out, 3 leave (Dialog_GameState)
    u8 stimulusThisFrame; // an actor got a stimulus (animation) this frame; else the actors stand still
    u8 stimulusPending;   // the menu still has to hide for the stimulus animation (HideMenuForStimulus)
    u16 padae;   // (alignment padding before camp_flag)
    int camp_flag;
    dialougeInstance inst;
};

class DialougeClass{
    public:
    u8 unused0;   // set to 0, never read
    WidgetMenu* menu; //uses DiaMenuSub as substruct
    dialougeInstance* inst;
    u32 menuShown;   // the box's menu has been added to the widget handler
    WidgetHandler* handler;
    Borg13Data* borg_13_dat;
    u32 unused18;
    u32 sameSpeakerNext; // the next line has the same speaker: don't advance the script
    u32 paused;      // a script command is running (SetUnk20 pauses, ResumeAfterPause resumes)
    u8 type;
    DialougeClass(WidgetHandler* h);
    ~DialougeClass();
    bool StartDialoug(Borg13Data *b13, dialougeInstance *dialogue, u8 boxType, u8 bg);
    bool ChooseAnswer(BaseWidget* w);
    void LoadMenuSubstruct(u8 bg);
    bool Setup();
    void ClearScrollMenu();
    void FreeWidgets();
    void SetUnk20();
    bool ResumeAfterPause();
    void BigBGDialoug(u8 bg);
    void FillBigBox();
};

struct borg_short {
    u32 borg_13;
    u16 pad; //unused? always 0
    u16 some_num;
};

//indecies of borg12's for "play SFX" borg13 commands
extern u32 dialoug_SFX[];
extern dialougemode_struct* dialougemode_pointer;
extern Borg13Header* borg_13_pointer;
extern u32 borg13_flag;
// 1 while a scene chain starts its next conversation itself (then the scene start
// doesn't switch the game state again)
extern u32 dialoug_chained;
// the game state to return to when a conversation ends (Dialog_GameState)
extern u32 dialoug_next_gamestate;
// true while a conversation is running (zone fog, actor drawing and movement check it)
extern u32 dialoug_active;
// set when a conversation ends into GameStateA_7: the next trek start uses GameStateB_7
extern u32 dialoug_ended_to_state7;
//seem to be indecies to "death" borg13's.
extern borg_short borg_short_list[];
extern u16 whoDied_short; //uses borg_short.some_num.
extern u32 unusedDialougToggle; //toggled, but not read.

void SetDialogueScript(DialougeClass* dialogue, Borg13Data* b13);
void look_for_dialouge_v_Num(char *str);

BaseWidget* Dialoug_UpButton(BaseWidget* caller, BaseWidget* box);
BaseWidget* Dialoug_DownButton(BaseWidget* caller, BaseWidget* box);
BaseWidget* Dialoug_LeftButton(BaseWidget* caller, BaseWidget* box);
BaseWidget* Dialoug_RightButton(BaseWidget* caller, BaseWidget* box);
BaseWidget* Dialoug_AButton(BaseWidget* caller, BaseWidget* box);
BaseWidget* Dialoug_DebugEnd(BaseWidget* caller, BaseWidget* box);
BaseWidget* Dialoug_BButton(BaseWidget* caller, BaseWidget* box);

typedef void (*DialogCallback)(dialougeInstance*,Borg13Data *,u16,u16);
typedef u32 (*DialogCallback2)(dialougeInstance*,Borg13Data *,u16,u16);

// the game's handlers for script commands (set by the dialogue mode, dialoug.cpp)
extern DialogCallback d_func_A_pointer;  // camera and actor commands (DialoguePreCallback)
extern DialogCallback2 d_func_B_pointer; // checks that give a value (DialogEvalCallback)
extern DialogCallback d_func_C_pointer;  // actions: flags, gold, items, shops (DialogCallbackC)

void set_dialougprecallback(DialogCallback f);
void set_dialoug_func_b(DialogCallback2 f);
void set_dialoug_func_c(DialogCallback f);
u8 check_command_bitmask(Borg13Data *dat, u8 line);
char * get_borg_13_text(Borg13Data *dat, u8 line);
u8 command_bitmask_6(Borg13Data *dat, u8 line);
u8 command_bitmask_7(Borg13Data *dat, u8 line);
bool DialogRunLineActions(dialougeInstance *inst, Borg13Data *dat, u8 line);
void DialogClearShownFlags(Borg13Data *dat);
u8 dialogNode_func_2(dialougeInstance *inst, Borg13Data *dat, u8 line);
u8 DialogNode_func(dialougeInstance *inst, Borg13Data *dat);
int dialoug_func_b_check(dialougeInstance *inst, Borg13Data *dat, u8 line);
void Dialoug_commands(dialougeInstance *inst, Borg13Data *dat, u8 line);
void dialoug_func_c_check(dialougeInstance *inst, Borg13Data *dat, u8 line);
int DialogAddLine(dialougeInstance *inst, Borg13Data *dat, u8 line, char *text);
void DialogClearLines(dialougeInstance *inst);
void get_dialouge_actors(dialougeInstance *inst, Borg13Data *dat);
void ResetDialogAtRefPoint(dialougeInstance *inst, Borg13Data *dat, u16 refPointID);
void NextDialogStep(dialougeInstance *inst, Borg13Data *dat, u8 line);
bool ShowDialogLineAt(dialougeInstance *inst, Borg13Data *dat, float fraction);
void Ofunc_800b6d30(void);
int DialogGetCommandValues(Borg13Data *dat, u16 *out);
int DialogSetCommandValues(Borg13Data *dat, u16 *values, int last);

//dialogue.cpp

void DialougCreateScriptCamera(s16 time, u16 id, playerData *player, u16 flags, float height);
ActorAndID * DialougGetActorAndID(dialougeInstance *inst, Borg13Data *dat, ItemID id);
CharSheet * DialougGetPartyMemberName(ItemID id);
void DialougFreeActors(dialougeInstance *inst, Borg13Data *dat);
void DialoguePreCallback(dialougeInstance *inst, Borg13Data *dat, u16 cmd, u16 refpointID);
u32 DialogEvalCallback(dialougeInstance *inst, Borg13Data *dat, u16 cmd, u16 val);
void dialougemode_0x90_funcs3(u32 state, dialougeInstance *inst, Borg13Data *dat);
void DialogCallbackC(dialougeInstance *inst, Borg13Data *dat, u16 cmd, u16 val);
char * DialougFindPlayerNameSpace(char *str);
void DialougInsertPlayerName(char *str);
void some_string_func(char *str);

//dialogmode.cpp

void  dialoug_func(u32 BorgID,u16 RefPointID,s16 MapDatA,s16 MapShortA,s16 MapShortB,u16 voxIndex); // s16: the callers load these with lh
void run_dialougemode_funcs3();
void CreateNewDialouge_(u32 id);
Gfx * RenderDialogFadeOut(Gfx *g, u16 delta);
int Dialog_GameState(Gfx **GG);
void run_dialougemode_funcs1();
void run_dialougemode_funcs2(BaseWidget* w);
u8 dialougSkillCheck(u8 skill);
void DialogReturnControl();
void DialogHideMenuWhileMoving();
void DialogHideMenu(u32 time);
void Dialog_NextGameState(u32 state);
void encounterDat_func();
void monsterparty_wanderstruct(Wanderer *wanderer);
bool DialougeAddPartyMember(ItemID id);
void DialogStimulus(u16 stimulus);
void some_debug_func_3();
ItemID set_shopkeep();
void init_skill_trainer();
void InitShop();
void set_some_borg13_flag();
void HideMenuForStimulus();
void TickMenuHideTimer(u16 delta);
void DialogWorldFrame(Gfx **gg, u16 delta);
void ApplyStimulus(playerData *actor, u16 stimulus);
void get_dialougemode_funcs();
void NOOP_80058dc8();
void LoadDialougBorg(u32 id);
u8 cutScene_control_func();
Gfx * DialogDrawWidgets(Gfx *g, u8 delta, bool always);
playerData * GetTalkPartner();
void run_dialougemode_funcs4();
void run_dialougemode_funcs5();
void DialogueModeInitPrescripted();
void load_one_of_two_cinematics();
void BGSceneStart();
void BGSceneLeave();
void DialogueModeInitPrescripted_set_map(s16 mapdatA,s16 short1,s16 short2);
void DialogEndInBattle();
void SetMapStateFromDialog();
void MapTalkStart();
void MapTalkTick();
void MapTalkChoice(BaseWidget *w);
void MapTalkStop();
playerData * GetSceneSpeaker();
void MapSceneStart();
void MapSceneTick();
void MapSceneChoice(BaseWidget *w);
void SceneEnd();
void SetUnkState11();
void NOOP_80059D08();
void BGSceneChoice(BaseWidget *w);
void OneLinerStart();
void NOOP_80059d7c();
void OneLinerChoice(BaseWidget *w);
void OneLinerEnd();
bool isDialougeMode();
