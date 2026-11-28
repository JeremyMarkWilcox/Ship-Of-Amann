// PORT (Q35): GEAR COMPARE (port/gear_compare.h). The member's numbers now (with the item), built from what the game
// adds on equipping (ApplyEquipment's stat and skill changes, armour's Dexterity and Stealth, gear's damage and
// protection, the weapon's hit and damage and its class's skill), and whether he can equip it by the game's own checks
// (the aspect, canEquipWeapon, NoSheildSkill, GearMinStatCheck, the two rings), nothing equipped.

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "port/gear_compare.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include "globals.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/WidgetClipText.h"
#include "data/itemDB.h"
#include "data/weapondb.h"
#include "gameclasses/itemInstances.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "gameclasses/CharStats.h"
#include "gameclasses/CharSkills.h"
#include "ui/widgets/WidgetTrainShop.h"   // gPartyPicker
#include "gameclasses/itemIDList.h"

#define ENTITY_ID(name) (entityList[EntInd_##name] + (DB_ENTITY << 8))   // (as Entity.cpp)

u8 gPortGearOwner = 0xFF;

namespace {
const s16 kRight = 149;   // ItemDetail.cpp's DETAIL_RIGHT
// the item types (ITEMIDTYPE) of the game's equip table (Party.cpp itemtype_funcs)
const u8 kArmor = 5, kShield = 6, kWeapon = 7, kRing = 12, kScroll = 17;
bool IsGear(u8 t) { return t == 9 || t == 10 || t == 11 || t == 13 || t == 14 || t == 15 || t == 19; }

enum { PRI_EQUIP, PRI_NUMBER, PRI_MOD, PRI_ALSO };
struct Line {
    char left[48];
    char right[24];
    u8 tone;   // 0 the panel's text colour, 1 green, 2 red
    u8 pri;
};

void Compare(std::vector<Line>& out, const char* label, s32 now, s32 with, u8 pri) {
    Line l;
    snprintf(l.left, sizeof l.left, "%s", label);
    snprintf(l.right, sizeof l.right, "%d (%d)", (int)now, (int)with);
    l.tone = with > now ? 1 : with < now ? 2 : 0;
    l.pri = pri;
    out.push_back(l);
}
void Plain(std::vector<Line>& out, const char* text, u8 tone, u8 pri) {
    Line l;
    snprintf(l.left, sizeof l.left, "%s", text);
    l.right[0] = 0;
    l.tone = tone;
    l.pri = pri;
    out.push_back(l);
}

// The item's stat and skill changes into `stat` / `skill`, with `sign` (+1 the item, -1 the piece it replaces).
void AddMods(ItemInstance* item, StatMod* skillMod, s8 dex, s8 stealth, int sign, int* stat, int* skill) {
    if (!item) return;
    StatMod* m = item->statMod;
    if (m && m->stat < STATCOUNT && m->stat != STAT_STAM) stat[m->stat] += sign * m->mod;   // (STAM: spell charges)
    if (skillMod && (u8)skillMod->stat < SKILLCOUNT) skill[(u8)skillMod->stat] += sign * skillMod->mod;
    stat[STAT_DEX] += sign * dex;
    skill[SKILL_Stealth] += sign * stealth;
}

// What `chara` wears in the place `item` would go (NULL: nothing, or the item adds to what's worn: a ring).
ItemInstance* Replaced(CharSheet* c, ItemInstance* item, StatMod** skillMod, s8* dex, s8* stealth) {
    u8 type = ITEMIDTYPE(item->id);
    *skillMod = NULL;
    *dex = *stealth = 0;
    if (type == kWeapon && c->weapons) {
        *skillMod = c->weapons->SkillMod;
        return &c->weapons->base;
    }
    if ((type == kArmor || type == kShield) && c->armor) {
        ArmorInstance* a = c->armor[type == kShield ? 1 : 0];
        if (!a) return NULL;
        *skillMod = a->skillmod;
        *dex = a->dex;
        *stealth = a->stealth;
        return &a->base;
    }
    if (IsGear(type) && c->pItemList && c->pItemList->pItem)
        for (u32 i = 0; i < c->pItemList->maxItems; i++) {
            GearInstance* g = c->pItemList->pItem[i];
            if (g && ITEMIDTYPE(g->base.id) == type) {
                *skillMod = g->skillMod;
                return &g->base;
            }
        }
    return NULL;
}

// Is `item` one of the pieces `c` wears?
bool Wears(CharSheet* c, ItemInstance* item) {
    if (c->weapons && &c->weapons->base == item) return true;
    for (int i = 0; c->armor && i < 2; i++)
        if (c->armor[i] && &c->armor[i]->base == item) return true;
    for (u32 i = 0; c->pItemList && c->pItemList->pItem && i < c->pItemList->maxItems; i++)
        if (c->pItemList->pItem[i] && &c->pItemList->pItem[i]->base == item) return true;
    return false;
}
} // namespace

const char* Port_GearWhyNot(CharSheet* c, ItemInstance* item, char* buf) {
    u8 type = ITEMIDTYPE(item->id);
    if (item->aspect != ASPECT_NONE && item->aspect != c->EXP->GetAspect()) return strcpy(buf, "Wrong aspect");
    if (type == kArmor) return NULL;   // (Entity::ret0)
    if (type == kShield) return Entity::NoSheildSkill(c, item->id) ? strcpy(buf, "No Shield skill") : NULL;
    if (type == kWeapon) {
        WeaponRam* w = &gWeaponsDB->weapons[GETINDEX(item->id)];
        switch (Entity::canEquipWeapon(c, item->id)) {
            case 0: return NULL;
            case 3: snprintf(buf, 32, "Needs STR %u", w->ReqSTR); return buf;
            default:
                if (c->ID == ENTITY_ID(Niesen)) return strcpy(buf, "Only her own staff");
                snprintf(buf, 32, "No %s skill", weapon_strings[w->wepClass]);
                return buf;
        }
    }
    if (IsGear(type) || type == kRing) {
        Gear_RAM* g = &gItemDBp->Gear[search_item_array(item->id)];
        switch (Entity::GearMinStatCheck(c, item->id)) {
            case 1: return strcpy(buf, "No free gear slot");
            case 2: snprintf(buf, 32, "Needs INT %u", g->INT); return buf;
            case 3: snprintf(buf, 32, "Needs STR %u", g->STR); return buf;
        }
        if (type == kRing) {
            int worn = 0;
            for (u32 i = 0; i < c->pItemList->maxItems; i++)
                if (c->pItemList->pItem[i] && ITEMIDTYPE(c->pItemList->pItem[i]->base.id) == kRing) worn++;
            if (worn >= 2) return strcpy(buf, "Two rings worn");
        }
        return NULL;
    }
    return strcpy(buf, "Not worn");   // (a scroll, a potion: no panel calls for them)
}

void WidgetItemDetail::PortGearCompare(ItemInstance* item, u16 contentEnd, u16 floor) {
    if (!Port_Enhanced(PORT_ENH_GEAR_COMPARE) || !item || !PARTY) return;
    CharSheet* c = PARTY->Members[gPartyPicker];
    u8 type = ITEMIDTYPE(item->id);
    if (!c || !(type == kArmor || type == kShield || type == kWeapon || type == kRing || IsGear(type))) return;
    std::vector<Line> lines;   // top to bottom
    char buf[64];
    // who wears it (the list's row: the panel's item is a copy)
    CharSheet* owner = gPortGearOwner < MAXPARTY ? PARTY->Members[gPortGearOwner] : NULL;
    if (owner == c || Wears(c, item)) {
        snprintf(buf, sizeof buf, "Worn by %s", c->name);
        Plain(lines, buf, 0, PRI_EQUIP);
    } else {
        // the numbers: the weapon's own, gear's damage and protection (armour's are the game's two lines below)
        StatMod* oldSkill;
        s8 oldDex, oldStealth;
        ItemInstance* old = Replaced(c, item, &oldSkill, &oldDex, &oldStealth);
        int stat[STATCOUNT] = {0}, skill[SKILLCOUNT] = {0};
        AddMods(old, oldSkill, oldDex, oldStealth, -1, stat, skill);
        if (type == kWeapon) {
            WeaponInstance* w = (WeaponInstance*)item;
            WeaponInstance* cur = c->weapons;
            u8 newClass = gWeaponsDB->weapons[GETINDEX(item->id)].wepClass;
            Compare(lines, "Damage", cur ? cur->damage : 0, w->damage, PRI_NUMBER);
            Compare(lines, "Base Hit", cur ? cur->hit : 0, w->hit, PRI_NUMBER);
            s32 skNow = cur ? c->Skills->getModdedWeapon(gWeaponsDB->weapons[GETINDEX(cur->base.id)].wepClass) : 0;
            s32 skWith = c->Skills->getModdedWeapon(newClass);
            Compare(lines, "Weapon Skill", skNow < 0 ? 0 : skNow, skWith < 0 ? 0 : skWith, PRI_NUMBER);
            AddMods(item, w->SkillMod, 0, 0, 1, stat, skill);
        } else if (type == kArmor || type == kShield) {
            ArmorInstance* a = (ArmorInstance*)item;
            AddMods(item, a->skillmod, a->dex, a->stealth, 1, stat, skill);
        } else {
            GearInstance* g = (GearInstance*)item;
            GearInstance* og = old ? (GearInstance*)old : NULL;
            s32 dmgNow = c->EXP->damage, protNow = c->EXP->protection;
            s32 dmgWith = dmgNow - (og ? og->damage : 0) + g->damage;
            s32 protWith = protNow - (og ? og->Protection : 0) + g->Protection;
            if (dmgWith != dmgNow || g->damage) Compare(lines, "Gear Damage", dmgNow, dmgWith, PRI_NUMBER);
            if (protWith != protNow || g->Protection) Compare(lines, "Gear Protection", protNow, protWith, PRI_NUMBER);
            AddMods(item, g->skillMod, 0, 0, 1, stat, skill);
        }
        for (int s = 0; s < STATCOUNT; s++)
            if (stat[s]) {
                s32 now = CharStats::getModded(c->Stats, (u8)s);
                Compare(lines, Stat_labels[s], now, now + stat[s] < 0 ? 0 : now + stat[s], PRI_MOD);
            }
        for (int s = 0; s < SKILLCOUNT; s++) {
            s32 now = c->Skills->SkillModded[s];
            if (skill[s] && now >= 0) Compare(lines, skill_strings[s], now, now + skill[s] < 0 ? 0 : now + skill[s], PRI_MOD);
        }
        const char* why = Port_GearWhyNot(c, item, buf);
        Plain(lines, why ? why : "Can equip", why ? 2 : 1, PRI_EQUIP);
        if (owner) {
            snprintf(buf, sizeof buf, "Worn by %s", owner->name);
            Plain(lines, buf, 0, PRI_MOD);
        }
    }
    // who else in the party can
    std::string also;
    int others = 0, members = 0;
    char reason[48];
    for (int m = 0; m < MAXPARTY; m++) {
        CharSheet* o = PARTY->Members[m];
        if (o && o != c) members++;
        if (!o || o == c || o == owner || Wears(o, item) || Port_GearWhyNot(o, item, reason)) continue;
        also += also.empty() ? "Also: " : ", ";
        also += o->name;
        others++;
    }
    // (U71, Jeremy's report 2026-11-28-113745: "Does the 'No one else can' line really have to be there?": not when
    // there is no one else in the party)
    if (members) {
        Line l;
        if (others) snprintf(l.left, sizeof l.left, "%s", also.c_str());
        else snprintf(l.left, sizeof l.left, "No one else can");
        l.right[0] = 0;
        l.tone = 0;
        l.pri = PRI_ALSO;
        lines.push_back(l);
    }

    // the line height (the narrow font, as the panel's), then leave out what doesn't fit: the least needed first
    WidgetClipText* probe = WClipTXT((char*)"Ag");
    s32 h = probe->GetHeight();
    delete probe;
    s32 room = (s32)floor - (s32)contentEnd - 2;
    for (int pri = PRI_ALSO; pri > PRI_EQUIP && (s32)lines.size() * h > room; pri--)
        for (int i = (int)lines.size() - 1; i >= 0 && (s32)lines.size() * h > room; i--)
            if (lines[i].pri == pri) lines.erase(lines.begin() + i);
    if ((s32)lines.size() * h > room) return;   // (not even the equip line: nothing)

    {   // the log (Linux draws nothing: the scripts read this)
        std::string text;
        for (Line& l : lines) text += std::string(" | ") + l.left + (l.right[0] ? std::string(" ") + l.right : "") +
                                      (l.tone == 1 ? " [green]" : l.tone == 2 ? " [red]" : "");
        Port_Log("gear compare: %s, %s:%s", c->name, item->name ? item->name : "?", text.c_str());
    }
    // laid out from the floor upwards, as the armour lines are
    s32 y = floor;
    for (int i = (int)lines.size() - 1; i >= 0; i--) {
        Line& l = lines[i];
        y -= h;
        s16 left = this->posX;
        if (l.right[0]) {
            WidgetClipText* r = WClipTXT(l.right);
            if (l.tone == 1) r->SetColor(0, 0x80, 0, 0xFF);
            else if (l.tone == 2) r->SetColor(0x80, 0, 0, 0xFF);
            else r->SetColor(COLOR_RED1);
            r->SetCoords((u16)(kRight - r->GetWidth()), (u16)y);
            this->Link(r);
        }
        WidgetClipText* t = WClipTXT(l.left);
        if (!l.right[0] && l.pri == PRI_ALSO && t->GetWidth() > kRight - left) {   // too many names: a count
            delete t;
            snprintf(l.left, sizeof l.left, "Also: %d others", others);
            t = WClipTXT(l.left);
        }
        if (!l.right[0] && l.tone == 1) t->SetColor(0, 0x80, 0, 0xFF);
        else if (!l.right[0] && l.tone == 2) t->SetColor(0x80, 0, 0, 0xFF);
        else t->SetColor(COLOR_RED1);
        t->SetCoords((u16)left, (u16)y);
        this->Link(t);
    }
}
