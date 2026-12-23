// PORT: scripted runs (stage A4 M8). See include/port/script.h.

#include "port/pad.h"
#include "port/quit.h"
#include "port/continue.h"
#include "port/controls_help.h"
#include "port/script.h"
#include "port/mouse_menu.h"
#include "port/volume.h"   // (U46a: `master`)   // (U45: `mouse`, `pointer`)
#include "port/gfx_walk.h"

#include <filesystem>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <cmath>
#include <sstream>
#include <vector>
#include "libultraship/libultra/controller.h"
#include "libultraship/libultra/os.h"
#include "port/port_log.h"
#include "port/save_order.h"
#include "port/screenshot.h"
#include "port/audio_out.h"
#include "port/tex_cache.h"
#include "port/image2d.h"
#include "port/picture.h"
#include "port/inv_sections.h"   // (U98)
#include "port/shop_equip.h"   // (U99)
#include "port/shop_switch.h"   // (U114)
#include "port/sprint.h"    // PORT (stage I0)
#include "port/report.h"    // PORT (stage J)
#include "port/tools.h"     // PORT (stage T)
#include "port/game_heap.h"   // `heap-poison` (the test audit, B83)
#include "port/guide.h"     // PORT (V1): the quest guide
#include "port/enhance.h"   // PORT (stage L0)
#include "port/autosave.h"  // PORT (O2)
#include "port/watchdog.h"  // PORT (P5)
#include "port/state_dump.h"   // PORT (U28)
#include "port/contpak.h"      // PORT (U28: pak keep)
#include "port/story.h"        // PORT (M16, from Eternal Chaos)
#include "port/record_steps.h" // PORT (M20, from Eternal Chaos)

void selectResMode(u8 mode);   // src/ui/menus/options/OptionsConfigControl.cpp (A5 G7)

namespace {

enum class Op {
    Wait, WaitUntil, Press, PressUntil, Stick, Expect, ExpectAudio, SaveTest, Screenshot, AudioDump, Video, Hold,
    Release, WalkTo, Filter2D, Render, Picture, Sprint, Camera, Report, Turbo, Skip, Battle, SaveAs, Load, Warp,
    Flag, Recruit, Stat, Skill, ExpectStat, ExpectFlag, Encounter, Cheat, God, Time, Weather, Noclip, Place, Where, ExpectStanding, Dismiss, ExpectNpc, SetGold, Talk, Use, Enhance, ExpectEnhance, SetHP, ExpectHP, ExpectEffects, Fall, Give, ExpectItem, Equip, Unequip, SetCharges, ExpectCharges, Watchdog, Freeze, ExpectFreezes, Battles, Doors, ExpectText, TeachSpell, Roll, ExpectAutosaves, Quit, Controls, Guide, Fight, CampAmbush, Turns, Dialogue, Cast, Walk, Answer, ShopLog, TrainerLog, MenuJob, StateDump, StateCompare, AutosaveDue, Drink,
    StoryBegin, StoryStep, StoryCheck, StoryDone, StoryEnd, StoryReady, StoryAt,   // (M16, from Eternal Chaos)
    RecordSteps,   // (M20, from Eternal Chaos)
    ExpectPopupText,   // (the test audit, B62)
    HeapPoison,   // (the test audit, B83)
    Mouse   // (U45, Q48)
};
enum class What { App, Game, Title, Pause, Options, Widgets, Combat, Music, Effects, Filter2D, Picture, Party, Line, Gold, Region, Cell, Quit, Continue, Controls, Aura, Guide, Popup, Turns, Action, Answers, AnswerState, Box, Shop, Trainer, MenuJob, Pointer, Master, MenuPick, MenuFresh, MenuList, Member, Weapon, Calendar, Target, ShopEquips, InvSection, ShopSection, SellSection, SkillSection, ShopSwitches, Marker, LastBattleSave, Stage };

struct Command {
    Op op;
    int line = 0;
    What what = What::App;
    int value = 0;
    u16 buttons = 0;
    int count = 0;      // wait: retraces; press/stick: reads held; press-until: every
    int timeout = 3600;
    s8 x = 0, y = 0;
    float targetX = 0, targetZ = 0;   // walk-to: where to, on the whole map
    float targetY = 0;                // place (K11a)
    std::vector<u16> sequence;        // press-until: the buttons of each press in turn (A,A,Z)
    std::string text;   // the line, for the log
    std::string name;   // screenshot: the file name
    std::vector<std::string> words;   // U28 state-compare: the ignored key prefixes
};

struct Run {
    bool skipSplash = false;   // K11g: the script's `skip-splash` line
    int pakKeep = 0;           // U28: `pak keep` 1, `pak keep new` 2 (the kept paks emptied first), else 0
    bool leadIn = false;       // (E5 play-here) a lead-in: at its end the player takes over, the program goes on
    std::vector<Command> commands;
    size_t next = 0;
    bool active = false;
    // the command being run
    bool started = false;
    u32 startRetrace = 0;
    u32 lastPress = 0;
    int phase = 0;      // press: 0 holding, 1 releasing
    int left = 0;
    // the pad for this retrace
    u16 buttons = 0;
    u16 held = 0;       // hold: buttons held until release (A5 G8)
    s8 stickX = 0, stickY = 0;
    s8 camX = 0, camY = 0;   // the camera stick (stage I2)
    s8 camHeldX = 0, camHeldY = 0;   // (P1) camera <x> <y> held: pushed on every read until the next camera line
    int failures = 0;
    std::string problem;       // (from Eternal Chaos) a lead-in that failed (a story point): told in a box when it ends
} gRun;

bool ParseButtons(const std::string& s, u16* out) {
    static const struct { const char* name; u16 bit; } kNames[] = {
        {"A", CONT_A},       {"B", CONT_B},         {"Z", CONT_G},         {"Start", CONT_START},
        {"L", CONT_L},       {"R", CONT_R},         {"CUp", CONT_E},       {"CDown", CONT_D},
        {"CLeft", CONT_C},   {"CRight", CONT_F},    {"DUp", CONT_UP},      {"DDown", CONT_DOWN},
        {"DLeft", CONT_LEFT}, {"DRight", CONT_RIGHT}, {"RStick", PORT_BTN_RSTICK},   // (P1: the right stick pressed in)
    };
    *out = 0;
    std::stringstream ss(s);
    std::string part;
    while (std::getline(ss, part, '+')) {
        bool found = false;
        for (auto& n : kNames)
            if (part == n.name) {
                *out |= n.bit;
                found = true;
            }
        if (!found) return false;
    }
    return *out != 0;
}

bool ParseWhat(const std::string& s, What* w) {
    if (s == "app") *w = What::App;
    else if (s == "game") *w = What::Game;
    else if (s == "title") *w = What::Title;
    else if (s == "pause") *w = What::Pause;
    else if (s == "options") *w = What::Options;
    else if (s == "widgets") *w = What::Widgets;
    else if (s == "combat") *w = What::Combat;
    else if (s == "music") *w = What::Music;
    else if (s == "effects") *w = What::Effects;
    else if (s == "filter2d") *w = What::Filter2D;
    else if (s == "picture") *w = What::Picture;
    else if (s == "party") *w = What::Party;
    else if (s == "line") *w = What::Line;
    else if (s == "gold") *w = What::Gold;
    else if (s == "region") *w = What::Region;   // N2: the map region (mapDatA; -1: no game)
    else if (s == "quit") *w = What::Quit;
    else if (s == "continue") *w = What::Continue;
    else if (s == "last-battle-save") *w = What::LastBattleSave;   // the autosave kept from before the last battle: its note + 1 (0: none)
    else if (s == "guide") *w = What::Guide;   // V1: the first current main step (1-46; 0: none or the guide off)
    else if (s == "popup") *w = What::Popup;   // the story tour: what holds the map paused (0 nothing, 1 a text popup; port/tools.h)
    else if (s == "turns") *w = What::Turns;   // the battle tour: rounds `turns` has left (0 done or none)
    else if (s == "answers") *w = What::Answers;   // the dialogue tour: the answer node's options (0 at a line, -1 none)
    else if (s == "box") *w = What::Box;   // the dialogue tour: 1 while the conversation's text box is up (0 before it, -1 none)
    else if (s == "shop") *w = What::Shop;   // the shop tour: the lines the shop sells (-1 not in a shop)
    else if (s == "trainer") *w = What::Trainer;   // the shop tour: the lines of the trainer list shown (-1 not at a trainer)
    else if (s == "pointer") *w = What::Pointer;   // (U45) the mouse's pointer is up for a menu (1) or not (0)
    else if (s == "menu-list") *w = What::MenuList;   // (U46c) the party page: the list shown, the member, the weapon
    else if (s == "member") *w = What::Member;
    else if (s == "weapon") *w = What::Weapon;
    else if (s == "shop-switches") *w = What::ShopSwitches;   // (U114) times a shop's or trainer's other screen was opened by its question
    else if (s == "skill-section") *w = What::SkillSection;   // (U102) the member's skills' section (0 ALL .. 2 OTHER; -1)
    else if (s == "sell-section") *w = What::SellSection;   // (U101) a shop's party list's tab (members, then the pack)
    else if (s == "shop-section") *w = What::ShopSection;   // (U100) a shop's section shown (0 ALL .. 3 ITEMS; -1)
    else if (s == "inv-section") *w = What::InvSection;   // (U98d) the inventory's section shown (0 ALL .. 4 KEY; -1)
    else if (s == "stage") *w = What::Stage;   // (B143) the reference point the conversation's shots and walks count from (0 the map's first; -1 none)
    else if (s == "shop-equips") *w = What::ShopEquips;   // (U99) gear put on in a shop this run (port/shop_equip.h)
    else if (s == "marker") *w = What::Marker;   // (2026-12-22) the battle's marker as x * 100 + z (-1: no battle)
    else if (s == "target") *w = What::Target;   // (U46e) the fighter chosen as a target (-1: not choosing)
    else if (s == "calendar") *w = What::Calendar;   // (U46d) the calendar page's choice: CAMP 0, HUNT 1, JOURNAL 2
    else if (s == "menu-pick") *w = What::MenuPick;   // (U46b) the shop's / pack's (100 +) / lesson's line chosen
    else if (s == "menu-fresh") *w = What::MenuFresh;   // (U46b) the value and cost lines show it (1) or are stale (0)
    else if (s == "master") *w = What::Master;   // (U46a) the MASTER volume in hundredths (0-100)
    else if (s == "menujob") *w = What::MenuJob;   // the shop tour: `buy` / `sell` / `train` pending (1), done (0), failed (-1)
    else if (s == "answer") *w = What::AnswerState;   // the dialogue tour: `answer <k>` pending (1), picked (0), failed (-1)
    else if (s == "action") *w = What::Action;   // the spell tour: `cast` / `use` (2 waiting or aiming, 1 acting, 0 done, -1 failed)
    else if (s == "aura") *w = What::Aura;   // U12: 1 while the Sense Aura box is open (0 not, -1 no battle)
    else if (s == "controls") *w = What::Controls;   // S11: the controls pop-up's page (-1 closed; port/controls_help.h)   // S10: the save Continue would load (port/continue.h)       // S9: Quit chosen this many times (port/quit.h)
    else if (s == "cell") *w = What::Cell;       // N2: the player's cell as x * 100 + y (-1: no game)     // K11j: the party's gold (-1: no game)     // K11f: the conversation's line (-1: none)   // K11f: the party's size (0: no game)
    else return false;
    return true;
}

int StateOf(What w, const Port_GameStatus& st) {
    switch (w) {
    case What::App: return st.appState;
    case What::Game: return st.appState == 1 ? st.gameState : -1;
    case What::Title: return st.titleMenu;
    case What::Pause: return st.pauseSection;
    case What::Options: return st.optionsPage;
    case What::Widgets: return st.widgets;
    case What::Combat: return st.combatState;
    case What::Music: return st.musicVolume;
    case What::Effects: return st.effectsVolume;
    case What::Filter2D: return st.filter2D;
    case What::Picture: return st.picture;
    case What::Party: return Port_ToolsPartySize();
    case What::Line: return Port_ToolsDialogueLine();
    case What::Gold: return Port_ToolsGold();
    case What::Region: return Port_ToolsRegion();
    case What::Cell: return Port_ToolsCell();
    case What::Quit: return Port_QuitCount();
    case What::Continue: return Port_ContinueScriptValue();
    case What::LastBattleSave: return Port_AutosaveKeptFile() + 1;
    case What::Stage: return Port_ToolsDialogueStage();
    case What::Controls: return Port_ControlsOpenPage();
    case What::Aura: return Port_ToolsSenseAuraOpen();
    case What::Guide: return Port_GuideFirstMain();
    case What::Popup: return Port_ToolsTrekPopup();
    case What::Turns: return Port_ToolsTurnsLeft();
    case What::Action: return Port_ToolsActionState();
    case What::Answers: return Port_ToolsDialogueAnswers();
    case What::Box: return Port_ToolsDialogueBox();
    case What::AnswerState: return Port_ToolsAnswerState();
    case What::Shop: return Port_ToolsShopLines();
    case What::Trainer: return Port_ToolsTrainerLines();
    case What::MenuJob: return Port_ToolsMenuJobState();
    case What::Pointer: return Port_MouseMenuShown() ? 1 : 0;
    case What::Master: return (int)(gAmannVolMaster * 100.0f + 0.5f);
    case What::MenuPick: return Port_ToolsMenuPick();
    case What::MenuFresh: return Port_ToolsMenuFresh();
    case What::MenuList: return Port_ToolsMenuList();
    case What::Member: return Port_ToolsMember();
    case What::Weapon: return Port_ToolsWeapon();
    case What::Calendar: return Port_ToolsCalendarChoice();
    case What::Target: return Port_MouseBattleCursor();
    case What::Marker: return Port_MouseBattleMarker();
    case What::ShopEquips: return Port_ShopEquipCount();
    case What::InvSection: return Port_ToolsInvSection();
    case What::ShopSection: return Port_ToolsShopSection();
    case What::SellSection: return Port_ToolsSellSection();
    case What::SkillSection: return Port_ToolsSkillSection();
    case What::ShopSwitches: return Port_ShopSwitchCount();
    }
    return -1;
}
const char* WhatName(What w) {
    static const char* const kNames[] = {"app", "game", "title", "pause", "options", "widgets", "combat", "music", "effects", "filter2d", "picture", "party", "line", "gold", "region", "cell", "quit", "continue", "controls", "aura", "guide", "popup", "turns", "action", "answers", "answer", "box", "shop", "trainer", "menujob", "pointer", "master", "menu-pick", "menu-fresh", "menu-list", "member", "weapon", "calendar", "target", "shop-equips", "inv-section", "shop-section", "sell-section", "skill-section", "shop-switches", "marker", "last-battle-save", "stage"};
    return kNames[(int)w];
}

// Optional "word N" pairs after the fixed words: for, every, timeout.
bool ParseOptions(std::istringstream& in, Command* c) {
    std::string word;
    while (in >> word) {
        int n;
        if (!(in >> n)) return false;
        if (word == "for" || word == "every" || word == "within") c->count = n;
        else if (word == "timeout") c->timeout = n;
        else return false;
    }
    return true;
}

bool ParseLine(const std::string& raw, int line, Command* c, std::string* why) {
    std::istringstream in(raw);
    std::string op;
    in >> op;
    c->line = line;
    c->text = raw;
    std::string a, b, btn;
    bool ok = true;
    if (op == "wait") {
        c->op = Op::Wait;
        ok = (bool)(in >> c->count);
    } else if (op == "wait-until") {
        c->op = Op::WaitUntil;
        ok = (in >> a >> c->value) && ParseWhat(a, &c->what) && ParseOptions(in, c);
    } else if (op == "press") {
        c->op = Op::Press;
        c->count = 5;
        ok = (in >> btn) && ParseButtons(btn, &c->buttons) && ParseOptions(in, c);
    } else if (op == "press-until") {
        c->op = Op::PressUntil;
        c->count = 120;
        ok = (in >> a >> c->value >> btn) && ParseWhat(a, &c->what) && ParseOptions(in, c);
        // the buttons: one set (A, A+B), or a sequence pressed in turn (A,A,Z)
        size_t start = 0;
        while (ok) {
            size_t comma = btn.find(',', start);
            u16 set = 0;
            ok = ParseButtons(btn.substr(start, comma == std::string::npos ? std::string::npos : comma - start), &set);
            c->sequence.push_back(set);
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
    } else if (op == "stick") {
        c->op = Op::Stick;
        c->count = 30;
        int x, y;
        ok = (in >> x >> y) && x >= -80 && x <= 80 && y >= -80 && y <= 80 && ParseOptions(in, c);
        c->x = (s8)x;
        c->y = (s8)y;
    } else if (op == "expect") {
        c->op = Op::Expect;
        ok = (bool)(in >> a);
        if (ok && a == "audio") {
            // expect audio loud|heard|silent [last N] (A6 S4, S5): value 1 loud, 2 heard, 0 silent; count: retraces
            // (buffers) looked at
            c->op = Op::ExpectAudio;
            std::string level, word;
            c->count = 60;
            ok = (bool)(in >> level) && (level == "loud" || level == "heard" || level == "silent");
            c->value = level == "loud" ? 1 : level == "heard" ? 2 : 0;
            if (ok && (in >> word)) ok = word == "last" && (in >> c->count) && c->count > 0 && c->count <= 600 && !(in >> a);
        } else if (ok && a == "stat") {   // expect stat <member> <STAT> <n> (stage T6): the base stat
            c->op = Op::ExpectStat;
            ok = (bool)(in >> c->count >> c->name >> c->value) && c->count >= 0 && c->count < 4 && !(in >> a);
        } else if (ok && a == "npc") {   // expect npc <hex entity> on|off (K11f): a talking NPC shown in the cell
            c->op = Op::ExpectNpc;
            std::string word;
            ok = (bool)(in >> c->name >> word) && (word == "on" || word == "off") && !(in >> a);
            c->value = word == "on";
            c->count = (int)strtol(c->name.c_str(), nullptr, 16);
        } else if (ok && (a == "text" || a == "popup-text")) {   // expect text <words...> [timeout <n>] (N5): the battle
            // text box shows the words (any case) now, or within n retraces (0: now); expect popup-text (the test audit,
            // B62): the walking message popup does (a trap's damage, a lock, a sign)
            c->op = a == "text" ? Op::ExpectText : Op::ExpectPopupText;
            std::string word;
            c->name.clear();
            c->timeout = 0;
            std::vector<std::string> words;
            while (in >> word) words.push_back(word);
            if (words.size() >= 2 && words[words.size() - 2] == "timeout") {
                c->timeout = atoi(words.back().c_str());
                words.resize(words.size() - 2);
            }
            for (const std::string& w : words) c->name += (c->name.empty() ? "" : " ") + w;
            ok = !c->name.empty() && c->timeout >= 0;
        } else if (ok && a == "item") {   // expect item <hex item> <n> (Q22): the count in the pack
            c->op = Op::ExpectItem;
            ok = (bool)(in >> c->name >> c->value) && c->value >= 0 && !(in >> a);
            c->count = (int)strtol(c->name.c_str(), nullptr, 16);
        } else if (ok && a == "freezes") {   // expect freezes <n> (P5): freeze reports written this run
            c->op = Op::ExpectFreezes;
            ok = (bool)(in >> c->value) && c->value >= 0 && !(in >> a);
        } else if (ok && a == "charges") {   // expect charges <member 0-3> <hex item> <n> (K10b; -1: not worn)
            c->op = Op::ExpectCharges;
            std::string member;
            ok = (bool)(in >> member >> c->name >> c->value) && !(in >> a);
            c->sequence.assign(1, ok ? atoi(member.c_str()) : -1);
            c->count = (int)strtol(c->name.c_str(), nullptr, 16);
            ok = ok && c->sequence[0] >= 0 && c->sequence[0] < 4 && c->count > 0 && c->count <= 0xFFFF;
        } else if (ok && a == "autosaves") {   // expect autosaves <n> (O2): autosaves made this run
            c->op = Op::ExpectAutosaves;
            ok = (bool)(in >> c->value) && c->value >= 0 && !(in >> a);
        } else if (ok && a == "hp") {   // expect hp <member> <n> (B07): a member's hit points
            c->op = Op::ExpectHP;
            ok = (bool)(in >> c->count >> c->value) && c->count >= 0 && c->count < 4 && c->value >= 0 && !(in >> a);
        } else if (ok && a == "active-effects") {   // expect active-effects <member> <n> (U108; "effects" is the volume): potions and spells running on a member
            c->op = Op::ExpectEffects;
            ok = (bool)(in >> c->count >> c->value) && c->count >= 0 && c->count < 4 && c->value >= 0 && !(in >> a);
        } else if (ok && a == "enhance") {   // expect enhance <name> <setting> (stage L0)
            c->op = Op::ExpectEnhance;
            std::string setting;
            ok = (bool)(in >> c->name >> setting) && !(in >> a);
            c->count = ok ? Port_EnhanceFind(c->name.c_str()) : -1;
            c->value = c->count >= 0 ? Port_EnhanceParseSetting((u8)c->count, setting.c_str()) : -1;
            ok = ok && c->count >= 0 && c->value >= 0;
        } else if (ok && a == "flag") {   // expect flag <n|name> on|off (stage T6)
            c->op = Op::ExpectFlag;
            std::string word;
            ok = (bool)(in >> c->name >> word) && (word == "on" || word == "off") && !(in >> a);
            c->value = word == "on";
        } else {
            ok = ok && (in >> c->value) && ParseWhat(a, &c->what);
        }
    } else if (op == "audio-dump") {
        c->op = Op::AudioDump;
        ok = (bool)(in >> c->name) && !(in >> a);   // a name, or "stop"
        for (char ch : c->name)
            if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' ||
                  ch == '_'))
                ok = false;
    } else if (op == "save-test") {
        c->op = Op::SaveTest;
    } else if (op == "state-dump" || op == "state-compare") {   // U28 (the save tour): the live state as text
        c->op = op == "state-dump" ? Op::StateDump : Op::StateCompare;
        ok = (bool)(in >> c->name);
        for (char ch : c->name)
            if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' ||
                  ch == '_'))
                ok = false;
        if (ok && c->op == Op::StateCompare && (in >> a)) {   // [ignore <prefix>...]
            ok = a == "ignore";
            while (ok && (in >> b)) c->words.push_back(b);
            ok = ok && !c->words.empty();
        } else if (ok && c->op == Op::StateDump) ok = !(in >> a);
    } else if (op == "autosave") {   // U28: `autosave due`: the ten minutes counted as gone (the game still decides)
        c->op = Op::AutosaveDue;
        ok = (in >> a) && a == "due" && !(in >> b);
    } else if (op == "report") {   // report [note words] (stage J; the note: M23)
        c->op = Op::Report;
        std::getline(in >> std::ws, c->name);
    } else if (op == "screenshot") {
        c->op = Op::Screenshot;
        ok = (bool)(in >> c->name) && !(in >> a);   // one name
        for (char ch : c->name)
            if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' ||
                  ch == '_'))
                ok = false;
    } else if (op == "walk-to") {
        c->op = Op::WalkTo;
        c->count = 3;
        ok = (in >> c->targetX >> c->targetZ) && ParseOptions(in, c);
    } else if (op == "hold") {
        c->op = Op::Hold;
        ok = (in >> btn) && ParseButtons(btn, &c->buttons) && !(in >> a);
    } else if (op == "release") {
        c->op = Op::Release;
    } else if (op == "video") {
        c->op = Op::Video;
        ok = (in >> c->value) && c->value >= 0 && c->value <= 2 && !(in >> a);
    } else if (op == "filter-2d") {   // filter-2d <crisp|smooth|sharp> [<kind>] (stage F)
        c->op = Op::Filter2D;
        Port_Image2DFilter filter;
        Port_Image2DKind kind;
        ok = (in >> a) && Port_Image2DParseFilter(a, &filter);
        c->value = filter;
        c->count = -1;   // the setting
        if (ok && (in >> c->name)) {
            if (c->name == "2d" || c->name == "pictures") c->count = -1;   // (F1's words: the one setting now)
            else if (Port_Image2DParseKind(c->name, &kind) && kind != PORT_2D_OTHER) c->count = kind;
            else ok = false;
            ok = ok && !(in >> a);
        }
    } else if (op == "picture") {   // picture 4:3|wide (stage H)
        c->op = Op::Picture;
        ok = (bool)(in >> a) && (a == "4:3" || a == "wide") && !(in >> c->name);
        c->value = a == "wide" ? PORT_PICTURE_WIDE : PORT_PICTURE_4_3;
    } else if (op == "render") {   // render <height>|window (stage F)
        c->op = Op::Render;
        ok = (bool)(in >> a) && !(in >> c->name);
        if (ok && a == "window") c->value = 0;
        else {
            c->value = atoi(a.c_str());
            ok = ok && c->value >= 240 && c->value <= 4320;
        }
    } else if (op == "camera") {   // camera <x> <y> [for N] (stage I2): hold the camera stick
        c->op = Op::Camera;
        c->count = 30;
        int x, y;
        ok = (bool)(in >> x >> y) && x >= -80 && x <= 80 && y >= -80 && y <= 80;
        std::streampos at = in.tellg();
        if (ok && (in >> a) && a == "held") {   // (P1) camera <x> <y> held: stays pushed until the next camera line
            c->value = 1;
            ok = !(in >> a);
        } else if (ok) {
            in.clear();
            in.seekg(at);
            ok = ParseOptions(in, c);
        }
        c->x = (s8)x;
        c->y = (s8)y;
    } else if (op == "controls") {   // controls [pad|keyboard] (S11): a press of View / Tab, the labels of that device
        c->op = Op::Controls;
        c->value = -1;
        if (in >> a) {
            ok = (a == "pad" || a == "keyboard") && !(in >> b);
            c->value = a == "pad" ? 1 : 0;
        }
    } else if (op == "sprint") {   // sprint on|off (stage I0)
        c->op = Op::Sprint;
        ok = (bool)(in >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->value = a == "on";
    } else if (op == "shop-switch") {   // shop-switch on|off (U114): the question on leaving a shop or a trainer
        c->op = Op::Sprint;
        ok = (bool)(in >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->value = a == "on" ? 31 : 30;
    } else if (op == "inventory") {   // inventory original|sections (U98)
        c->op = Op::Sprint;
        ok = (bool)(in >> a) && (a == "original" || a == "sections") && !(in >> c->name);
        c->value = a == "sections" ? 21 : 20;
    } else if (op == "run-speed") {   // run-speed original|faster (U96)
        c->op = Op::Sprint;
        ok = (bool)(in >> a) && (a == "original" || a == "faster") && !(in >> c->name);
        c->value = a == "faster" ? 11 : 10;
    } else if (op == "doors") {   // doors <n> (E05): the voxel chart counted down as n door trips
        c->op = Op::Doors;
        ok = (bool)(in >> c->value) && c->value >= 1 && c->value <= 100 && !(in >> a);
    } else if (op == "drink") {   // drink <member> <hex potion> (U28): on the map, as the pause menu's pack
        c->op = Op::Drink;
        ok = (in >> c->value >> c->name) && c->value >= 0 && c->value < 4 && !(in >> a);
        c->count = (int)strtol(c->name.c_str(), nullptr, 16);
        ok = ok && c->count > 0 && c->count <= 0xFFFF;
    } else if (op == "give") {   // give <hex item> [<n>] (Q22): into the party's pack
        c->op = Op::Give;
        c->value = 1;
        ok = (bool)(in >> c->name);
        if (ok && (in >> c->value)) ok = c->value >= 1 && c->value <= 99;
        ok = ok && !(in >> a);
        c->count = (int)strtol(c->name.c_str(), nullptr, 16);
        ok = ok && c->count > 0 && c->count <= 0xFFFF;
    } else if (op == "watchdog" || op == "freeze") {   // watchdog <s>: the freeze wait; freeze <s>: the main thread busy (P5)
        c->op = op == "watchdog" ? Op::Watchdog : Op::Freeze;
        ok = (bool)(in >> c->value) && c->value >= 1 && c->value <= 120 && !(in >> a);
    } else if (op == "equip" || op == "unequip") {   // equip|unequip <member 0-3> <hex item> (K10b)
        c->op = op == "equip" ? Op::Equip : Op::Unequip;
        ok = (bool)(in >> c->value >> c->name) && c->value >= 0 && c->value < 4 && !(in >> a);
        c->count = (int)strtol(c->name.c_str(), nullptr, 16);
        ok = ok && c->count > 0 && c->count <= 0xFFFF;
    } else if (op == "charges") {   // charges <member 0-3> <hex item> <n> (K10b): the worn one's spell charges
        c->op = Op::SetCharges;
        std::string member;
        ok = (bool)(in >> member >> c->name >> c->value) && c->value >= 0 && c->value <= 127 && !(in >> a);
        c->sequence.assign(1, ok ? atoi(member.c_str()) : -1);
        c->count = (int)strtol(c->name.c_str(), nullptr, 16);
        ok = ok && c->sequence[0] >= 0 && c->sequence[0] < 4 && c->count > 0 && c->count <= 0xFFFF;
    } else if (op == "fall") {   // fall <member 0-3> (Q21): falls in the battle as from a blow
        c->op = Op::Fall;
        ok = (bool)(in >> c->count) && c->count >= 0 && c->count < 4 && !(in >> a);
    } else if (op == "hp") {   // hp <member 0-3> <n> (B07): through the game's damage or healing
        c->op = Op::SetHP;
        ok = (bool)(in >> c->count >> c->value) && c->count >= 0 && c->count < 4 && c->value >= 0 && c->value <= 255 &&
             !(in >> a);
    } else if (op == "enhance") {   // enhance <name> <setting> (stage L0): for this run, not saved
        c->op = Op::Enhance;
        std::string setting;
        ok = (bool)(in >> c->name >> setting) && !(in >> a);
        c->count = ok ? Port_EnhanceFind(c->name.c_str()) : -1;
        c->value = c->count >= 0 ? Port_EnhanceParseSetting((u8)c->count, setting.c_str()) : -1;
        ok = ok && c->count >= 0 && c->value >= 0;   // (an unknown row or setting: `on` names a toggle's only)
    } else if (op == "turbo") {   // turbo <n> (stage T1): n retraces per drawn frame (1 normal)
        c->op = Op::Turbo;
        ok = (bool)(in >> c->value) && c->value >= 1 && c->value <= 16 && !(in >> c->name);
    } else if (op == "cheat") {   // cheat <name> [<n>] (stage T8): the game's cheat words; n for exp / gold
        c->op = Op::Cheat;
        c->value = 0;
        ok = (bool)(in >> c->name);
        if (ok && (in >> c->value)) ok = c->value > 0;
        ok = ok && !(in >> a);
    } else if (op == "god" || op == "noclip") {   // god on|off, noclip on|off (stages T9, T11)
        c->op = op == "god" ? Op::God : Op::Noclip;
        ok = (bool)(in >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->value = a == "on";
    } else if (op == "mouse") {   // mouse <x> <y> [click | hold | release | wheel up | wheel down] | mouse off (U45, U46a): the pointer
        c->op = Op::Mouse;
        if (in >> a && a == "off") {
            c->targetX = c->targetZ = -1000.0f;
            ok = !(in >> a);
        } else {
            c->targetX = (float)atof(a.c_str());
            ok = (bool)(in >> c->targetZ);
            std::string what, dir;
            if (ok && in >> what) {
                if (what == "click") c->value = 1;
                else if (what == "hold") c->value = 4;      // (U46a) the button pressed and kept down
                else if (what == "release") c->value = 5;   // (U46a) and let go
                else if (what == "wheel" && in >> dir && (dir == "up" || dir == "down")) c->value = dir == "up" ? 2 : 3;
                else ok = false;
                if (in >> dir) ok = false;
            }
        }
    } else if (op == "heap-poison") {   // heap-poison on|off (the test audit, B83): freed game memory filled with 0xA5
        c->op = Op::HeapPoison;
        ok = (bool)(in >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->value = a == "on";
    } else if (op == "battles") {   // battles on|off (the cell tour): off, no random battles
        c->op = Op::Battles;
        ok = (bool)(in >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->value = a == "on";
    } else if (op == "time") {   // time <hour>[:<minute>] (stage T10)
        c->op = Op::Time;
        int hour = -1, minute = 0;
        char colon = 0;
        ok = (bool)(in >> hour) && hour >= 0 && hour <= 23;
        if (ok && (in >> colon)) ok = colon == ':' && (bool)(in >> minute) && minute >= 0 && minute <= 59;
        ok = ok && !(in >> a);
        c->value = hour;
        c->count = minute;
    } else if (op == "weather") {   // weather clear|fog|rain|snow [<scale>] (stage T10)
        c->op = Op::Weather;
        c->targetX = -1.0f;
        ok = (bool)(in >> a);
        c->value = a == "clear" ? 0 : a == "fog" ? 1 : a == "rain" ? 2 : a == "snow" ? 3 : -1;
        ok = ok && c->value >= 0;
        if (ok && (in >> c->targetX)) ok = c->targetX >= 0.0f && c->targetX <= 1.0f;
        ok = ok && !(in >> a);
    } else if (op == "encounter") {   // encounter <name> [<name>...] (stage T7)
        c->op = Op::Encounter;
        c->sequence.clear();
        while (in >> a) {
            int ent = Port_ToolsEntityFind(a.c_str());
            if (ent < 0 || c->sequence.size() >= 12) { ok = false; break; }
            c->sequence.push_back((u16)ent);
        }
        ok = ok && !c->sequence.empty();
    } else if (op == "flag") {   // flag <n|name> on|off (stage T6)
        c->op = Op::Flag;
        std::string which;
        ok = (bool)(in >> which >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->name = which;
        c->value = a == "on";
    } else if (op == "use") {   // use <object> (K11k): the cell's map object, as A next to it; in a battle (the spell
        // tour) use <hex item>|hands|herbs [<fighter>|self]: a potion drunk, a flask thrown, a worn item's charge used
        c->op = Op::Use;
        std::string word;
        ok = (bool)(in >> word);
        c->value = -1;   // the map object (decimal)
        c->count = -1;   // the item (hex), -2 hands, -3 herbs
        c->timeout = -1; // the target: a fighter, -2 self, -1 the game's choice
        if (ok && word == "hands") c->count = -2;
        else if (ok && word == "herbs") c->count = -3;
        else if (ok && !word.empty() && word.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
            c->count = (int)strtol(word.c_str(), nullptr, 16);
            if (word.find_first_not_of("0123456789") == std::string::npos) c->value = atoi(word.c_str());
        } else ok = false;
        c->targetX = c->targetZ = 0;
        c->name = "";    // "spot": a spot (x z) for an area spell's marker
        if (ok && (in >> a)) {
            if (a == "self") c->timeout = -2;
            else if (!a.empty() && a.find_first_not_of("0123456789") == std::string::npos) {
                c->timeout = atoi(a.c_str());
                std::string b;
                if (in >> b) {   // two numbers: a spot
                    c->name = "spot";
                    c->targetX = (float)atof(a.c_str());
                    c->targetZ = (float)atof(b.c_str());
                    c->timeout = -1;
                    ok = !b.empty() && b.find_first_not_of("0123456789.-") == std::string::npos;
                }
            } else ok = false;
            ok = ok && !(in >> a);
        }
    } else if (op == "shop-log") {   // the shop tour: every line of the shop and the pack with the game's price
        c->op = Op::ShopLog;
        ok = !(in >> a);
    } else if (op == "trainer-log") {   // the shop tour: every lesson of the trainer with its prices
        c->op = Op::TrainerLog;
        ok = !(in >> a);
    } else if (op == "buy" || op == "sell") {   // buy|sell <line> (the shop tour): line k (0 the first) of the shop's or the pack's list, by the real menu;
        c->op = Op::MenuJob;                     // `sell item <hex id>`: the pack's line holding that item (not equipped)
        c->value = op == "buy" ? 1 : 2;
        std::string more;
        ok = (bool)(in >> a);
        if (ok && a == "item" && op == "sell") {
            ok = (bool)(in >> a) && !(in >> more) && a.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
            if (ok) c->count = -(int)strtol(a.c_str(), nullptr, 16);   // (negative: an item id)
        } else if (ok && a == "bought" && op == "sell") {   // `sell bought`: the item the last `buy` bought
            ok = !(in >> more);
            c->count = -0x10000;
        } else if (ok) {
            ok = !(in >> more) && a.find_first_not_of("0123456789") == std::string::npos;
            if (ok) c->count = atoi(a.c_str());
        }
    } else if (op == "train") {   // train spells|skills <line> (the shop tour): the lesson on that line, by the real menu
        c->op = Op::MenuJob;
        std::string more;
        ok = (bool)(in >> a) && (a == "spells" || a == "skills") && (bool)(in >> b) && !(in >> more) && b.find_first_not_of("0123456789") == std::string::npos;
        if (ok) { c->value = a == "spells" ? 3 : 4; c->count = atoi(b.c_str()); }
    } else if (op == "answer") {   // answer <k>|last (the dialogue tour): option k (0 the first) of the next answer node
        c->op = Op::Answer;
        std::string more;
        ok = (bool)(in >> a) && !(in >> more);
        if (ok && a == "last") c->value = -2;   // the last option shown (a book's "Close this book")
        else if (ok) { c->value = atoi(a.c_str()); ok = a.find_first_not_of("0123456789") == std::string::npos && c->value <= 7; }
    } else if (op == "walk") {   // walk <fighter>|<x> <z> (the spell tour): in a battle, the fighter walks there on its turn
        c->op = Op::Walk;
        std::string b;
        ok = (bool)(in >> a) && !a.empty() && a.find_first_not_of("0123456789.-") == std::string::npos;
        c->timeout = 0;
        c->count = ok ? atoi(a.c_str()) : -1;
        if (ok && (in >> b)) {
            ok = !b.empty() && b.find_first_not_of("0123456789.-") == std::string::npos;
            c->timeout = 1;
            c->targetX = (float)atof(a.c_str());
            c->targetZ = (float)atof(b.c_str());
        }
        ok = ok && !(in >> a);
    } else if (op == "cast") {   // cast <spell 0-58> [<fighter>|self|<x> <z>] (the spell tour): the spell book's spell on the next party turn
        c->op = Op::Cast;
        c->count = -1;   // the target fighter, -2 self, -1 the game's choice
        c->targetX = c->targetZ = 0;
        c->timeout = 0;  // 1: aimed at a spot (an area spell)
        ok = (bool)(in >> c->value) && c->value >= 0 && c->value < 59;
        if (ok && (in >> a)) {
            if (a == "self") c->count = -2;
            else if (!a.empty() && a.find_first_not_of("0123456789") == std::string::npos) {
                c->count = atoi(a.c_str());
                std::string b;
                if (in >> b) {   // two numbers: a spot
                    c->timeout = 1;
                    c->targetX = (float)atof(a.c_str());
                    c->targetZ = (float)atof(b.c_str());
                    c->count = -1;
                    ok = !b.empty() && b.find_first_not_of("0123456789.-") == std::string::npos;
                }
            } else ok = false;
            ok = ok && !(in >> a);
        }
    } else if (op == "fight") {   // fight <object> (the battle tour): the cell's battle party's battle, as its touch
        c->op = Op::Fight;
        ok = (bool)(in >> c->value) && c->value >= 0 && !(in >> a);
    } else if (op == "camp-ambush") {   // camp-ambush <terrain 0-26> <tier 0-9> (the battle tour)
        c->op = Op::CampAmbush;
        ok = (bool)(in >> c->value >> c->count) && c->value >= 0 && c->value <= 26 && c->count >= 0 && c->count <= 9 && !(in >> a);
    } else if (op == "turns") {   // turns <n> (the battle tour): Z for the party's turns for n rounds
        c->op = Op::Turns;
        ok = (bool)(in >> c->value) && c->value >= 1 && c->value <= 99 && !(in >> a);
    } else if (op == "dialogue") {   // dialogue <n> [<line>] (the battle tour): conversation n here, from line <line>
        c->op = Op::Dialogue;
        c->count = -1;
        c->timeout = -1;   // `at <object>` (the dialogue tour): the cell's dialogue object or talking NPC to start it from
        ok = (bool)(in >> c->value) && c->value > 0;
        std::string word;
        if (ok && (in >> word)) {
            if (word == "at") {   // the shop tour: `at <object> line <line>` also moves to that line once it runs
                ok = (bool)(in >> c->timeout) && c->timeout >= 0;
                if (ok && (in >> a)) ok = a == "line" && (bool)(in >> c->count) && c->count >= 0 && c->count < 256 && !(in >> a);
            }
            else {
                int line = atoi(word.c_str());
                c->count = line;
                ok = !word.empty() && word.find_first_not_of("0123456789") == std::string::npos && line >= 0 && line < 256 && !(in >> a);
            }
        }
    } else if (op == "talk") {   // talk <hex entity> (K11j): start that NPC's conversation, as A next to it
        c->op = Op::Talk;
        ok = (bool)(in >> c->name) && !(in >> a);
        c->count = (int)strtol(c->name.c_str(), nullptr, 16);
    } else if (op == "gold") {   // gold <n> (K11j): the party's gold set to n (0 .. 4294967295)
        c->op = Op::SetGold;
        long long n = -1;
        ok = (bool)(in >> n) && n >= 0 && n <= 0xFFFFFFFFLL && !(in >> a);
        c->targetX = 0;
        c->name = std::to_string(n);
    } else if (op == "dismiss") {   // dismiss <name> (K11c): the member leaves as a dialogue sends one away
        c->op = Op::Dismiss;
        ok = (bool)(in >> c->name) && !(in >> a);
    } else if (op == "recruit") {   // recruit <name> (stage T6)
        c->op = Op::Recruit;
        ok = (bool)(in >> c->name) && !(in >> a);
    } else if (op == "skill") {   // skill <member 0-3> <skill name|0-11> <n> (N3): the member's skill set to n
        c->op = Op::Skill;
        ok = (bool)(in >> c->count >> c->name >> c->value) && c->count >= 0 && c->count < 4 && !(in >> a);
    } else if (op == "roll") {   // roll <1-100> | roll off (N5): every die the game rolls shows n
        c->op = Op::Roll;
        std::string word;
        ok = (bool)(in >> word) && !(in >> a);
        if (ok && word == "off") c->value = 0;
        else {
            c->value = atoi(word.c_str());
            ok = ok && c->value >= 1 && c->value <= 100;
        }
    } else if (op == "spell") {   // spell <member 0-3> <spell 0-58> <level 1-10> (N5): learnt (the SpellInd order; Fireball 8)
        c->op = Op::TeachSpell;
        ok = (bool)(in >> c->count >> c->name >> c->value) && c->count >= 0 && c->count < 4 && !(in >> a);
    } else if (op == "stat") {   // stat <member 0-3> <INT|WIL|DEX|END|STR|STAM|LV> <n> (stage T6)
        c->op = Op::Stat;
        int member, n;
        ok = (bool)(in >> member >> c->name >> n) && member >= 0 && member < 4 && n >= 0 && n <= 255 && !(in >> a);
        c->count = member;
        c->value = n;
    } else if (op == "place") {   // place <x> <y> <z> (K11a): the player there as it is, in the current cell
        c->op = Op::Place;
        ok = (bool)(in >> c->targetX >> c->targetY >> c->targetZ) && !(in >> a);
    } else if (op == "expect-standing") {   // expect-standing (K11b): the player touches ground and isn't falling
        c->op = Op::ExpectStanding;
        ok = !(in >> a);
    } else if (op == "guide") {   // guide (V1): log the quest guide's current steps
        c->op = Op::Guide;
        ok = !(in >> a);
    } else if (op == "where") {   // where [<note>] (K11a): log the player's place
        c->op = Op::Where;
        std::getline(in, c->name);
    } else if (op == "warp") {   // warp <map> <cellX> <cellY> [<x> <z> [<y>]] (stage T4; y: E5)
        c->op = Op::Warp;
        int map, cx, cy;
        ok = (bool)(in >> map >> cx >> cy);
        c->value = map;
        c->count = cx;
        c->timeout = cy;
        float x = -1.0f, z = -1.0f;
        float y = kPortWarpNoY;
        if (ok && (in >> x)) {
            ok = (bool)(in >> z);
            if (ok && !(in >> y)) y = kPortWarpNoY;   // (E5: the height, optional)
        }
        c->targetX = x;   // (the position within the cell; -1 the centre)
        c->targetZ = z;
        c->targetY = y;
        in.clear();
        ok = ok && !(in >> a);
    } else if (op == "save-as" || op == "load") {   // save-as <name> | load <name> (stage T5)
        c->op = op == "load" ? Op::Load : Op::SaveAs;
        if (op == "load") {   // (M23) the rest of the line: a report's save.sav path may hold spaces (--load-save)
            std::getline(in >> std::ws, c->name);
            while (!c->name.empty() && isspace((unsigned char)c->name.back())) c->name.pop_back();
            ok = !c->name.empty();
        } else {
            ok = (bool)(in >> c->name) && !(in >> a);
        }
    } else if (op == "win-battle" || op == "lose-battle") {   // (stage T3)
        c->op = Op::Battle;
        c->value = op == "win-battle";
        ok = !(in >> a);
    } else if (op == "skip") {   // skip on|off (stage T2)
        c->op = Op::Skip;
        ok = (bool)(in >> a) && (a == "on" || a == "off") && !(in >> c->name);
        c->value = a == "on";
    } else if (op == "story-begin" || op == "story-end") {   // (M16, made by story-run: port/story.h)
        c->op = op == "story-begin" ? Op::StoryBegin : Op::StoryEnd;
        std::string speed;   // (M17) `story-begin fast`
        c->value = (in >> speed) && speed == "fast" ? 1 : 0;
    } else if (op == "story-step" || op == "story-check" || op == "story-done" || op == "story-ready" || op == "story-at") {
        c->op = op == "story-step" ? Op::StoryStep : op == "story-check" ? Op::StoryCheck : op == "story-done" ? Op::StoryDone
              : op == "story-ready" ? Op::StoryReady : Op::StoryAt;
        ok = (bool)(in >> c->name);
        std::string rest;
        if (ok && c->op == Op::StoryAt && (in >> rest)) c->words.push_back(rest);
    } else if (op == "record-steps") {   // record-steps start|stop (M20): a story step recorded (port/record_steps.h)
        c->op = Op::RecordSteps;
        std::string word;
        ok = (bool)(in >> word) && (word == "start" || word == "stop") && !(in >> a);
        c->value = word == "start";
    } else if (op == "quit") {
        c->op = Op::Quit;
    } else {
        ok = false;
    }
    if (!ok) *why = "line " + std::to_string(line) + ": not a command: " + raw;
    return ok;
}

void Fail(const Command& c, const char* fmt, const char* a, int v, int now) {
    gRun.failures++;
    char buf[256];
    snprintf(buf, sizeof(buf), fmt, a, v, now);
    Port_Log("script line %d FAILED: %s (%s)", c.line, buf, c.text.c_str());
}

} // namespace

// K11g `start-game`: from the program's start to walking on the first map, as a player starts a new game (the title's
// New Game, the default name, the FOR THIS GAME page begun with Start (N10), the opening cinematic skipped with Start,
// the first conversation pressed through with A), run at turbo 8 (silent) with the skip tool on, so the game's state is the one playing it gives. Ends at turbo 1,
// skip off, walking.
const char* const kStartGame[] = {
    "turbo 8",
    "wait-until game 15 timeout 1800",
    "wait-until title 0 timeout 600",
    "wait 180",
    "press Start",
    "wait-until title 1 timeout 300",
    "wait 180",
    "press A",
    "wait-until title 2 timeout 300",
    "wait 180",
    "press Start",
    "wait 60",
    "press A",
    "wait-until title 12 timeout 300",   // N10: the "FOR THIS GAME" page after the name (its choices: the script's `enhance` lines hold)
    "wait 90",
    "press Start",                       // BEGIN
    "wait-until title 6 timeout 600",
    "wait-until game 14 timeout 600",
    "wait 120",
    "press Start",
    "wait-until game 12 timeout 1200",
    "skip on",
    "press-until game 1 A every 120 timeout 7200",
    "skip off",
    "wait 120",
    "turbo 1",
};

bool Port_ScriptSkipSplash() { return gRun.skipSplash; }

namespace {
// One line of a script (or a lead-in): comments and blanks skipped, `skip-splash` and `start-game` expanded.
bool AddLine(std::string raw, int line, std::string* why) {
    size_t hash = raw.find('#');
    if (hash != std::string::npos) raw.erase(hash);
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t' || raw.back() == '\r')) raw.pop_back();
    size_t start = raw.find_first_not_of(" \t");
    if (start == std::string::npos) return true;
    raw = raw.substr(start);
    if (raw == "skip-splash") {   // K11g: straight to the title (read at load: the splash comes before the first command)
        gRun.skipSplash = true;
        return true;
    }
    if (raw == "pak keep" || raw == "pak keep new") {   // U28: the script paks kept between runs (read at load)
        gRun.pakKeep = raw == "pak keep new" ? 2 : 1;
        return true;
    }
    if (Port_StoryIsLine(raw)) {   // (M16) story-run / story-point: the lines they stand for
        std::vector<std::string> lines;
        if (!Port_StoryExpand(raw, &lines, why)) {
            *why = "line " + std::to_string(line) + ": " + *why;
            return false;
        }
        for (const std::string& l : lines)
            if (!AddLine(l, line, why)) return false;
        return true;
    }
    if (raw == "start-game") {   // K11g: the new game, as every bug script started, fast
        for (const char* part : kStartGame) {
            Command c;
            if (!ParseLine(part, line, &c, why)) return false;
            c.text = std::string("start-game: ") + part;
            gRun.commands.push_back(c);
        }
        return true;
    }
    Command c;
    if (!ParseLine(raw, line, &c, why)) return false;
    gRun.commands.push_back(c);
    return true;
}
} // namespace

bool Port_ScriptLoad(const std::string& path, std::string* why) {
    gRun = Run();
    Port_EnhanceScripted();   // (stage L0): every enhancement ORIGINAL, nothing saved, the config not read
    std::ifstream in(path);
    if (!in) {
        *why = "can't read the script " + path;
        return false;
    }
    std::string raw;
    int line = 0;
    while (std::getline(in, raw)) {
        line++;
        if (!AddLine(raw, line, why)) return false;
    }
    gRun.active = true;
    if (gRun.pakKeep) {   // U28: the kept paks in place of the run's emptied ones (they were opened before the script)
        std::string pakWhy;
        if (!Port_ContPakUseKept(gRun.pakKeep == 2, &pakWhy)) {
            *why = "pak keep: " + pakWhy;
            return false;
        }
    }
    Port_Log("script: %s (%zu commands)", path.c_str(), gRun.commands.size());
    return true;
}

std::vector<std::string> Port_PlayHereLines(const std::string& warpArgs) {
    // (A warp into another region lands on the asked spot too: measured on Linux, Terminor (3, 5) at (12, 5). A spot
    // the game finds no ground under puts the player at the region's way in: Port Saiid (1, 1) at (30, 60).)
    return {"start-game", "warp " + warpArgs, "wait 30"};
}

bool Port_ScriptLoadLeadIn(const std::vector<std::string>& lines, const char* name, std::string* why) {
    gRun = Run();   // (the player's enhancements and config are left alone: this is a player's run)
    gRun.leadIn = true;
    for (size_t i = 0; i < lines.size(); i++)
        if (!AddLine(lines[i], (int)i + 1, why)) return false;
    gRun.active = true;
    Port_Log("lead-in: %s (%zu commands)", name, gRun.commands.size());
    return true;
}

bool Port_ScriptActive() { return gRun.active; }
int Port_ScriptFailures() { return gRun.failures; }
int Port_ScriptLine() { return gRun.active && gRun.next < gRun.commands.size() ? gRun.commands[gRun.next].line : 0; }

bool Port_ScriptStep(const Port_GameStatus& st, u32 retrace) {
    if (!gRun.active) return false;
    gRun.buttons = gRun.held;
    gRun.stickX = gRun.stickY = 0;
    gRun.camX = gRun.camHeldX;
    gRun.camY = gRun.camHeldY;
    // run commands until one needs this retrace (a press or a wait), or the script ends
    while (gRun.next < gRun.commands.size()) {
        const Command& c = gRun.commands[gRun.next];
        if (!gRun.started) {
            gRun.started = true;
            gRun.startRetrace = retrace;
            gRun.lastPress = 0;
            gRun.phase = 0;
            gRun.left = c.count;
        }
        u32 elapsed = retrace - gRun.startRetrace;
        bool done = false;
        switch (c.op) {
        case Op::Wait:
            if ((int)elapsed >= c.count) done = true;
            else return true;
            break;
        case Op::WaitUntil: {
            int now = StateOf(c.what, st);
            if (now == c.value) {
                Port_Log("script line %d: %s %d at retrace %u", c.line, WhatName(c.what), c.value, retrace);
                done = true;
            } else if ((int)elapsed >= c.timeout) {
                Fail(c, "%s never became %d (it is %d)", WhatName(c.what), c.value, now);
                done = true;
            } else {
                return true;
            }
            break;
        }
        case Op::Press:
            if (gRun.phase == 0 && gRun.left > 0) {
                gRun.buttons |= c.buttons;
                gRun.left--;
                return true;
            }
            if (gRun.phase == 0) {
                gRun.phase = 1;
                gRun.left = 5;
            }
            if (gRun.left > 0) {
                gRun.left--;
                return true;
            }
            done = true;
            break;
        case Op::PressUntil: {
            int now = StateOf(c.what, st);
            if (now == c.value) {
                Port_Log("script line %d: %s %d at retrace %u", c.line, WhatName(c.what), c.value, retrace);
                done = true;
            } else if ((int)elapsed >= c.timeout) {
                Fail(c, "%s never became %d (it is %d)", WhatName(c.what), c.value, now);
                done = true;
            } else {
                if (elapsed % c.count < 5)   // held 5 reads, then released; a sequence's sets in turn
                    gRun.buttons |= c.sequence[(elapsed / c.count) % c.sequence.size()];
                return true;
            }
            break;
        }
        case Op::Stick:
            if (gRun.left == c.count) {
                if (int popup = Port_ToolsTrekPopup(); popup > 0)   // (the story tour: the stick would do nothing)
                    Port_Log("script line %d: the game is paused by %s: the stick reaches nothing", c.line,
                             Port_ToolsTrekPopupName(popup));
            }
            if (gRun.left > 0) {
                gRun.stickX = c.x;
                gRun.stickY = c.y;
                gRun.left--;
                return true;
            }
            done = true;
            break;
        case Op::Expect: {
            int now = StateOf(c.what, st);
            if (now != c.value) Fail(c, "%s is not %d (it is %d)", WhatName(c.what), c.value, now);
            done = true;
            break;
        }
        case Op::ExpectStat: {
            int stat = -1;
            for (int i = 0; i < 7; i++)
                if (c.name == Port_ToolsStatName(i)) stat = i;
            int now = stat < 0 ? -1 : Port_ToolsPartyStat(c.count, stat, true);
            if (now != c.value) {
                char what[64];
                snprintf(what, sizeof(what), "member %d's %s", c.count, c.name.c_str());
                Fail(c, "%s is not %d (it is %d)", what, c.value, now);
            }
            done = true;
            break;
        }
        case Op::ExpectNpc: {   // K11f: none of that character in the cell fails either way (the wrong cell)
            int now = Port_ToolsNpc(c.count);
            if (now < 0) Fail(c, "no talking NPC %s in this cell (on=%d, %d)", c.name.c_str(), c.value, now);
            else if (now != c.value) Fail(c, "NPC %s is not shown=%d (it is %d)", c.name.c_str(), c.value, now);
            done = true;
            break;
        }
        case Op::ExpectText:   // (N5)
        case Op::ExpectPopupText: {   // (the test audit, B62)
            const char* where = c.op == Op::ExpectText ? "the battle text" : "the popup";
            std::string have = c.op == Op::ExpectText ? Port_ToolsCombatText() : Port_ToolsPopupText(), want = c.name;
            for (char& ch : have) ch = (char)tolower((unsigned char)ch);
            for (char& ch : want) ch = (char)tolower((unsigned char)ch);
            if (have.find(want) != std::string::npos) {
                Port_Log("script line %d: %s has \"%s\" at retrace %u: %s", c.line, where, c.name.c_str(), retrace, have.c_str());
                done = true;
            } else if ((int)elapsed >= c.timeout) {
                Port_Log("script line %d FAILED: %s has no \"%s\" (it is \"%s\")", c.line, where, c.name.c_str(), have.c_str());
                gRun.failures++;
                done = true;
            } else {
                return true;
            }
            break;
        }
        case Op::ExpectAutosaves: {   // (O2)
            int now = Port_AutosaveCount();
            if (now != c.value) Fail(c, "autosaves made: not %s (it is %d)", std::to_string(c.value).c_str(), now, 0);
            done = true;
            break;
        }
        case Op::ExpectHP: {   // (B07)
            int now = Port_ToolsPartyHP(c.count);
            if (now != c.value) Fail(c, "member %s's HP is not %d (it is %d)", std::to_string(c.count).c_str(), c.value, now);
            done = true;
            break;
        }
        case Op::ExpectEffects: {   // (U108)
            int now = Port_ToolsPartyEffects(c.count);
            if (now != c.value)
                Fail(c, "member %s's potions and spells running are not %d (they are %d)", std::to_string(c.count).c_str(),
                     c.value, now);
            done = true;
            break;
        }
        case Op::Doors:   // (E05)
            Port_ToolsDoors(c.value);
            done = true;
            break;
        case Op::Drink:   // (U28)
            if (!Port_ToolsDrink(c.value, (u16)c.count)) Fail(c, "drink %s: refused", c.name.c_str(), 0, 0);
            done = true;
            break;
        case Op::Give:   // (Q22)
            if (!Port_ToolsGive((u16)c.count, c.value)) {
                Port_Log("script line %d FAILED: give %s %d", c.line, c.name.c_str(), c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Watchdog:   // (P5)
            Port_WatchdogSetSeconds(c.value);
            done = true;
            break;
        case Op::Freeze:     // (P5)
            Port_WatchdogTestFreeze(c.value);
            done = true;
            break;
        case Op::ExpectFreezes: {   // (P5)
            int now = Port_WatchdogFreezes();
            if (now != c.value) Fail(c, "freeze reports: not %s but %d", std::to_string(c.value).c_str(), now, 0);
            done = true;
            break;
        }
        case Op::Equip:     // (K10b)
        case Op::Unequip: {
            bool done2 = c.op == Op::Equip ? Port_ToolsEquip(c.value, (u16)c.count) : Port_ToolsUnequip(c.value, (u16)c.count);
            if (!done2) Fail(c, "%s: refused (member %d)", c.name.c_str(), c.value, 0);
            done = true;
            break;
        }
        case Op::SetCharges:   // (K10b)
            if (!Port_ToolsSetCharges(c.sequence[0], (u16)c.count, c.value)) Fail(c, "%s: not worn, or no spell (charges %d)", c.name.c_str(), c.value, 0);
            done = true;
            break;
        case Op::ExpectCharges: {   // (K10b)
            int now = Port_ToolsCharges(c.sequence[0], (u16)c.count);
            if (now != c.value) Fail(c, "item %s: the worn one's charges are not %d but %d", c.name.c_str(), c.value, now);
            done = true;
            break;
        }
        case Op::ExpectItem: {   // (Q22)
            int now = Port_ToolsItemCount((u16)c.count);
            if (now != c.value) Fail(c, "item %s: the pack holds not %d but %d", c.name.c_str(), c.value, now);
            done = true;
            break;
        }
        case Op::Fall:   // (Q21): at the next controller read
            Port_ToolsRequestFall(c.count);
            done = true;
            break;
        case Op::SetHP:   // (B07)
            if (!Port_ToolsPartySetHP(c.count, c.value)) {
                Port_Log("script line %d FAILED: hp %d %d (no such member)", c.line, c.count, c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::ExpectEnhance: {   // (stage L0)
            int now = Port_EnhanceLevel((u8)c.count);
            if (now != c.value)
                Fail(c, "enhancement %s is not setting %d (it is %d)", c.name.c_str(), c.value, now);
            done = true;
            break;
        }
        case Op::ExpectFlag: {
            int flag = Port_ToolsFlagFind(c.name.c_str());
            bool now = flag >= 0 && Port_ToolsFlagGet(flag);
            if (flag < 0 || now != (c.value != 0)) Fail(c, "flag %s is not on=%d (it is %d)", c.name.c_str(), c.value, now ? 1 : 0);
            done = true;
            break;
        }
        case Op::ExpectAudio: {
            // loud: RMS over the last N buffers above -60 dBFS; heard: their peak above -50 dBFS (sparse sounds);
            // silent: their peak below -80 dBFS
            float rms = -99, peak = -99;
            bool have = Port_AudioLevels(c.count, &rms, &peak);
            bool ok = have && (c.value == 1 ? rms > -60.0f : c.value == 2 ? peak > -50.0f : peak < -80.0f);
            const char* level = c.value == 1 ? "loud" : c.value == 2 ? "heard" : "silent";
            char got[96];
            snprintf(got, sizeof(got), "RMS %.1f, peak %.1f dBFS over the last %d retraces%s", rms, peak, c.count,
                     have ? "" : " (not that many yet)");
            if (!ok) {
                gRun.failures++;
                Port_Log("script line %d FAILED: the sound isn't %s: %s (%s)", c.line, level, got, c.text.c_str());
            } else {
                Port_Log("script line %d: the sound is %s: %s", c.line, level, got);
            }
            done = true;
            break;
        }
        case Op::AudioDump:
            if (c.name == "stop") Port_AudioDumpStop();
            else Port_AudioDumpStart(c.name);
            done = true;
            break;
        case Op::SaveTest: {
            std::string report;
            bool ok = Port_SaveRoundTrip(&report);
            Port_Log("script line %d: save round trip %s: %s", c.line, ok ? "passed" : "FAILED", report.c_str());
            if (!ok) gRun.failures++;
            done = true;
            break;
        }
        case Op::StateDump: {   // U28
            std::string why;
            if (!Port_StateDump(c.name, &why)) Fail(c, "state-dump: %s", why.c_str(), 0, 0);
            done = true;
            break;
        }
        case Op::StateCompare: {   // U28: a failure for each difference not allowed
            std::string why;
            int failures = 0, allowed = 0;
            if (!Port_StateCompare(c.name, c.words, &failures, &allowed, &why)) Fail(c, "state-compare: %s", why.c_str(), 0, 0);
            else if (failures) Fail(c, "state-compare: %s: %d keys differ", c.name.c_str(), failures, 0);
            else Port_Log("script line %d: state-compare %s passed (%d allowed differences)", c.line, c.name.c_str(), allowed);
            done = true;
            break;
        }
        case Op::AutosaveDue:   // U28
            Port_AutosaveDue();
            done = true;
            break;
        case Op::Report:   // (stage J) as F11: written at the next frame, with its screenshot; (M23) with a note; where nothing is drawn
                           // (Linux) the report is written here
            Port_ReportSetNote(c.name.c_str());
            Port_ReportRequest();
            if (!Port_ScreenshotAvailable()) Port_ReportTakePending();
            done = true;
            break;
        case Op::Screenshot:
            // taken from the frame drawn this retrace. PORT (2026-11-02): the next line waits for it: run in the
            // same retrace, a line that closed a box (`press B`) closed it before the frame was drawn, and the shot
            // missed it (the pause menu's quit box, S9; the controls panel, S11). Where nothing is drawn (Linux) the
            // next line waits the same retrace (2026-11-23, the test audit: it went on at once there, so every shot
            // put Windows a retrace behind Linux and the recorded sounds differed; now a script runs the same
            // retraces on both, and check everything's sound SHA-1s are the same on both).
            if (gRun.phase == 0) {
                Port_ScreenshotRequest(c.name);
                gRun.phase = 1;
                return true;
            } else if (!Port_ScreenshotPending()) {
                done = true;
            } else if ((int)elapsed >= 120) {
                Port_Log("script line %d: screenshot %s not taken in 120 retraces (no frame drawn); going on", c.line, c.name.c_str());
                done = true;
            } else {
                return true;
            }
            break;
        case Op::WalkTo: {
            // steer the stick towards the point (up is the way the camera looks), until there or no longer walking
            if (!st.walking) {
                Port_Log("script line %d: stopped walking at retrace %u (game state %d)", c.line, retrace, st.gameState);
                done = true;
                break;
            }
            if (int popup = Port_ToolsTrekPopup(); popup > 0) {   // (the story tour: the stick would reach nothing)
                Fail(c, "the game is paused by %s", Port_ToolsTrekPopupName(popup), 0, 0);
                done = true;
                break;
            }
            float dx = c.targetX - st.playerX, dz = c.targetZ - st.playerZ;
            float dist = sqrtf(dx * dx + dz * dz);
            if (dist <= (float)c.count) {
                Port_Log("script line %d: at (%.1f, %.1f) at retrace %u", c.line, st.playerX, st.playerZ, retrace);
                done = true;
                break;
            }
            if ((int)elapsed >= c.timeout) {
                char where[64];
                snprintf(where, sizeof(where), "(%.1f, %.1f), %.1f away", st.playerX, st.playerZ, dist);
                Fail(c, "%s (%d, %d) was never reached", "the point", (int)c.targetX, (int)c.targetZ);
                Port_Log("script line %d: still at %s", c.line, where);
                done = true;
                break;
            }
            dx /= dist;
            dz /= dist;
            float up = dx * st.cameraX + dz * st.cameraZ;          // along the camera's look
            float right = dx * -st.cameraZ + dz * st.cameraX;      // to its right
            gRun.stickX = (s8)(right * 80.0f);
            gRun.stickY = (s8)(up * 80.0f);
            return true;
        }
        case Op::Hold:
            gRun.held = c.buttons;
            done = true;
            break;
        case Op::Release:
            gRun.held = 0;
            done = true;
            break;
        case Op::Video:
            selectResMode((u8)c.value);   // as the options menu does; applied when no frame is being drawn
            Port_Log("script line %d: video mode %d", c.line, c.value);
            done = true;
            break;
        case Op::Filter2D:   // (stage F; port/image2d.h)
            if (c.count < 0) Port_Image2DSetSetting((Port_Image2DFilter)c.value);
            else Port_Image2DSetOverride((Port_Image2DKind)c.count, c.value);
            Port_Log("script line %d: 2D filter %s for %s", c.line, Port_Image2DFilterName((Port_Image2DFilter)c.value),
                     c.count == -1 ? "the setting" : c.name.c_str());
            done = true;
            break;
        case Op::Picture:   // (stage H): as the options line does, so the program applies it too
            if (Port_PictureGetSetting() != (Port_PictureShape)c.value) Port_PictureOptionFlip();
            Port_Log("script line %d: picture %s", c.line, c.value ? "wide" : "4:3");
            done = true;
            break;
        case Op::Camera:   // (stage I2): as Stick, for the camera stick
            gRun.camHeldX = gRun.camHeldY = 0;   // (P1: any camera line ends a held one)
            if (c.value == 1) {   // (P1) held: pushed from now on, until the next camera line
                gRun.camX = gRun.camHeldX = c.x;
                gRun.camY = gRun.camHeldY = c.y;
                done = true;
                break;
            }
            if (gRun.left > 0) {
                gRun.camX = c.x;
                gRun.camY = c.y;
                gRun.left--;
                return true;
            }
            gRun.camX = gRun.camY = 0;
            done = true;
            break;
        case Op::Cheat:   // (stage T8)
            if (!Port_ToolsCheat(c.name.c_str(), c.value)) {
                Port_Log("script line %d FAILED: cheat %s", c.line, c.name.c_str());
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Battles:   // (the cell tour)
            Port_ToolsSetNoBattles(c.value == 0);
            done = true;
            break;
        case Op::God:   // (stage T9)
            Port_ToolsSetGod(c.value != 0);
            done = true;
            break;
        case Op::Mouse:   // (U45)
            Port_MouseMenuSetEnabled(true);   // (the test's: whatever the player's setting)
            Port_MouseScriptUse();
            Port_MouseSetPointer(c.targetX, c.targetZ);
            if (c.value == 1) Port_MouseLeftPress();
            else if (c.value == 2) Port_MouseAddWheel(1.0f);
            else if (c.value == 3) Port_MouseAddWheel(-1.0f);
            else if (c.value == 4) {
                Port_MouseLeftPress();
                Port_MouseScriptLeftHeld(true);
            } else if (c.value == 5) Port_MouseScriptLeftHeld(false);
            Port_Log("script line %d: the pointer at (%.0f, %.0f)%s", c.line, c.targetX, c.targetZ,
                     c.value == 1 ? ", a click" : c.value == 2 ? ", the wheel up" : c.value == 3 ? ", the wheel down"
                     : c.value == 4 ? ", held" : c.value == 5 ? ", let go" : "");
            done = true;
            break;
        case Op::HeapPoison:   // (the test audit, B83)
            Port_SetHeapPoison(c.value != 0);
            Port_Log("tools: heap poison %s", c.value ? "on: the game's freed memory is filled with 0xA5" : "off");
            done = true;
            break;
        case Op::Place:   // (K11a)
            if (int popup = Port_ToolsTrekPopup(); popup > 0)   // U20: not under a popup (a scene started under it)
                Fail(c, "the game is paused by %s", Port_ToolsTrekPopupName(popup), 0, 0);
            else Port_ToolsPlace(c.targetX, c.targetY, c.targetZ);
            done = true;
            break;
        case Op::Use:   // (K11k; in a battle the spell tour's item use)
            if (st.appState == 1 && st.gameState == 2) {
                if (!Port_ToolsRequestUse(c.count, c.timeout, c.name == "spot", c.targetX, c.targetZ)) {
                    Port_Log("script line %d FAILED: use (in a battle) %d", c.line, c.count);
                    gRun.failures++;
                }
            } else if (c.value < 0 || c.timeout != -1 || c.name == "spot" || !Port_ToolsUse(c.value)) {
                Port_Log("script line %d FAILED: use %d%s", c.line, c.value, c.value < 0 || c.timeout != -1 || c.name == "spot" ? " (an item use: only in a battle)" : "");
                gRun.failures++;
            }
            done = true;
            break;
        case Op::ShopLog: Port_ToolsShopLog(); done = true; break;
        case Op::TrainerLog: Port_ToolsTrainerLog(); done = true; break;
        case Op::MenuJob:   // (the shop tour)
            if (!Port_ToolsRequestMenuJob(c.value, c.count)) {
                Port_Log("script line %d FAILED: %s %d", c.line, c.value == 1 ? "buy" : c.value == 2 ? "sell" : c.value == 3 ? "train spells" : "train skills", c.count);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Answer:   // (the dialogue tour)
            if (!Port_ToolsRequestAnswer(c.value)) {
                Port_Log("script line %d FAILED: answer %d", c.line, c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Walk:   // (the spell tour)
            if (!Port_ToolsRequestWalk(c.count, c.timeout == 1, c.targetX, c.targetZ)) {
                Port_Log("script line %d FAILED: walk", c.line);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Cast:   // (the spell tour)
            if (!Port_ToolsRequestCast(c.value, c.count, c.timeout == 1, c.targetX, c.targetZ)) {
                Port_Log("script line %d FAILED: cast %d", c.line, c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Fight:   // (the battle tour)
            if (!Port_ToolsFight(c.value)) {
                Port_Log("script line %d FAILED: fight %d", c.line, c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::CampAmbush:
            if (!Port_ToolsCampAmbush(c.value, c.count)) {
                Port_Log("script line %d FAILED: camp-ambush %d %d", c.line, c.value, c.count);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Turns:
            if (!Port_ToolsRequestTurns(c.value)) {
                Port_Log("script line %d FAILED: turns %d", c.line, c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Dialogue:   // (the battle tour)
            if (c.timeout >= 0 ? !Port_ToolsDialogueAt(c.value, c.timeout, c.count) : !Port_ToolsDialogue(c.value, c.count)) {
                Port_Log("script line %d FAILED: dialogue %d", c.line, c.value);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Talk:   // (K11j)
            if (!Port_ToolsTalk(c.count)) {
                Port_Log("script line %d FAILED: talk %s", c.line, c.name.c_str());
                gRun.failures++;
            }
            done = true;
            break;
        case Op::SetGold:   // (K11j)
            if (!Port_ToolsSetGold((u32)std::stoull(c.name))) {
                Port_Log("script line %d FAILED: gold %s", c.line, c.name.c_str());
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Dismiss:   // (K11c)
            if (!Port_ToolsDismiss(c.name.c_str())) {
                Port_Log("script line %d FAILED: dismiss %s", c.line, c.name.c_str());
                gRun.failures++;
            }
            done = true;
            break;
        case Op::ExpectStanding:   // (K11b)
            if (!Port_ToolsStanding()) {
                Port_Log("script line %d FAILED: the player isn't standing", c.line);
                Port_ToolsWhere("expect-standing");
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Guide:   // (V1)
            Port_GuideLog();
            done = true;
            break;
        case Op::Where:   // (K11a)
            Port_ToolsWhere(c.name.c_str());
            done = true;
            break;
        case Op::Noclip:   // (stage T11)
            Port_ToolsSetNoclip(c.value != 0);
            done = true;
            break;
        case Op::Time:   // (stage T10)
            if (!Port_ToolsSetTime(c.value, c.count)) {
                Port_Log("script line %d FAILED: time (no world)", c.line);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Weather:
            if (!Port_ToolsSetWeather(c.value, c.targetX)) {
                Port_Log("script line %d FAILED: weather (no world)", c.line);
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Encounter: {   // (stage T7)
            int ents[12];
            for (size_t i = 0; i < c.sequence.size() && i < 12; i++) ents[i] = c.sequence[i];
            Port_ToolsRequestEncounter(ents, (int)c.sequence.size());
            done = true;
            break;
        }
        case Op::Flag: {   // (stage T6)
            int flag = Port_ToolsFlagFind(c.name.c_str());
            if (flag < 0) {
                Port_Log("script line %d FAILED: no flag named %s", c.line, c.name.c_str());
                gRun.failures++;
            } else Port_ToolsFlagSet(flag, c.value != 0);
            done = true;
            break;
        }
        case Op::Recruit:
            if (!Port_ToolsRecruit(c.name.c_str())) {
                Port_Log("script line %d FAILED: recruit %s", c.line, c.name.c_str());
                gRun.failures++;
            }
            done = true;
            break;
        case Op::Stat: {
            int stat = -1;
            for (int i = 0; i < 7; i++)
                if (c.name == Port_ToolsStatName(i)) stat = i;
            if (stat < 0 || !Port_ToolsPartySetStat(c.count, stat, c.value)) {
                Port_Log("script line %d FAILED: stat %d %s %d", c.line, c.count, c.name.c_str(), c.value);
                gRun.failures++;
            }
            done = true;
            break;
        }
        case Op::Roll: {   // (N5)
            Port_ToolsForceRoll(c.value);
            done = true;
            break;
        }
        case Op::TeachSpell: {   // (N5)
            if (!Port_ToolsPartyTeachSpell(c.count, atoi(c.name.c_str()), c.value)) {
                Port_Log("script line %d FAILED: spell %d %s %d", c.line, c.count, c.name.c_str(), c.value);
                gRun.failures++;
            }
            done = true;
            break;
        }
        case Op::Skill: {   // (N3)
            int skill = Port_ToolsSkillByName(c.name.c_str());
            if (skill < 0 || !Port_ToolsPartySetSkill(c.count, skill, c.value)) {
                Port_Log("script line %d FAILED: skill %d %s %d", c.line, c.count, c.name.c_str(), c.value);
                gRun.failures++;
            }
            done = true;
            break;
        }
        case Op::Warp:   // (stage T4)
            // U20: not under a popup: the popup goes along and a scene the arrival starts runs under it, which the
            // widget list (ROM code) doesn't survive (story tour, story-4: a crash in WidgetHandler::Tick)
            if (int popup = Port_ToolsTrekPopup(); popup > 0)
                Fail(c, "the game is paused by %s", Port_ToolsTrekPopupName(popup), 0, 0);
            else Port_ToolsRequestWarp(c.value, c.count, c.timeout, c.targetX, c.targetZ, c.targetY);
            done = true;
            break;
        case Op::SaveAs:   // (stage T5): done at the next controller read
            Port_ToolsRequestSave(c.name.c_str());
            done = true;
            break;
        case Op::Load:
            if (c.name == "last-report") {   // (M23) the save of the report written last in this run
                std::string name = "report-" + std::filesystem::path(Port_ReportLastFolder()).filename().string();
                Port_ToolsRequestLoad(name.c_str());
            } else Port_ToolsRequestLoad(c.name.c_str());
            done = true;
            break;
        case Op::Battle:   // (stage T3)
            Port_ToolsRequestBattle(c.value != 0);
            done = true;
            break;
        case Op::Skip:   // (stage T2)
            Port_ToolsSetSkip(c.value != 0);
            done = true;
            break;
        case Op::Turbo:   // (stage T1)
            Port_ToolsSetTurbo(c.value);
            done = true;
            break;
        case Op::Enhance:   // (stage L0)
            Port_EnhanceSet((u8)c.count, (u8)c.value, false);
            done = true;
            break;
        case Op::Controls:   // (S11)
            if (c.value >= 0) Port_ControlsSetDevice(c.value);
            Port_ControlsToggle();
            Port_Log("script line %d: controls (page %d)", c.line, Port_ControlsOpenPage());
            done = true;
            break;
        case Op::Sprint:   // (stage I0; U96: 10 / 11 RUN SPEED)
            if (c.value >= 30) Port_ShopSwitchScriptAsks(c.value == 31);   // (U114)
            else if (c.value >= 20) Port_InvSectionsSet(c.value == 21);   // (U98)
            else if (c.value >= 10) Port_RunSpeedSet(c.value == 11);
            else Port_SprintSet(c.value != 0);
            done = true;
            break;
        case Op::Render:   // (stage F): the program applies it before the next frame
            Port_Image2DRequestRenderHeight(c.value);
            Port_Log("script line %d: frame height %s", c.line, c.value ? std::to_string(c.value).c_str() : "the window's");
            done = true;
            break;
        case Op::StoryBegin:   // (M16, M17)
            Port_StoryBegin(retrace, c.value != 0);
            done = true;
            break;
        case Op::StoryStep:
            Port_StoryStepStart(c.name, retrace, gRun.failures);
            done = true;
            break;
        case Op::StoryCheck: {
            std::string why;
            if (!Port_StoryCheck(c.name, &why)) {
                Port_Log("script line %d FAILED: %s", c.line, why.c_str());
                gRun.failures++;
            }
            if (Port_StoryStepFailing(gRun.failures)) {   // stop before the step's save: its point stays as it was
                Port_StoryStepDone(c.name, retrace, gRun.failures, false);
                if (gRun.problem.empty()) gRun.problem = "The story run stopped at step " + c.name + " (logs/story-run.txt says why).";
                gRun.next = gRun.commands.size();
            }
            done = true;
            break;
        }
        case Op::StoryDone:
            if (!Port_StoryStepDone(c.name, retrace, gRun.failures)) {   // (the run stops at the step that failed)
                if (gRun.problem.empty()) gRun.problem = "The story run stopped at step " + c.name + " (logs/story-run.txt says why).";
                gRun.next = gRun.commands.size();
            }
            done = true;
            break;
        case Op::StoryEnd:
            Port_StoryEnd(retrace, gRun.failures);
            done = true;
            break;
        case Op::StoryReady: {
            std::string why;
            if (!Port_StoryPointReady(c.name, &why)) {
                Port_Log("script line %d FAILED: %s", c.line, why.c_str());
                gRun.failures++;
                if (gRun.problem.empty()) gRun.problem = why;
                gRun.next = gRun.commands.size();
            }
            done = true;
            break;
        }
        case Op::StoryAt:
            Port_StoryPointAt(c.name + (c.words.empty() ? "" : " (profile " + c.words[0] + ")"));
            done = true;
            break;
        case Op::RecordSteps:   // (M20)
            if (c.value) Port_RecordStepsStart();
            else if (!Port_RecordStepsStop()) Fail(c, "%sno recording to stop, or its file couldn't be written", "", 0, 0);
            done = true;
            break;
        case Op::Quit:
            gRun.next = gRun.commands.size();
            done = true;
            break;
        }
        if (done) {
            gRun.next++;
            gRun.started = false;
        }
    }
    gRun.active = false;
    if (gRun.leadIn) {   // (E5 play-here) the player takes over; the window stays open
        Port_Log("lead-in: ended at retrace %u, %d failure(s); the player has the controls", retrace, gRun.failures);
        if (!gRun.problem.empty()) Port_ProblemBox(gRun.problem);   // (a story point that couldn't be loaded: told)
        return true;
    }
    Port_AudioDumpStop();   // a dump still open ends with the script (A6 S4)
    // the display lists of the run (A5 G1: the walker is the graphics handler during a script): any finding fails it
    Port_GfxWalkReport();
    Port_TexReport();
    Port_Image2DReport();
    if (Port_GfxWalkFindingCount()) {
        Port_Log("script: the display lists have %u finding(s) (see \"gfx walk\" above; port/gfx_walk.h)",
                 Port_GfxWalkFindingCount());
        gRun.failures++;
    }
    Port_Log("script: ended at retrace %u, %d failure(s)", retrace, gRun.failures);
    if (Port_ScreenshotChanged())   // (M25: flagged, not a failure: a picture changes when the art does)
        Port_Log("script: %d screenshot(s) CHANGED from their approved copies (screens/compare.txt, screens/changed/)", Port_ScreenshotChanged());
    return false;
}

void Port_ScriptPads(OSContPad* pads) {
    if (!gRun.active) return;
    pads[0].button = gRun.buttons;
    pads[0].stick_x = gRun.stickX;
    pads[0].stick_y = gRun.stickY;
    pads[0].right_stick_x = gRun.camX;
    pads[0].right_stick_y = gRun.camY;
    pads[0].err_no = 0;
}
