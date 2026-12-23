// PORT: bug and crash reports (stage J): see port/report.h.
#include "port/report.h"
#include <chrono>
#include "port/mods.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "port/script.h"
#include "port/sched.h"
#include "port/picture.h"
#include "port/image2d.h"
#include "port/inv_sections.h"   // (U98)
#include "port/sprint.h"
#include "port/screenshot.h"
#include "port/tools.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <vector>

std::string Port_CameraRecentText();   // (U89, src/engine/camera/Camera.cpp)

namespace {
std::string sBase, sPortLog, sLusLog, sConfig, sBuild, sLast;
constexpr int kRing = 120;
char sRing[kRing][256];
int sRingNext = 0, sRingCount = 0;
bool sPending = false;
std::string sNote;   // (M23) the next F11 report's note
bool sNoteBox = false;     // (U59) the "what happened?" box is open
std::string sNoteFolder;   // (U59) its report's folder

std::string TimeName() {
    time_t t = time(nullptr);
    struct tm tmv;
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d-%H%M%S", &tmv);
    return buf;
}

// The last `lines` lines of a text file into `out` (the whole file when it is short).
void Tail(const std::string& path, int lines, std::ofstream& out) {
    std::ifstream in(path);
    if (!in) {
        out << "(not found: " << path << ")\n";
        return;
    }
    std::vector<std::string> keep;
    std::string line;
    while (std::getline(in, line)) {
        keep.push_back(line);
        if ((int)keep.size() > lines) keep.erase(keep.begin());
    }
    for (auto& l : keep) out << l << "\n";
}

void WriteState(std::ofstream& out) {
    OSSched* sched = Port_GameBooted() ? Port_GameScheduler() : nullptr;
    out << "retrace " << (sched ? sched->retraceCount : 0) << ", while " << Port_Phase() << "\n";
    if (!Port_GameBooted()) {
        out << "the game had not booted\n";
        return;
    }
    Port_GameStatus st;
    Port_GetGameStatus(&st);
    out << "app state " << st.appState << ", game state " << st.gameState << ", title menu " << st.titleMenu
        << ", delta " << st.delta << ", ticker " << st.ticker << "\n";
    out << "heap used " << st.heapUsed / 1024 << " KB, free " << st.heapFree / 1024 << " KB\n";
    out << "pause page " << st.pauseSection << ", options page " << st.optionsPage << ", widgets " << st.widgets
        << ", combat state " << st.combatState << "\n";
    if (st.walking)
        out << "player at (" << st.playerX << ", " << st.playerZ << ") on map " << st.map << ", cell (" << st.cellX << ", "
            << st.cellY << ") at (" << st.cellPosX << ", " << st.cellPosZ << "); camera looking (" << st.cameraX << ", "
            << st.cameraZ << ")\n";
    out << "volumes: music " << st.musicVolume << ", effects " << st.effectsVolume << "\n";
    out << "settings: picture " << (Port_PictureIsWide() ? "wide" : "4:3") << ", 2D filter "
        << Port_Image2DFilterName(Port_Image2DGetSetting()) << ", sprint "
        << (Port_SprintAllowed() ? (Port_SprintOn() ? "on" : "allowed, off") : "disabled") << ", run speed "
        << (Port_RunSpeedFaster() ? "faster" : "original") << ", inventory "
        << (Port_InvSectionsOn() ? "sections" : "original") << "\n";   // (U96, U98)
    for (int m = 0; m < Port_ToolsPartyCount(); m++) {
        if (!*Port_ToolsPartyName(m)) continue;
        out << "party " << m << ": " << Port_ToolsPartyName(m);
        for (int st = 0; st < 7; st++)
            out << (st ? ", " : ": ") << Port_ToolsStatName(st) << " " << Port_ToolsPartyStat(m, st, true) << "/"
                << Port_ToolsPartyStat(m, st, false);
        out << "\n";
    }
    if (Port_ScriptActive()) out << "script line " << Port_ScriptLine() << ", failures " << Port_ScriptFailures() << "\n";
    for (const std::string& line : Port_ModSummary()) out << line << "\n";   // (M4: which mods were on)
    int stubs = Port_StubCount();
    if (stubs) {
        out << "stubs reached:";
        for (int i = 0; i < stubs; i++) out << " " << Port_StubName(i);
        out << "\n";
    }
}
// The same, when what is read may be what broke (a crash's report): a second crash in here would end the program with the
// report empty and no box.
bool WriteStateGuarded(std::ofstream& out) {
#ifdef _MSC_VER
    __try {
        WriteState(out);
    } __except (1) {   // (EXCEPTION_EXECUTE_HANDLER)
        return false;
    }
#else
    WriteState(out);
#endif
    return true;
}
} // namespace

void Port_ReportSetPaths(const std::string& base, const std::string& portLog, const std::string& lusLog,
                         const std::string& config, const std::string& build) {
    sBase = base;
    sPortLog = portLog;
    sLusLog = lusLog;
    sConfig = config;
    sBuild = build;
}

void Port_ReportNote(const char* line) {
    strncpy(sRing[sRingNext], line, sizeof(sRing[0]) - 1);
    sRing[sRingNext][sizeof(sRing[0]) - 1] = 0;
    sRingNext = (sRingNext + 1) % kRing;
    if (sRingCount < kRing) sRingCount++;
}

std::string Port_ReportWrite(const char* kind, const char* what, const char* stack) {
    if (sBase.empty()) return "";
    std::error_code ec;
    std::filesystem::path folder = std::filesystem::path(sBase) / (std::string(kind) + "es") / TimeName();
    if (std::string(kind) == "report") folder = std::filesystem::path(sBase) / "reports" / TimeName();
    if (std::string(kind) == "freeze") folder = std::filesystem::path(sBase) / "crashes" / TimeName();   // (P5: with the crashes)
    std::filesystem::create_directories(folder, ec);
    std::ofstream out(folder / "report.txt");
    if (!out) return "";
    out << "Ship Of Amann " << (std::string(kind) == "report" ? "bug" : kind) << " report\n";
    out << "build " << (sBuild.empty() ? "?" : sBuild) << ", " << TimeName() << "\n\n";
    out << "== what ==\n" << (what ? what : "?") << "\n\n";
    if (stack && *stack) out << "== the stack ==\n" << stack << "\n\n";
    out << "== the game ==\n";
    out.flush();   // (on the disk before the game's state is read)
    if (!WriteStateGuarded(out)) out << "\n(reading the rest crashed: what the game keeps there is broken)\n";
    out << "\n";
    out << "== the port log, last " << sRingCount << " lines ==\n";
    for (int i = 0; i < sRingCount; i++) out << sRing[(sRingNext - sRingCount + i + kRing) % kRing] << "\n";
    out << "\n== libultraship's log, tail ==\n";
    Tail(sLusLog, 200, out);
    out.close();
    if (!sPortLog.empty()) std::filesystem::copy_file(sPortLog, folder / "ship-of-amann-port.txt", std::filesystem::copy_options::overwrite_existing, ec);
    if (!sConfig.empty()) std::filesystem::copy_file(sConfig, folder / "ship-of-amann.cfg.json", std::filesystem::copy_options::overwrite_existing, ec);
    sLast = folder.string();
    Port_Log("%s: %s", std::string(kind) == "crash" ? "crash report" : std::string(kind) == "freeze" ? "freeze report" : "bug report", sLast.c_str());
    return sLast;
}

void Port_ReportRequest() {
    // PORT (U107, sweep 5 S5-E1; Jeremy 2026-12-09: "We want the debugging working well for players to easily send me
    // reports"): not while the "What happened?" box is open: F11 there made a second report, and the note being typed
    // went to it (the box's folder became the new one's), leaving the first report without its note
    if (sNoteBox) {
        Port_Log("report: F11 while the note box is open: ignored (the note goes to %s)", sNoteFolder.c_str());
        return;
    }
    sPending = true;
}
void Port_ReportNoteBoxForCheck(bool open, const char* folder) {   // (U107) the data check's
    sNoteBox = open;
    sNoteFolder = folder ? folder : "";
}
void Port_ReportPendingClearForCheck() { sPending = false; }   // (U107: the check asks no report of its own)
bool Port_ReportPending() {
    return sPending;
}
namespace {
std::string sNotice;
std::chrono::steady_clock::time_point sNoticeUntil;
int sReportsThisRun = 0;
} // namespace
bool Port_ReportNoteBoxOpen() { return sNoteBox; }

void Port_ReportNoteBoxDone(const char* tag, int weight, const char* text) {
    if (!sNoteBox) return;
    sNoteBox = false;
    if (!tag || sNoteFolder.empty()) {
        Port_Log("report: the note box skipped");
        return;
    }
    if (weight < 1) weight = 1;
    if (weight > 3) weight = 3;
    std::string line = std::string("[") + tag + " " + std::to_string(weight) + "] " + (text ? text : "");
    std::filesystem::path dir = sNoteFolder;
    std::ofstream more(dir / "report.txt", std::ios::app);
    more << "\n== the player's note ==\nnote: " << line << "\n";
    std::ofstream note(dir / "note.txt");
    note << line << "\n";
    Port_Log("report: note %s", line.c_str());
}

void Port_ReportSetNote(const char* note) {   // (M23, from Eternal Chaos)
    sNote = note ? note : "";
}
void Port_ReportTakePending() {
    if (!sPending) return;
    sPending = false;
    std::string what = "F11: a report asked for while playing";
    bool hadNote = !sNote.empty();
    if (!sNote.empty()) what += "\nnote: " + sNote;   // (M23)
    sNote.clear();
    std::string folder = Port_ReportWrite("report", what.c_str(), nullptr);
    if (folder.empty()) {
        sNotice = "THE BUG REPORT COULDN'T BE SAVED\n(is the game's folder read-only? Put it in Documents or on the Desktop)";
    } else {
        Port_ScreenshotRequestPath((std::filesystem::path(folder) / "screen.png").string());
        Port_Image2DTraceNextFrame((std::filesystem::path(folder) / "text-draws.txt").string());   // (U66)
        sReportsThisRun++;
        if (!hadNote && !Port_ScriptActive()) {   // (U59) the "what happened?" box
            sNoteBox = true;
            sNoteFolder = folder;
        }
        sNotice = "BUG REPORT SAVED: reports\\" + std::filesystem::path(folder).filename().string() +
                  "\nZip that folder and send it to " PORT_REPORT_EMAIL " or Discord " PORT_REPORT_DISCORD
                  "\nThe reports folder opens when you quit the game.";
        // M23 (from Eternal Chaos): the set flags, and a save of this moment (made at the game's next controller
        // read, port/tools.h), so whoever reads the report can stand where the player stood
        std::filesystem::path dir = folder;
        std::string flags = Port_ToolsSetFlagsText();
        if (!flags.empty()) {
            std::ofstream f(dir / "flags.txt");
            f << "# The event flags set at this moment (names: include/game/Flagindecies.h): flag <number> <name>; "
                 "computed ones are worked out from others.\n" << flags;
        }
        {   // (U89) the camera's last 10 seconds
            std::ofstream cam(dir / "camera.txt");
            cam << Port_CameraRecentText();
        }
        std::ofstream more(dir / "report.txt", std::ios::app);
        more << "\n== the save ==\n";
        if (Port_ToolsCanSave()) {
            std::string name = "report-" + dir.filename().string();
            Port_ToolsRequestSaveCopy(name.c_str(), (dir / "save.sav").string().c_str());
            more << "save.sav in this folder: the game at this moment. It is also in the save library as " << name
                 << ": the F2 panel's Save library loads it, and `ship-of-amann --load-save " << name << "` starts there.\n"
                 << "(From another PC: `--load-save <the path of save.sav>`.)\n";
        } else {
            more << "none: the game saves only while walking on a map, with no conversation.\n";
        }
    }
    sNoticeUntil = std::chrono::steady_clock::now() + std::chrono::seconds(10);
}
const char* Port_ReportNoticeText() {
    if (sNotice.empty() || std::chrono::steady_clock::now() > sNoticeUntil) return nullptr;
    return sNotice.c_str();
}
int Port_ReportsThisRun() {
    return sReportsThisRun;
}
const std::string& Port_ReportLastFolder() {
    return sLast;
}
