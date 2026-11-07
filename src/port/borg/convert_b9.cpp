// PORT (A3 D17): Borg type 9, maps (collision zones; docs/formats/borg9-collision.md if present).
//
// N64 file (the data follows the header; offsets from the start of the data): a 0x4C-byte Borg9Data (floats, bytes
// and counts up to 0x2C; then u32 offsets collideCount, someint, lightCount, verts, phys_pointer, someInt_2,
// voxelObjs, collideSections). In the ROM the parts are: the collision index list (u16), the voxel index list (u16),
// the vertices (vec3f), the triangles (borg9_phys, 32 bytes), the objects (voxelObject, 0x6C bytes), the sections
// (CollideSection, 20 bytes). The vertex list is padded to 8 bytes in some maps. someint and someInt_2 hold values
// that are not offsets (in every map): they are kept as they are (borg9_func_a makes pointers of them, and of the
// sections' unk4 from someint, that nothing uses, as on the N64).
//
// PC data, laid out again: Borg9Data, both index lists (swapped), the vertices (floats swapped), the triangles (56
// bytes: three 8-byte vertex pointers, kept as byte offsets into the vertex list; physProp is a number in an 8-byte
// slot, which ZoneEngine replaces with a pointer), the objects (the 40-byte header becomes 48; the scenery kind holds
// pointers and is rebuilt; the other kinds have the same layout and are swapped field by field in place; savepoint and
// code objects are kept as bytes), the sections (32 bytes: three pointers, kept as byte offsets into their lists).
// The offsets point at the PC parts. U33 (Q36): after the objects, room for kPortMapSpareObjects more (zeroed, the
// first's type kPortMapRoomMark), where CART TRAVEL adds the town carts when the map loads (port/cart_travel.h).

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include "borg/borg9.h"
#include "borg/borg9/b9phys.h"
#include "borg/borg9/b9voxel.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"
#include "port/cart_travel.h"   // U33 (Q36): the spare room

namespace {

constexpr size_t kN64Header = 0x4C, kN64Phys = 32, kN64Voxel = 0x6C, kN64VoxelHeader = 40, kN64Section = 20,
                 kUnion = 68;

constexpr size_t Align8(size_t n) {
    return (n + 7) & ~(size_t)7;
}

// The size of the numbers a member is made of (0: bytes, not swapped; 3: a monster party entry, u16 + 2 bytes).
template <class T> constexpr size_t Elem() {
    if constexpr (std::is_same_v<T, vec2f> || std::is_same_v<T, vec3f> || std::is_same_v<T, vec4f>) return 4;
    else if constexpr (std::is_same_v<T, Color32> || std::is_same_v<T, u8> || std::is_same_v<T, s8> ||
                       std::is_same_v<T, char>) return 0;
    else if constexpr (std::is_same_v<T, monsterpartyEntry>) return 3;
    else {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>, "a member the swap lists don't know");
        return sizeof(T);
    }
}

struct Field {
    size_t offset, size, elem;
};
#define F(T, m) Field{ offsetof(T, m), sizeof(((T*)nullptr)->m), Elem<std::remove_all_extents_t<decltype(T::m)>>() }

// The kinds whose layout is the same on both: their members, each swapped by the size of its numbers.
const Field kContainer[] = { F(container_Dat, unk0x0), F(container_Dat, chestSize), F(container_Dat, openFlag),
    F(container_Dat, explodeFlag), F(container_Dat, trap_lv), F(container_Dat, trapArmed), F(container_Dat, LootCat),
    F(container_Dat, LootType), F(container_Dat, LockLV), F(container_Dat, Gold), F(container_Dat, item),
    F(container_Dat, unk1A), F(container_Dat, lootCatDrop), F(container_Dat, unk0x38) };
const Field kLight[] = { F(light_dat, cols), F(light_dat, lightType), F(light_dat, pad), F(light_dat, f0),
    F(light_dat, f1), F(light_dat, f2), F(light_dat, align) };
const Field kAudio[] = { F(audio_obj_dat, borg12Index), F(audio_obj_dat, startPan), F(audio_obj_dat, volume),
    F(audio_obj_dat, randA), F(audio_obj_dat, randB), F(audio_obj_dat, soundFlag), F(audio_obj_dat, unk16),
    F(audio_obj_dat, volumeFade), F(audio_obj_dat, pan), F(audio_obj_dat, dcmId), F(audio_obj_dat, bubbleIndex),
    F(audio_obj_dat, dcmIndex) };
const Field kWander[] = { F(wandernode_dat, startCoords), F(wandernode_dat, wanderRadius), F(wandernode_dat, randVal),
    F(wandernode_dat, NodeChangeChance), F(wandernode_dat, Timer), F(wandernode_dat, nodeflags),
    F(wandernode_dat, NodeSiblings), F(wandernode_dat, align) };
const Field kMonster[] = { F(monsterparty_dat, enemyEntries), F(monsterparty_dat, entityID),
    F(monsterparty_dat, globalLoot), F(monsterparty_dat, wandererIndex), F(monsterparty_dat, unk0x26),
    F(monsterparty_dat, unk0x27), F(monsterparty_dat, minsize), F(monsterparty_dat, maxsize),
    F(monsterparty_dat, unk0x2c), F(monsterparty_dat, wanderNode), F(monsterparty_dat, flags),
    F(monsterparty_dat, unk0x32), F(monsterparty_dat, unk0x33), F(monsterparty_dat, borg_13) };
const Field kRefPoint[] = { F(referencepoint_dat, refpointID), F(referencepoint_dat, pad), F(referencepoint_dat, name),
    F(referencepoint_dat, position), F(referencepoint_dat, align) };
const Field kTeleport[] = { F(teleport_dat, MapDatA), F(teleport_dat, MapShort1), F(teleport_dat, MapShort2),
    F(teleport_dat, refPoint_Pos), F(teleport_dat, trap_value), F(teleport_dat, trapBool16), F(teleport_dat, lock_lv),
    F(teleport_dat, refPoint_Cam), F(teleport_dat, lock_flag), F(teleport_dat, lockpick_flag_2),
    F(teleport_dat, TrapFlag), F(teleport_dat, trapDisarmFlag), F(teleport_dat, secrect_door_flag),
    F(teleport_dat, secretDoorVal), F(teleport_dat, name), F(teleport_dat, unk0x54) };
const Field kCamera[] = { F(voxelCamera, refpoint_ID), F(voxelCamera, CameraFlags), F(voxelCamera, timestamp),
    F(voxelCamera, vec3_A), F(voxelCamera, vec3_b), F(voxelCamera, vec3_C), F(voxelCamera, moveProgress),
    F(voxelCamera, align) };
const Field kDialogue[] = { F(dialoug_dat, borg_13), F(dialoug_dat, MapDatA), F(dialoug_dat, MapShortA),
    F(dialoug_dat, MapShortB), F(dialoug_dat, RefPointID), F(dialoug_dat, unk0xA), F(dialoug_dat, name) };
const Field kTrigger[] = { F(Trigger_dat, triggertype), F(Trigger_dat, unk0x2), F(Trigger_dat, unk0x3),
    F(Trigger_dat, flagA), F(Trigger_dat, flagB), F(Trigger_dat, flagC) };
#undef F

struct Kind {
    const Field* fields;
    size_t count, size;
};
#define K(list, T) Kind{ list, sizeof(list) / sizeof(list[0]), sizeof(T) }
const Kind kKinds[13] = { {}, K(kContainer, container_Dat), K(kLight, light_dat), K(kAudio, audio_obj_dat),
    K(kWander, wandernode_dat), K(kMonster, monsterparty_dat), K(kRefPoint, referencepoint_dat),
    K(kTeleport, teleport_dat), K(kCamera, voxelCamera), K(kDialogue, dialoug_dat), K(kTrigger, Trigger_dat), {}, {} };
#undef K

static_assert(sizeof(container_Dat) <= kUnion && sizeof(light_dat) <= kUnion && sizeof(audio_obj_dat) <= kUnion &&
                  sizeof(wandernode_dat) <= kUnion && sizeof(monsterparty_dat) <= kUnion &&
                  sizeof(referencepoint_dat) <= kUnion && sizeof(teleport_dat) <= kUnion && sizeof(voxelCamera) <= kUnion &&
                  sizeof(dialoug_dat) <= kUnion && sizeof(Trigger_dat) <= kUnion,
              "every same-layout kind fits the N64's 68-byte union");

// Swap a same-layout kind in place: each member's numbers (2 or 4 bytes), or a monster party entry's u16.
void SwapKind(u8* u, const Kind& k) {
    for (size_t f = 0; f < k.count; f++) {
        const Field& m = k.fields[f];
        u8* p = u + m.offset;
        if (m.elem == 2)
            for (size_t i = 0; i < m.size; i += 2) { u16 v = Port_ReadBe16(p + i); memcpy(p + i, &v, 2); }
        else if (m.elem == 4)
            for (size_t i = 0; i < m.size; i += 4) { u32 v = Port_ReadBe32(p + i); memcpy(p + i, &v, 4); }
        else if (m.elem == 3)
            for (size_t i = 0; i < m.size; i += 4) { u16 v = Port_ReadBe16(p + i); memcpy(p + i, &v, 2); }
    }
}

struct Plan {
    u32 off[8];   // collideCount, someint, lightCount, verts, phys, someInt_2, voxelObjs, sections
    u32 physCount, voxelCount, sectionCount, vertCount;
    size_t pcList1, pcList2, pcVerts, pcPhys, pcVoxels, pcSections, pcSize;
};

bool Read(const u8* n64, size_t size, Plan* p, char* why, size_t whyLen) {
    if (size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 0x4C-byte header)", size);
        return false;
    }
    p->physCount = Port_ReadBe16(n64 + 0x24);
    p->voxelCount = Port_ReadBe16(n64 + 0x28);
    p->sectionCount = Port_ReadBe16(n64 + 0x2A);
    for (int i = 0; i < 8; i++) p->off[i] = Port_ReadBe32(n64 + 0x2C + 4 * i);
    const u32 list1 = p->off[0], list2 = p->off[2], verts = p->off[3], phys = p->off[4], vox = p->off[6], sec = p->off[7];
    // the parts in the ROM's order, each inside the file
    if (!(kN64Header <= list1 && list1 <= list2 && list2 <= verts && verts <= phys && (list2 - list1) % 2 == 0 &&
          (verts - list2) % 2 == 0 && (u64)phys + (u64)p->physCount * kN64Phys <= vox &&
          (u64)vox + (u64)p->voxelCount * kN64Voxel <= sec && (u64)sec + (u64)p->sectionCount * kN64Section <= size)) {
        snprintf(why, whyLen, "its parts are not in the expected order inside the file");
        return false;
    }
    p->vertCount = (phys - verts) / 12;   // (the list may be padded to 8 bytes)
    for (u32 i = 0; i < p->physCount; i++)
        for (int j = 0; j < 3; j++) {
            u32 v = Port_ReadBe32(n64 + phys + i * kN64Phys + 4 * j);
            if (v % 12 || v / 12 >= p->vertCount) {
                snprintf(why, whyLen, "triangle %u's vertex offset 0x%X is outside the %u vertices", i, v, p->vertCount);
                return false;
            }
        }
    for (u32 i = 0; i < p->voxelCount; i++) {
        const u8* o = n64 + vox + i * kN64Voxel;
        u16 type = Port_ReadBe16(o + 22);
        if (type > VOXEL_Code || Port_ReadBe32(o + 36) != 0) {
            snprintf(why, whyLen, "object %u has kind %u or a dynamic light set", i, type);
            return false;
        }
        if (type == VOXEL_Scene)
            for (int k = 0; k < 3; k++)
                if (Port_ReadBe32(o + kN64VoxelHeader + 12 * k + 8) != 0) {
                    snprintf(why, whyLen, "scenery object %u has a model pointer set", i);
                    return false;
                }
    }
    for (u32 i = 0; i < p->sectionCount; i++) {
        const u8* s = n64 + sec + i * kN64Section;
        u32 a = Port_ReadBe32(s), b = Port_ReadBe32(s + 8);
        u32 na = Port_ReadBe16(s + 12), nb = Port_ReadBe16(s + 16);
        if ((a & 1) || (b & 1) || (u64)list1 + a + 2ull * na > list2 || (u64)list2 + b + 2ull * nb > verts) {
            snprintf(why, whyLen, "section %u's lists are outside the index lists", i);
            return false;
        }
    }
    p->pcList1 = sizeof(Borg9Data);
    p->pcList2 = p->pcList1 + (list2 - list1);
    p->pcVerts = Align8(p->pcList2 + (verts - list2));
    p->pcPhys = Align8(p->pcVerts + (size_t)p->vertCount * sizeof(vec3f));
    p->pcVoxels = p->pcPhys + (size_t)p->physCount * sizeof(borg9_phys);
    // U33 (Q36): room for kPortMapSpareObjects more objects after the map's own (port/cart_travel.h); the first spare
    // slot is marked, the count stays the ROM's
    p->pcSections = p->pcVoxels + (size_t)(p->voxelCount + kPortMapSpareObjects) * sizeof(voxelObject);
    p->pcSize = p->pcSections + (size_t)p->sectionCount * sizeof(CollideSection);
    return true;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    return Read(n64, n64Size, &p, why, whyLen) ? p.pcSize : 0;
}

float F32(const u8* p) {
    u32 bits = Port_ReadBe32(p);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

vec3f V3(const u8* p) {
    return { F32(p), F32(p + 4), F32(p + 8) };
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Plan p;
    if (!Read(n64, n64Size, &p, why, whyLen) || p.pcSize != outSize) return false;
    Borg9Data* d = (Borg9Data*)out;
    d->floatsA = V3(n64);
    d->floatsB = { F32(n64 + 12), F32(n64 + 16) };
    memcpy(d->unk1, n64 + 20, 6);
    d->byte0x1a = n64[0x1A];
    d->byte0x1b = n64[0x1B];
    d->shortA = Port_ReadBe16(n64 + 0x1C);
    d->shortB = Port_ReadBe16(n64 + 0x1E);
    memcpy(d->unk, n64 + 0x20, 4);
    d->borghpys_count = (u16)p.physCount;
    d->unk0x26 = Port_ReadBe16(n64 + 0x26);
    d->voxelObjCount = (u16)p.voxelCount;
    d->collideSectionCount = (u16)p.sectionCount;
    // offsets from the data (borg9_func_a adds its address)
    d->collideCount = (s16*)(uintptr_t)p.pcList1;
    d->someint = (void*)(uintptr_t)p.off[1];   // not an offset in the ROM; kept as it is (unused)
    d->lightCount = (s16*)(uintptr_t)p.pcList2;
    d->verts = (vec3f*)(uintptr_t)p.pcVerts;
    d->phys_pointer = (borg9_phys*)(uintptr_t)p.pcPhys;
    d->someInt_2 = (void*)(uintptr_t)p.off[5];   // not an offset in the ROM; kept as it is (unused)
    d->voxelObjs = (voxelObject*)(uintptr_t)p.pcVoxels;
    d->collideSections = (CollideSection*)(uintptr_t)p.pcSections;

    Port_Swap16Array((u16*)memcpy(out + p.pcList1, n64 + p.off[0], p.off[3] - p.off[0]), (p.off[3] - p.off[0]) / 2);
    // (both index lists: the second follows the first directly on PC too)
    vec3f* verts = (vec3f*)(out + p.pcVerts);
    for (u32 i = 0; i < p.vertCount; i++) verts[i] = V3(n64 + p.off[3] + 12 * i);

    borg9_phys* phys = (borg9_phys*)(out + p.pcPhys);
    for (u32 i = 0; i < p.physCount; i++) {
        const u8* e = n64 + p.off[4] + i * kN64Phys;
        borg9_phys& T = phys[i];
        for (int j = 0; j < 3; j++) T.verts[j] = (vec3f*)(uintptr_t)Port_ReadBe32(e + 4 * j);   // byte offsets
        T.normal = V3(e + 12);
        T.envProperty = nullptr;
        T.physProp = Port_ReadBe32(e + 24);   // a number until ZoneEngine makes it a pointer
        T.flags = Port_ReadBe16(e + 28);
        T.GroundType = Port_ReadBe16(e + 30);
    }

    voxelObject* vox = (voxelObject*)(out + p.pcVoxels);
    for (u32 i = 0; i < p.voxelCount; i++) {
        const u8* o = n64 + p.off[6] + i * kN64Voxel;
        voxelObject& V = vox[i];
        voxelHeader& H = V.header;
        H.pos = V3(o);
        H.size = F32(o + 12);
        H.timestamp = Port_ReadBe32(o + 16);
        H.Bitfeild = Port_ReadBe16(o + 20);
        H.type = Port_ReadBe16(o + 22);
        H.LinkID[0] = Port_ReadBe16(o + 24);
        H.LinkID[1] = Port_ReadBe16(o + 26);
        H.flagA = Port_ReadBe16(o + 28);
        H.flagB = Port_ReadBe16(o + 30);
        H.flagC = Port_ReadBe16(o + 32);
        H.ptr0x24 = nullptr;
        const u8* u = o + kN64VoxelHeader;
        if (H.type == VOXEL_Scene) {
            Scene_obj_dat& S = V.scene;
            for (int k = 0; k < 3; k++) {
                S.borgArray[k].renderProx = F32(u + 12 * k);
                S.borgArray[k].borgIndex = Port_ReadBe32(u + 12 * k + 4);
                S.borgArray[k].b7 = nullptr;
            }
            S.rotation = V3(u + 36);
            S.scale = V3(u + 48);
            memcpy(&S.tint, u + 60, 4);
            S.BorgCount = Port_ReadBe16(u + 64);
            S.sceneflags = Port_ReadBe16(u + 66);
        } else {
            memcpy(V.dat, u, kUnion);
            if (kKinds[H.type].fields) SwapKind(V.dat, kKinds[H.type]);   // (savepoint, code: bytes as they are)
        }
    }

    vox[p.voxelCount].header.type = kPortMapRoomMark;   // U33 (Q36): the room after them (the rest of it zeroed)

    CollideSection* sec = (CollideSection*)(out + p.pcSections);
    for (u32 i = 0; i < p.sectionCount; i++) {
        const u8* s = n64 + p.off[7] + i * kN64Section;
        CollideSection& S = sec[i];
        S.collideIndecies = (u16*)(uintptr_t)Port_ReadBe32(s);   // byte offsets into their lists
        S.unk4 = (void*)(uintptr_t)Port_ReadBe32(s + 4);
        S.voxelIndecies = (u16*)(uintptr_t)Port_ReadBe32(s + 8);
        S.collideCount = Port_ReadBe16(s + 12);
        S.unk0xe = Port_ReadBe16(s + 14);
        S.voxelSceneCount = Port_ReadBe16(s + 16);
        S.unk0x12 = Port_ReadBe16(s + 18);
    }
    return true;
}

} // namespace

const PortBorgConverter kBorg9Converter = { "maps", PcSize, Convert };
