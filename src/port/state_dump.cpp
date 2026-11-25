// PORT (U28, the save round-trip tour): the live game's state as text, and a compare (port/state_dump.h).
// Everything a save keeps is read here from the running game itself, so a compare after a load shows what the save
// and the load lost or changed (`save-test` only proves the save agrees with itself). Debug-only.

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include "port/state_dump.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "port/enhance.h"
#include "globals.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "gameclasses/party.h"
#include "gameclasses/PartyInventory.h"
#include "gameclasses/CharStats.h"
#include "gameclasses/CharSkills.h"
#include "gameclasses/spells.h"
#include "gameclasses/potion.h"
#include "save/QuestData.h"
#include "save/SaveEntity.h"
#include "save/savefiles.h"
#include "world/world.h"
#include "world/voxelChart.h"
#include "world/MiniMap.h"

namespace {
std::string sFolder = "saves/dumps";

struct Dump {
    std::vector<std::pair<std::string, std::string>> lines;
    void Add(const std::string& key, const char* fmt, ...) {
        char buf[512];
        va_list a;
        va_start(a, fmt);
        vsnprintf(buf, sizeof buf, fmt, a);
        va_end(a);
        lines.emplace_back(key, buf);
    }
};

std::string Key(const char* fmt, ...) {
    char buf[128];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof buf, fmt, a);
    va_end(a);
    return buf;
}

void Item(Dump& d, const std::string& k, ItemInstance* it) {
    if (!it || !it->id) {
        d.Add(k, "-");
        return;
    }
    std::string s;
    char b[96];
    snprintf(b, sizeof b, "%04X %s", (unsigned)it->id, it->name ? it->name : "?");
    s = b;
    if (it->statMod) { snprintf(b, sizeof b, " stat %u%+d", it->statMod->stat, it->statMod->mod); s += b; }
    if (it->spellCharge) {
        snprintf(b, sizeof b, " spell %04X charges %u",
                 it->spellCharge->Spell ? (unsigned)it->spellCharge->Spell->base.id : 0u, it->spellCharge->Charges);
        s += b;
    }
    d.Add(k, "%s", s.c_str());
}
void Enchant(Dump& d, const std::string& k, Temp_enchant* e) {
    if (!e) return;
    d.Add(k, "index %u lv %u school %u varA %d varB %u timer %u unkc %u unk10 %u", e->index, e->lv, e->school, e->varA,
          e->varB, e->timer, e->unkc, e->unk10);
}
void Extra(Dump& d, const std::string& k, StatMod* skill, Temp_enchant* ench) {
    if (skill) d.Add(k + ".skillmod", "%u%+d", skill->stat, skill->mod);
    Enchant(d, k + ".enchant", ench);
}

void Sheet(Dump& d, const std::string& p, CharSheet* c, bool effects) {
    if (!c) {
        d.Add(p, "empty");
        return;
    }
    d.Add(p, "%04X %s", (unsigned)c->ID, c->name ? c->name : "?");
    if (c->EXP)
        d.Add(p + ".exp", "total %u spend %u school %u protection %u damage %u flags %u", c->EXP->total, c->EXP->spending,
              c->EXP->school, c->EXP->protection, c->EXP->damage, c->EXP->flags);
    if (c->Stats)
        for (int i = 0; i < STATCOUNT; i++)
            d.Add(Key("%s.stat%d", p.c_str(), i), "base %u health %d magic %u modded %d", c->Stats->Base[i],
                  c->Stats->health[i], c->Stats->magicMod[i], c->Stats->Modded[i]);
    if (c->Skills) {
        for (int i = 0; i < SKILLCOUNT; i++)
            d.Add(Key("%s.skill%d", p.c_str(), i), "%d / %d", c->Skills->SkillBase[i], c->Skills->SkillModded[i]);
        for (int i = 0; i < WEAPONCOUNT; i++)
            d.Add(Key("%s.weaponskill%d", p.c_str(), i), "%d / %d", c->Skills->WeaponBase[i], c->Skills->WeaponModded[i]);
        d.Add(p + ".shield", "%d / %d", c->Skills->ShieldBase, c->Skills->ShieldModded);
    }
    if (c->armor) {
        for (int i = 0; i < 2; i++) {
            std::string k = p + (i ? ".shielditem" : ".armor");
            ArmorInstance* a = c->armor[i];
            Item(d, k, a ? &a->base : nullptr);
            if (a && a->base.id) Extra(d, k, a->skillmod, a->enchantment);
        }
    }
    if (c->weapons) {
        Item(d, p + ".weapon", &c->weapons->base);
        if (c->weapons->base.id) Extra(d, p + ".weapon", c->weapons->SkillMod, c->weapons->enchantment);
    }
    if (c->pItemList && c->pItemList->pItem)
        for (int i = 0; i < GEARTOTAL; i++) {
            GearInstance* g = c->pItemList->pItem[i];
            std::string k = Key("%s.gear%d", p.c_str(), i);
            Item(d, k, g ? &g->base : nullptr);
            if (g && g->base.id) Extra(d, k, g->skillMod, g->enchantment);
        }
    if (c->spellbook) d.Add(p + ".spells", "%u", c->spellbook->spells ? c->spellbook->count : 0);
    if (c->spellbook && c->spellbook->spells) {
        // by ID (the list's order is the menu's: a load rebuilds it school by school, the tour's SV-03), the live
        // order on a line of its own
        std::vector<SpellInstance*> list;
        std::string order;
        for (int i = 0; i < c->spellbook->count; i++) {
            SpellInstance* s = c->spellbook->spells[i];
            if (!s) continue;
            list.push_back(s);
            char b[8];
            snprintf(b, sizeof b, "%s%04X", order.empty() ? "" : " ", (unsigned)s->base.id);
            order += b;
        }
        for (size_t i = 1; i < list.size(); i++)
            for (size_t j = i; j > 0 && list[j]->base.id < list[j - 1]->base.id; j--) std::swap(list[j], list[j - 1]);
        for (SpellInstance* s : list)
            d.Add(Key("%s.spell.%04X", p.c_str(), (unsigned)s->base.id), "%s rank %u", s->base.name ? s->base.name : "?", s->level);
        d.Add(p + ".spellorder", "%s", order.c_str());
    } else if (c->spellbook) d.Add(p + ".spellorder", "%s", "");   // (an empty book, with or without its list)
    if (effects && c->effects)
        for (int i = 0; i < MAGIC_FXMAX; i++) Enchant(d, Key("%s.effect%d", p.c_str(), i), c->effects[i]);
    if (effects && c->potionEffects)
        for (int i = 0; i < POTION_FXMAX; i++) {
            PotionEffect* e = c->potionEffects[i];
            if (e) d.Add(Key("%s.potion%d", p.c_str(), i), "id %u power %u timer %u", e->ID, e->power, e->timer);
        }
}

bool Collect(Dump& d, std::string* why) {
    if (!Port_GameBooted() || gGlobals.appstate != 1 || !PARTY || !TerrainPointer || !gameStates) {
        *why = "no game running";
        return false;
    }
    GlobalsSub& v = gGlobals.gameVars;
    d.Add("game.state", "%d", (int)gGlobals.gameStateA);
    d.Add("where.cell", "map %d cell (%d, %d)", v.mapDatA, v.mapShort1, v.mapShort2);
    if (gPlayer) {
        d.Add("where.x", "%.2f", gPlayer->collision.pos.x);
        d.Add("where.y", "%.2f", gPlayer->collision.pos.y);
        d.Add("where.z", "%.2f", gPlayer->collision.pos.z);
        d.Add("where.facing", "%.3f %.3f", gPlayer->facing.x, gPlayer->facing.y);
    }
    d.Add("where.camera", "%.1f %.1f %.1f", gCamera.pos.x, gCamera.pos.y, gCamera.pos.z);

    TerrainStruct* t = TerrainPointer;
    Calendar cal;
    World::GetCalendarDate(t, &cal);
    d.Add("clock.raw", "%u", t->InGameTime);
    d.Add("clock.date", "season %u week %u day %u", cal.season, cal.week, cal.day);
    d.Add("clock.time", "%02u:%02u", cal.hour, cal.minute);
    d.Add("clock.partofday", "%u", t->partOfDay);
    d.Add("clock.moon", "%u", t->moonPhases);
    d.Add("time.play", "%d", t->PlayTime);
    d.Add("weather.kind", "wind %u precip %u", t->windByte, t->rainByte);
    d.Add("weather.precip", "%.4f", t->PrecipScale);
    d.Add("weather.fog", "%.4f", t->FogFloat);
    d.Add("weather.thunder", "%.4f", t->ThunderFloat);
    d.Add("options.volume", "sfx %.3f bgm %.3f", gGlobals.VolSFX, gGlobals.VolBGM);
    d.Add("options.screen", "%u", gGlobals.scene.ResolutionSelect);
    for (int i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) {
        const PortEnhanceDef* e = Port_EnhanceDef((u8)i);
        d.Add(Key("options.enhance%d", i), "%s %u", e ? e->name : "?", Port_EnhanceLevel((u8)i));
    }

    Party* party = PARTY;
    d.Add("party.gold", "%u", party->Gold);
    d.Add("party.size", "%u", party->PartySize);
    d.Add("party.timers", "running %u walking %u sneaking %u", party->TimeRunning, party->timeWalking, party->timeSneaking);
    std::string order;
    for (int i = 0; i < MAXPARTY; i++) {
        char b[16];
        snprintf(b, sizeof b, "%s%04X", i ? " " : "", party->Members[i] ? (unsigned)party->Members[i]->ID : 0u);
        order += b;
    }
    d.Add("party.order", "%s", order.c_str());
    for (int i = 0; i < MAXPARTY; i++) Sheet(d, Key("member%d", i), party->Members[i], true);
    if (gSaveEntity)
        for (int i = MAXPARTY; i < SAVEENTSIZE; i++) {
            // (a character in the party: his slot is a mirror the next save writes again from him; U29)
            CharSheet* b = gSaveEntity[i];
            bool inParty = false;
            for (int m = 0; b && m < MAXPARTY; m++) inParty |= party->Members[m] && party->Members[m]->ID == b->ID;
            if (inParty) d.Add(Key("bench%d", i), "%04X in the party (the slot mirrors him)", (unsigned)b->ID);
            else Sheet(d, Key("bench%d", i), b, false);
        }

    PartyInventory* inv = party->Inventory;
    if (inv) {
        d.Add("pack.used", "%d", inv->GetQuantity());
        for (int i = 0; i < inv->GetMaxQuantity(); i++) {
            Inventory_item* e = inv->GetItemEntry(i);
            if (!e || !e->base.id) continue;
            char b[16];
            snprintf(b, sizeof b, " x%d", (int)e->Quantity);
            std::string k = Key("pack.slot%d", i);
            Item(d, k, &e->base);
            d.lines.back().second += b;
        }
    }

    for (int f = 0; f < gameStates->flagTotal; f++) {
        if (!getEventFlag((u16)f)) continue;
        d.Add(Key(f < gameStates->bitFlags ? "flag.%d" : "cflag.%d", f), "set");
    }

    u8 mini[64];
    memset(mini, 0, sizeof mini);
    MiniMap_Save(mini);
    std::string hex;
    for (int i = 0; i < 64; i++) {
        char b[4];
        snprintf(b, sizeof b, "%02X", mini[i]);
        hex += b;
    }
    d.Add("minimap", "%s", hex.c_str());
    d.Add("voxelchart.index", "%u", voxelChartIndex);
    for (int i = 0; i < VCHARTCOUNT; i++) {
        VoxelChartEntry& e = voxelChart[i];
        if (!e.used) continue;
        d.Add(Key("voxelchart.%d", i), "id %u map %u cell (%u, %u) type %u left %d value %08X", e.id, e.MapDatA,
              e.MapShortA, e.MapShortB, e.type, e.framesLeft, e.savedInt);
    }
    return true;
}

std::string PathOf(const std::string& name) { return (std::filesystem::path(sFolder) / (name + ".txt")).string(); }

// Allowed differences: a key prefix and a tolerance (numbers), or -1 for any change.
struct Allowance {
    const char* prefix;
    double tolerance;
    const char* why;
};
const Allowance kAllowed[] = {
    // (time.play and clock.raw: checked apart, below)
    {"clock.time", -1, "the clock runs on (clock.raw is the check)"},
    {"clock.date", -1, "the clock runs on (clock.raw is the check)"},
    {"clock.partofday", -1, "the clock runs on (clock.raw is the check)"},
    {"party.timers", -1, "the walking / running timers run on"},
    {"where.camera", -1, "the camera is placed anew by the load"},
    {"where.y", 0.6, "the ground snap of the load"},
    {"where.x", 0.1, "the load's settle on the ground (seen: 0.05 on the sewer's sloped floor, the story run's M20)"},
    {"where.z", 0.1, "the load's settle on the ground (seen: 0.05 on the sewer's sloped floor, the story run's M20)"},
    {"weather.precip", 0.0015, "saved as thousandths"},
    {"weather.fog", 0.0015, "saved as thousandths"},
    {"weather.thunder", 0.0015, "saved as thousandths"},
    {"flag.3617", -1, "FLAG_NewJournalEntry: the load clears it"},
    {"game.state", -1, "the state the dump was taken in"},
    {"bench4.spellorder", -1, "a benched character's spell list: a load rebuilds it school by school (U29 keeps the party's)"},
    {"bench5.spellorder", -1, "a benched character's spell list: a load rebuilds it school by school (U29 keeps the party's)"},
    {"bench6.spellorder", -1, "a benched character's spell list: a load rebuilds it school by school (U29 keeps the party's)"},
    {"bench7.spellorder", -1, "a benched character's spell list: a load rebuilds it school by school (U29 keeps the party's)"},
    {"bench8.spellorder", -1, "a benched character's spell list: a load rebuilds it school by school (U29 keeps the party's)"},
};

// A flag that follows the clock and the weather only (the story run, M15, 2026-11-24): the calendar's and the
// weather's bit flags (2299-2320: the game rolls the weather again when the part of the day changes,
// World::SeveralTimeFuncs), or a computed flag whose rule reads only such flags, down to the bit flags.
bool FollowsClock(u16 flag, int depth) {
    if (!gameStates || flag >= gameStates->flagTotal || depth > 8) return false;
    if (flag <= FLAG_True) return true;   // (the constants)
    const Struct_State* st = &gameStates->States_pointer[flag];
    if (st->type >= FLAG_BIT) return flag >= 2299 && flag <= 2320;
    int n = st->length > 16 ? 16 : st->length;
    if (n == 0) return false;
    const u16* inputs = gameStates->other_pointer + st->shortB;
    for (int i = 0; i < n; i++)
        if (inputs[i] != 0xFFFF && !FollowsClock(inputs[i], depth + 1)) return false;
    return true;
}

// Whether a flag may read otherwise in the two states only because the clock moved (*clock: a calendar flag did): the
// same in both, a calendar flag (2299-2320), or a computed one whose inputs are each of these. A rule that reads the
// part of the day and a story flag (5006: 5284, the day, set and 5005 clear) changes with the clock while its story
// flag stays; FollowsClock (every input a calendar flag) kept it a difference (the story run's M30a with the side
// steps before it, 2026-11-24: the clock passed into the night between its dump and its load).
bool ClockOrSame(u16 flag, const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b,
                 int depth, bool* clock) {
    if (!gameStates || flag >= gameStates->flagTotal || depth > 8) return false;
    if (flag <= FLAG_True) return true;   // (the constants)
    char k[24];
    snprintf(k, sizeof k, flag < gameStates->bitFlags ? "flag.%d" : "cflag.%d", (int)flag);
    auto x = a.find(k);
    auto y = b.find(k);
    if ((x == a.end() ? std::string() : x->second) == (y == b.end() ? std::string() : y->second)) return true;
    const Struct_State* st = &gameStates->States_pointer[flag];
    if (st->type >= FLAG_BIT) {
        if (flag < 2299 || flag > 2320) return false;
        *clock = true;
        return true;
    }
    int n = st->length > 16 ? 16 : st->length;
    if (n == 0) return false;
    const u16* inputs = gameStates->other_pointer + st->shortB;
    for (int i = 0; i < n; i++)
        if (inputs[i] != 0xFFFF && !ClockOrSame(inputs[i], a, b, depth + 1, clock)) return false;
    return true;
}

bool Numbers(const std::string& a, const std::string& b, double tol) {
    char* ea;
    char* eb;
    double x = strtod(a.c_str(), &ea);
    double y = strtod(b.c_str(), &eb);
    if (ea == a.c_str() || eb == b.c_str() || *ea || *eb) return false;
    return std::fabs(x - y) <= tol + 1e-9;
}
// Two effect lines alike but for their timers ("... timer T"), the second at most two in-game minutes (the save's
// step, MINUTES(2) = 6960) and the frames' run (72 a frame) below the first, never above it.
bool TimerOnly(const std::string& a, const std::string& b, long frames) {
    size_t ia = a.rfind(" timer "), ib = b.rfind(" timer ");
    if (ia == std::string::npos || ib == std::string::npos || a.compare(0, ia, b, 0, ib) != 0) return false;
    long ta = atol(a.c_str() + ia + 7), tb = atol(b.c_str() + ib + 7);
    size_t ea = a.find(' ', ia + 7), eb = b.find(' ', ib + 7);   // (spell effects carry more after the timer)
    if ((ea == std::string::npos) != (eb == std::string::npos)) return false;
    if (ea != std::string::npos && a.substr(ea) != b.substr(eb)) return false;
    long run = ta - tb;
    return run >= 0 && run <= 6960 + (frames > 0 ? frames : 0) * 72 + 720;
}
} // namespace

void Port_StateSetFolder(const std::string& folder) { sFolder = folder; }

bool Port_StateDump(const std::string& name, std::string* why) {
    Dump d;
    if (!Collect(d, why)) return false;
    std::error_code ec;
    std::filesystem::create_directories(sFolder, ec);
    std::ofstream out(PathOf(name));
    if (!out) {
        *why = "can't write " + PathOf(name);
        return false;
    }
    for (auto& l : d.lines) out << l.first << " = " << l.second << "\n";
    Port_Log("state: dumped '%s' (%zu lines)", name.c_str(), d.lines.size());
    return true;
}

bool Port_StateCompare(const std::string& name, const std::vector<std::string>& ignores, int* failures, int* allowed,
                       std::string* why) {
    *failures = *allowed = 0;
    std::ifstream in(PathOf(name));
    if (!in) {
        *why = "no dump " + PathOf(name);
        return false;
    }
    std::map<std::string, std::string> before;
    std::vector<std::string> order;
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find(" = ");
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        if (!before.count(k)) order.push_back(k);
        before[k] = line.substr(eq + 3);
    }
    Dump d;
    if (!Collect(d, why)) return false;
    std::map<std::string, std::string> after;
    for (auto& l : d.lines) {
        if (!after.count(l.first) && !before.count(l.first)) order.push_back(l.first);
        after[l.first] = l.second;
    }
    // Play time (a frame count) runs on after the load: it may only grow, by at most a minute of frames; the clock runs
    // at most with it, 72 a frame (TerrainStruct::daySpeed), never back.
    long playA = before.count("time.play") ? atol(before["time.play"].c_str()) : 0;
    long playB = after.count("time.play") ? atol(after["time.play"].c_str()) : 0;
    long frames = playB - playA;
    // The calendar flags (moon, part of day, weekday, day, week, season: 2299-2318, and their computed ones 5275-5284,
    // 5726) and the moon follow the clock: they may change only where the date or the part of the day did.
    bool dayMoved = before["clock.date"] != after["clock.date"] || before["clock.partofday"] != after["clock.partofday"];
    // The weather too: the game rolls it again when the part of the day changes (the story run's M15, 2026-11-24).
    auto calendarKey = [](const std::string& k) {
        int n = -1;
        if (k.compare(0, 5, "flag.") == 0) n = atoi(k.c_str() + 5);
        else if (k.compare(0, 6, "cflag.") == 0) n = atoi(k.c_str() + 6);
        else return k == "clock.moon" || k.compare(0, 8, "weather.") == 0;
        return (n >= 2299 && n <= 2318) || (n >= 5275 && n <= 5284) || n == 5726 || (n >= 0 && FollowsClock((u16)n, 0));
    };
    auto clockMoved = [&](const std::string& k) {   // (a computed flag that reads the clock and story flags that stayed)
        if (k.compare(0, 6, "cflag.") != 0) return false;
        bool clock = false;
        return ClockOrSame((u16)atoi(k.c_str() + 6), before, after, 0, &clock) && clock;
    };
    for (const std::string& k : order) {
        auto a = before.find(k);
        auto b = after.find(k);
        std::string va = a == before.end() ? "(none)" : a->second;
        std::string vb = b == after.end() ? "(none)" : b->second;
        if (va == vb) continue;
        const char* reason = nullptr;
        char note[128];
        if (k == "time.play" && frames >= 0 && frames <= 3600) {
            snprintf(note, sizeof note, "play time runs on: %ld frames since", frames);
            reason = note;
        } else if (TimerOnly(va, vb, frames)) {
            reason = "an effect's timer: saved in steps of two in-game minutes, then running on";
        } else if (k.compare(0, 5, "bench") == 0 && va == "empty" && vb.size() > 35 &&
                   vb.compare(vb.size() - 35, 35, "in the party (the slot mirrors him)") == 0) {
            // (a companion who joined since the last load: the save writes his mirror into his slot; story run, M06)
            reason = "a party member's slot: the save writes his mirror into it";
        } else if (dayMoved && (calendarKey(k) || clockMoved(k))) {
            reason = "the calendar or the weather: the clock passed into another day or part of the day";
        } else if (k == "clock.raw" && frames >= 0) {
            // (no more than the frames allow: the clock stops in the pause menu, where play time runs on)
            double run = atof(vb.c_str()) - atof(va.c_str()), most = frames * 72.0 + 720.0;
            if (run >= 0.0 && run <= most) {
                snprintf(note, sizeof note, "the clock runs on: %.0f for %ld frames", run, frames);
                reason = note;
            }
        }
        for (const Allowance& al : kAllowed) {
            if (reason) break;
            if (k.compare(0, strlen(al.prefix), al.prefix) != 0) continue;
            if (al.tolerance < 0 || Numbers(va, vb, al.tolerance)) reason = al.why;
            break;
        }
        for (const std::string& ig : ignores)
            if (!reason && k.compare(0, ig.size(), ig) == 0) reason = "ignored by the script";
        if (reason) {
            (*allowed)++;
            Port_Log("state: %s: %s -> %s (allowed: %s)", k.c_str(), va.c_str(), vb.c_str(), reason);
        } else {
            (*failures)++;
            Port_Log("state: %s: %s -> %s", k.c_str(), va.c_str(), vb.c_str());
        }
    }
    Port_Log("state: compared with '%s': %zu keys, %d different (%d allowed)", name.c_str(), order.size(),
             *failures + *allowed, *allowed);
    return true;
}
