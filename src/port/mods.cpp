// PORT (E4): Borg files replaced by mods (see port/mods.h).

#include "port/mods.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include "port/rom.h"
#include "port/port_log.h"

namespace {
Port_ModFileSource gSource = nullptr;
std::set<s32> gLogged;   // each replaced file is logged once
std::vector<Port_Mod> gMods;
std::string gFolder;
std::vector<std::string> gNextOrder;   // M5: file names, the next start's order

std::string Lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
} // namespace

void Port_SetModFileSource(Port_ModFileSource source) {
    gSource = source;
}

bool Port_ModBorgFile(s32 index, s32 type, std::vector<u8>* bytes) {
    if (!gSource) return false;
    char path[32];
    snprintf(path, sizeof path, "borg/%d.b%d", (int)index, (int)type);
    std::string archive;
    if (!gSource(path, bytes, &archive) || bytes->empty()) return false;
    if (gLogged.insert(index).second) {
        Port_Log("mods: Borg file %d (type %d) from %s (%zu bytes)", (int)index, (int)type, archive.c_str(), bytes->size());
        for (Port_Mod& m : gMods)   // (M4: counted for the mod it came from)
            if (m.path == archive) {
                m.loaded++;
                break;
            }
    }
    return true;
}

bool Port_ModHasPicture(s32 index) {
    std::vector<u8> bytes;
    return Port_ModBorgFile(index, 8, &bytes);
}

bool Port_PartyPageModded() {
    static int modded = -1;
    if (modded < 0) modded = Port_ModHasPicture(217) ? 1 : 0;   // (BORG8_PauseBGStats)
    return modded == 1;
}

s32 Port_ModHeadingPicture(const char* text) {
    static const char* const kPictureHeadings[] = {"AUDIO", "GRAPHICS", "CONTROLS", "BATTLE", "RULES", "HELPERS",
                                                   "GAME", "AUTOSAVES"};
    if (!text) return -1;
    for (u32 i = 0; i < sizeof kPictureHeadings / sizeof kPictureHeadings[0]; i++) {
        const char* a = kPictureHeadings[i];
        const char* b = text;
        while (*a && *b && toupper((unsigned char)*a) == toupper((unsigned char)*b)) a++, b++;
        if (*a || *b) continue;
        s32 index = PORT_PICTURE_HEADINGS + (s32)i;
        return Port_ModHasPicture(index) ? index : -1;
    }
    return -1;
}

// ── The loaded mods (M4) ────────────────────────────────────────────────────

void Port_SetMods(std::vector<Port_Mod> mods, const std::string& folder) {
    gMods = std::move(mods);
    gNextOrder.clear();
    for (Port_Mod& m : gMods) {
        m.loaded = 0;
        if (m.file.empty()) m.file = std::filesystem::path(m.path).filename().string();
        gNextOrder.push_back(m.file);
    }
    gFolder = folder;
    gLogged.clear();
}

const std::vector<Port_Mod>& Port_Mods() {
    return gMods;
}

const std::string& Port_ModsFolder() {
    return gFolder;
}

bool Port_ModsOn() {
    return gSource != nullptr;
}

bool Port_ModBorgPath(const std::string& path, s32* borg, s32* type) {
    int n = -1, t = -1, used = 0;
    if (sscanf(path.c_str(), "borg/%d.b%d%n", &n, &t, &used) != 2 || used != (int)path.size() || n < 0 || t < 0)
        return false;
    *borg = n;
    *type = t;
    return true;
}

bool Port_ModMatchesRom(const Port_Mod& mod) {
    if (mod.romSha1.empty()) return true;
    std::string a = mod.romSha1, b = Rom::Sha1();
    for (char& c : a) c = (char)tolower((unsigned char)c);
    return a == b;
}

// ── T0c: the two games' mods kept apart ─────────────────────────────────────

const char* const kPortModGame = "ship-of-amann";

std::string Port_ModGameId(const Port_Mod& mod) {
    std::string id = Lower(mod.game);
    return id.empty() ? "ship-of-amann" : id;
}

std::string Port_ModGameName(const Port_Mod& mod) {
    std::string id = Port_ModGameId(mod);
    if (id == "ship-of-amann") return "Ship Of Amann";
    if (id == "eternal-chaos") return "Eternal Chaos";
    return mod.game;
}

bool Port_ModForThisGame(const Port_Mod& mod) {
    return Port_ModGameId(mod) == kPortModGame;
}

std::vector<Port_ModConflict> Port_ModConflicts() {
    std::map<std::pair<s32, s32>, Port_ModConflict> byFile;
    for (int i = 0; i < (int)gMods.size(); i++)
        if (Port_ModForThisGame(gMods[i]))   // (T0c: another game's mod isn't loaded: it competes for nothing)
        for (const Port_ModFile& f : gMods[i].files) {
            Port_ModConflict& c = byFile[{f.borg, f.type}];
            c.borg = f.borg;
            c.type = f.type;
            c.mods.push_back(i);
            if (f.used) c.used = i;
        }
    std::vector<Port_ModConflict> out;
    for (auto& [file, c] : byFile)
        if (c.mods.size() > 1) out.push_back(c);
    return out;
}

const char* Port_BorgKindName(s32 type) {
    static const char* const kNames[] = {"general", "texture", "geometry", "camera", "light", "model", "animation",
                                         "animated object", "picture", "map", "collision material", "sample",
                                         "music", "dialogue", "game states"};
    return type >= 0 && type < 15 ? kNames[type] : "file";
}

std::string Port_ModFileKinds(const Port_Mod& mod) {
    std::map<s32, int> count;
    for (const Port_ModFile& f : mod.files) count[f.type]++;
    std::string out;
    for (const auto& [type, n] : count) {
        char part[64];
        snprintf(part, sizeof part, "%s%d %s%s", out.empty() ? "" : ", ", n, Port_BorgKindName(type), n > 1 ? "s" : "");
        out += part;
    }
    return out.empty() ? "no game files" : out;
}

std::vector<std::string> Port_ModSummary() {
    std::vector<std::string> out;
    if (!Port_ModsOn()) {
        out.push_back("mods: off (a script or the data check)");
        return out;
    }
    char line[600];
    snprintf(line, sizeof line, "mods: %zu in %s", gMods.size(), gFolder.c_str());
    out.push_back(line);
    for (size_t i = 0; i < gMods.size(); i++) {
        const Port_Mod& m = gMods[i];
        if (!m.opened) {
            snprintf(line, sizeof line, "mods: %zu. %s: COULD NOT BE OPENED (not a readable .o2r)", i + 1, m.path.c_str());
            out.push_back(line);
            continue;
        }
        if (!Port_ModForThisGame(m)) {   // T0c
            snprintf(line, sizeof line, "mods: %zu. %s (\"%s\" %s by %s): MADE FOR %s, NOT LOADED (%s)", i + 1, m.path.c_str(),
                     m.name.c_str(), m.version.c_str(), m.author.c_str(), Port_ModGameName(m).c_str(), Port_ModFileKinds(m).c_str());
            out.push_back(line);
            continue;
        }
        snprintf(line, sizeof line, "mods: %zu. %s (\"%s\" %s by %s): %s, %u loaded so far%s", i + 1, m.path.c_str(),
                 m.name.c_str(), m.version.c_str(), m.author.c_str(), Port_ModFileKinds(m).c_str(), m.loaded,
                 Port_ModMatchesRom(m) ? "" : "; MADE FOR ANOTHER ROM");
        out.push_back(line);
    }
    for (const Port_ModConflict& c : Port_ModConflicts()) {
        std::string who;
        for (int i : c.mods) who += (who.empty() ? "" : ", ") + gMods[i].name;
        snprintf(line, sizeof line, "mods: %s %d is in %s: %s's is used", Port_BorgKindName(c.type), (int)c.borg,
                 who.c_str(), c.used >= 0 ? gMods[c.used].name.c_str() : "?");
        out.push_back(line);
    }
    return out;
}

// ── The load order (M5) ─────────────────────────────────────────────────────

const char* const kPortModOrderFile = "load-order.txt";

std::vector<std::string> Port_ModLoadOrder(const std::string& folder, std::vector<std::string>* missing) {
    namespace fs = std::filesystem;
    std::vector<fs::path> files;
    std::error_code ec;
    if (folder.empty() || !fs::is_directory(folder, ec)) return {};
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2) || Lower(it->path().extension().string()) != ".o2r") continue;
        files.push_back(fs::absolute(it->path(), e2));
    }
    std::sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) {
        return Lower(a.filename().string()) < Lower(b.filename().string());
    });
    std::vector<std::string> out;
    std::vector<bool> taken(files.size(), false);
    std::ifstream order(fs::path(folder) / kPortModOrderFile);
    for (std::string line; order && std::getline(order, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line[start] == '#') continue;
        std::string name = Lower(line.substr(start));
        bool found = false;
        for (size_t i = 0; i < files.size(); i++)
            if (!taken[i] && Lower(files[i].filename().string()) == name) {
                taken[i] = found = true;
                out.push_back(files[i].string());
                break;
            }
        if (!found && missing) missing->push_back(line.substr(start));
    }
    for (size_t i = 0; i < files.size(); i++)
        if (!taken[i]) out.push_back(files[i].string());
    return out;
}

const std::vector<std::string>& Port_ModNextOrder() {
    return gNextOrder;
}

bool Port_ModMove(const std::string& file, int delta) {
    auto it = std::find(gNextOrder.begin(), gNextOrder.end(), file);
    if (it == gNextOrder.end()) return false;
    int from = (int)(it - gNextOrder.begin()), to = from + delta;
    if (to < 0 || to >= (int)gNextOrder.size() || gFolder.empty()) return false;
    std::vector<std::string> order = gNextOrder;
    std::swap(order[from], order[to]);
    std::ofstream out(std::filesystem::path(gFolder) / kPortModOrderFile, std::ios::trunc);
    if (!out) return false;
    out << "# Ship Of Amann: the order the mods load in, first to last (one file name a line).\n"
           "# A later mod wins a game file two mods both replace. Mods not named here load after these, by name.\n";
    for (const std::string& name : order) out << name << "\n";
    out.close();
    if (!out) return false;
    gNextOrder = std::move(order);
    Port_Log("mods: %s moved %s; the new order (%s) applies at the next start", file.c_str(), delta < 0 ? "up" : "down",
             kPortModOrderFile);
    return true;
}

bool Port_ModOrderChanged() {
    if (gNextOrder.size() != gMods.size()) return false;
    for (size_t i = 0; i < gMods.size(); i++)
        if (gMods[i].file != gNextOrder[i]) return true;
    return false;
}
