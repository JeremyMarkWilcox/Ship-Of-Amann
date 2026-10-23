// =============================================================================
// World: game time, time of day, moon, weather and wind
//
// A TerrainStruct holds the state of the world outside: the in-game clock
// (InGameTime, counted in 1/60 seconds and wrapping after one year), the part
// of the day (morning ... night), the moon phase, the kind of land the party
// is in (terrain), and the weather (rain or snow, fog, thunder, wind).
// Each time the clock moves, SeveralTimeFuncs works out the date, the moon
// and the part of the day, may roll new weather, changes the wind a little and
// updates the event flags that depend on them.
// The "spellvisuals" functions shift the sky's time of day for spell effects
// (TimeOfDayFloat slides towards a target at a set speed).
//
// Used by: the game loop, the zone engine and maps, camping and resting,
// spell visuals, the save system, the weather and sky code.
//
// ROM: 0x7C2D0-0x7D120 (Rev 1); yaml name "terrain"
// BUILD: terrain 7c2d0
//
// All 32 functions match. Notes: Rev 1 has no "invalid terrain" check and no
// ShiftTimeOfDay (debug only); the afternoon ends at hour 18, not 17; the
// terrain rain chances are signed (156 = -100); spellvisuals_1's "mode" is u16.
// =============================================================================

#include "world/world.h"
#include "globals.h"
#include "lib/stringN64.h"
#include "game/eventFlag.h"

// The size of a number (written this way in the original: x > 0 ? x : -x).
#define ABS(x) ((x) > 0.0f ? (x) : -(x))

// Set up a new world state: clear it, 1.2 seconds per tick, a light wind.
void World::init(TerrainStruct* ter) {
    CLEAR(ter);
    ter->daySpeed = 72;
    ter->windByte = WIND_CLEAR;
    ter->partOfDay = TIME_MORNING;
    ter->moonPhases = 0;
    ter->terrain = 0;
    ter->rainByte = PRECIP_CLEAR;
    ter->windVelocity.x = 1.0f;
    ter->windVelocity.y = -0.1f;
    ter->windVelocity.z = 1.0f;
    Vec3Normalize(&ter->windVelocity);
    Vec3Scale(&ter->windVelocity, 0.0231481493f);  // about 1/43.2
}

// Change the kind of land the party is in (a new terrain also moves the part of the day on).
void World::SetTerrain(TerrainStruct* ter, u8 type) {
    if (ter->terrain != type) {
        ter->partOfDay++;
        ter->partOfDay %= 5;
    }
    ter->terrain = type;
    SeveralTimeFuncs(ter);
    set_terrain_flags(ter->terrain);
}

// Return the kind of land the party is in.
u8 World::getTerrain(TerrainStruct* ter) {
    return ter->terrain;
}

// Move on to the next part of the day (morning, midday, ...).
void World::IncTimeOfDay(TerrainStruct* ter) {
    ter->partOfDay++;
    ter->partOfDay %= 5;
    SeveralTimeFuncs(ter);
}

// Count one more spell that holds the day/night cycle still.
void World::inc_dayNightMagic(TerrainStruct* ter) {
    ter->DayNightMagic++;
}

// Count one spell less that holds the day/night cycle still.
void World::dec_dayNightMagic(TerrainStruct* ter) {
    if (ter->DayNightMagic != 0) {
        ter->DayNightMagic--;
    }
}

// Set the clock from a calendar date.
void World::SetTimeFromCalendar(TerrainStruct* ter, Calendar* cal) {
    ter->InGameTime = cal->season * SEASONS(1) + cal->week * DAYS(7) + cal->day * DAYS(1)
                    + cal->hour * HOURS(1) + cal->minute * MINUTES(1) + cal->second * SECONDS(1);
    SeveralTimeFuncs(ter);
    SetFlagArray_on_Time(ter->partOfDay, cal->day, cal->week, cal->season);
}

// Turn the clock into a calendar date.
void World::GetCalendarDate(TerrainStruct* ter, Calendar* cal) {
    cal->season = GetSeason(ter);
    cal->week = GetWeek(ter);
    cal->day = GetDay(ter);
    cal->hour = GetHour(ter);
    cal->minute = GetMinute(ter);
    cal->second = GetSecond(ter);
}

// Maybe turn the wind a little (chance dirChance) and make it stronger or weaker (chance magChance).
void World::ChangeWind(TerrainStruct* ter, vec3f* wind, float dirChance, float magChance) {
    float strength = Vec3Normalize(wind);
    if (RAND.GetFloat0To1() <= dirChance) {
        wind->x += RAND.GetFloatRange(-0.1f, 0.1f);
        wind->y += RAND.GetFloatRange(-0.004f, 0.001f);
        wind->z += RAND.GetFloatRange(-0.1f, 0.1f);
        Vec3Normalize(wind);
    }
    if (RAND.GetFloat0To1() <= magChance) {
        strength += RAND.GetFloatRange(-0.00231481483f, 0.00231481483f);
        if (strength > 0.231481478f) strength = 0.231481478f;
        else if (strength < 0.0f) strength = 0.0f;
    }
    Vec3Scale(wind, strength);
}

// Set the weather from a saved copy.
void World::SetWithWeatherTemp(TerrainStruct* ter, WeatherTemp* w) {
    ter->rainByte = w->precip;
    ter->PrecipScale = w->PrecipScale;
    ter->FogFloat = w->FogFloat;
    ter->ThunderFloat = w->ThunderFloat;
    WeatherStruct* weather = &gGlobals.gameVars.weather;
    weather->fogTime = ter->FogFloat;
    weather->timer = ter->PrecipScale;
    set_weather_flags(ter->rainByte);
}

// Save a copy of the weather.
void World::GetWeatherTemp(TerrainStruct* ter, WeatherTemp* w) {
    w->precip = ter->rainByte;
    w->PrecipScale = ter->PrecipScale;
    w->FogFloat = ter->FogFloat;
    w->ThunderFloat = ter->ThunderFloat;
}

// Work out the moon phase from the day of the month (4 weeks of 7 days).
void World::set_moonPhase(TerrainStruct* ter, Calendar* cal) {
    s8 day = cal->day + (cal->week & 3) * 7;
    if ((u8)day < 3) {
        ter->moonPhases = 3;
        return;
    }
    if (day >= 14 && day <= 16) {
        ter->moonPhases = 0;
        return;
    }
    if ((day >= 3 && day <= 7) || (day >= 23 && day <= 27)) {
        ter->moonPhases = 2;
        return;
    }
    if ((day >= 9 && day <= 13) || (day >= 17 && day <= 21)) {
        ter->moonPhases = 1;
        return;
    }
    // day 8 and day 22 change at noon
    if (cal->hour < 12) {
        if (day == 8) ter->moonPhases = 2;
        else ter->moonPhases = 1;
    } else {
        if (day == 8) ter->moonPhases = 1;
        else ter->moonPhases = 2;
    }
}

// Work out the part of the day from the hour; returns true if it changed.
u8 World::UpdateTimeOfDay(TerrainStruct* ter, Calendar* cal) {
    if (ter->DayNightMagic) return false;
    u8 hour = cal->hour;
    u8 oldPart = ter->partOfDay;
    if (hour < 6) ter->partOfDay = TIME_NIGHT;
    else if (hour < 9) ter->partOfDay = TIME_MORNING;
    else if (hour < 12) ter->partOfDay = TIME_MIDDAY;
    else if (hour < 18) ter->partOfDay = TIME_AFTERNOON;
    else if (hour < 21) ter->partOfDay = TIME_EVENING;
    else ter->partOfDay = TIME_NIGHT;
    return ter->partOfDay != oldPart;
}

// Roll for new weather (done when the part of the day changes).
void World::SetWeather(TerrainStruct* ter, Calendar* cal) {
    if (RollD(1, 100) > 75) {
        ter->windByte = WIND_CLEAR;
        ter->rainByte = PRECIP_CLEAR;
        ter->PrecipScale = 0.0f;
        ter->FogFloat = 0.0f;
        s16 chance = sSeasonPrecipChance[cal->season] + sTerrainPrecipChance[ter->terrain];
        if (chance >= (s16)RollD(1, 100)) {
            if (RollD(1, 100) < 70) {
                ter->windByte = WIND_STORM;
                ter->rainByte = PRECIP_RAIN;
                if (ter->terrain == 5) ter->rainByte = PRECIP_SNOW;
                ter->PrecipScale = RAND.GetFloatRange(sTerrainPrecipScale[ter->terrain] - 0.15f,
                                                      sTerrainPrecipScale[ter->terrain] + 0.15f);
                if (ter->PrecipScale < 0.0f) ter->PrecipScale = 0.0f;
                ter->FogFloat = RAND.GetFloatRange(0.1f, 0.35f);
            } else {
                // no rain, but fog
                ter->windByte = WIND_FOG;
                ter->rainByte = PRECIP_CLEAR;
                ter->PrecipScale = 0.0f;
                ter->FogFloat = RAND.GetFloatRange(0.1f, 0.75f);
            }
        }
        ter->ThunderFloat = 0.0f;
        if (ter->rainByte == PRECIP_RAIN) {
            ter->ThunderFloat = RAND.GetFloat0To1() * ter->PrecipScale;
        }
    }
}

// The clock moved: update the moon, the part of the day, the weather, the wind and the time flags.
void World::SeveralTimeFuncs(TerrainStruct* ter) {
    Calendar cal;
    STACK_PAD(cal);
    GetCalendarDate(ter, &cal);
    set_moonPhase(ter, &cal);
    if (UpdateTimeOfDay(ter, &cal)) SetWeather(ter, &cal);
    ChangeWind(ter, &ter->windVelocity, 0.05f, 0.05f);
    SetFlagArray_on_Time(ter->partOfDay, cal.day, cal.week, cal.season);
    set_weather_flags(ter->rainByte);
    terrainStruct_floats(ter);
}

// Keep the clock inside one year.
void World::cap_ingame_time(TerrainStruct* ter) {
    if (ter->InGameTime >= YEAR) ter->InGameTime -= YEAR;
}

// Let 10 seconds pass.
void World::Lapse10Seconds(TerrainStruct* ter) {
    ter->InGameTime += SECONDS(10);
    cap_ingame_time(ter);
    SeveralTimeFuncs(ter);
}

// Let `ticks` ticks pass (each tick is daySpeed 1/60 seconds).
void World::IncGameTime(TerrainStruct* ter, s32 ticks) {
    ter->InGameTime += ticks * ter->daySpeed;
    cap_ingame_time(ter);
    SeveralTimeFuncs(ter);
}

// Let 8 hours pass.
void World::Lapse8Hours(TerrainStruct* ter) {
    ter->InGameTime += HOURS(8);
    cap_ingame_time(ter);
    SeveralTimeFuncs(ter);
}

// Add to the total time played.
void World::AddPlayTime(TerrainStruct* ter, s32 time) {
    ter->PlayTime += time;
}

// Return the clock.
u32 World::GetTime(TerrainStruct* ter) {
    return ter->InGameTime;
}

// Set the clock.
void World::SetTime(TerrainStruct* ter, u32 time) {
    ter->InGameTime = time;
}

// Return the season (0-5; each lasts 8 weeks).
u8 World::GetSeason(TerrainStruct* ter) {
    return ter->InGameTime / SEASONS(1);
}

// Return the week of the season.
u8 World::GetWeek(TerrainStruct* ter) {
    return (ter->InGameTime % SEASONS(1)) / DAYS(7);
}

// Return the day of the week.
u8 World::GetDay(TerrainStruct* ter) {
    return (ter->InGameTime % DAYS(7)) / DAYS(1);
}

// Return the hour of the day.
u8 World::GetHour(TerrainStruct* ter) {
    return (ter->InGameTime % DAYS(1)) / HOURS(1);
}

// Return the minute of the hour.
u8 World::GetMinute(TerrainStruct* ter) {
    return (ter->InGameTime % HOURS(1)) / MINUTES(1);
}

// Return the second of the minute.
u8 World::GetSecond(TerrainStruct* ter) {
    return (ter->InGameTime % MINUTES(1)) / SECONDS(1);
}

// Return the time of day as 0.0 (midnight) to 1.0, with the spell shift added.
float World::get_timeofDay_float(TerrainStruct* ter) {
    float time = (float)(ter->InGameTime % DAYS(1)) / (float)DAYS(1) + ter->TimeOfDayFloat;
    while (time < 0.0f) time += 1.0;
    while (time >= 1.0f) time -= 1.0;
    return time;
}

// Slide the spell shift of the time of day towards its target.
void World::terrainStruct_floats(TerrainStruct* ter) {
    float delta = gGlobals.delta;
    if (ter->spellVisValB != 0.0f) {
        float distance = ABS(ter->spellVisValA - ter->TimeOfDayFloat);
        if (ABS(ter->spellVisValB * delta) < distance) {
            ter->TimeOfDayFloat += ter->spellVisValB * delta;
            return;
        }
        ter->TimeOfDayFloat = ter->spellVisValA;
        ter->spellVisValB = 0.0f;
    }
}

// Start shifting the time of day towards `target` (0-1) over `duration`.
// mode 0: straight there; 1: forwards; 2: backwards.
void World::spellvisuals_1(TerrainStruct* ter, float target, float duration, u16 mode) {
    // the time of day without the current shift
    float shift = ter->TimeOfDayFloat;
    ter->TimeOfDayFloat = 0.0f;
    float time = get_timeofDay_float(ter);
    ter->TimeOfDayFloat = shift;
    if (mode == 0) {
        ter->spellVisValA = ABS(target) - time;
        ter->spellVisValB = (ter->spellVisValA - ter->TimeOfDayFloat) / duration;
        return;
    }
    // forwards: keep the shift inside 0-1 (backwards: then one day back)
    ter->spellVisValA = ABS(target) - time;
    while (ter->spellVisValA < 0.0f) ter->spellVisValA += 1.0;
    while (ter->spellVisValA >= 1.0f) ter->spellVisValA -= 1.0;
    if (mode == 2) ter->spellVisValA -= 1.0;
    ter->spellVisValB = (ter->spellVisValA - ter->TimeOfDayFloat) / duration;
}

// Start shifting the time of day back to normal over `duration`.
void World::spellvisuals_2(TerrainStruct* ter, float duration) {
    if (duration <= 0.0f) duration = 1.0f;
    ter->spellVisValA = 0.0f;
    ter->spellVisValB = (0.0f - ter->TimeOfDayFloat) / duration;
}
