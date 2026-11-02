// PORT: Continue on the title (stage S10): see port/continue.h.
#include "port/continue.h"
#include "port/contpak.h"
#include "port/autosave.h"
#include "port/save_layout.h"
#include "port/save_order.h"
#include "port/port_log.h"
#include "engine/Controller.h"
#include "lib/CRC.h"
#include "save/QuestData.h"
#include "save/savefiles.h"
#include <cstring>

namespace {
SaveDatStruct sSave;   // (7 KB: one read at a time)

// Read note `note` of the selected pak into sSave; true if it is one of our saves with a good checksum.
bool ReadNote(u8 note) {
    fileState_aidyn file;
    if (Controller::GetPakSaveState(&file, note, 0)) return false;
    if (file.comp_code != THQCompCode || file.game_code != AidynGameCode) return false;
    if (Controller::ReadPakSave((u8*)&sSave, note, 0, sizeof(SaveDatStruct), 0)) return false;
    Port_SaveSwapOrder(&sSave);   // (N64 byte order on the pak, native in memory)
    CRCTable::Init();
    return QuestData::VerifyChecksum(&sSave);
}

// a is newer than b
bool Newer(const Port_ContinuePick& a, int aRank, const Port_ContinuePick& b, int bRank) {
    if (!b.found) return true;
    if (a.stamp != b.stamp) return a.stamp > b.stamp;   // (a stamp beats none)
    if (a.stamp) return false;
    // both from before S10: an autosave by the ring's order (rank 0 the newest), then play time
    if (a.pak != b.pak) return a.pak == PORT_PAK_AUTO;
    if (a.pak == PORT_PAK_AUTO) return aRank < bRank;
    return a.playTime > b.playTime;
}
}   // namespace

Port_ContinuePick Port_ContinueFind(bool log) {
    Port_ContinuePick best = {};
    int bestRank = 99;
    int was = Port_ContPakSelected();
    int count = 0;
    for (int pak : { PORT_PAK_NORMAL, PORT_PAK_AUTO }) {
        Port_ContPakSelect(pak);
        int rankOf[16];
        for (int i = 0; i < 16; i++) rankOf[i] = 99;
        if (pak == PORT_PAK_AUTO)
            for (u8 step = 0; step < 16; step++) rankOf[Port_AutosaveReadOrder(step)] = step;
        for (u8 note = 0; note < 16; note++) {
            if (!ReadNote(note)) continue;
            count++;
            Port_ContinuePick c = {};
            c.found = true;
            c.pak = pak;
            c.note = note;
            c.stamp = Port_SaveStampRead(&sSave);
            c.playTime = sSave.headerDat.time;
            memcpy(c.name, sSave.headerDat.name, sizeof(c.name));
            c.name[sizeof(c.name) - 1] = 0;
            if (Newer(c, rankOf[note], best, bestRank)) {
                best = c;
                bestRank = rankOf[note];
            }
        }
    }
    Port_ContPakSelect(was == PORT_PAK_AUTO ? PORT_PAK_AUTO : PORT_PAK_NORMAL);
    if (log) {
        if (best.found)
            Port_Log("continue: %d save(s); the newest: %s note %u (%s, play time %d, %s)", count,
                     best.pak == PORT_PAK_AUTO ? "the autosaves'" : "the player's", best.note, best.name, best.playTime,
                     best.stamp ? "stamped" : "made before S10");
        else
            Port_Log("continue: no saves");
    }
    return best;
}

bool Port_ContinueAvailable() {
    return Port_ContinueFind(true).found;
}

bool Port_ContinueLoad() {
    Port_ContinuePick p = Port_ContinueFind(true);
    if (!p.found) return false;
    int was = Port_ContPakSelected();
    Port_ContPakSelect(p.pak);
    bool ok = ReadNote(p.note);
    Port_ContPakSelect(was == PORT_PAK_AUTO ? PORT_PAK_AUTO : PORT_PAK_NORMAL);
    if (!ok) {
        Port_Log("continue: the save could not be read again");
        return false;
    }
    QuestData::LoadFromMemPak(&sSave, 0);   // as the Load page with a save chosen
    Port_Log("continue: loaded %s note %u", p.pak == PORT_PAK_AUTO ? "the autosaves'" : "the player's", p.note);
    return true;
}

int Port_ContinueScriptValue() {
    Port_ContinuePick p = Port_ContinueFind(false);
    return p.found ? p.pak * 100 + p.note + 1 : 0;
}
