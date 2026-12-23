// =============================================================================
// UI menus: WidgetOptionsConfig, the "Options" screen
//
// The settings screen of the options menu: sound effect and music volume
// (with slider bars), the screen resolution and, from the pause menu, renaming
// the hero. The highlighted line pulses between two colours. The menu and the
// name entry box fade in and out (60 alpha a frame). Its button functions
// (options_func_*) are in another file.
//
// Used by: the options menu (title screen and pause menu).
//
// ROM: 0x41C80-0x42BD0 (Rev 1); yaml name "unk_41c80" (the debug build's
//   WidgetOptionsConfig)
// =============================================================================
// BUILD: unk_41c80 41c80

#include "globals.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/InputMenu.h"
#include "ui/widgets/Utilities.h"
#include "engine/graphics.h"
#include "engine/Controller.h"
#include "port/image2d.h"   // PORT (stage G): the 2D filter line
#include "port/inv_sections.h"   // (U98)
#include "port/picture.h"   // PORT (stage H): the picture line (in place of the resolution)

#include "port/sprint.h"    // PORT (stage I3): the sprint line
#include "port/pad.h"       // PORT (stage I4): the bindings
#include "port/enhance.h"   // PORT (stage L0): the enhancements
#include "port/volume.h"    // PORT: MASTER, AMBIENCE
#include "port/music_new.h"   // PORT: MUSIC NEW / ORIGINAL
#include "port/mouse_menu.h"   // PORT (U45): the mouse in menus
#include "port/button_icons.h"   // PORT (U50, Q61): BUTTON ICONS
#include "port/old_pads.h"   // PORT (U87, Q84): OLD CONTROLLERS
#include <algorithm>
#include <array>
#include <utility>
#include <cstdio>
#include "audio/SFX.h"
#include "port/mods.h"   // PORT: a mod's picture of a heading

// PORT (stage I3): the groups and their lines. The texts are the game's strings where it has them (upper case, as
// its font shows them); the port's lines carry their value in the text (ChangeWidgetText refreshes it).
static const char* OptionsText_Audio() { return gGlobals.CommonStrings[0xA3]; }
static const char* OptionsText_Sound() { return "SFX"; }   // (the game's text says SOUND for the effects; Jeremy: SFX)
static const char* OptionsText_Master() { return "MASTER"; }       // (port/volume.h)
static const char* OptionsText_Ambience() { return "AMBIENCE"; }
static const char* OptionsText_Music() { return gGlobals.CommonStrings[0xA5]; }
static const char* OptionsText_Graphics() { return gGlobals.CommonStrings[0xA6]; }
static const char* OptionsText_Game() { return gGlobals.CommonStrings[0xAA]; }
static const char* OptionsText_Rename() { return gGlobals.CommonStrings[0xAB]; }
static const char* OptionsText_Controls() { return "CONTROLS"; }
static const OptionsLineDef kAudioLines[] = {
    { OptionsLine_Slider, OptionsText_Master, NULL, &gAmannVolMaster, 0, "EVERY SOUND'S VOLUME" },
    { OptionsLine_Slider, OptionsText_Music, NULL, &gGlobals.VolBGM, 0, "THE MUSIC'S VOLUME" },
    { OptionsLine_Slider, OptionsText_Sound, NULL, &gGlobals.VolSFX, 0, "THE SOUND EFFECTS' VOLUME" },
    { OptionsLine_Slider, OptionsText_Ambience, NULL, &gAmannVolAmbience, 0, "BACKGROUND SOUNDS: WATER, WIND" },
#if PORT_MUSIC_NEW_SHOWN   // (hidden while the songs are placed by hand: port/music_new.h)
    { OptionsLine_Toggle, Port_MusicOptionText, Port_MusicOptionFlip, NULL, 0, "NEW SONGS FROM THE MUSIC FOLDER" },   // (2026-12-14)
#endif
};
static const char* OptionsText_Bind();   // (below)
static const OptionsLineDef kGraphicsLines[] = {
    { OptionsLine_Toggle, Port_Image2DOptionText, Port_Image2DOptionFlip, NULL, 0, "UPSCALED 4X, CRISP PIXELS, N64 BLUR" },
    { OptionsLine_Enhance, OptionsText_Bind, NULL, NULL, PORT_ENH_DRAW_DISTANCE, NULL },   // PORT (N1): a table row shown here (its text and help from the table)
};
static const char* OptionsText_Defaults() { return "DEFAULTS"; }
static const char* OptionsText_Bind() { return ""; }   // (a bind line's text is made in ShowGroup: action and binding)
static const OptionsLineDef kControlsLines[] = {
    { OptionsLine_Toggle, Port_RunSpeedOptionText, Port_RunSpeedOptionFlip, NULL, 0, "FASTER THAN ORIGINAL" },   // (U96; U97, Jeremy's report 2026-12-02-172302)
    { OptionsLine_Toggle, Port_SprintOptionText, Port_SprintOptionFlip, NULL, 0, "THE SPRINT BUTTON: FASTER STILL" },
    { OptionsLine_Toggle, Port_MouseMenuOptionText, Port_MouseMenuOptionFlip, NULL, 0, "SHOW THE MOUSE IN MENUS WITH A PAD ON" },   // (U45, Q48)
    { OptionsLine_Toggle, Port_ButtonIconsOptionText, Port_ButtonIconsOptionFlip, NULL, 0, "N64 ICONS, OR THE BUTTONS YOU PRESS" },   // (U50, Q61)
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 0, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 1, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 2, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 3, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 4, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 5, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 6, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 7, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 8, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 9, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 10, NULL }, { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 11, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 12, NULL }, { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 13, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 14, NULL },
    { OptionsLine_Action, OptionsText_Defaults, NULL, NULL, Options_DefaultsAction, "THE PAD AND THE KEYS AS SHIPPED" },
    { OptionsLine_Toggle, Port_OldPadsOptionText, Port_OldPadsOptionFlip, NULL, 0, "OLD USB AND N64 PADS. TAKES A RESTART" },   // (U87, Q84)
    { OptionsLine_Toggle, Port_InvSectionsOptionText, Port_InvSectionsOptionFlip, NULL, 0, "WEAPONS, ARMOR, ITEMS, KEY ITEMS" },   // (U98, Q89)
};
// (a line past the page's limit would never be shown: the last two, OLD CONTROLLERS and INVENTORY, once weren't)
static_assert(sizeof(kControlsLines) / sizeof(kControlsLines[0]) <= OPTIONS_MAX_LINES, "the Controls page has more lines than a page shows");
// What each action does (the bind lines' help), by pad action (port/pad.h's order).
static const char* const kBindHelp[PORT_PAD_ACTIONS] = {
    "CONFIRM. TALK. ATTACK",            "BACK. CANCEL",                     "SNEAK (HOLD). IN COMBAT: END TURN",
    "THE PAUSE MENU",                   "MENUS: THE PAGE BEFORE",           "NEXT PAGE. HOLD: TURN THE CAMERA",
    "APPRAISE. IN COMBAT: ITEMS (HOLD)", "DETAILS (HOLD). COMBAT: SKILLS",  "THE MEMBER OR GROUP BEFORE",
    "THE NEXT MEMBER OR GROUP",         "MENUS: UP",                        "MENUS: DOWN",
    "MENUS: LEFT",                      "MENUS: RIGHT",                     "SPRINT. PRESS AGAIN TO STOP",
};
static const char* OptionsHelpFor(const OptionsLineDef* line, bool listening) {
    if (listening) return "PRESS A BUTTON. VIEW / ESC: CANCEL";
    if (line->kind == OptionsLine_Bind) return line->action < PORT_PAD_ACTIONS ? kBindHelp[line->action] : "";
    return line->help ? line->help : "";
}
// A bind line's text: "A: SOUTH / X", or "A: PRESS A BUTTON" while listening.
static char sBindLineText[96];
static const char* OptionsBindText(const OptionsLineDef* line, bool listening) {
    snprintf(sBindLineText, sizeof(sBindLineText), "%s: %s", Port_PadActionName(line->action),
             listening ? "PRESS A BUTTON" : Port_PadActionBinding(line->action));
    return sBindLineText;
}
// PORT (stage L0): the enhancements, a line for each row of port/enhance.h's table (its text and help come from the
// table, by the row in `action`). Q46 (2026-11-16, Jeremy's pick): in three pages flipped with C-left / C-right, as
// the Options groups are, so each fits without scrolling: BATTLE, RULES, HELPERS, on the pause menu (this game's) and
// on the new-game page (with BEGIN on each; Start begins from any line). A new row must be put on one of the pages:
// the static_assert below counts them.
// (U65, Q73, Jeremy: "Not sure why we need the 'This game' in the headers?": the left arrow went under the roll; each
// page is only ever the pause menu's (this game) or the new game's)
static const char* OptionsText_PageBattle() { return "BATTLE"; }
static const char* OptionsText_PageRules() { return "RULES"; }
static const char* OptionsText_PageHelpers() { return "HELPERS"; }
static const char* OptionsText_Begin() { return "< BEGIN <"; }   // (U65, Q72: a skull either side, the font's '<')
// PORT (Jeremy, 2026-12-12): BEGIN and the ALL line in a soft purple (the titles' glow, lighter), at the lines' size,
// so they stand out but fit (copper at first); the
// skulls stay white (two white copies of the line over it, each clipped to its skull). The page's: InitMenu forgets
// them, ShowGroup makes them again (they're linked to the page, which frees them with itself).
#define OPTIONS_SOFT_PURPLE 186, 152, 230
static s8 sBeginLine = -1;
static WidgetClipText* sSkulls[2] = { NULL, NULL };
static constexpr u8 kPageBattle[] = { PORT_ENH_ENEMY_TURNS, PORT_ENH_BATTLE_FADES, PORT_ENH_BATTLE_TEXT,
                                      PORT_ENH_AIM_INFO, PORT_ENH_TURN_ORDER, PORT_ENH_BATTLE_INFO,
                                      PORT_ENH_SPELL_DETAILS, PORT_ENH_MOVE_EDGE };
static constexpr u8 kPageRules[] = { PORT_ENH_REVIVAL, PORT_ENH_ALARON_FALL, PORT_ENH_SAPPHIRE_GEM,
                                     PORT_ENH_POTION_PRICES, PORT_ENH_THIEF_HIT, PORT_ENH_RANGER_HARVEST };
static constexpr u8 kPageHelpers[] = { PORT_ENH_QUEST_GUIDE, PORT_ENH_GEAR_COMPARE, PORT_ENH_CART_TRAVEL,
                                       PORT_ENH_PRICE_DETAILS, PORT_ENH_STAMINA_COSTS, PORT_ENH_SKILL_DETAILS,
                                       PORT_ENH_CUTSCENE_SPEED,
                                       PORT_ENH_NO_RETURN };
// every row before the Graphics ones on exactly one page
static constexpr bool OptionsPagesCoverRows() {
    for (u8 row = 0; row < PORT_ENH_FIRST_GRAPHICS; row++) {
        int seen = 0;
        for (u8 r : kPageBattle) seen += r == row;
        for (u8 r : kPageRules) seen += r == row;
        for (u8 r : kPageHelpers) seen += r == row;
        if (seen != 1) return false;
    }
    return std::size(kPageBattle) + std::size(kPageRules) + std::size(kPageHelpers) == PORT_ENH_FIRST_GRAPHICS;
}
static_assert(OptionsPagesCoverRows(), "every enhancement row (before the Graphics ones) must be on exactly one page");
static_assert(std::size(kPageHelpers) + 1 <= OPTIONS_ROWS, "a page (with BEGIN) must fit without scrolling");
template <size_t N, size_t... I>
static constexpr std::array<OptionsLineDef, N> OptionsPageLines(const u8 (&rows)[N], std::index_sequence<I...>) {
    return {{ { OptionsLine_Enhance, OptionsText_Bind, NULL, NULL, rows[I], NULL }... }};
}
template <size_t N, size_t... I>
static constexpr std::array<OptionsLineDef, N + 1> OptionsPageLinesBegin(const u8 (&rows)[N], std::index_sequence<I...>) {
    return {{ { OptionsLine_Enhance, OptionsText_Bind, NULL, NULL, rows[I], NULL }...,
              { OptionsLine_Action, OptionsText_Begin, NULL, NULL, Options_BeginAction, "A OR START: BEGIN. B: THE NAME" } }};
}
#define OPTIONS_PAGE(rows) OptionsPageLines(rows, std::make_index_sequence<std::size(rows)>())
#define OPTIONS_PAGE_BEGIN(rows) OptionsPageLinesBegin(rows, std::make_index_sequence<std::size(rows)>())
static constexpr auto kBattleLines = OPTIONS_PAGE(kPageBattle);
static constexpr auto kRulesLines = OPTIONS_PAGE(kPageRules);
static constexpr auto kHelpersLines = OPTIONS_PAGE(kPageHelpers);
static constexpr auto kBattleLinesNew = OPTIONS_PAGE_BEGIN(kPageBattle);
static constexpr auto kRulesLinesNew = OPTIONS_PAGE_BEGIN(kPageRules);
static constexpr auto kHelpersLinesNew = OPTIONS_PAGE_BEGIN(kPageHelpers);
// A line's text: a bind's or an enhancement's is made from its row, the others' by their function.
static const char* OptionsLineText(const OptionsLineDef* line, bool listening, bool newGame) {
    if (line->kind == OptionsLine_Bind) return OptionsBindText(line, listening);
    if (line->kind == OptionsLine_Enhance) return Port_EnhanceOptionText(line->action, newGame);   // (N10: the title's page shows the new-game choices)
    return line->text();
}
static const OptionsLineDef kGameLines[] = {
    { OptionsLine_Action, OptionsText_Rename, NULL, NULL, Options_RenameAction, "A NEW NAME FOR THE HERO" },
};
static const OptionsGroupDef kGroups[] = {   // (N10: `where` says which pages show a group)
    // (Q46: the counts from the arrays themselves: a hand-written 3 outlived the Picture line and read past the end)
    { OptionsText_Audio, kAudioLines, (u8)std::size(kAudioLines), OptionsWhere_Title | OptionsWhere_Pause },
    { OptionsText_Graphics, kGraphicsLines, (u8)std::size(kGraphicsLines), OptionsWhere_Title | OptionsWhere_Pause },
    { OptionsText_Controls, kControlsLines, (u8)std::size(kControlsLines), OptionsWhere_Title | OptionsWhere_Pause },
    { OptionsText_PageBattle, kBattleLines.data(), (u8)kBattleLines.size(), OptionsWhere_Pause },
    { OptionsText_PageRules, kRulesLines.data(), (u8)kRulesLines.size(), OptionsWhere_Pause },
    { OptionsText_PageHelpers, kHelpersLines.data(), (u8)kHelpersLines.size(), OptionsWhere_Pause },
    { OptionsText_PageBattle, kBattleLinesNew.data(), (u8)kBattleLinesNew.size(), OptionsWhere_NewGame },
    { OptionsText_PageRules, kRulesLinesNew.data(), (u8)kRulesLinesNew.size(), OptionsWhere_NewGame },
    { OptionsText_PageHelpers, kHelpersLinesNew.data(), (u8)kHelpersLinesNew.size(), OptionsWhere_NewGame },
    { OptionsText_Game, kGameLines, (u8)std::size(kGameLines), OptionsWhere_Pause },
};
#define OPTIONS_GROUPS ((u8)(sizeof(kGroups) / sizeof(kGroups[0])))

// PORT (B92, the art audit's pick 4): every help line the pages can show, each once, for the data check
// (port/check_borg.cpp CheckHelpLines measures them in pixels against OPTIONS_HELP_X..OPTIONS_HELP_X1).
std::vector<std::string> Options_HelpLines() {
    std::vector<std::string> out;
    auto add = [&](const char* text) {
        if (text && *text && std::find(out.begin(), out.end(), text) == out.end()) out.push_back(text);
    };
    for (const OptionsGroupDef& g : kGroups)
        for (u8 i = 0; i < g.count; i++) {
            const OptionsLineDef* line = &g.lines[i];
            if (line->kind == OptionsLine_Enhance) {   // (each setting's help, and from the pause menu the title-only line)
                const PortEnhanceDef* row = Port_EnhanceDef(line->action);
                for (u8 k = 0; row && k < row->settings && k < PORT_ENH_MAX_SETTINGS; k++) add(row->help[k]);
                add(Port_EnhanceOptionHelp(line->action, true));
            } else {
                add(OptionsHelpFor(line, false));
            }
        }
    add(OptionsHelpFor(&kControlsLines[0], true));   // (a bind line listening for its button: the same text for any line)
    for (int i = 0; Port_EnhanceAllHintText(i); i++) add(Port_EnhanceAllHintText(i));   // (Q65: the ALL line, measured the same)
    return out;
}
#define OPTIONS_HELP_Y 222   // the help line's y: a gap under the last row (OPTIONS_ROWS)
// The group arrows: in the page's line colour since U57 (Jeremy, 2026-11-26), white on the title's dark panel, brown
// on the parchment; the rule and the help line too since U54 (they were the accent, OPTIONS_ACCENT in optionsMenu.h).
// PORT (Q58): on the pause menu's parchment the group arrows are the darker purple (OPTIONS_ACCENT_DARK: the light one
// measured 1.0:1 over the blotches), lit under the pointer in the title's gold (as the calendar's arrow); from the
// title, on the dark panel, the light purple, lit in the chosen line's gold (U45c)
static void OptionsArrowColor(OptionsConfigSubstruct* sub, WidgetBorg8* arrow, bool lit) {
    if (!arrow) return;
    if (sub->fromTitle) {
        if (lit) arrow->SetColor(sub->red1, sub->green1, sub->blue1, sub->alpha0);
        else arrow->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);   // (U57: the lines' colour, was OPTIONS_ACCENT)
    } else {
        if (lit) arrow->SetColor(255, 225, 150, sub->alpha0);
        else arrow->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);   // (U57: the lines' colour, was OPTIONS_ACCENT_DARK)
    }
}

// The title style (optionsMenu.h): make the parts for `text` at `scale`; parts[0] is the gold top half. Linked to
// the page in drawing order: the outline first, then the two halves.
void OptionsTitleMake(BaseWidget* page, BaseWidget** parts, const char* text, float scale, u8 alpha) {
    s32 picture = Port_ModHeadingPicture(text);   // (2026-12-12: a mod's picture of it, as MENU's: port/mods.h)
    if (picture >= 0) {
        parts[0] = WidgetB8(picture);
        parts[0]->SetColor(255, 255, 255, alpha);
        for (int i = 1; i < OPTIONS_TITLE_PARTS; i++) parts[i] = NULL;
        page->Link(parts[0]);
        return;
    }
    for (int i = 0; i < OPTIONS_TITLE_PARTS; i++) {
        WidgetClipText* t = WClipTXTSafe((char*)text);
        ((WidgetSubstruct_ClipText*)t->substruct)->scale.x = scale;
        ((WidgetSubstruct_ClipText*)t->substruct)->scale.y = scale;
        t->boundX1 = SCREEN_WIDTH;
        parts[i] = t;
    }
    for (int i = 2; i < OPTIONS_TITLE_PARTS; i++) {   // the outline: purple
        parts[i]->SetColor(110, 60, 190, alpha);
        page->Link(parts[i]);
    }
    parts[1]->SetColor(140, 80, 30, alpha);    // the bottom half: bronze
    parts[0]->SetColor(255, 225, 150, alpha);  // the top half: gold
    page->Link(parts[1]);
    page->Link(parts[0]);
}
// Place the parts at (x, y): the outline around, the halves split at the letters' middle.
void OptionsTitlePlace(BaseWidget** parts, s16 x, s16 y) {
    static const s8 kOutline[8][2] = { {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1} };
    if (!parts[1]) {   // (a mod's picture)
        parts[0]->SetCoords(x, y);
        return;
    }
    s16 h = parts[0]->GetHeight();
    s16 mid = y + h / 2;
    for (int i = 0; i < OPTIONS_TITLE_PARTS; i++) {
        s16 dx = i >= 2 ? kOutline[i - 2][0] : 0, dy = i >= 2 ? kOutline[i - 2][1] : 0;
        parts[i]->SetCoords(x + dx, y + dy);
        parts[i]->boundY0 = i == 1 ? mid : (s16)(y - 2);
        parts[i]->boundY1 = i == 0 ? mid : (s16)(y + h + 2);
    }
}
void OptionsTitleFree(BaseWidget* page, BaseWidget** parts) {
    for (int i = 0; i < OPTIONS_TITLE_PARTS; i++) {
        if (!parts[i]) continue;
        page->Unlink(parts[i]);
        delete parts[i];
        parts[i] = NULL;
    }
}

// The groups the page offers (by its `where`, N10: the title's Options page the global groups, the pause menu's all,
// the new-game page FOR THIS GAME), by index.
static u8 OptionsWhereOf(const OptionsConfigSubstruct* sub) {
    return sub->newGame ? OptionsWhere_NewGame : sub->fromTitle ? OptionsWhere_Title : OptionsWhere_Pause;
}
static const OptionsGroupDef* OptionsGroupAt(const OptionsConfigSubstruct* sub, u8 index) {
    u8 n = 0;
    u8 where = OptionsWhereOf(sub);
    for (u8 g = 0; g < OPTIONS_GROUPS; g++) {
        if (!(kGroups[g].where & where)) continue;
        if (n == index) return &kGroups[g];
        n++;
    }
    return &kGroups[0];
}
const OptionsGroupDef* OptionsConfig_Group(const OptionsConfigSubstruct* sub) {
    return OptionsGroupAt(sub, sub->group);
}
bool OptionsConfig_SliderSelected(const OptionsConfigSubstruct* sub) {
    const OptionsGroupDef* g = OptionsConfig_Group(sub);
    return sub->selected < g->count && g->lines[sub->selected].kind == OptionsLine_Slider;
}

// Make the screen (`page`: OptionsPage_Title, OptionsPage_Pause (its colours and the rename line) or, N10,
// OptionsPage_NewGame: the "FOR THIS GAME" page after a new game's name).
WidgetOptionsConfig::WidgetOptionsConfig(u8 page) : WidgetMenu() {
    InitMenu(page);
}

// Delete the name entry box, the sliders and the menu.
WidgetOptionsConfig::~WidgetOptionsConfig() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (sub->nameEntry) {
        delete sub->nameEntry;
        sub->nameEntry = NULL;
    }
    delete sub;
    substruct = NULL;
    Port_VolumeSaveIfChanged();   // PORT: MASTER and AMBIENCE kept for every save (port/volume.h)
    if (SFXSlider) {
        delete SFXSlider;
        SFXSlider = NULL;
    }
    if (BGMSlider) {
        delete BGMSlider;
        BGMSlider = NULL;
    }
}

// Build the screen: the title picture, then the first group (PORT, stage I3: a
// page per group; the game laid its three sections out in one column).
void WidgetOptionsConfig::InitMenu(u8 page) {
    OptionsConfigSubstruct* sub = new OptionsConfigSubstruct;
    bool fromTitle = page != OptionsPage_Pause;
    u8 where = page == OptionsPage_Pause ? OptionsWhere_Pause : page == OptionsPage_NewGame ? OptionsWhere_NewGame : OptionsWhere_Title;
    substruct = sub;
    // written this way to match the original: alpha1 = 0 set inside each branch
    if (fromTitle) {   // light grey
        sub->red1 = 225;
        sub->red0 = 225;
        col.R = 225;
        sub->green1 = 225;
        sub->green0 = 225;
        col.G = 225;
        sub->blue1 = 225;
        sub->blue0 = 225;
        col.B = 225;
        sub->alpha0 = 255;
        sub->alpha1 = 0;
        // PORT (Q47): the highlight pulsed to see-through (alpha1 0), so the chosen line read faintest on the page, as if
        // disabled: it pulses to the page title's gold instead, fully drawn
        sub->red1 = 255;
        sub->green1 = 225;
        sub->blue1 = 150;
        sub->alpha1 = 255;
    }
    else {   // the pause menu's red and brown
        sub->red0 = 130;
        col.R = 130;
        sub->green0 = 80;
        col.G = 80;
        sub->blue0 = 80;
        col.B = 80;
        // PORT (Q58, the art audit's pick 3): the lines in the scroll lists' brown (COLOR_BROWN2), not the game's red
        // (RED1 measured 2.3:1 over the parchment's blotches, BROWN2 4.7:1): the pair every scroll list uses since Q47
        sub->red0 = 68;
        col.R = 68;
        sub->green0 = 42;
        col.G = 42;
        sub->blue0 = 34;
        col.B = 34;
        // PORT (U61, Jeremy 2026-11-27: "it should be the same color on the character menu screen"): back to the party
        // page's list colour (COLOR_RED1, the game's own for these lines), over Q58's darker brown
        sub->red0 = 130;
        col.R = 130;
        sub->green0 = 80;
        col.G = 80;
        sub->blue0 = 80;
        col.B = 80;
        sub->red1 = 103;
        sub->green1 = 70;
        sub->blue1 = 60;
        sub->alpha0 = 255;
        sub->alpha1 = 0;
        // PORT (Q47): to the parchment's darker purple (OPTIONS_ACCENT_DARK), fully drawn, not to see-through
        sub->red1 = 110;
        sub->green1 = 60;
        sub->blue1 = 170;
        sub->alpha1 = 255;
    }
    s16 y = 22;   // PORT (stage I4): the page starts higher (was 40, 50 from the title) and reaches wider: Controls
    sub->blendStep = 0;
    sub->blendDir = 1;
    sub->blendSteps = 20;
    if (fromTitle) y = 28;
    sub->selected = 0;
    sub->nameEntry = NULL;
    sub->renameOpen = 0;
    sub->fromTitle = fromTitle;
    sub->newGame = page == OptionsPage_NewGame;
    sub->group = 0;
    sub->groupCount = 0;
    for (u8 g = 0; g < OPTIONS_GROUPS; g++)
        if (kGroups[g].where & where) sub->groupCount++;
    sub->lineCount = 0;
    sub->firstRow = 0;
    sub->listening = 0;
    sub->GroupTitle = NULL;
    sub->HelpText = NULL;
    sub->AllHint = NULL;   // PORT (Q65)
    for (int i = 0; i < OPTIONS_TITLE_PARTS; i++) sub->TitleParts[i] = NULL;
    sub->arrowL = sub->arrowR = NULL;
    for (u8 i = 0; i < OPTIONS_MAX_LINES; i++) sub->optionTitles[i] = NULL;
    sub->TitleImage = NULL;   // (stage I4: the group's header is the page's title: "Options" was said by the entry)
    sub->headerY = y;
    SFXSlider = WidgetB8(BORG8_Spacer);
    BGMSlider = WidgetB8(BORG8_Spacer);
    BGMSlider->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    SFXSlider->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    LeftButtonFunc = options_func_Left;
    RightButtonFunc = options_func_Right;
    UpButtonFunc = options_func_Up;
    DownButtonFunc = options_func_Down;
    AButtonFunc = options_func_AButton;
    BButtonFunc = options_func_BButton;
    StartButtonFunc = options_func_StartButton;
    CLeftButtonFunc = options_func_CLeft;
    CRightButtonFunc = options_func_CRight;
    CUpButtonFunc = options_func_CUp;   // PORT (Q65): the ALL switch (on the enhancement pages only)
    if (fromTitle) {   // (stage I4: on the title screen L and R page the groups too, as they page the pause menu in game)
        LButtonFunc = options_func_CLeft;
        RButtonFunc = options_func_CRight;
    }
    sBeginLine = -1;   // PORT (2026-12-12): another page's were freed with it
    sSkulls[0] = sSkulls[1] = NULL;
    ShowGroup(0);
    Controller::GetDelay(0);
}

// Show a group: its header (with the arrows to the groups beside it) and its lines, in place of the last group's.
void WidgetOptionsConfig::ShowGroup(u8 group) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    for (u8 i = 0; i < OPTIONS_MAX_LINES; i++) {
        if (sub->optionTitles[i]) {
            Unlink(sub->optionTitles[i]);
            delete sub->optionTitles[i];
            sub->optionTitles[i] = NULL;
        }
    }
    OptionsTitleFree(this, sub->TitleParts);
    sub->GroupTitle = NULL;
    if (sub->arrowL) { Unlink(sub->arrowL); delete sub->arrowL; sub->arrowL = NULL; }
    portArrowHover = 0;   // PORT (U45c): the new arrows start in the accent (the mouse lights one again)
    if (sub->arrowR) { Unlink(sub->arrowR); delete sub->arrowR; sub->arrowR = NULL; }
    if (sub->AllHint) { Unlink(sub->AllHint); delete sub->AllHint; sub->AllHint = NULL; }   // PORT (Q65)
    portAllHover = 0;
    for (int k = 0; k < 2; k++)   // PORT (2026-12-12): BEGIN's white skulls
        if (sSkulls[k]) { Unlink(sSkulls[k]); delete sSkulls[k]; sSkulls[k] = NULL; }
    sBeginLine = -1;
    sub->group = group < sub->groupCount ? group : 0;
    sub->selected = 0;
    sub->firstRow = 0;
    sub->listening = 0;
    const OptionsGroupDef* def = OptionsConfig_Group(sub);
    s16 y = sub->headerY;
    OptionsTitleMake(this, sub->TitleParts, def->name(), 1.5f, sub->alpha0);   // (stage I4: the page's title, in the "Menu" style)
    sub->GroupTitle = sub->TitleParts[0];
    s16 headerX = SCREEN_CENTERW - sub->GroupTitle->GetWidth() / 2;   // (centred, as the title picture was)
    OptionsTitlePlace(sub->TitleParts, headerX, y);
    // the arrows: the group before and the group after (none at the ends)
    s16 arrowY = y + (sub->GroupTitle->GetHeight() / 2) - 4;
    if (sub->group > 0) {
        sub->arrowL = WidgetB8(BORG8_SliderArrowL);
        sub->arrowL->SetCoords(headerX - sub->arrowL->GetWidth() - 8, arrowY);
        OptionsArrowColor(sub, sub->arrowL, false);
        Link(sub->arrowL);
    }
    if (sub->group + 1 < sub->groupCount) {
        sub->arrowR = WidgetB8(BORG8_SliderArrowR);
        sub->arrowR->SetCoords(headerX + sub->GroupTitle->GetWidth() + 8, arrowY);
        OptionsArrowColor(sub, sub->arrowR, false);
        Link(sub->arrowR);
    }
    y += sub->GroupTitle->GetHeight() + 10;
    sub->lineCount = def->count < OPTIONS_MAX_LINES ? def->count : OPTIONS_MAX_LINES;
    for (u8 i = 0; i < sub->lineCount; i++) {
        const OptionsLineDef* line = &def->lines[i];
        const char* text = OptionsLineText(line, false, sub->fromTitle);   // (N10: from the title = the new-game page)
        sub->optionTitles[i] = WClipTXTSafe((char*)text);
        sub->optionTitles[i]->SetCoords(OPTIONS_LEFT + 16, y);
        sub->optionTitles[i]->boundX1 = SCREEN_WIDTH - 8;   // (a long binding may run to the page's edge)
        sub->optionTitles[i]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
        Link(sub->optionTitles[i]);
        if (line->text == OptionsText_Begin) sBeginLine = (s8)i;
    }
    if (sBeginLine >= 0) {   // PORT (2026-12-12): BEGIN soft purple (Render), its skulls white over it
        sub->optionTitles[sBeginLine]->SetColor(OPTIONS_SOFT_PURPLE, sub->alpha0);
        for (int k = 0; k < 2; k++) {
            sSkulls[k] = WClipTXTSafe((char*)OptionsText_Begin());
            sSkulls[k]->SetColor(225, 225, 225, sub->alpha0);
            Link(sSkulls[k]);
        }
    }
    LayoutRows();
    if (!sub->HelpText) {   // the help line, at the page's foot (made once)
        // (stage I4: plain, not outlined: the outlined version was hard to read, Jeremy; the accent colour since K3)
        sub->HelpText = WClipTXTSafe((char*)"");
        sub->HelpText->SetCoords(OPTIONS_HELP_X, OPTIONS_HELP_Y);
        // (U54, Jeremy 2026-11-26: "the purple kind of breaks the vibe and isn't as readable as white": the lines'
        // own colour, white on the title's dark panel, the scroll lists' brown on the parchment; was OPTIONS_ACCENT)
        sub->HelpText->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
        // (U61, Jeremy 2026-11-27: "the bottom should be white since it is mostly off of the page": in the pause menu the
        // line sits under the parchment's torn edge, so white there too)
        if (!sub->fromTitle) sub->HelpText->SetColor(225, 225, 225, sub->alpha0);
        sub->HelpText->boundX1 = OPTIONS_HELP_X1;   // (B92: every help line is measured against this: the data check)
        Link(sub->HelpText);
    }
    // PORT (Q65, Jeremy 2026-11-26): on BATTLE, RULES and HELPERS, the ALL switch's line above the rule, at the right
    // (what C-UP, or a click on it, does next: port/enhance.h Port_EnhanceAllNext); the pages' rows end well above it
    if (def->name == OptionsText_PageBattle || def->name == OptionsText_PageRules || def->name == OptionsText_PageHelpers) {
        sub->AllHint = WClipTXTSafe((char*)Port_EnhanceAllHint(sub->fromTitle));
        sub->AllHint->boundX1 = SCREEN_WIDTH - 8;
        sub->AllHint->SetColor(OPTIONS_SOFT_PURPLE, sub->alpha0);   // (2026-12-12: soft purple; was the lines' colour, U54)
        Link(sub->AllHint);
        OptionsConfig_RefreshAllHint(sub);
    }
    RefreshHelp();
    Utilities::SetAlpha(this, col.A);
}

// PORT (Q65): the ALL line's text for the rows as they are now, right-aligned to the rule's end
void OptionsConfig_RefreshAllHint(OptionsConfigSubstruct* sub) {
    if (!sub->AllHint) return;
    Utilities::ChangeWidgetText(sub->AllHint, (char*)Port_EnhanceAllHint(sub->fromTitle), true);
    sub->AllHint->SetCoords(SCREEN_WIDTH - 24 - sub->AllHint->GetWidth(), OPTIONS_HELP_Y - 18);
}

// The selected line's help at the page's foot.
void WidgetOptionsConfig::RefreshHelp() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (!sub->HelpText) return;
    const char* help = "";
    if (sub->selected < sub->lineCount) {
        const OptionsLineDef* line = &OptionsConfig_Group(sub)->lines[sub->selected];
        help = line->kind == OptionsLine_Enhance ? Port_EnhanceOptionHelp(line->action, !sub->fromTitle)   // (stage L0)
                                                 : OptionsHelpFor(line, sub->listening);
    }
    Utilities::ChangeWidgetText(sub->HelpText, (char*)help, true);
}

// Place the rows shown (OPTIONS_ROWS from firstRow, which follows the selection); the others go above the screen,
// where the widgets' bounds clip them.
void WidgetOptionsConfig::LayoutRows() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    const OptionsGroupDef* def = OptionsConfig_Group(sub);
    if (sub->selected < sub->firstRow) sub->firstRow = sub->selected;
    if (sub->selected >= sub->firstRow + OPTIONS_ROWS) sub->firstRow = sub->selected - OPTIONS_ROWS + 1;
    s16 y = sub->GroupTitle->posY + sub->GroupTitle->GetHeight() + 10;
    for (u8 i = 0; i < sub->lineCount; i++) {
        bool shown = i >= sub->firstRow && i < sub->firstRow + OPTIONS_ROWS;
        sub->optionTitles[i]->SetCoords(OPTIONS_LEFT + 16, shown ? y : -100);
        if (!shown) continue;
        y += 4 + sub->optionTitles[i]->GetHeight();
        if (def->lines[i].kind == OptionsLine_Slider) y += SFXSlider->GetHeight();
    }
    sub->boxBottom = y;
    if (sBeginLine >= 0 && sBeginLine < sub->lineCount && sSkulls[0] && sSkulls[1]) {   // PORT (2026-12-12)
        WidgetClipText* t = sub->optionTitles[sBeginLine];
        s16 x = t->posX, w = (s16)t->GetWidth();
        s16 left = (s16)Font::GetWidth(gGlobals.scene.font, "<");
        s16 right = (s16)Font::GetWidth(gGlobals.scene.font, "< BEGIN ");
        for (int k = 0; k < 2; k++) {
            sSkulls[k]->SetCoords(x, t->posY);
            sSkulls[k]->boundY0 = t->posY - 2;
            sSkulls[k]->boundY1 = t->posY + t->GetHeight() + 2;
        }
        sSkulls[0]->boundX0 = x - 2;
        sSkulls[0]->boundX1 = x + left + 1;
        sSkulls[1]->boundX0 = x + right;
        sSkulls[1]->boundX1 = x + w + 2;
    }
}

// PORT (U45, Q48): the mouse points at a line: as Up / Down to it (the old line's colour back, the rows, the help)
void WidgetOptionsConfig::PortMouseSelect(u8 line) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (line >= sub->lineCount || line == sub->selected || sub->renameOpen || sub->listening) return;
    if (sub->selected < sub->lineCount) sub->optionTitles[sub->selected]->SetColor(sub->red0, sub->green0, sub->blue0, col.A);
    sub->selected = line;
    LayoutRows();
    RefreshHelp();
}
// PORT (U45c, Jeremy: "make them highlight as well"): the page arrow under the pointer in the chosen line's highlight
// colour (the title's gold, the parchment's darker purple: Q47's), the other in the page's accent
void WidgetOptionsConfig::PortMouseArrowHover(s8 side) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    portArrowHover = side;
    OptionsArrowColor(sub, sub->arrowL, side < 0);
    OptionsArrowColor(sub, sub->arrowR, side > 0);
}
// PORT (Q65): the ALL line lit under the pointer (as the arrows: the chosen line's gold from the title, the light gold
// on the parchment), else the accent (the dark one on the parchment, Jeremy 2026-11-26: easier to read)
void WidgetOptionsConfig::PortMouseAllHover(bool lit) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    portAllHover = lit;
    if (!sub->AllHint) return;
    if (!lit) sub->AllHint->SetColor(OPTIONS_SOFT_PURPLE, col.A);   // (2026-12-12: soft purple)
    else if (sub->fromTitle) sub->AllHint->SetColor(sub->red1, sub->green1, sub->blue1, col.A);
    else sub->AllHint->SetColor(255, 225, 150, col.A);
}

// PORT (U46a): the mouse sets a volume line (a press on its bar, then the drag)
void WidgetOptionsConfig::PortMouseSlider(u8 line, float value) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (line >= sub->lineCount || sub->renameOpen || sub->listening) return;
    const OptionsLineDef* def = &OptionsConfig_Group(sub)->lines[line];
    if (def->kind != OptionsLine_Slider || !def->volume) return;
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    *def->volume = value;
}

// The button a click on the line presses: A (an action, a binding, an enhancement's next setting), Right (a toggle
// flips, a slider steps up)
u16 WidgetOptionsConfig::PortMouseButton(u8 line) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (line >= sub->lineCount) return 0;
    OptionsLineKind kind = OptionsConfig_Group(sub)->lines[line].kind;
    return kind == OptionsLine_Toggle || kind == OptionsLine_Slider ? 0x0100 : 0x8000;
}

// A line's text again (a toggle's value or a binding changed).
void WidgetOptionsConfig::RefreshLine(u8 line) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (line >= sub->lineCount) return;
    const OptionsLineDef* def = &OptionsConfig_Group(sub)->lines[line];
    const char* text = OptionsLineText(def, sub->listening && line == sub->selected, sub->fromTitle);
    Utilities::ChangeWidgetText(sub->optionTitles[line], (char*)text, true);
}

// Draw the name entry box (if open), the volume sliders (a dim bar, then the
// set part in colour), the pulsing highlight, and the lines.
Gfx* WidgetOptionsConfig::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    // PORT (U45, Q48): the shown lines and the page arrows are the mouse's (modal: the page is the only menu then);
    // not while a name is typed or a binding listens
    Port_MouseModalBegin();
    if ((sub->renameOpen || sub->listening) && portArrowHover) PortMouseArrowHover(0);
    if (!sub->renameOpen && !sub->listening) {
        for (u8 i = 0; i < sub->lineCount; i++) {
            WidgetClipText* t = sub->optionTitles[i];
            if (!t || t->posY < 0) continue;   // (a row scrolled off the page)
            Port_MouseTarget(PORT_MOUSE_OPTION_LINE, this, i, t->posX - 4, t->posY - 2, OPTIONS_HELP_X1, t->posY + t->GetHeight() + 2);
        }
        // (U46a) each volume bar: from its left end to its full width, a few pixels taller than the bar
        const OptionsGroupDef* sliders = OptionsConfig_Group(sub);
        for (u8 i = 0; i < sub->lineCount; i++) {
            WidgetClipText* t = sub->optionTitles[i];
            if (!t || t->posY < 0 || sliders->lines[i].kind != OptionsLine_Slider || !SFXSlider) continue;
            float bx = t->posX, by = t->posY + t->GetHeight();
            Port_MouseTarget(PORT_MOUSE_OPTION_SLIDER, this, i, bx, by - 1, bx + SFXSlider->GetWidth(), by + SFXSlider->GetHeight() + 3);
        }
        if (sub->arrowL) Port_MouseTarget(PORT_MOUSE_OPTION_ARROW, this, -1, sub->arrowL->posX - 4, sub->arrowL->posY - 4,
                                          sub->arrowL->posX + sub->arrowL->GetWidth() + 4, sub->arrowL->posY + sub->arrowL->GetHeight() + 4);
        if (sub->arrowR) Port_MouseTarget(PORT_MOUSE_OPTION_ARROW, this, 1, sub->arrowR->posX - 4, sub->arrowR->posY - 4,
                                          sub->arrowR->posX + sub->arrowR->GetWidth() + 4, sub->arrowR->posY + sub->arrowR->GetHeight() + 4);
        if (sub->AllHint) Port_MouseTarget(PORT_MOUSE_OPTION_ALL, this, 0, sub->AllHint->posX - 4, sub->AllHint->posY - 2,   // (Q65)
                                           sub->AllHint->posX + sub->AllHint->GetWidth() + 4, sub->AllHint->posY + sub->AllHint->GetHeight() + 2);
    }
    if ((sub->renameOpen || sub->listening) && portAllHover) PortMouseAllHover(false);
    Port_MouseModalEnd();
    if (sub->nameEntry) {
        Utilities::MoveWidget2(sub->nameEntry, posX, posY);
        g = sub->nameEntry->Render(g, x0, y0, x1, y1);
    }
    // PORT (stage I3): a slider under each slider line (the group's table): a dim full bar, then the set part in colour
    const OptionsGroupDef* def = OptionsConfig_Group(sub);
    for (u8 i = 0; i < sub->lineCount; i++) {
        if (def->lines[i].kind != OptionsLine_Slider) continue;
        WidgetBorg8* slider = SFXSlider;   // (one bar drawn for each slider line in turn)
        s16 x = sub->optionTitles[i]->posX;
        s16 y = sub->optionTitles[i]->posY + sub->optionTitles[i]->GetHeight();
        slider->col.A = col.A;
        slider->SetCoords(x, y);
        slider->SetColor(100, 100, 100, col.A >> 2);
        g = slider->Render(g, x0, y0, x1, y1);
        s16 right = slider->boundX1;
        slider->boundX1 = slider->posX + (u32)(slider->GetWidth() * *def->lines[i].volume);
        slider->SetColor(sub->red0, sub->green0, sub->blue0, col.A);
        g = slider->Render(g, x0, y0, x1, y1);
        slider->boundX1 = right;
    }
    // PORT (stage I4): a rule above the help line, the page's width, in the lines' colour (U54; was the accent)
    if (sub->HelpText)
        g = DrawRectangle(g, OPTIONS_LEFT - 8, OPTIONS_HELP_Y - 5, SCREEN_WIDTH - 24, OPTIONS_HELP_Y - 4, sub->red0, sub->green0, sub->blue0,   // (U54)
                          (u8)(col.A * 3 / 4));
    // the highlighted line pulses from (red0, green0, blue0, alpha0) to
    // (red1, green1, blue1, alpha1) in blendSteps steps; blendStep is the step, blendDir the direction
    col.R = sub->red0 + ((sub->red1 - sub->red0) / sub->blendSteps) * sub->blendStep;
    col.G = sub->green0 + ((sub->green1 - sub->green0) / sub->blendSteps) * sub->blendStep;
    col.B = sub->blue0 + ((sub->blue1 - sub->blue0) / sub->blendSteps) * sub->blendStep;
    u8 alpha = sub->alpha0 + ((sub->alpha1 - sub->alpha0) / sub->blendSteps) * sub->blendStep;
    sub->blendStep += sub->blendDir;
    if (sub->blendStep == 0 || sub->blendStep == sub->blendSteps) sub->blendDir = -sub->blendDir;
    if (sBeginLine >= 0 && sBeginLine < sub->lineCount && sBeginLine != sub->selected)   // PORT (2026-12-12): soft purple at rest
        sub->optionTitles[sBeginLine]->SetColor(OPTIONS_SOFT_PURPLE, col.A);
    for (int k = 0; k < 2; k++)
        if (sSkulls[k]) sSkulls[k]->col.A = col.A;
    if (sub->selected < sub->lineCount)
        sub->optionTitles[sub->selected]->SetColor(col.R, col.G, col.B, alpha * (u8)(col.A / 255));
    return RenderChildren(g, x0, y0, x1, y1);
}

// Fade the name entry box and the menu in or out (60 a frame): while the box
// is open the menu fades out and the box in, else the other way round.
u8 WidgetOptionsConfig::Tick() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (sub->listening) {   // PORT (stage I4): a bind line waits for a press, or the defaults are being restored
        Port_PadBindTick();
        if (Port_PadBindFinished()) {
            sub->listening = 0;
            for (u8 i = 0; i < sub->lineCount; i++) RefreshLine(i);
            RefreshHelp();
            PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
        }
    }
    if (sub->nameEntry) sub->nameEntry->Tick();
    if (sub->renameOpen) {   // the name entry box fades in, the menu out
        if (sub->nameEntry->col.A < 195) {
            sub->nameEntry->col.A += 60;
            Utilities::SetAlpha(sub->nameEntry, sub->nameEntry->col.A);
        }
        else {
            sub->nameEntry->col.A = 255;
            Utilities::SetAlpha(sub->nameEntry, sub->nameEntry->col.A);
        }
        if (col.A > 60) {
            col.A -= 60;
            Utilities::SetAlpha(this, col.A);
        }
        else {
            col.A = 0;
            Utilities::SetAlpha(this, 0);
        }
    }
    else {   // the box fades out (and closes), the menu in
        if (sub->nameEntry) {
            if (sub->nameEntry->col.A > 60) {
                sub->nameEntry->col.A -= 60;
                Utilities::SetAlpha(sub->nameEntry, sub->nameEntry->col.A);
            }
            else if (sub->nameEntry->col.A != 0) {
                sub->nameEntry->col.A = 0;
                Utilities::SetAlpha(sub->nameEntry, 0);
            }
            else {   // faded out: close it
                Unlink(sub->nameEntry);
                if (sub->nameEntry) delete sub->nameEntry;
                sub->nameEntry = NULL;
            }
        }
        if (col.A < 195) {
            col.A += 60;
            Utilities::SetAlpha(this, col.A);
        }
        else {
            col.A = 255;
            Utilities::SetAlpha(this, 255);
        }
    }
    return TickChildren();
}

// Widget type number.
u32 WidgetOptionsConfig::GetNumber() {
    return WidgetN_Other;
}
