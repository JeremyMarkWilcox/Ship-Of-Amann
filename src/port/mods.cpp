// PORT (E4): Borg files replaced by mods (see port/mods.h).

#include "port/mods.h"

#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include "port/rom.h"
#include "port/port_log.h"

namespace {
Port_ModFileSource gSource = nullptr;
std::set<s32> gLogged;   // each replaced file is logged once
std::vector<Port_Mod> gMods;
std::string gFolder;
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

// ── The loaded mods (M4) ────────────────────────────────────────────────────

void Port_SetMods(std::vector<Port_Mod> mods, const std::string& folder) {
    gMods = std::move(mods);
    for (Port_Mod& m : gMods) m.loaded = 0;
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

std::vector<Port_ModConflict> Port_ModConflicts() {
    std::map<std::pair<s32, s32>, Port_ModConflict> byFile;
    for (int i = 0; i < (int)gMods.size(); i++)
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
    for (const Port_Mod& m : gMods) {
        snprintf(line, sizeof line, "mods: %s (\"%s\" %s by %s): %s, %u loaded so far%s", m.path.c_str(), m.name.c_str(),
                 m.version.c_str(), m.author.c_str(), Port_ModFileKinds(m).c_str(), m.loaded,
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
