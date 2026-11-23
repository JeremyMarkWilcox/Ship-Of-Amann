// PORT (M20): story steps recorded by playing (see include/port/record_steps.h and docs/STORY_RUN.md).

#include "port/record_steps.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <vector>
#include "globals.h"
#include "port/boot.h"
#include "port/picture.h"
#include "port/port_log.h"
#include "port/tools.h"
#include "ui/font.h"

Gfx* DrawRectangle(Gfx* gfx, u16 x, u16 y, u16 x1, u16 y1, u8 red, u8 green, u8 blue, u8 alpha);

namespace {

struct Point {
    float x, z;
};
const int kPlainFlags = 5000;

struct Recording {
    bool on = false;
    std::vector<std::string> lines;
    std::string from;                 // where it began, for the head
    // the walk since the last line
    std::vector<Point> path;
    bool havePos = false;
    Point last{0, 0};
    int region = -1;                  // the region the lines so far are in (-1: not known yet)
    bool started = false;             // the opening `warp` is written
    int warpWait = 0;                 // reads left to a tool's warp taking place: the walk isn't followed meanwhile
    // the game's state as last seen
    int state = -1;
    bool conv = false;
    bool atQuestion = false;
    int qCount = 0, qLine = -1, qPick = 0;
    int popup = 0;
    bool inBattle = false, battleTurn = false;   // battleTurn: the player's fighter got a turn in it
    bool noted[32] = {};
    std::vector<bool> flags;
    u32 reads = 0, lastLine = 0;      // controller reads so far; at the last line written
} gRec;

std::string gDir = ".";
int sShow = 0;
bool sShowWritten = false;

void Line(const char* fmt, ...) {
    char b[200];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    gRec.lines.push_back(b);
    gRec.lastLine = gRec.reads;
}

// A wait's timeout: the default, or twice what it took while recording (since the line before) and ten seconds.
int Timeout(int usual) {
    int took = (int)(gRec.reads - gRec.lastLine) * 2 + 600;
    return took > usual ? took : usual;
}

// A number as a step writes it: one decimal, none when it is whole.
std::string Num(float v) {
    char b[32];
    snprintf(b, sizeof b, "%.1f", v);
    std::string s = b;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    return s;
}

// The path's points that matter (Ramer-Douglas-Peucker): the others are within `eps` of the straight lines kept.
void Simplify(const std::vector<Point>& p, size_t a, size_t b, float eps, std::vector<bool>* keep) {
    if (b <= a + 1) return;
    float dx = p[b].x - p[a].x, dz = p[b].z - p[a].z, len = sqrtf(dx * dx + dz * dz);
    float worst = 0;
    size_t at = a;
    for (size_t i = a + 1; i < b; i++) {
        float d = len < 0.001f ? sqrtf((p[i].x - p[a].x) * (p[i].x - p[a].x) + (p[i].z - p[a].z) * (p[i].z - p[a].z))
                               : fabsf((p[i].x - p[a].x) * dz - (p[i].z - p[a].z) * dx) / len;
        if (d > worst) {
            worst = d;
            at = i;
        }
    }
    if (worst <= eps) return;
    (*keep)[at] = true;
    Simplify(p, a, at, eps, keep);
    Simplify(p, at, b, eps, keep);
}

// The walk so far written as `walk-to` lines; the path starts again from its last point.
void FlushWalk() {
    std::vector<Point>& p = gRec.path;
    if (p.size() >= 2) {
        float total = 0;
        for (size_t i = 1; i < p.size(); i++) total += sqrtf((p[i].x - p[i - 1].x) * (p[i].x - p[i - 1].x) + (p[i].z - p[i - 1].z) * (p[i].z - p[i - 1].z));
        if (total >= 1.5f) {   // (less: turning on the spot)
            std::vector<bool> keep(p.size(), false);
            keep.back() = true;
            Simplify(p, 0, p.size() - 1, 0.6f, &keep);
            Point from = p[0];
            for (size_t i = 1; i < p.size(); i++) {
                if (!keep[i]) continue;
                float d = sqrtf((p[i].x - from.x) * (p[i].x - from.x) + (p[i].z - from.z) * (p[i].z - from.z));
                if (d < 0.75f && i + 1 < p.size()) continue;   // (a corner cut that short isn't worth a line)
                Line("walk-to %s %s within 1 timeout %d", Num(p[i].x).c_str(), Num(p[i].z).c_str(), 600 + (int)(d * 40));
                from = p[i];
            }
        }
    }
    if (!p.empty()) {
        Point end = p.back();
        p.clear();
        p.push_back(end);
    }
}

void Note(int which, const char* text) {   // a comment written once in a recording
    if (gRec.noted[which]) return;
    gRec.noted[which] = true;
    gRec.lines.push_back(std::string("# ") + text);
}

// A question the player answered: A through the lines up to it, the option picked.
void WriteAnswer() {
    if (!gRec.atQuestion) return;
    gRec.atQuestion = false;
    Line("press-until answers %d A every 30 timeout %d", gRec.qCount, Timeout(6000));
    Line("answer %d", gRec.qPick < 0 ? 0 : gRec.qPick);
    Line("wait-until answer 0 timeout 300");
    Line("wait 20");
}

std::string Now(const char* fmt) {
    time_t t = time(nullptr);
    char b[40];
    strftime(b, sizeof b, fmt, localtime(&t));
    return b;
}

}   // namespace

void Port_RecordStepsSetDir(const std::string& exeDir) {
    gDir = exeDir.empty() ? "." : exeDir;
}
bool Port_RecordingSteps() {
    return gRec.on;
}

void Port_RecordStepsStart() {
    if (gRec.on) return;
    gRec = Recording();
    gRec.on = true;
    gRec.flags.assign(kPlainFlags + 1, false);
    if (Port_GameBooted())
        for (int f = 1; f <= kPlainFlags; f++) gRec.flags[(size_t)f] = Port_ToolsFlagGet(f);
    Port_GameStatus st;
    Port_GetGameStatus(&st);
    gRec.state = st.appState == 1 ? st.gameState : -1;
    gRec.conv = false;    // (a conversation already running is written from its `wait-until box 1` on)
    gRec.popup = 0;
    // where it begins: the step's opening warp (a recording begun off a map gets it at the first step walked)
    if (Port_GameBooted() && gPlayer && st.appState == 1 && (st.gameState == 1 || st.gameState == 12) && gGlobals.gameVars.borg9DatPointer) {
        int map = gGlobals.gameVars.mapDatA, cx = gGlobals.gameVars.mapShort1, cy = gGlobals.gameVars.mapShort2;
        gRec.started = true;
        Line("warp %d %d %d %s %s", map, cx, cy, Num(gPlayer->collision.pos.x).c_str(), Num(gPlayer->collision.pos.z).c_str());
        Line("wait 30");
        char b[96];
        snprintf(b, sizeof b, "map %d, cell (%d, %d)", map, cx, cy);
        gRec.from = b;
        gRec.region = map;
    }
    sShow = 0;
    Port_Log("record-steps: recording (F4 or `record-steps stop` ends it)");
}

void Port_RecordStepsToggle() {
    if (gRec.on) Port_RecordStepsStop();
    else Port_RecordStepsStart();
}

void Port_RecordUse(const voxelObject* v, u16 index) {
    if (!gRec.on || !v || index == 0x7FFF) return;   // (0x7FFF: the game using one again after its lock or trap menu)
    FlushWalk();
    if (v->header.type == VOXEL_MonsterParty && v->monster.borg_13) Line("talk %04X", (unsigned)v->monster.entityID);
    else {
        const char* what = v->header.type == VOXEL_Container ? "a container" : v->header.type == VOXEL_Teleporter ? "a door"
                         : v->header.type == VOXEL_Dialouge ? "a dialogue spot" : v->header.type == VOXEL_MonsterParty ? "a party" : "";
        Line(*what ? "use %u   # %s" : "use %u", (unsigned)index, what);
    }
}

void Port_RecordWarp(int map, int cellX, int cellY, float x, float z) {
    if (!gRec.on) return;
    FlushWalk();
    Line("warp %d %d %d %s %s", map, cellX, cellY, Num(x).c_str(), Num(z).c_str());
    Line("wait 30");
    gRec.started = true;
    gRec.warpWait = 20;   // (the warp happens at a later read; the `wait 30` covers it)
    gRec.region = map;
    gRec.path.clear();
    gRec.havePos = false;
}

void Port_RecordStepsTick() {
    if (sShow > 0) sShow--;
    if (!gRec.on || !Port_GameBooted()) return;
    Port_GameStatus st;
    Port_GetGameStatus(&st);
    if (st.appState != 1) return;
    gRec.reads++;
    const int state = st.gameState;
    const bool conv = Port_ToolsDialogueBox() != -1;
    const bool convEnded = gRec.conv && !conv, convBegan = !gRec.conv && conv;
    const bool stateChanged = state != gRec.state;
    bool convWritten = false;

    // a question being answered: the option under the highlight while it shows; written when the node is left
    if (conv) {
        int answers = Port_ToolsDialogueAnswers(), line = Port_ToolsDialogueLine();
        if (gRec.atQuestion && (answers != gRec.qCount || line != gRec.qLine)) WriteAnswer();
        if (answers >= 2) {
            if (!gRec.atQuestion) {
                gRec.atQuestion = true;
                gRec.qCount = answers;
                gRec.qLine = line;
                gRec.qPick = 0;
            }
            int h = Port_ToolsDialogueHighlight();
            if (h >= 0) gRec.qPick = h;
        }
    } else if (gRec.atQuestion) WriteAnswer();   // (the answer ended the conversation)

    if (convBegan) {
        FlushWalk();
        Line("wait-until box 1 timeout %d", Timeout(3600));
    }

    if (stateChanged) {
        const int was = gRec.state;
        auto through = [&](const char* button, int every) {   // out of the conversation or screen before, into this state
            if (gRec.conv || conv) {
                Line("press-until game %d A every 30 timeout %d", state, Timeout(6000));
                convWritten = true;
            } else if (*button) Line("press-until game %d %s every %d timeout %d", state, button, every, Timeout(3600));
            else Line("wait-until game %d timeout %d", state, Timeout(1200));
        };
        if (state == 2) {   // a battle: written when it ends (below)
            FlushWalk();
            through("", 0);
            gRec.inBattle = true;
            gRec.battleTurn = false;
        } else if (gRec.inBattle && state != 6) {   // (6: the pages after it)
            gRec.inBattle = false;
            if (gRec.battleTurn) {   // a fight: won by the tool (the run tests the story, not the fights)
                Line("wait-until combat 1 timeout 1200");
                Line("win-battle");
                Line("skip on                                # (the pages after the battle)");
                Line("wait-until game %d timeout %d", state, Timeout(3600));
                Line("skip off");
            } else {   // the player's fighter never got a turn: a scripted fight, A through it
                Line("press-until game %d A every 30 timeout %d   # (a scripted fight: no turn of the player's)", state, Timeout(9000));
            }
            Line("wait 60");
        } else if (state == 5 || state == 7) {   // a trainer's screen, a shop
            FlushWalk();
            through("", 0);
            Note(state, state == 5 ? "(a trainer's screen: what was trained isn't recorded)" : "(a shop: what was bought or sold isn't recorded)");
        } else if (was == 5 || was == 7) {
            Line("press-until game %d B every 30 timeout %d", state, Timeout(900));
            Line("wait 60");
        } else if (state == 14) {   // a cinematic
            FlushWalk();
            through("", 0);
        } else if (was == 14) {
            Line("press-until game %d Start every 60 timeout %d", state, Timeout(3600));
            Line("wait 60");
        } else if (state != 1 && state != 12 && state != 6) {
            Note(8 + (state & 15), "(a menu was opened here: not recorded)");
        }
        gRec.state = state;
    }

    if (gRec.inBattle && st.combatState == 1) gRec.battleTurn = true;

    if (convEnded && !convWritten) {
        Line("press-until box -1 A every 30 timeout %d", Timeout(6000));
        Line("wait 30");
    }
    gRec.conv = conv;

    // a popup on the map (a journal entry, a note): B closes it
    int popup = Port_ToolsTrekPopup();
    if (popup != 1 && popup != 2) popup = 0;   // (3: a conversation's menu; 4: a debug menu)
    if (popup && !gRec.popup) FlushWalk();
    if (!popup && gRec.popup) {
        Line("wait 60");
        Line("press-until popup 0 B every 20 timeout 600");
    }
    gRec.popup = popup;

    // walking: the path
    if (gRec.warpWait > 0) {
        gRec.warpWait--;
        gRec.region = st.walking ? st.map : gRec.region;
        return;
    }
    if (!st.walking || conv || popup || state != 1) return;
    Point p{st.playerX, st.playerZ};
    if (!gRec.started) {   // where the recording begins
        gRec.started = true;
        Line("warp %d %d %d %s %s", st.map, st.cellX, st.cellY, Num(st.cellPosX).c_str(), Num(st.cellPosZ).c_str());
        Line("wait 30");
        char b[96];
        snprintf(b, sizeof b, "map %d, cell (%d, %d)", st.map, st.cellX, st.cellY);
        gRec.from = b;
        gRec.region = st.map;
        gRec.path.clear();
        gRec.havePos = false;
    }
    bool jump = gRec.havePos && (st.map != gRec.region || fabsf(p.x - gRec.last.x) + fabsf(p.z - gRec.last.z) > 8.0f);
    if (st.map != gRec.region || jump) {
        // the game moved the player (a door, a scene's end), or a tool's warp did: the path starts again here
        if (!gRec.path.empty() && gRec.havePos) FlushWalk();
        if (st.map != gRec.region) {
            Line("wait-until region %d timeout %d", st.map, Timeout(1800));
            Line("wait 60");
        }
        gRec.region = st.map;
        gRec.path.clear();
        gRec.havePos = false;
    }
    if (!gRec.havePos || gRec.path.empty()) {
        gRec.path.clear();
        gRec.path.push_back(p);
    } else if (fabsf(p.x - gRec.path.back().x) + fabsf(p.z - gRec.path.back().z) >= 0.4f) gRec.path.push_back(p);
    gRec.last = p;
    gRec.havePos = true;
}

bool Port_RecordStepsStop() {
    if (!gRec.on) return false;
    FlushWalk();
    WriteAnswer();
    if (gRec.conv) gRec.lines.push_back("# (stopped in a conversation: the step ends inside it)");
    if (gRec.inBattle) gRec.lines.push_back("# (stopped in a battle: the step ends inside it)");
    gRec.on = false;
    // the flags the stretch set: story flags as `expect`, the calendar's, the weather's and the terrain's (they follow the clock, chance and
    // the ground) and anything past twelve in a comment
    std::string expects, others, cleared;
    int expected = 0;
    for (int f = 1; Port_GameBooted() && f <= kPlainFlags; f++) {
        bool now = Port_ToolsFlagGet(f);
        if (now == gRec.flags[(size_t)f]) continue;
        std::string name;
        for (int i = 0, n = Port_ToolsFlagCount(); i < n; i++)
            if (Port_ToolsFlagNumber(i) == f) name = Port_ToolsFlagName(i);
        std::string word = std::to_string(f) + (name.empty() ? "" : " (" + name + ")");
        if (!now) cleared += (cleared.empty() ? "" : ", ") + word;
        else if (name.rfind("Calendar", 0) == 0 || name.rfind("Terrain", 0) == 0 || name.rfind("Weather", 0) == 0 || expected >= 12) others += (others.empty() ? "" : ", ") + word;
        else {
            expects += "    expect flag " + std::to_string(f) + " on" + (name.empty() ? "" : "   # " + name) + "\n";
            expected++;
        }
    }
    std::string text = "# A story step recorded by playing (" + Now("%Y-%m-%d %H:%M:%S") + (gRec.from.empty() ? "" : "; from " + gRec.from) +
                       "). Name it (a quest guide step,\n# M01-M46 / O01-O18, or a name of your own), read it through, and paste it into "
                       "tools/port/story/main.txt.\nstep NEW                                   # (what this step is)\n    skip off"
                       "                               # (a recorded step carries its own presses)\n";
    for (const std::string& l : gRec.lines) text += "    " + l + "\n";
    if (!others.empty()) text += "    # also set: " + others + "\n";
    if (!cleared.empty()) text += "    # cleared: " + cleared + "\n";
    text += expects;
    if (expects.empty()) text += "    # (no story flag was set: add what this step must leave true, e.g. `expect flag <n> on`)\n";
    std::error_code ec;
    std::filesystem::path logs = std::filesystem::path(gDir) / "logs";
    std::filesystem::create_directories(logs / "recorded-steps", ec);
    std::filesystem::path last = logs / "recorded-step.txt", kept = logs / "recorded-steps" / ("step-" + Now("%Y%m%d-%H%M%S") + ".txt");
    bool ok = (bool)(std::ofstream(last, std::ios::trunc) << text);
    std::ofstream(kept, std::ios::trunc) << text;
    Port_Log("record-steps: %zu line(s), %d flag(s) expected; written to %s%s", gRec.lines.size(), expected, last.string().c_str(),
             ok ? "" : " FAILED");
    sShow = 300;
    sShowWritten = ok;
    return ok;
}

Gfx* Port_RecordStepsDraw(Gfx* g) {
    if ((!gRec.on && sShow <= 0) || !font_pointer) return g;
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) return g;   // (as the autosave's note: only on the map)
    Port_PictureSideScope portSide(Port_PictureEdgeSide(1));
    const char* text = gRec.on ? "RECORDING: F4 STOPS" : sShowWritten ? "STEP WRITTEN (LOGS)" : "STEP NOT WRITTEN";
    const float scale = 0.65f;
    int w = Font::GetWidthScaled(font_pointer, (char*)text, scale);
    int x1 = 306, y0 = 38, x0 = x1 - w - 6, y1 = y0 + 12;   // (under the autosave's; Eternal Chaos's reload note sits between)
    u8 a = gRec.on ? 255 : sShow < 30 ? (u8)(sShow * 255 / 30) : 255;
    g = DrawRectangle(g, x0, y0, x1, y1, 0, 0, 0, (u8)(a * 160 / 255));
    font_pointer->col.R = 240;
    font_pointer->col.G = gRec.on ? 110 : 200;
    font_pointer->col.B = gRec.on ? 110 : 140;
    font_pointer->col.A = a;
    Font::PrintMain(font_pointer, &g, (char*)text, x0 + 3, y0 + 1, 0, 320, 0, 0, 320, 240, scale, scale);
    return g;
}
