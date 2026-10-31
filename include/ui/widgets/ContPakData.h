// Controller Pak menus: saving, loading and the pak widgets.
// Code: src/save/contpak/ContPakData.cpp, src/save/contpak/ContPakWidget.cpp, src/ui/widgets/WidgetTimed.cpp

#pragma once

#include "ui/widgets/Utilities.h"
#include "save/savefiles.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetChild6.h"

class WidgetTimed: public WidgetMenu{
    public:
    u32 timer;
    WidgetTimed(u32 t, buttonFunc AButton);
    ~WidgetTimed();
    u8 Tick();
    BaseWidget* Control(controller_aidyn* input);
};

class WidgetContPakData : public WidgetMenu{
    public:
    SaveDatPointers saveDatsP[16];
    WidgetMenuChild *sliders;
    WidgetScrollMenu *scroll;
    void (*funcA)(void);
    void (*funcB)(void);
    u8 OtherState;
    u8 pfsErr;
    u8 saveSlot;
    u8 AidynSaveSlots;
    u8 pakManagerOpen; // the Controller Pak manager is open on top
    u8 scrollInited;
    u16 menuX; // where the menu is placed
    u16 menuY;
    u8 pad296[2];
    u32 titleIndex;
    WidgetBorg8 *titleWidget;
    WidgetClipText* autoTitle[10];   // PORT (O2): the Autosaves page's text title (OPTIONS_TITLE_PARTS; else NULLs)
    WidgetChoiceDia *waitPrompt;
    u8 showingSaveFiles;
    Color32 col0;
    Color32 col1;
    Color32 col2;
    u8 pad2b1[3];
    u32 attemptedRepair;
    u8 contStatus;
    u8 waitTicks; // frames to wait before and after writing a save
    u8 fileToSave;
    u8 pad2bb;
    WidgetHandler wHandler;
    WidgetContPakData(u16,u16,void (*)(),void (*)(),u32,Color32*,Color32 *,Color32*);
    ~WidgetContPakData();
    u8 Tick();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* LeftFunc();
    BaseWidget* RightFunc();
    BaseWidget* Control(controller_aidyn* input);
    void OpenPakManager();
    void GetPFSErr(u8 unused); // (the ROM's callers pass the button's varU8)
    void TryRepair(u8 unused);
    void EraseFile(u8 file);
    void SetCancelled();
    void PressShownFile();
    void RepairWithWait(u8 unused); // (the ROM's callers pass the button's varU8)
    void FreeWidget(BaseWidget* box);
    void ClearAndCancel();
    void TestPak2();
    void PfsErrAction();
    void State2_ReadPrompt();
    void ReadSaveFile();
    void State4_FilesShown();
    void RestartAfterPakChange();
    void SetWaitController();
    void CheckContStatus();
    void State5_Done();
    void State6_Cancelled();
    void State8_WaitController();
    void SavingPrompt();
    void State10_WriteSave();
    void State11_CloseSaving();
    // (pure virtual: these vtable slots point to __pure_virtual in the ROM)
    virtual void Unused() = 0;
    virtual void ShowSaveFiles() = 0;
    virtual void LoadSaveFile(u8) = 0;
    virtual u32 SetupFileSlider(BaseWidget*) = 0;
    virtual void NewSaveFile();
    virtual void ShowFileButtons() = 0;
    virtual void WriteSaveFile(u8 slot); // (returns nothing: the save menu's version leaves $v0 unset)
    virtual void AfterSaving();
    virtual void NewContPak();
    void PfsErrDevice();
    void CourrputPak();
    void DamagedPak();
    void ConfirmOverwrite(char* text);
    void PfsErrBadRead();
    void PfsErrBadPak();
    void PfsErrNoPak();
    void PfsErrOK();
    void CorruptSaveFile(u8 file);
    void RepairFail();
    void RepairOK();
    ControllerPakSliders* LoadSliders(SaveDatPointers *save, u8 file); // returns the new slider
    void ClearScrollMenu();
    void FreeWaitPrompt();
    void MakeWidgets();
    void ReadPakPrompt();
    void CloseAllBoxes();
};

class WidgetContPakDataSave:public WidgetContPakData{
    public:
    SaveDatStruct *dataBuffer; // (Save only: the load menu object is 0x2C4 bytes, the save menu 0x2CC)
    s32 filenum;
    WidgetContPakDataSave(u16,u16,void(*)(),void(*)(),Color32 *,Color32 *,Color32 *);
    ~WidgetContPakDataSave();
    void Unused();
    void ShowSaveFiles();
    void LoadSaveFile(u8 file);
    u32 SetupFileSlider(BaseWidget* w);
    void NewSaveFile();
    void ShowFileButtons();
    void WriteSaveFile(u8 file);
    void AfterSaving();
    void LowSpaceWarn();
    void FullWarning();
    void NewContPak();
};
class WidgetContPakDataLoad: public WidgetContPakData{
    public:
    WidgetContPakDataLoad(u16,u16,void(*)(),void(*)(),Color32 *,Color32 *,Color32 *);
    void Unused();
    void ShowSaveFiles();
    void LoadSaveFile(u8 file);
    u32 SetupFileSlider(BaseWidget* w);
    void ShowFileButtons();
};

// PORT (O2): the Autosaves page: the Load page over the autosaves' pak (selected while it exists), newest first, a
// text "AUTOSAVES" title. Loading one is loading any save; the player's pak is selected again when the page goes.
class WidgetContPakDataAuto: public WidgetContPakDataLoad{
    public:
    WidgetContPakDataAuto(u16,u16,void(*)(),void(*)(),Color32 *,Color32 *,Color32 *);
    ~WidgetContPakDataAuto();
};

WidgetText * ContPakTextWidget(char *txt,BaseWidget *(*AFunc)(BaseWidget *,BaseWidget *),u16 length);
WidgetText * ContPakTextWidget2(u16 value,char *txt,BaseWidget *(*AFunc)(BaseWidget *,BaseWidget *));
WidgetChoiceDia * ContPak_OpenMessageBox(u16 choices, char *title);
WidgetChoiceDia *OpenChoiceBox(void (*func)(BaseWidget*),WidgetHandler *handler,u16 choices,char *title,u16 var);
void open_mempak_menu(u32 returnState, u32 state, s32 x, s32 y, u32 shadow); // (x, y: ints, passed on without narrowing)
u32 ContPak_GameState(Gfx **gg);
u8 ContPakState_Control(void);
void appState2_Tick(Gfx **gg, u8 delta);
u32 ContPakManager_GetState();
void make_mempak_menu(s32 x, s32 y, u32 shadow); // (x, y: ints, passed to SetCoords without narrowing)
u32 ContPak_ContinueWithoutSaving(void);

class ContPakWidget:public WidgetMenu{
    public:
    BaseWidget * freePagesText; // the number after "Unused Pages:"
    WidgetScrollMenu *fileList; // the saved files on the pak
    u8 menuState;
    u8 pfserr;
    u8 fileNum;
    u8 windowLoaded;
    u32 BgShadow;
    WidgetHandler handler;
    u8 contStat;
    u8 unk95[3]; //align bytes?
    ContPakWidget(u32 shadow);
    ~ContPakWidget();
    u8 IsSelfElsePressA(BaseWidget *w);
    void CheckAgainAfterNo();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    u8 Tick();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    BaseWidget* Control(controller_aidyn* input);
    void ConfirmDelete(BaseWidget* w);
    void ErasePakSave(BaseWidget* w);
    void CheckAgain();
    void RepairAndReport(BaseWidget* w);
    void GetPfsErr();
    void ErrSwitch();
    void LoadWindowCheck();
    void PrintMemcardFiles();
    void WatchPak();
    void WaitForController();
    void WatchPakWhileBoxOpen();
    void PfsOK();
    void PfsNoPak();
    void PfsNewPak();
    void PfsErr();
    void DeviceErr();
    void FatalErr();
    void ShowRepairBox(char* title);
    void ShowCorruptBox();
    void ShowDamagedBox();
    void ShowRepairFailedBox(u8 value);
    void ShowRepairOkBox(u8 value);
    void RepairAfterWait(u8 value);
    void LoadWindow();
    void PrintFreeSpace();
    void PrintFile(u8 fileno, char *name, char *ext, u16 size);
    void PrintBlankFile(u8 fileno);
    void RunHandlerBFuncs();
    void CheckContStatus2();
    void RemoveWidget(BaseWidget* w);
    void ControllerUnplugged();
};
BaseWidget * ContPak_DeleteMenu(BaseWidget *w0, BaseWidget *w1);
BaseWidget * ContPak_EraseMenu(BaseWidget *w0, BaseWidget *w1);
BaseWidget * ContPakManager_ContinueNoSave(BaseWidget *w0, BaseWidget *w1);
BaseWidget * ContPakManager_CheckAgain(BaseWidget *w0, BaseWidget *w1);
BaseWidget * ContPakManager_Repair(BaseWidget *w0, BaseWidget *w1);
void ContPakManager_FreeWidget(BaseWidget *w);
void ContPakManager_FreeMessageBox(BaseWidget *w);
BaseWidget * ContPakManager_NoCheckAgain(BaseWidget *w0, BaseWidget *w1);
BaseWidget * ContPakManager_RetryRepair(BaseWidget *w0, BaseWidget *w1);

WidgetContPakData * WContPakData_Save(u16 x,u16 y,void (*onDone)(),
      Color32 *col0,Color32 *col1,Color32 *col2);
WidgetContPakData * WContPakData_Load(u16 x,u16 y,void (*onDone)(),
      void (*onCancel)(),Color32* col0, Color32 *col1,Color32 *col2);
WidgetContPakData * WContPakData_Autosaves(u16 x,u16 y,void (*onDone)(),   // PORT (O2)
      void (*onCancel)(),Color32* col0, Color32 *col1,Color32 *col2);
BaseWidget * PakButton_CheckAgain(BaseWidget *wo,BaseWidget *w1);
BaseWidget * PakButton_OpenManager(BaseWidget *wo,BaseWidget *w1);
BaseWidget * PakButton_Repair(BaseWidget *wo,BaseWidget *w1);
BaseWidget * PakButton_RepairAfterWait(BaseWidget *wo,BaseWidget *w1);
BaseWidget * PakButton_AskDelete(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_AskOverwrite(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_UseFile(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_EraseFile(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_Cancel(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_ClearAndCancel(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_CloseWaitAndCancel(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_PressFile(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakButton_NewFile(BaseWidget *w0,BaseWidget *w1);
BaseWidget * PakMessage_Full(BaseWidget *w0,BaseWidget *w1);
BaseWidget * repeated_space_warning(BaseWidget *w0,BaseWidget *w1);

void PakMessage_Close(BaseWidget *box);
u32 PakButton_ClearAndCancelB(void);
WidgetClipText * PakMakeButton(u8 value8, u16 value16, char *txt, BaseWidget::buttonFunc onA);


extern WidgetContPakData* contPakDat;
extern u16 gContPakDatTimer;

#define SaveFileMax 16