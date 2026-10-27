// =============================================================================
// Borg asset system: type 9, collision zone (map collision data)
//
// A Borg 9 file holds one map's collision data: vertices, collision
// triangles ("phys"), the sections of the map with their lists of triangles
// and voxel objects, and more. When it is loaded, all of its pointers are
// stored as offsets; borg9_func_a turns them into real pointers, including
// the vertex pointers of every triangle and the lists of every section.
// (The original file name was ./src/n64BorgCollisionZone.cpp.)
//
// Used by: the zone engine (maps), the Borg loader.
//
// ROM: 0x9DB90-0x9DE20 (Rev 1)
// =============================================================================
// BUILD: n64Borg/CollisionZone 9db90

#include "port/map_patch.h"
#include "borg/n64Borg.h"
#include "engine/heapN64.h"

#define FILENAME "./src/n64BorgCollisionZone.cpp"

// Attach loaded data to its header (nothing to do: the data is in the header).
u8 borg9_func_b(void* header, void* data) {
    return false;
}

// Return base + offset (turns a stored offset into a pointer).
void* set_pointer_offset(void* base, void* offset) {
    return (void*)((uintptr_t)base + (uintptr_t)offset);
}

// Set up a freshly loaded collision zone: turn all stored offsets into pointers.
void borg9_func_a(Borg9Header* header) {
    Borg9Data* map = &header->dat;
    u16 i;
    u16 j;

    // (the original reads each offset through header->dat and writes through map)
    map->collideCount = (s16*)set_pointer_offset(map, header->dat.collideCount);
    map->someint = set_pointer_offset(map, header->dat.someint);
    map->lightCount = (s16*)set_pointer_offset(map, header->dat.lightCount);
    map->phys_pointer = (borg9_phys*)set_pointer_offset(map, header->dat.phys_pointer);
    map->verts = (vec3f*)set_pointer_offset(map, header->dat.verts);
    map->someInt_2 = set_pointer_offset(map, header->dat.someInt_2);
    map->voxelObjs = (voxelObject*)set_pointer_offset(map, header->dat.voxelObjs);
    map->collideSections = (CollideSection*)set_pointer_offset(map, header->dat.collideSections);

    // each triangle's three vertex pointers are offsets into the vertex list
    vec3f* verts = map->verts;
    for (i = 0; i < map->borghpys_count; i++) {
        borg9_phys* phys = &map->phys_pointer[i];
        for (j = 0; j < 3; j++) {
            phys->verts[j] = (vec3f*)set_pointer_offset(phys->verts[j], verts);
        }
    }

    // each section's lists are offsets into the map's shared lists
    s16* collideList = map->collideCount;
    void* unkList = map->someint;
    s16* voxelList = map->lightCount;
    for (i = 0; i < map->collideSectionCount; i++) {
        CollideSection* section = &map->collideSections[i];
        section->collideIndecies = (u16*)set_pointer_offset(section->collideIndecies, collideList);
        section->unk4 = set_pointer_offset(section->unk4, unkList);
        section->voxelIndecies = (u16*)set_pointer_offset(section->voxelIndecies, voxelList);
    }
}

// Free a collision zone and update the Borg memory counters.
void n64BorgCollisionZone_free(Borg9Header* header) {
    s32 memBefore = get_memUsed();
    if (header->head.index == -1) {
        HFREE(header, 240);
    } else {
        dec_borg_count(header->head.index);
    }
    borg_mem[9] -= memBefore - get_memUsed();
    borg_count[9]--;
}

// Load collision zone number `index` from the ROM (map collision and
// interaction data).
Borg9Header* loadBorg9(u32 index) {
    setBorgFlag();
    Borg9Header* header = (Borg9Header*)getBorgItem(index);
    if (header) Port_PatchMap(index, &header->dat);   // PORT (K11k): fixes to the game's map objects
    return header;
}

// Free a collision zone.
void remove_borg_9(Borg9Header* header) {
    n64BorgCollisionZone_free(header);
}
