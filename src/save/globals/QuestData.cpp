// =============================================================================
// Global variables that used to be defined in QuestData.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: save files. Globals: gQuestdataSnapshot, LoadedGameSaveFlag, gWeatherTemp.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gQuestdataSnapshot at 0x800DA530 (ROM 0xDB130)
//   LoadedGameSaveFlag at 0x800DA534 (ROM 0xDB134)
//   gWeatherTemp at 0x800E6870 (zeroed memory, no bytes in the ROM)
// =============================================================================

#include "save/QuestData.h"

void* gQuestdataSnapshot=NULL;

u32 LoadedGameSaveFlag=false;

WeatherTemp gWeatherTemp;
