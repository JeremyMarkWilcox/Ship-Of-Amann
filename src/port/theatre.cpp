// PORT (stage K4, B06): the Theatre's unlocks beside the pak. See include/port/theatre.h.

#include "port/theatre.h"

#include <filesystem>
#include <fstream>
#include <vector>
#include "game/Flagindecies.h"
#include "port/port_log.h"

namespace {
const u16 kCinematicFlags[] = {FLAG_Cinematic0, FLAG_Cinematic1, FLAG_Cinematic2, FLAG_Cinematic3};
std::string gPath;
std::vector<u16> gUnlocked;

bool IsCinematicFlag(u16 flag) {
    for (u16 f : kCinematicFlags)
        if (f == flag) return true;
    return false;
}
} // namespace

std::string Port_TheatrePath(const std::string& pakPath) {
    std::filesystem::path p(pakPath);
    p.replace_extension(".theatre");
    return p.string();
}

void Port_TheatreInit(const std::string& pakPath) {
    gPath = pakPath.empty() ? std::string() : Port_TheatrePath(pakPath);
    gUnlocked.clear();
    if (gPath.empty()) return;
    std::ifstream in(gPath);
    unsigned v;
    while (in >> v)
        if (v < 0x10000 && IsCinematicFlag((u16)v) && !Port_TheatreUnlocked((u16)v)) gUnlocked.push_back((u16)v);
    if (!gUnlocked.empty()) Port_Log("Theatre: %zu cinematic(s) unlocked by %s", gUnlocked.size(), gPath.c_str());
}

bool Port_TheatreUnlocked(u16 flag) {
    for (u16 f : gUnlocked)
        if (f == flag) return true;
    return false;
}

void Port_TheatreFlagSet(u16 flag) {
    if (!IsCinematicFlag(flag) || Port_TheatreUnlocked(flag)) return;
    gUnlocked.push_back(flag);
    if (gPath.empty()) return;
    std::error_code ec;
    std::filesystem::path p(gPath);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(gPath, std::ios::trunc);
    for (u16 f : gUnlocked) out << f << "\n";
    if (out) Port_Log("Theatre: cinematic flag %u noted in %s", flag, gPath.c_str());
    else Port_Log("Theatre: couldn't write %s", gPath.c_str());
}
