// =============================================================================
// Combat: boss kill flags
//
// After a won battle, set the "killed" event flag of every boss that was in
// the fight.
//
// Used by: the end of a battle.
//
// ROM: 0x68390-0x68490 (Rev 1); yaml name "combat/bossFlag"
// =============================================================================
// BUILD: combat/bossFlag 68390

#include "globals.h"
#include "combat/CombatStruct.h"
#include "game/eventFlag.h"

// Set the "killed" event flag of each boss among the battle's enemies.
void set_boss_flag(CombatStruct* combat) {
    EncounterDat* enc = &gGlobals.encounterDat;
    for (u8 i = 0; i < 4; i++) {
        if (enc->enemy_entities[i] == 0) continue;
        switch (GETINDEX(enc->enemy_entities[i])) {
            case EntInd_Ehud:
                setEventFlag(FLAG_KilledShamsuk, true);
                break;
            case EntInd_Lugash:
                setEventFlag(FLAG_KilledLugash, true);
                break;
            case EntInd_Pochanargat:
                setEventFlag(FLAG_KilledPochanargat, true);
                break;
            case EntInd_Kitarak:
                setEventFlag(FLAG_KilledKitarak, true);
                break;
            case EntInd_Behrooz:
                setEventFlag(FLAG_KilledBehrooz, true);
                break;
            case EntInd_Nasim:
                setEventFlag(FLAG_KilledNasim, true);
                break;
            case EntInd_Golnar:
                setEventFlag(FLAG_KilledGolnar, true);
                break;
            case EntInd_Mehrdad:
                setEventFlag(FLAG_KilledMehrdad, true);
                break;
            case EntInd_Shatrevar:
                setEventFlag(FLAG_KilledShatrevar, true);
                break;
            case EntInd_Ksathra:
                setEventFlag(FLAG_KilledKsathra, true);
                break;
            case EntInd_Assim:
                setEventFlag(FLAG_KilledAssim, true);
                break;
        }
    }
}
