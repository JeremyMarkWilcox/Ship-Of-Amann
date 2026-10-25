// The options menu and its settings screen.
// Code: src/ui/menus/options/OptionsMenu.cpp, src/ui/menus/options/OptionsConfigControl.cpp, src/ui/menus/options/OptionsControl.cpp, src/ui/menus/options/OptionsConfig.cpp

#pragma once

#include "ui/widgets/Utilities.h"
class InputMenu;


struct WidgetOptionsSubstruct {
    WidgetScrollMenu *ScrollMenu;
    BaseWidget *theatreMenu;
    class WidgetOptionsConfig *optionsConfig;
    BaseWidget *contPakWidget;
    BaseWidget *page;      // the page shown (fading in)
    BaseWidget *oldPage;   // the page before it (fading out)
    u8 selected;
};

class WidgetOptionsMenu: public WidgetMenu{
    public:
    u8 alpha0;
    u8 alpha1;
    u16 unk7e;
    WidgetOptionsMenu();
    ~WidgetOptionsMenu();
    u32 InitMenu(u8 sel);
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    void MakeScrollList();
    void InitConfigMenu();
    void InitTheatreMenu();
    void ContPakLoad();
    void ContPakSave();
    u32 GetNumber();
};


#define OptionN_SaveGame COMMONSTRING_OptionsSaveGame
#define OptionN_LoadGame COMMONSTRING_OptionsLoadGame
#define OptionN_Config COMMONSTRING_OptionsOptions
#define OptionN_Help COMMONSTRING_OptionsHelp
#define OptionN_Flee COMMONSTRING_OptionsFlee
#define OptionN_Theatre COMMONSTRING_OptionsTheatre
#define OptionN_Credits 9999

BaseWidget* WidgetOptions_Left(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_Right(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_Up(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_Down(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_BButton(BaseWidget* w0,BaseWidget* w1);
BaseWidget* PauseMenuSelectCallback(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_StartButton(BaseWidget* w0,BaseWidget* w1);


struct OptionsConfigSubstruct{
WidgetClipText* AudioTitle;
WidgetClipText* GraphicsTitle;
WidgetClipText* GameTitle;
WidgetClipText* optionTitles[5];   // PORT (stage G): one more line, the 2D filter
WidgetBorg8* TitleImage;
u8 selected;
InputMenu* nameEntry;
u8 renameOpen;
u8 red0,green0,blue0,alpha0;
u8 red1,green1,blue1;
u8 alpha1;     // the highlight colour pulses between (red0..alpha0) and (red1..alpha1)
u8 blendStep;  // current step, 0..blendSteps
s8 blendDir;   // +1 or -1
u8 blendSteps; // steps from one colour to the other
};

//the sound/resolution/Character Rename menu
class WidgetOptionsConfig : public WidgetMenu{
  public:
  WidgetBorg8* SFXSlider;
  WidgetBorg8* BGMSlider;
  WidgetOptionsConfig(u8 fromPause);
  ~WidgetOptionsConfig();
  void InitMenu(u8 fromPause);
  Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
  u8 Tick();
  u32 GetNumber();
};

void selectResMode(u8 mode);
void OptionsConfig_NameEntryClosed(BaseWidget* w);
u8 Options_RenameMenu(BaseWidget* w);
BaseWidget* options_func_Left(BaseWidget* w0,BaseWidget* w1);
BaseWidget* options_func_Right(BaseWidget* w0,BaseWidget* w1);
BaseWidget* options_func_Up(BaseWidget* w0,BaseWidget* w1);
BaseWidget* options_func_Down(BaseWidget* w0,BaseWidget* w1);
BaseWidget* options_func_BButton(BaseWidget* w0,BaseWidget* w1);
BaseWidget* options_func_AButton(BaseWidget* w0,BaseWidget* w1);
BaseWidget* options_func_StartButton(BaseWidget* w0,BaseWidget* w1);

extern u32 gOptionsMenuContPak;
