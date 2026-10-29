// PORT (E4): Borg files replaced by mods (see port/mods.h).

#include "port/mods.h"

#include <cstdio>
#include <set>
#include "port/port_log.h"

namespace {
Port_ModFileSource gSource = nullptr;
std::set<s32> gLogged;   // each replaced file is logged once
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
    if (gLogged.insert(index).second)
        Port_Log("mods: Borg file %d (type %d) from %s (%zu bytes)", (int)index, (int)type, archive.c_str(), bytes->size());
    return true;
}
