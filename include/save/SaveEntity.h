// Saving and loading characters.
// Code: src/save/SaveEntity.cpp

#pragma once

#include "gameclasses/party.h"
#include "engine/heapN64.h"

extern CharSheet** gSaveEntity;
#define SAVEENTSIZE 9

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct SaveEntity {
    static void Init();
    static void Free();
    static void BenchParty(Party *party);
    static CharSheet* GetMember(u16 x);
    static void EraseEntry(u16 x);
    static void LoadMember(CharSheet *member, u16 slot);
    static void EraseEntityOfID(ItemID id);
    static void CopyMember(CharSheet *member);
    static CharSheet * InitEntity(ItemID id);
    static void TransferArmor(CharSheet *from, CharSheet *to, u8 slot);
    static void TransferWeapons(CharSheet *from, CharSheet *to);
    static void TransferGear(CharSheet *from, CharSheet *to, u8 slot);
    static void TransferSpells(CharSheet *from, CharSheet *to);
    static char * Copy(CharSheet *from, CharSheet *to);
    static void BenchInSlot(CharSheet *member);
    static s32 GetSlot(ItemID id);
    static void IDK_NOOP();
    
};