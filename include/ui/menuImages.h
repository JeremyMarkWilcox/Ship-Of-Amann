// Menu icons and pictures.
// Code: src/ui/MenuImages.cpp

#pragma once

#include "gameclasses/itemID.h"

u8 GetItemImage(ItemID id,u32 *index);
u8 getAspectIcon(u16 id,u32 *index);
u8 getSchoolIcon(u16 id,u32 *index); // (u16: the ROM masks the id with 0xFFFF)
u8 GetSpellIcon(ItemID id,u32 *index);
u8 GetSpellIcons(ItemID ID,u32 *aspect,u32 *school,u32 *type);
u8 GetSkillIcons(ItemID id,u32 *index);

// One entry of an icon table: an id (item, skill, aspect, school or spell
// symbol) and its Borg8 icon index. Each table is followed by its length.
struct IconDict {
    u16 key;
    u16 value;
};
extern IconDict ItemIcons[];
extern u32 ItemIconCount;
extern IconDict SkillIcons[];
extern u32 SkillIconCount;
extern IconDict aspectIcons[];
extern u32 aspectIconCount;
extern IconDict SchoolIcons[];
extern u32 SchoolIconCount;
extern IconDict iconDictSpellSymbol[];
extern u32 iconDictSpellSymbolCount;
