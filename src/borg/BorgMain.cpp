// =============================================================================
// Borg asset system: the loader, and the Borg types 0 to 7
//
// "Borg" files are the game's assets (textures, models, animations, images,
// maps, sounds...), stored in the cartridge ROM in 15 types. A listing table
// in the ROM gives each file's type, compression, sizes and position.
// getBorgItem loads one file: it copies and unpacks it, then calls the
// type's two set-up functions (borg_funcs_a: turn stored offsets into
// pointers, borg_funcs_b: make the header). Files of some types are shared:
// a second load only counts up gBorgBytes[index], and the free functions
// count down (dec_borg_count) and free the data when nobody uses it.
// This file also has the set-up and free functions of types 0 to 7:
//   0 unused ("GEN"), 1 textures, 2 geometry (vertices and display lists),
//   3 camera perspective, 4 lights, 5 models (scenes), 6 animations,
//   7 actors.
// (The original file name was ./src/n64borg.cpp.)
//
// Used by: every Borg loader (loadBorg8, BorgAnimLoadScene, the zone engine,
// audio...), and the game start-up (SetBorgListing).
//
// ROM: 0x994D0-0x9B300 (Rev 1)
//
// All 38 functions match.
// =============================================================================
// BUILD: n64borg/Borgmain 994d0

#include "globals.h"
#include "include_rom.h"
#include "engine/romcopy.h"
#include "lib/decompress.h"
#include "port/mods.h"   // PORT: pictures only a mod has
#include "port/borg_convert.h"   // PORT: the asset pipeline (A3 D6)
#include "port/rom_records.h"   // PORT: the listing is big-endian

#define FILENAME "./src/n64borg.cpp"


// Load the next files as private copies (not shared with other users).
void setBorgFlag() {
    borgFlag = true;
}

// Load the next files as shared data (reuse a loaded copy).
void clearBorgFlag() {
    borgFlag = false;
}

// Return the number of Borg files.
u32 Ofunc_getBorgTotal() {
    return borgTotal;
}

// Remember where the listing table and the files are in the ROM, and make
// the tables of loaded files.
void SetBorgListing(void* listing, void* files) {
    u32 header[2];  // the first 8 bytes of the listing: header[0] = number of files
    STACK_PAD(header);

    BorgListingPointer = listing;
    borgFilesPointer = files;
    ROMCOPYS(header, listing, 8, 252);
    header[0] = Port_Swap32(header[0]);   // PORT: big-endian in the ROM
    borgTotal = header[0];
    ALLOCS(gBorgpointers, header[0] * sizeof(borgHeader*), 266);
    N64memset(gBorgpointers, 0, header[0] * sizeof(borgHeader*));
    ALLOCS(gBorgBytes, header[0] * sizeof(*gBorgBytes), 269);
    N64memset(gBorgBytes, 0, header[0] * sizeof(*gBorgBytes));
    N64memset(borg_mem, 0, sizeof(borg_mem));
    N64memset(borg_count, 0, sizeof(borg_count));
}

// Copy a Borg file from the ROM to `borgfile` and unpack it.
u8 decompressBorg(void* romAddr, u32 compSize, u8* borgfile, u32 outSize, s32 compression) {
    u8* packed;
    u32 size;  // in: room in borgfile, out: the unpacked size
    switch (compression) {
        case Compress_None:
            ROMCOPYS(borgfile, romAddr, compSize, 373);
            break;
        case Compress_LZ01x:
            ALLOCS(packed, compSize, 383);
            ROMCOPYS(packed, romAddr, compSize, 387);
            size = outSize;
            decompress_LZ01(packed, compSize, borgfile, &size);
            HFREE(packed, 397);
            break;
        case Compress_LZB:
            ALLOCS(packed, compSize, 407);
            ROMCOPYS(packed, romAddr, compSize, 411);
            size = outSize;
            decompress_LZB(packed, compSize, borgfile, &size);
            HFREE(packed, 421);
            break;
    }
    return true;
}

// Return the Borg type of file `index` (-1 if there is no such file).
s16 get_borg_listing_type(s32 index) {
    BorgListing listing;
    STACK_PAD(listing);
    s32 header[2];
    STACK_PAD(header);

    ROMCOPYS(header, BorgListingPointer, 8, 446);
    header[0] = (s32)Port_Swap32((u32)header[0]);   // PORT: big-endian in the ROM
    if (index < 0 || index >= header[0]) return -1;
    ROMCOPYS(&listing, (u8*)BorgListingPointer + index * sizeof(BorgListing) + 8, sizeof(BorgListing), 454);
    Port_SwapBorgListing(&listing);   // PORT
    return listing.Type;
}

// Copy the listing entry of file `index` to `itemInfo` and return its type
// (-1 if there is no such file).
s16 GetBorgItemInfo(BorgListing* itemInfo, s32 index) {
    s32 header[2];
    STACK_PAD(header);

    if ((uintptr_t)itemInfo & 7) {
        CRASH("n64Borg.cpp, GetBorgItemInfo()", "itemInfo is not 8 bytes aligned!");
    }
    ROMCOPYS(header, BorgListingPointer, 8, 476);
    header[0] = (s32)Port_Swap32((u32)header[0]);   // PORT: big-endian in the ROM
    if (index < 0 || index >= header[0]) return -1;
    ROMCOPYS(itemInfo, (u8*)BorgListingPointer + index * sizeof(BorgListing) + 8, sizeof(BorgListing),
             488);
    Port_SwapBorgListing(itemInfo);   // PORT
    return itemInfo->Type;
}

// Return the shared copy of file `index` (NULL if it isn't loaded).
borgHeader* getLoadedBorg(s32 index) {
    return gBorgpointers[index];
}

// Load Borg file `index` and return its header.
borgHeader* getBorgItem(s32 index) {
    BorgListing listing;
    STACK_PAD(listing);
    borgHeader* borg;
    u8* data;   // (the N64's u32 size is gone: Port_LoadBorgFile sizes the block)

    s32 memBefore = get_memUsed();
    if (index >= PORT_PICTURE_FIRST && Port_ModHasPicture(index)) {
        // PORT (2026-12-12): a picture only a mod has (port/mods.h): a private copy, freed as one (index -1)
        listing.Type = 8;
        listing.Compression = 0;
        listing.compressed = listing.uncompressed = listing.Offset = 0;
        borg = (borgHeader*)Port_LoadBorgFile(index, &listing, gBorgHeaderSizes[8], __LINE__);
        borg_funcs_a[8](borg);
        borg_funcs_b[8](borg, NULL);
        borg->index = -1;
        borg->unk = 0;
        borg_mem[8] += get_memUsed() - memBefore;
        borg_count[8]++;
        return borg;
    }
    if (index >= (s32)borgTotal || index < 0) {
        CRASH("n64Borg.cpp, GetBorgItem()", "item index is out of range");
    }
    // (the listing table starts with an 8-byte count)
    BorgListing* entries = (BorgListing*)((u8*)BorgListingPointer + 8);
    ROMCOPYS(&listing, &entries[index], sizeof(BorgListing), 541);
    Port_SwapBorgListing(&listing);   // PORT: big-endian in the ROM
    if ((u16)listing.Type < 3 || listing.Type == 6 || listing.Type == 11 || listing.Type == 12 ||
        listing.Type == 13 || listing.Type == 14) {
        // these types keep their data apart from the header
        if (!borgFlag) {
            // shared: load the data only once
            ALLOCS(borg, gBorgHeaderSizes[listing.Type] + sizeof(void*), 561);
            if (gBorgBytes[index] == 0) {
                data = Port_LoadBorgFile(index, &listing, 0, 566);   // PORT: unpack and convert (was ALLOCS + decompressBorg)
                borg_funcs_a[listing.Type](data);
                gBorgpointers[index] = (borgHeader*)data;
                gBorgBytes[index] = 1;
                borg->index = index;
                borg->unk = 0;
            } else {
                data = (u8*)gBorgpointers[index];
                gBorgBytes[index]++;
                // (the same two stores in both branches: written this way to match)
                borg->index = index;
                borg->unk = 0;
            }
            borg_funcs_b[listing.Type](borg, data);
        } else {
            // a private copy
            ALLOCS(borg, gBorgHeaderSizes[listing.Type] + sizeof(void*), 600);
            data = Port_LoadBorgFile(index, &listing, 0, 602);   // PORT: unpack and convert (was ALLOCS + decompressBorg)
            borg_funcs_a[listing.Type](data);
            gBorgpointers[index] = NULL;
            gBorgBytes[index] = 0;
            borg->index = -1;
            borg->unk = 0;
            borg_funcs_b[listing.Type](borg, data);
        }
    } else if (borgFlag) {
        // the data follows the header: a private copy
        // PORT: the header and the converted data in one block (was ALLOCS of header + uncompressed size,
        // bzero, decompressBorg after the header)
        borg = (borgHeader*)Port_LoadBorgFile(index, &listing, gBorgHeaderSizes[listing.Type], 627);
        borg_funcs_a[listing.Type](borg);
        borg_funcs_b[listing.Type](borg, NULL);
        gBorgpointers[index] = NULL;
        gBorgBytes[index] = 0;
        borg->index = -1;
        borg->unk = 0;
    } else if (gBorgBytes[index] == 0) {
        // the data follows the header: the first shared copy
        // PORT: the header and the converted data in one block (was ALLOCS of header + uncompressed size,
        // bzero, decompressBorg after the header)
        borg = (borgHeader*)Port_LoadBorgFile(index, &listing, gBorgHeaderSizes[listing.Type], 653);
        borg_funcs_a[listing.Type](borg);
        borg_funcs_b[listing.Type](borg, NULL);
        gBorgpointers[index] = borg;
        gBorgBytes[index] = 1;
        borg->index = index;
        borg->unk = 0;
    } else {
        // already loaded: share it
        borg = gBorgpointers[index];
        gBorgBytes[index]++;
    }
    borg_mem[listing.Type] += get_memUsed() - memBefore;
    borg_count[listing.Type]++;
    return borg;
}

// Print the memory used by each Borg type (empty in the retail game).
void PrintBorgMemory() {
}

// Return how many users file `index` has.
s16 get_borg_index_count(s32 index) {
    return gBorgBytes[index];
}

// One user less for file `index`; free its data when nobody uses it.
// Returns true when the data was freed.
u8 dec_borg_count(s32 index) {
    u8 freed;
    if (gBorgBytes[index] > 0) {
        gBorgBytes[index]--;
        if (gBorgBytes[index] == 0) {
            HFREE(gBorgpointers[index], 761);
            gBorgpointers[index] = NULL;
            freed = true;
        } else {
            freed = false;
        }
    } else {
        freed = false;
    }
    return freed;
}

// ---- Borg type 0 (unused) ----

// Set up a type 0 file: its first word is an offset.
void borg0_func_a(void** data) {
    data[0] = (void*)((uintptr_t)data[0] + (uintptr_t)data);
}

// Attach type 0 data to its header.
u8 borg0_func_b(void** header, void* data) {
    header[2] = data;
    return false;
}

// Free a type 0 file.
void Ofunc_borg0_free(void** header) {
    s32 memBefore = get_memUsed();
    if ((s32)(intptr_t)header[0] == -1) {   // PORT: the index kept in the pointer slot
        HFREE(header[2], 834);
    } else {
        dec_borg_count((s32)(intptr_t)header[0]);
    }
    HFREE(header, 841);
    borg_mem[0] -= memBefore - get_memUsed();
    borg_count[0]--;
}

// Load a type 0 file and return its data.
void* Ofunc_getborg(s32 index) {
    clearBorgFlag();
    return *(void**)((void**)getBorgItem(index))[2];
}

// ---- Borg type 1: textures ----

// Set up a texture: its display list, bitmap and palette are offsets.
void borg1_func_a(Borg1Data* texture) {
    if (texture->dList) texture->dList = (Gfx*)((uintptr_t)texture->dList + (uintptr_t)texture);
    if (texture->bmp) texture->bmp = (u8*)((uintptr_t)texture->bmp + (uintptr_t)texture);
    if (texture->pallette) {
        texture->pallette = (u16*)((uintptr_t)texture->pallette + (uintptr_t)texture);
    }
}

// Make a texture's header. A "procedural" texture (one the game draws into)
// gets its own copy of the bitmap, so it can't be shared.
u8 InitBorgTexture(Borg1Header* header, Borg1Data* texture) {
    header->dat = texture;
    if (texture->flag & B1_Procedural) {
        s32 bytesPerPixel;
        if (texture->type < B1_CI8) {  // RGBA16, IA16
            bytesPerPixel = 2;
        } else if ((s16)texture->type == B1_RGBA32) {  // (the original compares it as signed here)
            bytesPerPixel = 4;
        } else {
            CRASH("n64Borg.cpp, InitBorgTexture()",
                  "Procedural flag on a texture type other than 32B_RGBA,16B_RGBA/IA!");
            bytesPerPixel = 0;
        }
        u32 size = bytesPerPixel * header->dat->Width * header->dat->Height;
        header->bitmapA = header->dat->bmp;
        ALLOCS(header->bitmapB, size, 943);
        memcpy(header->bitmapB, header->dat->bmp, size);
        header->dat->bmp = header->bitmapA8;
        // a private copy from now on
        // PORT FIX: a copy loaded as a private one has the index -1 already: the original then cleared the entry before
        // the first of both tables (the heap's own marks around them)
        if (header->head.index != -1) {
            gBorgpointers[header->head.index] = NULL;
            gBorgBytes[header->head.index] = 0;
        }
        header->head.index = -1;
        header->head.unk = 0;
    } else {
        header->bitmapA = header->bitmapB = texture->bmp;
    }
    return false;
}

// Free a texture.
void borg1_free(Borg1Header* header) {
    s32 memBefore = get_memUsed();
    // PORT FIX: InitBorgTexture copies the bitmap of a procedural RGBA16, IA16 or RGBA32 texture, but the N64
    // freed the copy only for the 16-bit ones (type < CI8): each RGBA32 one leaked 4 KB (4 moving textures).
    if ((header->dat->flag & B1_Procedural) && (header->dat->type < B1_CI8 || header->dat->type == B1_RGBA32)) {
        HFREE(header->bitmapB, 996);
    }
    if (header->head.index == -1) {
        HFREE(header->dat, 1001);
    } else {
        dec_borg_count(header->head.index);
    }
    HFREE(header, 1008);
    borg_mem[1] -= memBefore - get_memUsed();
    borg_count[1]--;
}

// ---- Borg type 2: geometry (vertices and display lists) ----

// Set up geometry: turn its stored offsets into pointers.
// (Reads go through `geo`, writes through `map`, as in the original; the
// table pointer is written as an int, so the compiler keeps its order.)
void borg2_func_a(Borg2Data* geo) {
    int i;
    Borg2Data* map = geo;
    map->dsplists = (Gfx**)((uintptr_t)geo->dsplists + (uintptr_t)map);
    map->vertlist = (Vtx*)((uintptr_t)geo->vertlist + (uintptr_t)map);
    map->vertlist2 = (Vtx*)((uintptr_t)geo->vertlist2 + (uintptr_t)map);
    map->materials = (Borg2Struct*)((uintptr_t)geo->materials + (uintptr_t)map);
    Gfx** dlist = map->dsplists;
    for (i = geo->dsplistcount; i != 0; i--) {
        *dlist = (Gfx*)((uintptr_t)*dlist + (uintptr_t)map);
        dlist++;
    }
    int* sub = geo->unk0x3c;
    if (sub) {
        map->unk0x3c = (int*)((intptr_t)sub + (intptr_t)map);   // PORT: the whole pointer (was written as an int)
        map->unk0x3c[1] += (int)map;   // PORT (A3): unreachable: unk0x3c is 0 in every geometry file (convert_b2.cpp rejects it)
        // (the original goes on through the stored offset, not the new pointer)
        sub[2] += (int)map;   // PORT (A3): unreachable: unk0x3c is 0 in every geometry file (convert_b2.cpp rejects it)
        int* entry = (int*)sub[2];   // PORT (A3): unreachable: unk0x3c is 0 in every geometry file (convert_b2.cpp rejects it)
        for (i = sub[0]; i != 0; i--) {
            if (entry[0] > 1) entry[1] += (int)map;   // PORT (A3): unreachable: unk0x3c is 0 in every geometry file (convert_b2.cpp rejects it)
            entry += 2;
        }
    }
}

// Make a geometry header, with a 32-command display list buffer for each list.
u8 borg2_func_b(Borg2Header* header, Borg2Data* geo) {
    header->lookat[0] = NULL;
    header->lookat[1] = NULL;
    header->dat = geo;
    if (geo->dsplistcount) {
        ALLOCS(header->dlistSet, geo->dsplistcount, 1111);
        ALLOCS(header->dlist, header->dat->dsplistcount * sizeof(Gfx*), 1112);
        for (s32 i = 0; i < header->dat->dsplistcount; i++) {
            header->dlist[i] = (Gfx*)HALLOC(0x20 * sizeof(Gfx), 1118);
            header->dlistSet[i] = 1;
        }
    } else {
        header->dlistSet = NULL;
        header->dlist = NULL;
    }
    guMtxIdentF(header->someMtx);
    return false;
}

// Free geometry.
void borg_2_free(Borg2Header* header) {
    s32 memBefore = get_memUsed();
    if (header->dlist) {
        for (s32 i = 0; i < header->dat->dsplistcount; i++) {
            if (header->dlist[i]) HFREE(header->dlist[i], 1157);
        }
        HFREE(header->dlist, 1161);
    }
    if (header->dlistSet) HFREE(header->dlistSet, 1166);
    if (header->head.index == -1) {
        HFREE(header->dat, 1171);
    } else {
        get_borg_index_count(header->head.index);
        dec_borg_count(header->head.index);
    }
    HFREE(header, 1184);
    borg_mem[2] -= memBefore - get_memUsed();
    borg_count[2]--;
}

// ---- Borg type 4: lights ----

// Set up a light (nothing to do).
void borg4_func_a(void* light) {
}

// Make a light's header (nothing to do: the data is in the header).
u8 borg4_func_b(void* header, void* light) {
    return false;
}

// Free a light.
void Borg4_free(borgHeader* header) {
    s32 memBefore = get_memUsed();
    if (header->index == -1) {
        HFREE(header, 1240);
    } else {
        dec_borg_count(header->index);
    }
    borg_mem[4] -= memBefore - get_memUsed();
    borg_count[4]--;
}

// ---- Borg type 3: camera perspective ----

// Set up a perspective: its viewport pointer is an offset.
void borg3_func_a(Borg3Header* header) {
    header->dat.mtx_ = NULL;
    header->dat.viewportP = (Vp*)((uintptr_t)header->dat.viewportP + (uintptr_t)&header->dat);
}

// Make a perspective's header (nothing to do: the data is in the header).
u8 borg3_func_b(void* header, void* data) {
    return false;
}

// Free a perspective.
void borg3_free(Borg3Header* header) {
    s32 memBefore = get_memUsed();
    if (header->head.index == -1) {
        HFREE(header, 1312);
    } else {
        dec_borg_count(header->head.index);
    }
    borg_mem[3] -= memBefore - get_memUsed();
    borg_count[3]--;
}

// ---- Borg type 5: models (scenes) ----

// a pointer stored as an offset from the model data
#define B5_POINTER(type, offset) ((type)((uintptr_t)(offset) + (uintptr_t)&header->dat))

// Set up a model: turn its stored offsets into pointers.
void borg5_func_a(Borg5Header* header) {
    s32 i;
    if (header->dat.transforms) {
        header->dat.transforms = B5_POINTER(Borg5Transform*, header->dat.transforms);
        Borg5Transform* transform = header->dat.transforms;
        for (i = header->dat.transformCount; i != 0; i--) {
            transform->links = B5_POINTER(Borg5Transform**, transform->links);
            transform++;
        }
    }
    if (header->dat.unused20) header->dat.unused20 = B5_POINTER(void*, header->dat.unused20);
    if (header->dat.borg4i) header->dat.borg4i = B5_POINTER(s32*, header->dat.borg4i);
    if (header->dat.borg2i) header->dat.borg2i = B5_POINTER(s32*, header->dat.borg2i);
    if (header->dat.borg1i) header->dat.borg1i = B5_POINTER(s32*, header->dat.borg1i);
    if (header->dat.aniTextures) {
        header->dat.aniTextures = B5_POINTER(Borg5AniTexture*, header->dat.aniTextures);
    }
    if (header->dat.aniTextureCount > 0) {
        Borg5AniTexture* ani = header->dat.aniTextures;
        for (i = header->dat.aniTextureCount; i != 0; i--) {
            ani->p = B5_POINTER(void*, ani->p);
            ani++;
        }
    }
    header->head.unk = 0;
    header->dat.instructions = B5_POINTER(u16*, header->dat.instructions);
    header->dat.ParticleDat = B5_POINTER(Borg5_particle*, header->dat.ParticleDat);
}

// Make a model's header: load the perspective, lights, geometry and textures
// it uses, and give it one buffer for its matrices, lights, vertices and
// "look at" data.
// (Written this way to match the ROM:
//   `transform++` in the first loop's header, `j` reused as the copy counter, size
//   added at the end of the first loop,
//   rounding done in place, Vtx (8-byte aligned) copies, fresh pointers in the last
//   loops, p moved on right after it is handed out.)
u8 InitBorgScene(Borg5Header* header, void* data) {
    s32 i;
    s32 j;
    u32 size;

    if (header->dat.aniTextureCount) {
        ALLOCS(header->aniTextures, header->dat.aniTextureCount * 8, 1471);
        if (header->aniTextures) {
            N64memset(header->aniTextures, 0, header->dat.aniTextureCount * 8);
        } else {
            CRASH("n64borg.cpp, InitBorgScene()", "Alloc for animated texture states failed!");
        }
    }
    // first count the buffer size
    size = 0;
    s32 count = header->dat.transformCount;
    Borg5Transform* transform = header->dat.transforms;
    for (i = 0; i < count; i++, transform++) {
        // each link is the number of another transform
        Borg5Transform** link = transform->links;
        for (j = transform->tier; j != 0; j--) {
            *link = &header->dat.transforms[(s32)(intptr_t)*link];   // PORT: the index kept in the pointer slot
            link++;
        }
        size += sizeof(Borg5Struct2);
    }
    if (header->dat.borg3i != -1) {
        size += sizeof(Mtx) * 2;
        setBorgFlag();
        header->dat.borg3P = (Borg3Header*)getBorgItem(header->dat.borg3i);
    } else {
        header->dat.borg3P = NULL;
    }
    Borg4Header** light;
    if (header->dat.borg4p) {
        light = header->dat.borg4p;
        for (i = header->dat.borg4Count; i != 0; i--) {
            size += sizeof(Light) * 2;
            setBorgFlag();
            *light = (Borg4Header*)getBorgItem((s32)(intptr_t)*light);   // PORT: the index kept in the pointer slot
            light++;
        }
    }
    Borg2Header** geo;
    if (header->dat.borg2p) {
        geo = header->dat.borg2p;
        for (i = header->dat.borg2Count; i != 0; i--) {
            clearBorgFlag();
            Borg2Header* b2 = (Borg2Header*)getBorgItem((s32)(intptr_t)*geo);   // PORT: the index kept in the pointer slot
            *geo = b2;
            Borg2Data* geoDat = b2->dat;
            if (geoDat->unk0x3c) {
                size += 7;
                size &= ~7;
                size += geoDat->vertcount * sizeof(Vtx);
            }
            u8 needsLookAt = false;
            Borg2Struct* part = geoDat->materials;
            for (j = geoDat->dsplistcount; j != 0; j--) {
                if (part->flags & (B2S_0001 | B2S_LinText)) needsLookAt |= true;
                part++;
            }
            if (needsLookAt) {
                size += sizeof(LookAt) * 3;
                b2->lookat[0] = (LookAt*)-1;
                b2->lookat[1] = (LookAt*)-1;
            } else {
                b2->lookat[0] = NULL;
                b2->lookat[1] = NULL;
            }
            geo++;
        }
    }
    clearBorgFlag();
    if (header->dat.borg1p) {
        Borg1Header** texture = header->dat.borg1p;
        for (u32 n = header->dat.borg1Count; n != 0; n--) {
            *texture = (Borg1Header*)getBorgItem((s32)(intptr_t)*texture);   // PORT: the index kept in the pointer slot
            texture++;
        }
    }

    // then hand out the buffer
    header->allocedDat = (u8*)HALLOC(size, 1727);
    u8* p = (u8*)header->allocedDat;   // PORT: explicit cast from void* (C++)
    transform = header->dat.transforms;
    for (i = header->dat.transformCount; i != 0; i--) {
        transform->matrices = (Borg5Struct2*)p;
        p += sizeof(Borg5Struct2);
        transform->matrices->posSpeed.x = 0;
        transform->matrices->posSpeed.y = 0;
        transform->matrices->posSpeed.z = 0;
        transform->matrices->posAccel.x = 0;
        transform->matrices->posAccel.y = 0;
        transform->matrices->posAccel.z = 0;
        transform->matrices->rotSpeed.x = 0;
        transform->matrices->rotSpeed.y = 0;
        transform->matrices->rotSpeed.z = 0;
        transform->matrices->rotAccel.x = 0;
        transform->matrices->rotAccel.y = 0;
        transform->matrices->rotAccel.z = 0;
        guMtxIdent(&transform->matrices->mtxs[0]);
        guMtxIdent(&transform->matrices->mtxs[1]);
        transform++;
    }
    if (header->dat.borg3P) {
        header->dat.borg3P->dat.mtx_ = (Mtx*)p;
        p += sizeof(Mtx) * 2;
    }
    if (header->dat.borg4p) {
        Borg4Header** lights = header->dat.borg4p;
        i = header->dat.borg4Count;
        while (i != 0) {
            i--;
            (*lights)->dat.l = (Light*)p;
            lights++;
            p += sizeof(Light) * 2;
        }
    }
    if (header->dat.borg2p) {
        Borg2Header** geos = header->dat.borg2p;
        for (i = header->dat.borg2Count; i != 0; i--) {
            Borg2Data* geoDat = (*geos)->dat;
            if (geoDat->unk0x3c) {
                // a copy of the vertices (8-byte aligned); vertcount becomes its address
                p += 7;
                p = (u8*)((uintptr_t)p & ~7);
                u32 count = geoDat->vertcount;
                // (barrier, last resort: the ROM loads the count before the source
                // pointer; 20 statement orders failed)
                COMPILER_BARRIER();
                Vtx* to = (Vtx*)p;
                geoDat->vertcount = (u32)p;   // PORT (A3): unreachable: only for geometry with unk0x3c, which no file has (convert_b2.cpp)
                Vtx* from = geoDat->vertlist2;
                for (j = count; j != 0; j--) {
                    *to++ = *from++;
                }
                p += count * sizeof(Vtx);
            }
            if ((*geos)->lookat[0]) {
                (*geos)->lookat[0] = (LookAt*)p;
                p += sizeof(LookAt) * 2;
            }
            if ((*geos)->lookat[1]) {
                (*geos)->lookat[1] = (LookAt*)p;
                p += sizeof(LookAt);
            }
            geos++;
        }
    }
    return false;
}

// Free a model and everything it loaded.
void borg5_free(Borg5Header* header) {
    // written this way to match the original: every local declared here with a starting
    // value (the extra stores, deleted later, decide which of borg_mem/borg_count gets $s3)
    s32 i = 0;
    Borg4Header** light = NULL;
    Borg2Header** geo = NULL;
    Borg1Header** texture = NULL;
    s32 memBefore = get_memUsed();
    if (header->dat.borg3P) borg3_free(header->dat.borg3P);
    if (header->dat.borg4p) {
        light = header->dat.borg4p;
        for (i = header->dat.borg4Count; i != 0; i--, light++) {
            Borg4_free(&(*light)->head);
        }
    }
    if (header->dat.borg2p) {
        geo = header->dat.borg2p;
        for (i = header->dat.borg2Count; i != 0; i--, geo++) {
            borg_2_free(*geo);
        }
    }
    if (header->dat.borg1p) {
        texture = header->dat.borg1p;
        for (i = header->dat.borg1Count; i != 0; i--, texture++) {
            borg1_free(*texture);
        }
    }
    if (header->head.index == -1) {
        HFREE(header->allocedDat, 1931);
        HFREE(header, 1935);
    } else {
        // the buffer goes with the last user
        if (get_borg_index_count(header->head.index) == 1) HFREE(header->allocedDat, 1941);
        dec_borg_count(header->head.index);
    }
    borg_mem[5] -= memBefore - get_memUsed();
    borg_count[5]--;
}

// ---- Borg type 6: animations ----

// Set up an animation: turn its stored offsets into pointers.
// (The fix-ups add to the stored values as ints, as the original does: that keeps
// the ROM's order of loads and stores.)
void borg6_func_a(Borg6Data* anim) {
    s32 count1 = anim->struct1Count;
    anim->struct1 = (Borg6Struct1*)((uintptr_t)anim->struct1 + (uintptr_t)anim);
    Borg6Struct1* track = anim->struct1;
    for (s32 i = 0; i < count1; i++, track++) {
        s32 count2 = track->struct2Count;
        track->struct2 = (Borg6Struct2*)((uintptr_t)track->struct2 + (uintptr_t)anim);
        Borg6Struct2* channel = track->struct2;
        for (s32 j = 0; j < count2; j++, channel++) {
            channel->struct3 = (Borg6Struct3*)((uintptr_t)channel->struct3 + (uintptr_t)anim);   // PORT: the whole pointer (was written as an int)
            // the keys up to the one with the channel's last frame
            Borg6Struct3* key = channel->struct3;
            key->values = (float*)((uintptr_t)key->values + (uintptr_t)anim);   // PORT: the whole pointer (was written as an int)
            while ((s16)key->frame != channel->lastFrame) { // (read signed, as in the ROM)
                key++;
                key->values = (float*)((uintptr_t)key->values + (uintptr_t)anim);   // PORT: the whole pointer
            }
        }
    }
}

// Make an animation's header: a playback state for every track and channel,
// and the first key's values (4 floats per channel).
u8 borg6_func_b(Borg6Header* header, Borg6Data* anim) {
    // written this way to match the original: the declaration order sets GCC's numbering of
    // the loop temporaries (j + 1, channel + 1, chState + 1 take the ROM's registers)
    Borg6Struct2* channel;
    Borg6Struct5* chState;
    u32 size;
    s32 i;
    s32 j;
    s32 count;
    s32 n;                       // channels of the current track (both passes)

    header->dat = anim;
    // written this way to match the original: the flag is stored as an int (not the s32
    // count's type), so the track count can be read before this store
    *(int*)&header->flag = 0;
    header->weight = 1.0f;
    header->struct4 = (Borg6Struct4*)HALLOC(anim->struct1Count * sizeof(Borg6Struct4), 2064);
    Borg6Struct4* state = header->struct4;
    Borg6Struct1* track = header->dat->struct1;
    size = 0;                    // (set here, after the call: the ROM zeroes it late)
    count = header->dat->struct1Count;
    for (i = 0; i < count; i++, track++, state++) {
        s32 channels = track->struct2Count;
        state->struct1 = track;
        state->unused4 = 0;
        state->unused8 = 0;
        state->struct5 = (Borg6Struct5*)HALLOC(channels * sizeof(Borg6Struct5), 2081);
        chState = state->struct5;
        channel = track->struct2;
        // written this way to match the original: the target is stored as a 32-bit number
        // (the file's value), so the count below is read after it
        state->target = track->target;   // PORT: the whole pointer (was copied as a 32-bit number)
        n = track->struct2Count;
        for (j = 0; j < n; j++, channel++, chState++) {
            size += sizeof(float) * 4;
            chState->struct2 = channel;
            chState->frame = 1;
            chState->struct3 = channel->struct3;
        }
    }
    float* values = (float*)HALLOC(size, 2173);
    track = header->dat->struct1;
    state = header->struct4;
    count = header->dat->struct1Count;
    for (i = 0; i < count; i++, track++, state++) {
        n = track->struct2Count;
        channel = track->struct2;
        chState = state->struct5;
        for (j = 0; j < n; j++, channel++, chState++) {
            // written this way to match the original: the buffer pointer is stored before it
            // is copied, and moved on only after the key's values are copied
            chState->values = values;
            float* v = values;
            // bit k of the key's mask: value k is stored in the key, else it is 0
            Borg6Struct3* key = channel->struct3;
            s16 used = key->mask;
            float* from = key->values;
            for (s32 k = 4; k != 0; k--) {
                if (used & 1) {
                    *v = *from++;
                } else {
                    *v = 0.0f;
                }
                used >>= 1;
                v++;
            }
            values += 4;
        }
    }
    header->link = NULL;
    header->link2 = NULL;
    return false;
}

// Free an animation.
void borg_6_free(Borg6Header* header) {
    s32 memBefore = get_memUsed();
    if (header->struct4) {
        // all the key values are one buffer
        HFREE(header->struct4->struct5->values, 2263);
        for (s32 i = 0; i < header->dat->struct1Count; i++) {
            HFREE(header->struct4[i].struct5, 2269);
        }
        HFREE(header->struct4, 2272);
    }
    if (header->head.index == -1) {
        HFREE(header->dat, 2277);
    } else {
        dec_borg_count(header->head.index);
    }
    HFREE(header, 2284);
    borg_mem[6] -= memBefore - get_memUsed();
    borg_count[6]--;
}

// ---- Borg type 7: actors ----

// Set up an actor: each animation's branch list is an offset.
void borg7_func_a(Borg7Header* header) {
    Borg7Data* actor = &header->dat;
    if (actor->subCount > 0) {
        // (the 12-byte data header is as big as one entry, and the original
        // walks the entries as entry[1] from the start of the data)
        Borg7Struct1* entry = (Borg7Struct1*)actor;
        for (s32 i = actor->subCount; i != 0; i--) {
            entry[1].p = (Borg7Struct2*)((uintptr_t)entry[1].p + (uintptr_t)actor);
            entry++;
        }
    }
}

// Make an actor's header and load its first animation.
u8 borg7_func_b(Borg7Header* header, Borg7Data* data) {
    Borg7Data* actor = &header->dat;
    s32 count = actor->subCount;
    struct_1* anim;
    ALLOCS(anim, count * sizeof(struct_1), 2350);
    header->sets = anim;
    for (s32 i = 0; i < count; i++) {
        anim[i].sub = &actor->sub[i];
        anim[i].b6 = NULL;
    }
    N64memset(&header->aniChache, 0, sizeof(header->aniChache));
    clearBorgFlag();
    Borg6Header* first = (Borg6Header*)getBorgItem(actor->sub[0].borg6);
    u32 firstIndex = actor->sub[0].borg6;
    struct_1* sets = header->sets;
    header->aniChache.anis[0] = first;
    header->sceneDat = NULL;
    header->currentAni = 0;
    header->prevAni = 0;
    header->nextAni = 0;
    sets->b6 = first;
    header->lastPos.x = 0.0f;
    header->lastPos.y = 0.0f;
    header->lastPos.z = 0.0f;
    header->moved.x = 0.0f;
    header->moved.y = 0.0f;
    header->moved.z = 0.0f;
    header->noMoveTicks = 1;
    header->aniChache.indecies[0] = firstIndex;
    header->current = sets + actor->firstSet;
    return true;
}

// Free an actor and its cached animations.
void borg7_free(Borg7Header* header) {
    for (s32 i = 0; i < 3; i++) {
        if (header->aniChache.anis[i]) borg_6_free(header->aniChache.anis[i]);
    }
    s32 memBefore = get_memUsed();
    if (header->head.index == -1) {
        HFREE(header->sets, 2422);
        HFREE(header, 2424);
    } else {
        if (get_borg_index_count(header->head.index) == 1) HFREE(header->sets, 2430);
        dec_borg_count(header->head.index);
    }
    borg_mem[7] -= memBefore - get_memUsed();
    borg_count[7]--;
}

// Turn the animation cache on or off.
void set_AnimCache(u8 on) {
    AnimCache = on;
}
