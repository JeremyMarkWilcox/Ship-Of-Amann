// The world clock, calendar, terrain and weather state.
// Code: src/world/Terrain.cpp

#pragma once

#include "engine/mathN64.h"

enum TIME_OF_DAY{
  TIME_MORNING, 
  TIME_MIDDAY, 
  TIME_AFTERNOON, 
  TIME_EVENING, 
  TIME_NIGHT
};
enum PRECIPITATION {
    PRECIP_CLEAR,
    PRECIP_RAIN,
    PRECIP_SNOW
};
enum WIND{
  WIND_CLEAR,
  WIND_FOG,
  WIND_STORM,
};

struct TerrainStruct {
    u16 daySpeed; /* set to 72 (1.2 seconds per tick) */
    u8 partOfDay; /* 21-6 night, 6-9 morning, 9-12 midday, 12-17 afternoon, 17-21 evening */
    u8 moonPhases; /* ranges from 0-3 */
    u8 windByte;
    u8 DayNightMagic;
    u8 rainByte; /* clear, rain, snow */
    float PrecipScale;
    float FogFloat;
    float ThunderFloat;
    vec3f windVelocity;
    u32 InGameTime; /* measured in seconds * 60 */
    u8 terrain; /* detemines terrain? */
    float TimeOfDayFloat;
    float spellVisValA;
    float spellVisValB;
    int PlayTime;
};

struct Calendar { // TerrainStruct->IngameTime modulo'd and div'd
   u8 season;
   u8 week;
   u8 day;
   u8 hour;
   u8 minute;
   u8 second;
};

struct WeatherTemp {
  float PrecipScale;
  float FogFloat;
  float ThunderFloat;
  u8 precip;
  u8 unk0xd[3]; //likely padding
};

extern char** humidity_labels;
extern char** timeofday_labels;
extern char** moon_phase_labels;
extern char** dark_storm_labels;
extern char** weekday_labels;
extern char** terrain_labels;
extern char** precip_labels;

extern TerrainStruct* TerrainPointer;

extern u8 sSeasonPrecipChance[];
extern s8 sTerrainPrecipChance[]; // signed: some terrains lower the chance (156 = -100)
extern float sTerrainPrecipScale[];
extern u8 timeofday_hours[5]; //debug only {6,9,12,18,21}


// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct World {
static void init(TerrainStruct *ter);
static void SetTerrain(TerrainStruct *ter, u8 type);
static u8 getTerrain(TerrainStruct *ter);
static void IncTimeOfDay(TerrainStruct *ter);
static void inc_dayNightMagic(TerrainStruct *ter);
static void dec_dayNightMagic(TerrainStruct *ter);
static void SetTimeFromCalendar(TerrainStruct *ter, Calendar *cal);
static void GetCalendarDate(TerrainStruct *ter, Calendar *cal);
static void ShiftTimeOfDay(TerrainStruct *,s8 );
static void ChangeWind(TerrainStruct *ter, vec3f *wind, float dirChance, float magChance);
static void SetWithWeatherTemp(TerrainStruct *ter, WeatherTemp *w);
static void GetWeatherTemp(TerrainStruct *ter, WeatherTemp *w);
static void set_moonPhase(TerrainStruct *ter, Calendar *cal);
static u8 UpdateTimeOfDay(TerrainStruct *ter, Calendar *cal);
static void SetWeather(TerrainStruct *ter, Calendar *cal);
static void SeveralTimeFuncs(TerrainStruct *ter);
static void cap_ingame_time(TerrainStruct *ter);
static void Lapse10Seconds(TerrainStruct *ter);
static void IncGameTime(TerrainStruct *ter, s32 ticks);
static void Lapse8Hours(TerrainStruct *ter);
static void AddPlayTime(TerrainStruct *ter, s32 time);
static u32 GetTime(TerrainStruct *ter);
static void SetTime(TerrainStruct *ter, u32 time);
static u8 GetSeason(TerrainStruct *ter);
static u8 GetWeek(TerrainStruct *ter);
static u8 GetDay(TerrainStruct *ter);
static u8 GetHour(TerrainStruct *ter);
static u8 GetMinute(TerrainStruct *ter);
static u8 GetSecond(TerrainStruct *ter);
static float get_timeofDay_float(TerrainStruct *ter);
static void terrainStruct_floats(TerrainStruct *ter);
static void spellvisuals_1(TerrainStruct *ter, float target, float duration, u16 mode);
static void spellvisuals_2(TerrainStruct *ter, float duration);
};

#define TICKSPERSECOND 60
#define SECONDS(x) (x*TICKSPERSECOND) // in-game seconds
#define MINUTES(x) (SECONDS(60)*x) // in-game minutes
#define HOURS(x) (MINUTES(60)*x) // in-game hours
#define DAYS(x) (HOURS(24)*x) // in-game days
#define SEASONS(x) (DAYS(56)*x) // in-game seaons (each season lasts 2 months)
//based on cap_ingame_time()
#define YEAR SEASONS(6)