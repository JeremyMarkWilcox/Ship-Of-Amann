// PORT (U29): the save's layout 3 bits (port/save_extra.h).

#include "port/save_extra.h"
#include "port/port_log.h"
#include "globals.h"
#include "gameclasses/party.h"
#include "gameclasses/spells.h"
#include "save/savefiles.h"
#include "world/world.h"

namespace {
const u32 kBitsWind = 2;
const u32 kBitsCount = 6;   // spells in a member's list (more: the order isn't kept, the save's is used)
const u32 kBitsSpell = 6;   // a spell's place in the spell table (gSpellDBp, 59 spells)

int TableIndex(ItemID id) {
    for (int i = 0; i < gSpellDBp->Total; i++)
        if (gSpellDBp->spells[i].Id == id) return i;
    return -1;
}
} // namespace

u8 sLoadedWind = WIND_CLEAR;   // the loaded save's wind, applied again with its weather (Port_SaveExtraWeatherAgain)

const u32 kStreamBits = sizeof(((SaveDatStruct*)0)->gameState) * 8;   // 1984 bytes

void Port_SaveExtraBits(SaveFile* sav) {
    SaveParty::SaveBits(sav, TerrainPointer ? TerrainPointer->windByte & 3 : 0, kBitsWind);
    for (int m = 0; m < MAXPARTY; m++) {
        CharSheet* c = PARTY ? PARTY->Members[m] : nullptr;
        SpellBook* book = c ? c->spellbook : nullptr;
        u32 n = book && book->spells ? book->count : 0;
        bool fits = n < (1u << kBitsCount) && gSpellDBp->Total <= (1 << kBitsSpell);
        for (u32 i = 0; fits && i < n; i++)
            if (!book->spells[i] || TableIndex(book->spells[i]->base.id) < 0) fits = false;
        // room for this list and the counts of the members after it
        if (fits && sav->pos + kBitsCount + n * kBitsSpell + (MAXPARTY - 1 - m) * kBitsCount > kStreamBits) {
            Port_Log("save: %s's spell order (%u spells) doesn't fit the save: the load's order", c->name, n);
            fits = false;
        }
        if (!fits) n = 0;   // (none kept: the load's own order)
        SaveParty::SaveBits(sav, n, kBitsCount);
        for (u32 i = 0; i < n; i++) SaveParty::SaveBits(sav, (u32)TableIndex(book->spells[i]->base.id), kBitsSpell);
    }
}

void Port_LoadExtraBits(SaveFile* sav) {
    u8 wind = (u8)SaveParty::LoadBits(sav, kBitsWind);
    if (wind > WIND_STORM) wind = WIND_CLEAR;
    sLoadedWind = wind;
    if (TerrainPointer) TerrainPointer->windByte = wind;
    for (int m = 0; m < MAXPARTY; m++) {
        u32 n = SaveParty::LoadBits(sav, kBitsCount);
        int order[64];
        for (u32 i = 0; i < n; i++) order[i] = (int)SaveParty::LoadBits(sav, kBitsSpell);
        CharSheet* c = PARTY ? PARTY->Members[m] : nullptr;
        SpellBook* book = c ? c->spellbook : nullptr;
        if (!n || !book || !book->spells) continue;
        // the saved order first (spells the book has), then any the book has that the order lacks, as they are
        u32 at = 0;
        for (u32 i = 0; i < n; i++) {
            if (order[i] >= gSpellDBp->Total) continue;
            ItemID id = gSpellDBp->spells[order[i]].Id;
            for (u32 j = at; j < book->count; j++)
                if (book->spells[j] && book->spells[j]->base.id == id) {
                    SpellInstance* s = book->spells[j];
                    for (u32 k = j; k > at; k--) book->spells[k] = book->spells[k - 1];
                    book->spells[at++] = s;
                    break;
                }
        }
    }
}

void Port_SaveExtraDefaults() {
    // the wind as the weather roll pairs it (World::SetWeather): rain or snow a storm, fog alone fog
    if (!TerrainPointer) return;
    TerrainStruct* t = TerrainPointer;
    t->windByte = t->rainByte != PRECIP_CLEAR ? WIND_STORM : t->FogFloat > 0.0f ? WIND_FOG : WIND_CLEAR;
    sLoadedWind = t->windByte;
}

void Port_SaveExtraWeatherAgain() {
    if (TerrainPointer) TerrainPointer->windByte = sLoadedWind;
}
