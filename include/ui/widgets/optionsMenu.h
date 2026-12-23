// The options menu and its settings screen.
// Code: src/ui/menus/options/OptionsMenu.cpp, src/ui/menus/options/OptionsConfigControl.cpp, src/ui/menus/options/OptionsControl.cpp, src/ui/menus/options/OptionsConfig.cpp

#pragma once
#include "ui/widgets/ShadowText.h"

#include "ui/widgets/Utilities.h"
#include <string>
#include <vector>
class InputMenu;


struct WidgetOptionsSubstruct {
    WidgetScrollMenu *ScrollMenu;
    BaseWidget *theatreMenu;
    class WidgetOptionsConfig *optionsConfig;
    BaseWidget *contPakWidget;
    BaseWidget *page;      // the page shown (fading in)
    BaseWidget *oldPage;   // the page before it (fading out)
    u8 selected;
    BaseWidget *portArrow = nullptr;   // PORT (U46d): the list page's arrow to the right (the pause menu's: the mouse's)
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
    void ContPakLoad(bool autosaves = false);   // PORT (O2): the Autosaves page is the Load page over the autosaves' pak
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
#define OptionN_Autosaves 9998   // PORT (O2): the Autosaves page (the Load page over the autosaves' pak)
#define OptionN_Quit 9997        // PORT (S9): Quit Game (asks first: port/quit.h)

// PORT (stage I4): the "Menu"-style text title (OptionsConfig.cpp), shared with the Autosaves page (O2): `parts` is
// OPTIONS_TITLE_PARTS widgets, linked to `page`; parts[0] is the one to measure. (2026-12-12) When a mod has a
// picture for the heading (port/mods.h), parts[0] is that picture and the rest are NULL.
void OptionsTitleMake(BaseWidget* page, BaseWidget** parts, const char* text, float scale, u8 alpha);
void OptionsTitlePlace(BaseWidget** parts, s16 x, s16 y);
void OptionsTitleFree(BaseWidget* page, BaseWidget** parts);

BaseWidget* WidgetOptions_Left(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_Right(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_Up(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_CLeft(BaseWidget* w0,BaseWidget* w1);    // PORT (stage I3)
BaseWidget* WidgetOptions_CRight(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_CUp(BaseWidget* w0,BaseWidget* w1);       // PORT (Q65)
BaseWidget* WidgetOptions_Down(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_BButton(BaseWidget* w0,BaseWidget* w1);
BaseWidget* PauseMenuSelectCallback(BaseWidget* w0,BaseWidget* w1);
BaseWidget* WidgetOptions_StartButton(BaseWidget* w0,BaseWidget* w1);


// PORT (stage I3): the options page is a page per group (Audio, Graphics, Controls, Game), C-left/right switching the
// group; each group's lines come from a table in OptionsConfig.cpp. The page keeps the game's look: the title
// picture, the group's header (with arrows) and its lines below; the highlighted line pulses.
// The menus' accent (the options page's group arrows, rule and help line; the save pages' "More Files" arrow, N10c):
// the header outline's purple, lighter (K3 follow-up, Jeremy: the gold looked wrong there). One place to tune.
#define OPTIONS_ACCENT 175, 130, 240
#define OPTIONS_ACCENT_DARK 110, 60, 170   // the same purple, darker, for text on the parchment (the save pages, N10d)
#define OPTIONS_MAX_LINES 24       // the lines a group may have (the Controls group has 22; OptionsConfig.cpp checks it)
#define OPTIONS_ROWS 11            // the lines shown at once; the rest scroll (stage I4; 8 until Jeremy, 2026-10-30)
#define OPTIONS_LEFT 48            // the page's left edge (the lines 16 further in; the header centred); was 72 / 88
#define OPTIONS_HELP_X (OPTIONS_LEFT - 8)      // the help line's left (at the page's foot)
#define OPTIONS_HELP_X1 (SCREEN_WIDTH - 8)     // its right: the text is cut there (272 pixels of line; B92)
// PORT (B92): every help line the options pages can show (each group's lines, the bind lines', the listening line,
// each enhancement's for every setting, the title-only line), for the data check's measure against the page
std::vector<std::string> Options_HelpLines();
enum OptionsLineKind : u8 { OptionsLine_Slider, OptionsLine_Toggle, OptionsLine_Action, OptionsLine_Bind,
                            OptionsLine_Enhance };   // (stage L0: an enhancement, `action` its row in port/enhance.h)
enum OptionsAction : u8 { Options_RenameAction = 1, Options_DefaultsAction, Options_BeginAction };   // (N10: the new-game page's "BEGIN")
// N10 (Q20): the pages that show a group. The title's Options page (the global settings), the pause menu's (all), and
// the "FOR THIS GAME" page after a new game's name (the enhancements only, with BEGIN).
enum OptionsWhere : u8 { OptionsWhere_Title = 1, OptionsWhere_Pause = 2, OptionsWhere_NewGame = 4 };
enum OptionsPage : u8 { OptionsPage_Title = 0, OptionsPage_Pause = 1, OptionsPage_NewGame = 2 };   // WidgetOptionsConfig's argument
struct OptionsLineDef {
    OptionsLineKind kind;
    const char* (*text)();      // the line's text (a toggle's shows its value)
    void (*flip)();             // a toggle: Left or Right
    float* volume;              // a slider: the volume it sets
    u8 action;                  // an action: Options_RenameAction, Options_DefaultsAction; a bind: the pad action;
                                // an enhancement: its row (stage L0)
    const char* help;           // a line about it, shown at the page's foot while selected (stage I4)
};
struct OptionsGroupDef {
    const char* (*name)();      // the header
    const OptionsLineDef* lines;
    u8 count;
    u8 where;                   // OptionsWhere bits: the pages that show it (N10; was pauseOnly)
};
struct OptionsConfigSubstruct{
BaseWidget* GroupTitle;    // the group's header (was the Audio header; the title screen's box follows it)
WidgetBorg8* arrowL;
WidgetBorg8* arrowR;
WidgetClipText* optionTitles[OPTIONS_MAX_LINES];   // the shown group's lines
WidgetClipText* HelpText;      // the selected line's help, at the page's foot (stage I4): plain, in the title's gold
// PORT (stage I4): the title style of the game's "Menu" picture, imitated with the font: a purple outline (the text
// drawn eight times around itself), gold on the top half of the letters, bronze on the bottom (the widgets clip
// vertically). parts[0] is the gold half (the one the page lays out and measures); the others follow it.
#define OPTIONS_TITLE_PARTS 10
BaseWidget* TitleParts[OPTIONS_TITLE_PARTS];
WidgetBorg8* TitleImage;       // (NULL since I4: the group's header is the page's title; the "Options" picture went)
u8 selected;                   // the line, within the group
u8 group;                      // the group shown (an index into the groups the page offers)
u8 groupCount;
u8 lineCount;
u8 firstRow;                   // the first line shown (the rows scroll with the selection, stage I4)
u8 listening;                  // a bind line is listening for a press (stage I4)
u8 fromTitle;                  // (the title's Options page, or the new-game page: the new-game choices, N10)
u8 newGame;                    // N10: the "FOR THIS GAME" page (BEGIN closes it)
s16 boxBottom;                 // the last line's bottom (the title screen's shadow box)
s16 headerY;                   // the header's y (the page's title, stage I4)
InputMenu* nameEntry;
u8 renameOpen;
u8 red0,green0,blue0,alpha0;
u8 red1,green1,blue1;
u8 alpha1;     // the highlight colour pulses between (red0..alpha0) and (red1..alpha1)
u8 blendStep;  // current step, 0..blendSteps
s8 blendDir;   // +1 or -1
u8 blendSteps; // steps from one colour to the other
WidgetClipText* AllHint;       // PORT (Q65): the enhancement pages' ALL switch: "<C-up>: ALL ON" above the rule (NULL elsewhere)
};
const OptionsGroupDef* OptionsConfig_Group(const OptionsConfigSubstruct* sub);   // the group shown
bool OptionsConfig_SliderSelected(const OptionsConfigSubstruct* sub);           // the selected line is a slider
void OptionsConfig_RefreshAllHint(OptionsConfigSubstruct* sub);                 // PORT (Q65): the ALL line's text again

//the sound/resolution/Character Rename menu
class WidgetOptionsConfig : public WidgetMenu{
  public:
  WidgetBorg8* SFXSlider;
  WidgetBorg8* BGMSlider;
  WidgetOptionsConfig(u8 page);   // OptionsPage_* (N10)
  ~WidgetOptionsConfig();
  void InitMenu(u8 page);
  void ShowGroup(u8 group);   // PORT (stage I3): build the group's header and lines
  void LayoutRows();          // PORT (stage I4): place the shown rows (the selection scrolls them)
  void RefreshLine(u8 line);  // PORT (stage I4): a line's text again (a binding changed)
  void RefreshHelp();         // PORT (stage I4): the selected line's help
  void PortMouseSelect(u8 line);   // PORT (U45): the mouse points at a line (as Up / Down to it)
  u16 PortMouseButton(u8 line);    // PORT (U45): the button a click on it presses (A; Right for a toggle or slider)
  void PortMouseSlider(u8 line, float value);   // PORT (U46a): a volume line set by the mouse (0 to 1)
  void PortMouseArrowHover(s8 side);   // PORT (U45c): the page arrow the pointer is on (-1, +1; 0 none) in the highlight colour
  s8 portArrowHover = 0;
  void PortMouseAllHover(bool lit);    // PORT (Q65): the ALL line under the pointer in the highlight colour
  u8 portAllHover = 0;
  Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
  u8 Tick();
  u32 GetNumber();
};

void selectResMode(u8 mode);
BaseWidget* options_func_CLeft(BaseWidget* w0, BaseWidget* w1);    // PORT (stage I3): the group before
BaseWidget* options_func_CRight(BaseWidget* w0, BaseWidget* w1);   // PORT (stage I3): the group after
BaseWidget* options_func_CUp(BaseWidget* w0, BaseWidget* w1);      // PORT (Q65): the enhancement pages' ALL switch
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
