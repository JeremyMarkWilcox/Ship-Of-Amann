// The party: its members, gold, inventory and what they do outside combat.
// Code: src/gameclasses/Party.cpp

#pragma once

#include "gameclasses/entity.h"
#include "gameclasses/PartyInventory.h"

#define MAXPARTY 4
class Party { /* holds party and inventory data */
    public:
    CharSheet *Members[MAXPARTY]; /* pointer to party members */
    PartyInventory *Inventory;
    u32 Gold; /* moneyz */
    u32 timeSneaking; //measures time in sneak pose % 10 in-game minutes. 
    u32 timeWalking; //measures time walking % 30 in-game minutes,
    u32 TimeRunning; //measures time running % 5 in-game minutes.
    u8 PartySize; /* how big is the party? */
    
    void Init();
    void Free();
    void CheckFlags(ItemID id, bool alive, bool state);
    void CheckDeaths();
    u8 AddMember(ItemID id);
    u8 isMemberUnequipped(u8 slot);
    CharSheet* GetMemberById(ItemID id);
    CharSheet* GetMemberById2(ItemID id, u8* oIndex);
    void MoveCharSheet();
    u8 GetMemberIndex(ItemID id);
    u8 removeAliveMemberByID(ItemID id);
    u8 RemoveAliveMember(u8 slot);
    void RemoveAllMembers();
    u8 IsCharacterInParty(ItemID id);
    void BringOutYourDead();
    void ScoochMembers();
    void StripMember(u8 slot,u32 all);
    void RemoveMember(u8 slot,u32 all);
    u8 HasEntity(CharSheet* chara);
    u32 GetAvgLevel();
    void MoveEquipToInventory(ItemID id,StatMod *mod,s8 charges);
    void ClearInventory();
    u8 GetEquipError2(u8 error);
    u8 CombatItemCheck1(CharSheet* chara, u8 slot, ItemID id, char* file, u32 line); // file/line: debug only, callers pass NULL, 0
    u8 GetEquipError(u8 slot, char invSlot, ItemID* oId);
    bool UseScroll(u8 slot, GearInstance *item, CharSheet *chara);
    u8 RemoveGearFrom(u8 slot, u8 index);
    u8 RemoveWeaponsFrom(u8 slot);
    u8 RemoveArmorFrom(u8 slot);
    u8 RemoveShieldFrom(u8 slot);
    u32 DiplomatCheck(); // u32: SkillCheck compares it unsigned
    s32 LoremasterCheck();
    u32 UnusedLoremasterCheck();
    u8 ArmorCraftCheck(u8 slot);
    u32 UnusedMechanicCheck(u8 slot);
    float Barter(u8 merchInt,u8 merchSk);
    u8 AmbushDamage();
    u32 UnusedRangerCheck();
    u8 UnusedRangerCheck3();
    u8 GetMemberRangerIntStam(u8 slot);
    u8 MechanicCheckUnused();
    u8 DisarmDamageUnused(u8 slot);
    u8 DisarmDamage(u8 slot);
    u8 SecretLock();
    u8 TroubadourCheck();
    u8 GetMemberWarriorIntStam(u8 slot);
    void DoHerbHeal(u8 userSlot, u8 targetSlot);
    char * HealingFunc2(u8 userSlot, u8 targetSlot, u8 stat);
    u32 CraftPotion(u8 user,u8 item);
    bool Lockpicking(u8 lock,char *text);
    bool Port_LockpickingWith(u8 slot,u8 lock,char *text);   // PORT (U105): a member the player picked
    u8 UnusedMechanic4(u8 slot);
    float HarvestSkill();
    u8 DisarmSkill(u8 level);
    float UnusedRangerCheck2();
    char * ApraisePrice(ItemInstance* item,u16 price); // u16: the ROM masks it
    u8 DisarmCheck(u8 skill, u8 level);
    u8 GetMostSkilledMember(u8 skill); //0xFF: none (callers test 0xFF unmasked)
    u8 CampCheck();
    void CampAmbush();
    void CampHeal(bool halfHeal); // bool: the ROM uses it unmasked as an index
    u8 CampAmbushCheck();
    void DecRitualTimers(u32 count, u32 time);
    void TickMoveCounters(s32 delta);
    u32 SkillCheck(u8 skill);
    u32 BestStat(u8 stat);
    u32 WorstStat(u8 stat);
    u32 GetMemberStat(ItemID id, u8 stat);
    u32 AlchemistCheck();
    u32 HealerCheck();
    u32 MechanicCheck();
    u32 MerchantCheck();
    u32 RangerCheck();
    u32 StealthCheck();
    u32 ThiefCheck();
    u32 WarriorCheck();
    u32 WizardCheck();
    char* PrintHeal(u8 A, u8 B);
    void DoHandsHeal(u8 userSlot, u8 targetSlot);
    char* HerbHeal(u8 A, u8 B);
    u8 SetWandererVal(u8 count);
    u8 CraftArmor(char slot, ItemID armor, ItemID material, u8 need);
    u8 UnequipMemberItemOfID(s32 slot, ItemID id);
    u8 TakeItem(ItemID id);
    u8 HasItemEquipped(s32 slot, ItemID id);
    u8 hasItem(ItemID id);
    u8 GetEquipError3(u8 slot, ItemInstance *item, CharSheet *chara, u8 max, ItemID* oId);

};
void ItemCampStamina(ItemInstance *item, float percent);
//party pointer shorthand
#define PARTY gGlobals.scene.party

extern char** equip_error_labels;
extern char** task_failure_labels;
// One entry of the item type -> equip function table.
// PORT: a plain function pointer. On the N64 this was a Party member-function pointer (GCC 2.x layout:
// delta 0, index -1 for "not virtual", then the address), but the functions it pointed to are free
// functions taking the Party first (itemtype_armor...), called through a GCC-only cast. Same calls.
struct itemtype_func {
    u8 type;
    u8 (*func)(Party*, u8, ItemInstance*, CharSheet*, ItemID*);
};

extern char** price_strings;
