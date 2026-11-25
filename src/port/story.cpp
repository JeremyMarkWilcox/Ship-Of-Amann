// PORT (M16): the story run and story points (see include/port/story.h and docs/STORY_RUN.md).

#include "port/story.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include "port/guide.h"
#include "port/port_log.h"
#include "port/tools.h"

namespace {

std::string gDir = ".";   // the exe's folder (its logs/)
// a story file: from where the game runs (the repo's root, or $HOME/lt with its tools link), else beside the exe, else
// the repo's root above build/dev44 (the editor starts the game in its own folder)
std::string StoryFile(const char* name) {
    std::error_code ec;
    for (const std::string& root : {std::string("."), gDir, gDir + "/../.."}) {
        std::filesystem::path p = std::filesystem::path(root) / "tools/port/story" / name;
        if (std::filesystem::exists(p, ec)) return p.string();
    }
    return std::string("tools/port/story/") + name;
}
#define kPathFile StoryFile("main.txt").c_str()
#define kProfileFile StoryFile("profiles.txt").c_str()
std::string ReportPath() {
    return gDir + "/logs/story-run.txt";
}
#define kReport ReportPath().c_str()
// (M17, fast story runs) a run's speed unless it is asked to be `slow`: the test tools' turbo (game retraces per drawn
// frame, silent: the game's own clock and so its state are the same) with the skip tool pressing through scenes
const int kRunTurbo = 16;
const int kPlainFlags = 5000;   // (the set and cleared flags: the computed ones, 5001 up, follow from them)

struct Block {
    std::string kind, id, variant;   // "setup", "step", "profile"
    std::vector<std::string> lines;
    int at = 0;                      // its line in the file
};

std::vector<std::string> Words(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> w;
    std::string x;
    while (in >> x) w.push_back(x);
    return w;
}

// A path or profile file: `setup`, `step <id> [<variant>]`, `profile <name>` heads; the lines under each indented
bool ReadBlocks(const char* file, std::vector<Block>* out, std::string* why) {
    std::ifstream in(file);
    if (!in) {
        *why = std::string("can't read ") + file;
        return false;
    }
    std::string raw;
    int n = 0;
    while (std::getline(in, raw)) {
        n++;
        std::string line = raw;
        size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.pop_back();
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        bool indented = start > 0;
        std::vector<std::string> w = Words(line);
        if (!indented) {
            Block b;
            b.kind = w[0];
            b.at = n;
            if (b.kind == "setup" && w.size() == 1) {
            } else if ((b.kind == "step" || b.kind == "profile") && (w.size() == 2 || (b.kind == "step" && w.size() == 3))) {
                b.id = w[1];
                if (w.size() == 3) b.variant = w[2];
                if (b.variant == "side" && std::none_of(out->begin(), out->end(), [](const Block& o) { return o.kind == "step" && o.variant != "side"; })) {
                    *why = std::string(file) + " line " + std::to_string(n) + ": a side step needs a main step before it";
                    return false;
                }
            } else {
                *why = std::string(file) + " line " + std::to_string(n) + ": `setup`, `step <id> [<variant>]` or `profile <name>` (the lines under it indented)";
                return false;
            }
            for (const Block& o : *out)
                if (o.kind == b.kind && !b.id.empty() && o.id == b.id && o.variant == b.variant) {
                    *why = std::string(file) + " line " + std::to_string(n) + ": " + b.kind + " " + b.id + " twice";
                    return false;
                }
            out->push_back(b);
            continue;
        }
        if (out->empty()) {
            *why = std::string(file) + " line " + std::to_string(n) + ": a line before any `setup`, `step` or `profile`";
            return false;
        }
        out->back().lines.push_back(line.substr(start));
    }
    return true;
}

std::string Hash(const std::string& s) {
    unsigned long long h = 1469598103934665603ull;
    for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
    char b[20];
    snprintf(b, sizeof b, "%016llx", h);
    return b;
}
// (2026-11-24) `step <id> side`: a side step. It plays from the point of the step before it (after a main step, or
// after other side steps of the same main step), is checked and saved as its own point, and then the run loads the
// main path's point again: a side quest, a recruit or a fight that leaves the main story as it was.
bool IsSide(const Block& b) {
    return b.kind == "step" && b.variant == "side";
}
// the path's steps up to and including `id` (their lines): a point is stale when this changed since it was made
// (the side steps before it are left out: the main path doesn't keep what they did)
std::string PathHashUpTo(const std::vector<Block>& blocks, const std::string& id) {
    std::string all;
    for (const Block& b : blocks) {
        if (b.kind != "setup" && b.kind != "step") continue;
        if (IsSide(b) && b.id != id) continue;
        all += b.kind + " " + b.id + " " + b.variant + "\n";
        for (const std::string& l : b.lines) all += l + "\n";
        if (b.kind == "step" && b.id == id) break;
    }
    return Hash(all);
}
std::string SaveName(const std::string& id) {
    return "story-" + id;
}
std::string Now() {
    time_t t = time(nullptr);
    char b[32];
    strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", localtime(&t));
    return b;
}
// the guide's step for an id (M01-M46, O01-O18), or -1
int GuideIndex(const std::string& id) {   // "M30", "O07", "M30a" (a sub-step: guide.h)
    if (id.size() < 3 || id.size() > 4) return -1;
    for (int i = 0; i < Port_GuideStepCount(); i++) {
        char b[8];
        Port_GuideLabel(Port_GuideStep(i), b);
        if (id == b) return i;
    }
    return -1;
}
std::string GuideLabel(const PortGuideStep* s) {
    char b[8];
    Port_GuideLabel(s, b);
    return b;
}
std::string FlagWords(int f) {
    static std::map<int, std::string> names;
    if (names.empty())
        for (int i = 0; i < Port_ToolsFlagCount(); i++) names[Port_ToolsFlagNumber(i)] = Port_ToolsFlagName(i);
    auto it = names.find(f);
    return std::to_string(f) + (it == names.end() ? "" : " (" + it->second + ")");
}

struct RunState {
    bool reporting = false;
    std::string step;
    u32 stepRetrace = 0, runRetrace = 0;
    int stepFailures = 0, passed = 0;
    std::vector<bool> flags;
} gStory;

void Report(const std::string& line) {
    std::ofstream f(kReport, std::ios::app);
    f << line << "\n";
}

}   // namespace

void Port_StorySetDir(const std::string& exeDir) {
    gDir = exeDir.empty() ? "." : exeDir;
}

bool Port_StoryIsLine(const std::string& line) {
    std::vector<std::string> w = Words(line);
    return !w.empty() && (w[0] == "story-run" || w[0] == "story-point");
}

bool Port_StoryExpand(const std::string& line, std::vector<std::string>* out, std::string* why) {
    std::vector<std::string> w = Words(line);
    std::vector<Block> blocks;
    if (!ReadBlocks(kPathFile, &blocks, why)) return false;
    std::vector<const Block*> steps;
    const Block* setup = nullptr;
    for (const Block& b : blocks) {
        if (b.kind == "setup") setup = &b;
        else if (b.kind == "step") steps.push_back(&b);
        else {
            *why = std::string(kPathFile) + " line " + std::to_string(b.at) + ": profiles go in " + kProfileFile;
            return false;
        }
    }
    auto find = [&](const std::string& id) {
        for (size_t i = 0; i < steps.size(); i++)
            if (steps[i]->id == id || steps[i]->id + ":" + steps[i]->variant == id) return (int)i;
        return -1;
    };
    if (w[0] == "story-run") {   // story-run [from <step>] [to <step>] [slow]
        bool fast = true;   // (M17) turbo and the skip tool, unless `slow` (the run at the game's speed, to watch)
        if (w.size() % 2 == 0 && w.back() == "slow") {
            fast = false;
            w.pop_back();
        }
        const std::string turbo = "turbo " + std::to_string(kRunTurbo);
        int from = 0, to = (int)steps.size() - 1;
        for (size_t i = 1; i + 1 < w.size(); i += 2) {
            int k = find(w[i + 1]);
            if ((w[i] != "from" && w[i] != "to") || k < 0) {
                *why = "story-run [from <step>] [to <step>] [slow]: no step \"" + w[i + 1] + "\" in " + kPathFile;
                return false;
            }
            (w[i] == "from" ? from : to) = k;
        }
        if (w.size() % 2 == 0 || steps.empty() || from > to) {
            *why = steps.empty() ? std::string("no steps in ") + kPathFile : "story-run [from <step>] [to <step>] [slow]";
            return false;
        }
        out->push_back(fast ? "story-begin fast" : "story-begin");
        out->push_back("start-game");
        if (fast) out->push_back(turbo);   // (start-game ends at turbo 1)
        if (setup)
            for (const std::string& l : setup->lines) out->push_back(l);
        auto mainBefore = [&](int i) {   // the main step a step plays after (its side steps passed over)
            while (i > 0 && IsSide(*steps[(size_t)i - 1])) i--;
            return i - 1;
        };
        if (from > 0 && mainBefore(from) >= 0) {   // (from the point the step before made: a main step's, sides passed over)
            const std::string prev = steps[(size_t)mainBefore(from)]->id;
            out->push_back("story-ready " + prev);
            out->push_back("load " + SaveName(prev));
            out->push_back("wait-until game 1 timeout 1200");
            out->push_back("wait 120");
        }
        for (int i = from; i <= to; i++) {
            const Block& s = *steps[(size_t)i];
            const std::string name = SaveName(s.id);
            out->push_back("story-step " + s.id);
            if (fast) {   // each step starts fast, whatever the one before left; its own lines may slow down
                out->push_back(turbo);
                out->push_back("skip on");
            }
            std::string ignores;   // (a step's `compare-ignore <prefix>...`: a known difference its save and load make)
            for (const std::string& l : s.lines) {
                std::istringstream w(l);
                std::string first;
                w >> first;
                if (first == "compare-ignore") {
                    for (std::string p; w >> p && p[0] != '#';) ignores += " " + p;
                    continue;
                }
                out->push_back(l);
            }
            if (fast) {   // the checks: fast too, but with no presses of the skip tool's
                out->push_back(turbo);
                out->push_back("skip off");
            }
            // the checks every step gets: nothing left open, standing, the guide's step done, a save and load the same
            out->push_back("press-until popup 0 B every 20 timeout 600");
            out->push_back("wait-until box -1 timeout 1800");
            out->push_back("wait 30");
            out->push_back("expect-standing");
            out->push_back("story-check " + s.id);
            out->push_back("state-dump " + name);
            out->push_back("save-as " + name);
            out->push_back("wait 30");
            out->push_back("load " + name);
            out->push_back("wait-until game 1 timeout 1200");
            out->push_back("wait 120");
            out->push_back("state-compare " + name + (ignores.empty() ? "" : " ignore" + ignores));
            out->push_back("story-done " + s.id);
            if (IsSide(s) && i < to && mainBefore(i) >= 0) {   // back on the main path: the point of the main step before it
                out->push_back("load " + SaveName(steps[(size_t)mainBefore(i)]->id));
                out->push_back("wait-until game 1 timeout 1200");
                out->push_back("wait 120");
            }
        }
        out->push_back("story-end");
        return true;
    }
    // story-point <step> [profile <name>]
    if (w.size() != 2 && !(w.size() == 4 && w[2] == "profile")) {
        *why = "story-point <step> [profile <name>]";
        return false;
    }
    if (find(w[1]) < 0) {
        *why = "story-point: no step \"" + w[1] + "\" in " + kPathFile;
        return false;
    }
    const std::string id = steps[(size_t)find(w[1])]->id;
    out->push_back("start-game");
    out->push_back("story-ready " + id);
    out->push_back("load " + SaveName(id));
    out->push_back("wait-until game 1 timeout 1200");
    out->push_back("wait 120");
    if (w.size() == 4) {
        std::vector<Block> profiles;
        if (!ReadBlocks(kProfileFile, &profiles, why)) return false;
        const Block* p = nullptr;
        for (const Block& b : profiles)
            if (b.kind == "profile" && b.id == w[3]) p = &b;
        if (!p) {
            *why = "story-point: no profile \"" + w[3] + "\" in " + kProfileFile;
            return false;
        }
        for (const std::string& l : p->lines) out->push_back(l);
    }
    out->push_back("story-at " + id + (w.size() == 4 ? " " + w[3] : ""));
    return true;
}

void Port_StoryBegin(u32 retrace, bool fast) {
    gStory = RunState();
    gStory.reporting = true;
    gStory.runRetrace = retrace;
    std::error_code ec;
    std::filesystem::create_directories(gDir + "/logs", ec);
    std::ofstream(kReport, std::ios::trunc) << "The story run, " << Now() << " (" << kPathFile << (fast ? "" : "; slow: at the game's speed") << ")\n";
    Port_Log("story run: begins (%s)", kPathFile);
}

void Port_StoryStepStart(const std::string& id, u32 retrace, int failures) {
    gStory.step = id;
    gStory.stepRetrace = retrace;
    gStory.stepFailures = failures;
    gStory.flags.assign(kPlainFlags + 1, false);
    for (int f = 1; f <= kPlainFlags; f++) gStory.flags[(size_t)f] = Port_ToolsFlagGet(f);
    Port_Log("story run: step %s", id.c_str());
}

bool Port_StoryCheck(const std::string& id, std::string* why) {
    int g = GuideIndex(id);
    if (g < 0) return true;   // (a step that isn't a quest guide step: its expects are its checks)
    if (Port_GuideStepCurrent(g)) {
        *why = "step " + id + " is still current (its done flag isn't set)";
        return false;
    }
    const PortGuideStep* s = Port_GuideStep(g);
    if (!s->main) return true;
    for (int i = g + 1; i < Port_GuideStepCount(); i++) {   // the next main step in the table that isn't done: current now
        const PortGuideStep* n = Port_GuideStep(i);   // (2026-11-24: by the table's order, for the sub-steps M30a...;
        if (n->main) {                                 // one already done is passed over, as M30a after a step that ran on)
            bool done = false;
            for (int c = 0; c < 3 && n->clear[c]; c++) done = done || Port_ToolsFlagGet(n->clear[c]);
            if (done) continue;
            if (!Port_GuideStepCurrent(i)) {
                *why = "the next main step " + GuideLabel(n) + " isn't current after " + id;
                return false;
            }
            break;
        }
    }
    return true;
}

bool Port_StoryStepDone(const std::string& id, u32 retrace, int failures, bool saved) {
    double secs = (retrace - gStory.stepRetrace) / 60.0;
    if (failures > gStory.stepFailures) {
        char b[160];
        snprintf(b, sizeof b, "%s FAILED after %.1f s: %d check(s) failed (the log's \"FAILED\" lines); the run stopped here",
                 id.c_str(), secs, failures - gStory.stepFailures);
        Report(b);
        Port_Log("story run: %s", b);
        std::error_code ec;   // (a save the failed step made isn't a point: story-point says to run the story)
        if (saved) std::filesystem::remove(Port_ToolsSavePath((SaveName(id) + ".txt").c_str()), ec);
        Port_ToolsSetTurbo(1);   // (M17: the run stops here)
        Port_ToolsSetSkip(false);
        return false;
    }
    // what the step changed: the set and cleared flags, by name
    std::string set, cleared;
    int changed = 0;
    for (int f = 1; f <= kPlainFlags && f < (int)gStory.flags.size(); f++) {
        bool now = Port_ToolsFlagGet(f);
        if (now == gStory.flags[(size_t)f]) continue;
        if (++changed > 40) continue;
        (now ? set : cleared) += (now ? (set.empty() ? "" : ", ") : (cleared.empty() ? "" : ", ")) + FlagWords(f);
    }
    char b[96];
    snprintf(b, sizeof b, "%s ok, %.1f s", id.c_str(), secs);
    std::string line = b;
    if (!set.empty()) line += "; set " + set;
    if (!cleared.empty()) line += "; cleared " + cleared;
    if (changed > 40) line += " (and " + std::to_string(changed - 40) + " more)";
    Report(line);
    Port_Log("story run: %s", line.c_str());
    // the point's note: when, and the path's lines up to it (a point is stale when they change)
    std::vector<Block> blocks;
    std::string why;
    if (ReadBlocks(kPathFile, &blocks, &why)) {
        std::ofstream f(Port_ToolsSavePath((SaveName(id) + ".txt").c_str()), std::ios::trunc);
        f << "story point " << id << "\nmade " << Now() << "\npath " << PathHashUpTo(blocks, id) << "\n";
    }
    gStory.passed++;
    return true;
}

bool Port_StoryStepFailing(int failures) {
    return failures > gStory.stepFailures;
}

void Port_StoryEnd(u32 retrace, int failures) {
    double secs = (retrace - gStory.runRetrace) / 60.0;
    char b[128];
    snprintf(b, sizeof b, "%d step(s) passed in %.0f s%s", gStory.passed, secs, failures ? " (with failures: see above)" : "");
    Report(b);
    Port_Log("story run: %s", b);
    gStory.reporting = false;
    Port_ToolsSetTurbo(1);   // (M17: a fast run ends at the game's speed)
    Port_ToolsSetSkip(false);
}

bool Port_StoryPointReady(const std::string& id, std::string* why) {
    std::error_code ec;
    std::string note = Port_ToolsSavePath((SaveName(id) + ".txt").c_str());
    if (!std::filesystem::exists(Port_ToolsSavePath((SaveName(id) + ".sav").c_str()), ec) || !std::filesystem::exists(note, ec)) {
        *why = "There is no story point " + id + " yet: the story run makes it (it stops at the first step that fails; " +
               kReport + " says where).";
        return false;
    }
    std::ifstream in(note);
    std::string l, made, hash;
    while (std::getline(in, l)) {
        if (l.rfind("made ", 0) == 0) made = l.substr(5);
        if (l.rfind("path ", 0) == 0) hash = l.substr(5);
    }
    std::vector<Block> blocks;
    std::string err;
    if (ReadBlocks(kPathFile, &blocks, &err) && hash != PathHashUpTo(blocks, id))
        Port_Log("story point %s: the path's steps up to it changed since it was made (%s): run the story again", id.c_str(), made.c_str());
    Port_Log("story point %s (made %s)", id.c_str(), made.c_str());
    return true;
}

void Port_StoryPointAt(const std::string& id) {
    Port_Log("story point %s: the player has the controls", id.c_str());
}
