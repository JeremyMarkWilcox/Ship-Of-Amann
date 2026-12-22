// PORT: the controls pop-up (stage S11): see port/controls_help.h.
#include "port/controls_help.h"
#include "port/pad.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "port/guide.h"
#include "port/shadow_plate.h"   // U69
#include "globals.h"
#include "game/game.h"
#include "unkStructs.h"
#include "borg/borg8.h"
#include <chrono>   // (U83)
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/debugBG.h"
#include "ui/widgets/optionsMenu.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
// A line: what it does, and either N64 button bits (the player's bindings) or fixed names for the pad and the keys.
struct Line {
    const char* what;
    u16 bits;
    const char* pad;   // (bits 0)
    const char* key;
};
struct Page {
    const char* title;
    Line lines[10];
};
const u16 kA = 0x8000, kB = 0x4000, kZ = 0x2000, kStart = 0x1000, kL = 0x0020, kR = 0x0010;
const u16 kCUp = 0x0008, kCDown = 0x0004, kCLeft = 0x0002, kCRight = 0x0001;
const u16 kDUp = 0x0800;   // (V1: the quest guide's line)
const Line kMove = { "Move", 0, "D-pad or left stick", "Arrows or W A S D" };

const Page kPages[PORT_CONTROLS_PAGES] = {
    { "TITLE", { kMove, { "Choose", kA }, { "Back", kB } } },
    { "MAP",
      { { "Walk", 0, "Left stick", "W A S D" },
        { "Sprint on or off", PORT_BTN_SPRINT },
        { "Sneak, hold", kZ },
        { "Use, talk, open", kA },
        { "Portraits and map", kB },
        { "Next step, quest guide", kDUp },   // (V1: shown only with the guide on)
        { "Turn the camera", 0, "Right stick", "Mouse" },
        { "Pause menu", kStart } } },
    { "BATTLE",
      { { "Move, your turn", 0, "Left stick", "W A S D" },
        { "Choose, confirm", kA },
        { "End the turn", kZ | kL },
        { "Spells and skills, hold", kCDown },
        { "Items, hold", kCUp },
        { "Pick a target", 0, "Stick or D-pad", "A, D or arrows" },
        { "Turn the camera", 0, "Right stick", "Hold E, W A S D" },
        { "Battle menu", kStart } } },
    { "MENU",
      { kMove,
        { "Choose", kA },
        { "Back", kB },
        { "Pages", kL | kR },
        { "Another member", kCLeft | kCRight },
        { "Inventory or skills section", kCUp },   // (U98d, U102: with INVENTORY SECTIONS)
        { "Item details, hold", kCDown },
        { "Close the menu", kStart } } },
    { "SHOP",
      { { "Move", 0, "D-pad up, down", "Arrows up, down" },
        { "Shop or party list", 0, "D-pad left, right", "Arrows left, right" },
        { "Buy or sell", kA },
        { "Section, member or pack", kCUp },   // (U100, U101: with INVENTORY SECTIONS; ORIGINAL: C-up appraises)
        { "Appraise, shop's side", kZ },   // (U100)
        { "Equip, your side", kZ },   // (U99)
        { "Another member", kCLeft | kCRight },   // (U97)
        { "Item details, hold", kCDown },
        { "Leave", kB } } },
    { "TRAINER", { kMove, { "Train", kA }, { "Skills section", kCUp }, { "Details, hold", kCDown }, { "Leave", kB } } },   // (U102)
    { "CONVERSATION",
      { { "Next line, answer", kA },
        { "Pick an answer", 0, "D-pad or left stick", "Arrows or W A S D" },
        { "Skip to the question", 0, "Hold Start 1.5 seconds", "Hold Space 1.5 seconds" } } },
    { "CINEMATIC", { { "Skip", kStart } } },
};

int sPage = PORT_CONTROLS_CLOSED;
int sDevice = 0;           // 0 keyboard, 1 pad
bool sViewHeld = false;
bool sBHeld = true;        // (B is taken on a press: down when the panel opened doesn't close it)
u16 sSwallow = 0;          // buttons held when it closed: kept from the game until let go (no press reaches it)
// (U69) the panel: the game's ragged shadow picture over its box, then its lines
class PlatePanel : public WidgetDebugBG {
  public:
    PlatePanel() : WidgetDebugBG(10, 8, 6, 225) {}
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) override {
        g = Port_ShadowPlate(g, posX, posY, posX + width, posY + height, 235);
        return RenderChildren(g, x0, y0, x1, y1);
    }
};
BaseWidget* sPanel = NULL;
int sBuiltPage = -1, sBuiltDevice = -1;

int CurrentPage() {
    if (!Port_GameBooted() || gGlobals.appstate != 1) return PORT_CONTROLS_TITLE;
    switch (gGlobals.gameStateA) {
        case GameStateA_Combat: return PORT_CONTROLS_BATTLE;
        case GameStateA_Pause:
        case GameStateA_8: return PORT_CONTROLS_PAUSE;
        case GameStateA_5: return PORT_CONTROLS_TRAINER;
        case GameStateA_6:
        case GameStateA_7: return PORT_CONTROLS_SHOP;
        case GameStateA_Dialog: return PORT_CONTROLS_CONVERSATION;
        case GameStateA_Cinematic:
        case GameStateA_Credits: return PORT_CONTROLS_CINEMATIC;
        case GameStateA_1:
            if (gGlobals.scene.diaClass && gGlobals.scene.diaClass->menu) return PORT_CONTROLS_CONVERSATION;
            return PORT_CONTROLS_MAP;
        default: return PORT_CONTROLS_TITLE;
    }
}

// The bindings of `bits` on the device shown ("A, B"; "" when none)
std::string Keys(const Line& l, int device) {
    if (!l.bits) return device ? l.pad : l.key;
    std::string out;
    for (u16 bit = 0x8000; bit; bit >>= 1) {
        if (!(l.bits & bit)) continue;
        char text[96];
        Port_PadBindingText(bit, text, sizeof(text));   // "<pad> / <keys>"
        std::string s = text;
        size_t cut = s.find(" / ");
        std::string part = cut == std::string::npos ? s : device ? s.substr(0, cut) : s.substr(cut + 3);
        if (part.empty() || part == "-") continue;
        if (!out.empty()) out += ", ";
        out += part;
    }
    return out;
}

WidgetText* Text(BaseWidget* parent, const std::string& s, s16 x, s16 y, u8 r, u8 g, u8 b) {
    WidgetText* t = new WidgetText(s.c_str(), (u16)(s.size() + 1));
    t->SetCoords(x, y);
    t->SetColor(r, g, b, 255);
    t->SetBounds(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    parent->Link(t);
    t->Tick();
    return t;
}

void Build(int page, int device) {
    if (sPanel) {
        delete sPanel;
        sPanel = NULL;
    }
    const Page& p = kPages[page];
    const s16 lineH = 12, gap = 14, margin = 10;
    // the lines, measured: the "what" column then the keys
    std::string what[10], keys[10];
    int n = 0;
    for (const Line& l : p.lines) {
        if (!l.what) break;
        if (l.bits == kDUp && !Port_GuideOn()) continue;   // (V1: the quest guide's line only with the guide on)
        std::string k = Keys(l, device);
        if (k.empty()) continue;   // (nothing bound on this device: the line isn't shown)
        what[n] = l.what;
        keys[n] = k;
        n++;
    }
    sPanel = new PlatePanel();   // (U69: the game's ragged shadow picture behind the lines, was a plain box)
    std::vector<WidgetText*> w(n), k(n);
    std::string title = std::string("CONTROLS: ") + p.title;
    // the foot, a text per word with a real gap: the font's space is narrow and a second one adds little ("OR B"
    // read as "ORB", Jeremy's screenshots)
    const char* footWords[4] = { device ? "VIEW" : "TAB", "/", "B:", "CLOSE" };   // (Jeremy: "View / B")
    const s16 wordGap = 6;
    WidgetText* tt = Text(sPanel, title, 0, 0, 225, 225, 225);   // (U63: white, was the purple OPTIONS_ACCENT)
    WidgetText* ft[4];
    s16 footW = -wordGap;
    for (int i = 0; i < 4; i++) {
        ft[i] = Text(sPanel, footWords[i], 0, 0, 225, 225, 225);   // (U63)
        footW += ft[i]->GetWidth() + wordGap;
    }
    s16 whatW = 0, keysW = 0;
    for (int i = 0; i < n; i++) {
        w[i] = Text(sPanel, what[i], 0, 0, 255, 255, 255);
        k[i] = Text(sPanel, keys[i], 0, 0, 230, 200, 120);
        if (w[i]->GetWidth() > whatW) whatW = w[i]->GetWidth();
        if (k[i]->GetWidth() > keysW) keysW = k[i]->GetWidth();
    }
    s16 inner = whatW + gap + keysW;
    if (tt->GetWidth() > inner) inner = tt->GetWidth();
    if (footW > inner) inner = footW;
    s16 width = inner + margin * 2;
    s16 height = margin * 2 + lineH * (n + 2) + 8;
    s16 x0 = (SCREEN_WIDTH - width) / 2, y0 = (SCREEN_HEIGHT - height) / 2;
    sPanel->SetCoords(x0, y0);
    sPanel->SetWidth(width);
    sPanel->SetHeight(height);
    sPanel->SetBounds(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    s16 y = y0 + margin;
    tt->SetCoords(x0 + (width - tt->GetWidth()) / 2, y);
    y += lineH + 4;
    for (int i = 0; i < n; i++, y += lineH) {
        w[i]->SetCoords(x0 + margin, y);
        k[i]->SetCoords(x0 + margin + whatW + gap, y);
    }
    y += 4;
    s16 fx = x0 + (width - footW) / 2;
    for (int i = 0; i < 4; i++) {
        ft[i]->SetCoords(fx, y);
        fx += ft[i]->GetWidth() + wordGap;
    }
    sBuiltPage = page;
    sBuiltDevice = device;
}

void Open() {
    sPage = CurrentPage();
    sBHeld = true;
    Port_Log("controls: open (%s, %s labels)", kPages[sPage].title, sDevice ? "pad" : "keyboard");
}
void Close(const char* why) {
    Port_Log("controls: closed (%s)", why);
    sPage = PORT_CONTROLS_CLOSED;
}
}   // namespace

void Port_ControlsInput(bool viewHeld, int device) {
    if (device >= 0) sDevice = device;
    bool pressed = viewHeld && !sViewHeld;
    sViewHeld = viewHeld;
    if (pressed && !Port_PadBinding()) Port_ControlsToggle();   // (the Controls page takes View as its cancel)
}

void Port_ControlsToggle() {
    if (sPage == PORT_CONTROLS_CLOSED) Open();
    else Close("the same button");
}

int Port_ControlsDevice() { return sDevice; }   // (U50, Q61: BUTTON ICONS)

void Port_ControlsSetDevice(int device) {
    sDevice = device ? 1 : 0;
}

void Port_ControlsPad(u16* buttons, s8* stickX, s8* stickY, s8* camX, s8* camY) {
    if (sPage == PORT_CONTROLS_CLOSED) {
        sSwallow &= *buttons;
        *buttons &= ~sSwallow;
        return;
    }
    bool b = (*buttons & kB) != 0;
    if (b && !sBHeld) Close("B");
    sBHeld = b;
    sSwallow = *buttons;
    *buttons = 0;   // (open or just closed: the game sees nothing this read; the B that closed it does nothing)
    *stickX = *stickY = *camX = *camY = 0;
}

Gfx* Port_ControlsDraw(Gfx* g) {
    if (sPage == PORT_CONTROLS_CLOSED) {
        if (sPanel) {
            delete sPanel;
            sPanel = NULL;
            sBuiltPage = -1;
        }
        return g;
    }
    int page = CurrentPage();   // (the screen can change under it: a battle starts)
    sPage = page;
    if (!sPanel || page != sBuiltPage || sDevice != sBuiltDevice) {
        Build(page, sDevice);
        Port_Log("controls: drawn (%s) at (%d, %d) %u x %u, game state %d", kPages[page].title, sPanel->posX, sPanel->posY,
                 sPanel->GetWidth(), sPanel->GetHeight(), gGlobals.gameStateA);
    }
    RSPFUNC6(g);
    g = sPanel->Render(g, FULL_SCREENSPACE);
    RSPFUNC6(g);
    return g;
}

int Port_ControlsOpenPage() {
    return sPage;
}

bool Port_ControlsCheckTexts(char* why, int size) {
    auto drawable = [](const char* s, char* bad) {
        for (const char* c = s; *c; c++) {
            u32 i = (u8)*c - ' ';
            if (*c == ' ') continue;
            if (i >= sizeof(struct_unk_.textIndexies) || struct_unk_.textIndexies[i] == 0x2b) {
                *bad = *c;
                return false;
            }
        }
        return true;
    };
    const char* foots[] = { "VIEW", "TAB", "/", "B:", "CLOSE", "CONTROLS: " };
    char bad = 0;
    for (const char* f : foots)
        if (!drawable(f, &bad)) { snprintf(why, size, "'%s' has '%c'", f, bad); return false; }
    for (const Page& p : kPages) {
        if (!drawable(p.title, &bad)) { snprintf(why, size, "'%s' has '%c'", p.title, bad); return false; }
        for (const Line& l : p.lines) {
            if (!l.what) break;
            const char* texts[] = { l.what, l.pad ? l.pad : "", l.key ? l.key : "" };
            for (const char* t : texts)
                if (!drawable(t, &bad)) { snprintf(why, size, "'%s' has '%c'", t, bad); return false; }
        }
    }
    why[0] = 0;
    return true;
}

// (U83) the pad's connection note: see port/controls_help.h
namespace {
const char* sPadNotice = nullptr;
std::chrono::steady_clock::time_point sPadNoticeUntil;
}
void Port_ControlsPadChanged(bool connected) {
    sPadNotice = connected ? "CONTROLLER CONNECTED" : "CONTROLLER DISCONNECTED";
    sPadNoticeUntil = std::chrono::steady_clock::now() + std::chrono::seconds(3);
}
const char* Port_ControlsPadNoticeText() {
    if (!sPadNotice || std::chrono::steady_clock::now() > sPadNoticeUntil) return nullptr;
    return sPadNotice;
}
