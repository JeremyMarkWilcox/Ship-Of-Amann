// PORT: a save -> pak -> load -> save round trip in a running game (stage A4 M7; see port/save_order.h).

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "globals.h"
#include "engine/Controller.h"
#include "lib/CRC.h"
#include "port/save_order.h"
#include "save/QuestData.h"
#include "save/savefiles.h"

namespace {
std::string Fmt(const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    return buf;
}
int FirstDifference(const void* a, const void* b, size_t n) {
    const u8* x = (const u8*)a;
    const u8* y = (const u8*)b;
    for (size_t i = 0; i < n; i++)
        if (x[i] != y[i]) return (int)i;
    return -1;
}
} // namespace

bool Port_SaveRoundTrip(std::string* report) {
    static SaveDatStruct first, onPak, read, second;
    std::string& r = *report;
    r.clear();
    if (!PARTY || !gPlayer || !TerrainPointer) {
        r = "no game running";
        return false;
    }
    CRCTable::Init();   // as the save menu does
    bool snap = !gQuestdataSnapshot;   // U28: the weather's copy made fresh, as the save menu has it (port/tools.cpp)
    if (snap) QuestData::TakeSnapshot();   // (held for both saves: the picture is part of the bytes compared)
    struct FreeAtEnd { bool on; ~FreeAtEnd() { if (on) QuestData::FreeSnapshot(); } } freeAtEnd{snap};
    QuestData::InitSaveFile(&first);
    bool ok = QuestData::VerifyChecksum(&first);
    r += Fmt("saved (%s, play time %d, %s); ", ok ? "checksum good" : "CHECKSUM BAD", first.headerDat.time,
             first.headerDat.name);

    // the pak, as WidgetContPakDataSave does it: a new note, the save written in N64 byte order, read back
    u8 file = 0;
    u8 err = Controller::NewPakSave(&file, "CHRONICLES", (char*)"Z", THQCompCode, AidynGameCode, sizeof(SaveDatStruct), 0);
    if (err == PFS_ERR_EXIST)
        err = Controller::GetPakSave(&file, (char*)"CHRONICLES", (char*)"Z", THQCompCode, AidynGameCode, 0);
    if (err) {
        r += Fmt("the pak refused the note (error %u)", err);
        CRCTable::Free();
        return false;
    }
    onPak = first;
    Port_SaveSwapOrder(&onPak);
    err = Controller::WritePakSave((u8*)&onPak, file, 0, sizeof(SaveDatStruct), 0);
    if (!err) err = Controller::ReadPakSave((u8*)&read, file, 0, sizeof(SaveDatStruct), 0);
    if (err) {
        r += Fmt("writing or reading note %u failed (error %u)", file, err);
        CRCTable::Free();
        return false;
    }
    bool sameOnPak = memcmp(&read, &onPak, sizeof(read)) == 0;
    Port_SaveSwapOrder(&read);
    bool readBack = memcmp(&read, &first, sizeof(read)) == 0 && QuestData::VerifyChecksum(&read);
    ok &= sameOnPak && readBack;
    r += Fmt("note %u written and read back %s; ", file, readBack ? "the same" : "DIFFERENT");

    // load it (no teleport) and save again: the same bytes
    SaveDatPointers p;
    QuestData::SetPointers(&read, &p);
    QuestData::LoadFile(&p, false);
    QuestData::InitSaveFile(&second);
    // (S10: the two saves were made at different moments: the second takes the first's timestamp, port/save_layout.h)
    memcpy((u8*)&second + 0x21, (u8*)&first + 0x21, 8);
    Port_SaveSetChecksum(&second);
    int diff = FirstDifference(&first, &second, sizeof(first));
    if (diff < 0) r += "loaded and saved again: the same bytes";
    else r += Fmt("loaded and saved again: DIFFERENT from byte 0x%X (%02X, was %02X)", diff, ((u8*)&second)[diff],
                  ((u8*)&first)[diff]);
    ok &= diff < 0;
    Controller::ErasePakSave(file, 0);
    CRCTable::Free();
    return ok;
}
