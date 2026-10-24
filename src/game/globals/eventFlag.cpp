// =============================================================================
// Global variables that used to be defined in eventFlag.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game. Globals: gameStates, eventflagArrayStats, eventflagArraySkills, eventflag_types1, eventflag_types2.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gameStates at 0x800DAF40 (ROM 0xDBB40)
//   not used by our built code yet, so no address: eventflagArrayStats, eventflagArraySkills, eventflag_types1, eventflag_types2
// =============================================================================

#include "game/eventFlag.h"
#include "gameclasses/CharStats.h"   // PORT: STAT_* (this file was never built before)
#include "gameclasses/CharSkills.h"  // PORT: SKILL_*

GameStateFunnel* gameStates=NULL;

event_flag_array eventflagArrayStats[]={
    {FLAG_StatIntA,FLAG_StatIntE,0,STAT_INT},{FLAG_StatWilA,FLAG_StatWilE,0,STAT_WIL},
    {FLAG_StatEndA,FLAG_StatEndE,0,STAT_END},
    {FLAG_StatDexA,FLAG_StatDexE,0,STAT_DEX},{FLAG_StatStrA,FLAG_StatStrE,0,STAT_STR}
};

event_flag_array eventflagArraySkills[]={
    {FLAG_SkillMechA,FLAG_SkillMechE,0,SKILL_Mechanic},//Diplomat skipped?
    {FLAG_SkillLoreA,FLAG_SkillLoreA,0,SKILL_Loremaster},
    {FLAG_SkillWizA,FLAG_SkillWizE,0,SKILL_Wizard},
    //Large blank space below, may be from proceeding script instead.
    {0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},
    {0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},{0},
};

char eventflag_types1[][4]={
    "LOG","VAL","CNT","BIT","INV"
};

char eventflag_types2[][4]={
    "AND","IOR","EOR","NOT","MSK","EQU","GRT","LST","NEG","INV"
};
