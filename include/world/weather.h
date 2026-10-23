// Weather (rain, snow, fog).
// Code: src/world/Weather.cpp

#pragma once

#include "engine/particle.h"

struct WeatherStruct {
    s16 rainShortA; // the precipitation wanted now (PRECIPITATION)
    s16 rainShortB; // the precipitation shown (follows rainShortA once timer is 0)
    float timer;
    u32 unused8;   // (no code reads or writes it)
    float fogTime;
    u16 skyBgdat;
    ParticleEmmiter *rainParticles;
    Borg12Header *Sfx;
    s32 sfxID;
    u8 sfxIndex;
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Weather {
    static void Init(WeatherStruct* W);
    static void Free(WeatherStruct* W);
    static void AlignParticle(Particle_s *part, vec3f *pos, vec3f *normal);
    static void PrecipParticleFuncC(ParticleHeadStruct *head, ParticleEmmiter *emmi, Particle_s *part);
    static void RainParticleFunc(ParticleHeadStruct *head, ParticleEmmiter *emmi);
    static void PrecipParticleFuncB(ParticleHeadStruct *head, ParticleEmmiter *emmi);
    static ParticleEmmiter * AllocPrecipParticles(vec3f *aim, vec3f *vel, vec4f *col, s16 dropTexture, s16 splashTexture, ParticleFuncB splashFunc);
    static void RemoveSFX(WeatherStruct *W);
    static void ProcessWeather(WeatherStruct *W ,s16 delta);
    
};