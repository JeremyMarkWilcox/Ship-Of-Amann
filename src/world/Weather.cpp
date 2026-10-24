// =============================================================================
// World: weather effects (rain, snow, fog and the rain sound)
//
// The weather itself is rolled by World:: (src/world/Terrain.cpp) and stored
// in the TerrainStruct. This file shows it: once per frame ProcessWeather
// fades the weather in or out (timer goes 0 -> PrecipScale), makes the rain
// or snow particles follow the camera and the wind, plays the rain sound
// and fades the fog towards the wanted amount.
// Rain and snow use two particle emitters: the falling drops, and a "splash"
// emitter whose particles are placed where a drop hits the ground.
//
// Used by: the zone engine (ZoneEngine: init, free, and once per frame).
//
// ROM: 0x1EB40-0x1F9A0 (Rev 1); yaml name "weather"
// BUILD: weather 1eb40
//
// All 9 functions match. Notes: the game reloads W->rainParticles after every
// store into a vector (see mathN64.h); Rev 1's unknown-precipitation case
// calls the crash screen without text.
// =============================================================================

#include "globals.h"
#include "world/weather.h"
#include "world/world.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "engine/crash.h"
#include "borg/freeQueue.h"
#include "lib/stringN64.h"

// Set when ProcessWeather changed the sky for rain or snow, so it can change it back.
// (Defined with the other data globals; see src/pending_globals/.)
s16 ProcessWeatherFlag;  // PORT: was extern (N64 data block). TODO(A3): initial values from ROM 0xDBB20

// Clear the weather state.
void Weather::Init(WeatherStruct* W) {
    CLEAR(W);
}

// Free the weather state (stop the rain sound).
void Weather::Free(WeatherStruct* W) {
    RemoveSFX(W);
}

// Turn a particle into a splash lying on the ground at `pos`, facing `normal`.
void Weather::AlignParticle(Particle_s* part, vec3f* pos, vec3f* normal) {
    vec3f lift = *normal;
    STACK_PAD(lift);
    Vec3Scale(&lift, 0.05f);
    Particle::SetFlag(part, PARTICLE_0004);
    guAlign(&part->alignMtx, 0.0f, normal->x + 1.0E-6f, normal->y, normal->z);
    Vec3Copy(pos, &part->pos);
    Vec3Sum(&part->pos, &part->pos, &lift);
    Vec2Scale(&part->scale, 3.0f);
    Vec4Copy(&part->colorA, &part->colorB);
    Vec4Scale(&part->colorB, -(1.0f / 120));
    part->lifespan = 120;
}

// Each frame for a falling drop: once it stops getting closer to where it will
// land, look for the ground under it and leave a splash there.
void Weather::PrecipParticleFuncC(ParticleHeadStruct* head, ParticleEmmiter* emmi, Particle_s* part) {
    vec3f above;
    STACK_PAD(above);
    vec3f below;
    STACK_PAD(below);
    vec3f dist;
    STACK_PAD(dist);
    vec3f normal;
    STACK_PAD(normal);

    Vec3Sub(&dist, &part->pos, (vec3f*)&part->precipPos);
    float distSQ = SQ(dist.x) + SQ(dist.y) + SQ(dist.z);
    if (distSQ < part->precipPos.w) {
        part->precipPos.w = distSQ;
    } else {
        above = below = part->pos;
        below.y -= 5.0f;
        above.y += 5.0f;
        if (CheckCollision(gGlobals.gameVars.borg9DatPointer, &above, &below, 0.1f, &dist, &normal, 1)
            && Particle::MoveParticleToEmitter(head, emmi->link, part)) {
            AlignParticle(part, &dist, &normal);
        }
    }
}

// Splash emitter: put a splash on the ground at a random spot near the camera.
void Weather::RainParticleFunc(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    vec3f above;
    STACK_PAD(above);
    vec3f below;
    STACK_PAD(below);
    vec2f offset;
    STACK_PAD(offset);
    vec3f pos;
    STACK_PAD(pos);
    vec3f normal;
    STACK_PAD(normal);

    ParticleEmmiter* drops = emmi->link;
    vec3f* center = (vec3f*)drops->object;
    RAND.GetVec2(&offset, RAND.GetFloatRange(0.01f, drops->randVec.x * 0.5f));
    above.x = center->x + drops->vel.x + offset.x;
    above.y = center->y + drops->vel.y;
    above.z = center->z + drops->vel.z + offset.y;
    below = above;
    above.y += 50.0f;
    below.y -= 50.0f;
    if (CheckCollision(gGlobals.gameVars.borg9DatPointer, &above, &below, 0.1f, &pos, &normal, 0)) {
        Particle_s* p = Particle::AddParticle(head, emmi, 120);
        Particle::SetScale(p, 0.25f, 0.25f);
        Vec4Copy(&drops->colvec4, &p->colorA);
        Particle::SetFlag(p, PARTICLE_0200);
        Vec4Copy(&p->colorA, &p->colorB);
        Vec4Scale(&p->colorB, -0.75 / (float)drops->partLifespan);
        AlignParticle(p, &pos, &normal);
    }
}

// Drop emitter: start a new drop at a random spot near the camera and work out
// where it will land.
void Weather::PrecipParticleFuncB(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    vec3f fall;
    STACK_PAD(fall);
    vec3f landing;
    STACK_PAD(landing);
    vec2f offset;
    STACK_PAD(offset);

    s16 lifespan = emmi->partLifespan;
    vec3f* center = (vec3f*)emmi->object;
    Particle_s* p = Particle::AddParticle(head, emmi, lifespan);
    Particle::SetScale(p, 0.25f, 0.25f);
    RAND.GetVec2(&offset, RAND.GetFloatRange(0.01f, emmi->randVec.x));
    Particle::SetPos(p, center->x + emmi->vel.x + offset.x, center->y + emmi->vel.y,
                     center->z + emmi->vel.z + offset.y);
    // where the drop is at the end of its life (colorB holds its movement per frame)
    Vec3Copy((vec3f*)&emmi->particles->colorB, &fall);
    Vec3Scale(&fall, (float)lifespan);
    Vec3Sum(&fall, &fall, &p->pos);
    if (CheckCollision(gGlobals.gameVars.borg9DatPointer, &p->pos, &fall, 0.1f, &landing, NULL, 1)) {
        Vec4Set(&p->precipPos, landing.x, landing.y, landing.z, 100000.0f);
    } else {
        Vec4Set(&p->precipPos, 0.0f, -1000.0f, 0.0f, 100000.0f);
    }
    Vec4Copy(&emmi->colvec4, &p->colorA);
    Particle::SetFlag(p, PARTICLE_0200);
    Vec4Copy(&p->colorA, &p->colorB);
    Vec4Scale(&p->colorB, -0.75 / (float)lifespan);
}

// Make the two emitters for rain or snow (drops around `aim`, and splashes);
// returns the drop emitter, or NULL.
ParticleEmmiter* Weather::AllocPrecipParticles(vec3f* aim, vec3f* vel, vec4f* col, s16 dropTexture,
                                               s16 splashTexture, ParticleFuncB splashFunc) {
    ParticleEmmiter* splashes = Particle::AllocParticleEmitter(&gGlobals.gameVars.particleHead, 60,
                                                               splashTexture, 0, NULL, splashFunc,
                                                               NULL, NULL, NULL);
    if (splashes == NULL) return NULL;
    Particle::SetColorB(splashes->particles, -(1.0f / 120), -(1.0f / 120), -(1.0f / 120), 0.0f);
    Particle::SetFlag(splashes->particles, PARTICLE_0400);
    ParticleEmmiter* drops = Particle::AllocParticleEmitter(&gGlobals.gameVars.particleHead, 60,
                                                            dropTexture, 0, NULL, PrecipParticleFuncB,
                                                            PrecipParticleFuncC, aim, splashes);
    if (drops == NULL) {
        Particle::ResetEmmiter(&gGlobals.gameVars.particleHead, splashes);
        return NULL;
    }
    splashes->link = drops;
    Vec4Copy(col, &drops->colvec4);
    Vec3Copy(vel, &drops->vel);
    Particle::SetFlag(drops->particles, PARTICLE_0080);
    return drops;
}

// Stop and free the rain sound.
void Weather::RemoveSFX(WeatherStruct* W) {
    if (W->Sfx) {
        DCM::Remove(W->sfxIndex, W->sfxID);
        FREEQB12(W->Sfx);
    }
}

// Once per frame: fade the weather in and out, move the rain or snow with the
// camera and the wind, play the rain sound and fade the fog.
void Weather::ProcessWeather(WeatherStruct* W, s16 delta) {
    s16 dropTexture = 0;
    s16 splashTexture = 0;
    u8 noWeather = gGlobals.sky.Type == SkyType4;  // no weather with this sky

    u8 precip = TerrainPointer->rainByte;
    W->rainShortA = precip;
    if (W->rainShortB != precip) W->rainParticles = NULL;
    // the old weather has faded out: switch to the new one
    if (W->timer <= 0.0f) {
        W->rainShortB = W->rainShortA;
        RemoveSFX(W);
    }
    if (W->rainShortA == PRECIP_CLEAR && ProcessWeatherFlag) {
        ProcessWeatherFlag = false;
        Sky::SetBackgroundType(gGlobals.sky.Type, gGlobals.gameVars.weather.skyBgdat, 600.0f);
    }

    // start the rain or snow particles
    if (W->rainShortB == W->rainShortA && W->rainShortB != PRECIP_CLEAR && W->rainParticles == NULL
        && !noWeather) {
        ParticleFuncB splashFunc = NULL;
        ProcessWeatherFlag = true;
        vec3f precipVel;
        STACK_PAD(precipVel);
        precipVel.x = 0.0f;
        precipVel.y = 7.0f;
        precipVel.z = 0.0f;
        vec4f precipCol;
        STACK_PAD(precipCol);
        switch (W->rainShortB) {
            default:  // (written first: the ROM has this block before the others)
                CRASH("weather.cpp::ProcessWeather", "Unknown Precipitation Type");
                break;
            case PRECIP_RAIN:
                Sky::SetBackgroundType(gGlobals.sky.Type, 2, 600.0f);
                dropTexture = 4;
                splashTexture = 16;
                splashFunc = RainParticleFunc;
                precipCol.x = 140.0f / 256;
                precipCol.y = 190.0f / 256;
                precipCol.z = 210.0f / 256;
                precipCol.w = 0.8f;
                break;
            case PRECIP_SNOW:
                Sky::SetBackgroundType(gGlobals.sky.Type, 2, 600.0f);
                dropTexture = 0;
                splashTexture = 0;
                precipCol.x = precipCol.y = precipCol.z = precipCol.w = 1.0f;
                break;
        }
        W->rainParticles = AllocPrecipParticles(&gCamera.aim, &precipVel, &precipCol, dropTexture,
                                                splashTexture, splashFunc);
    }

    // move the particles with the camera and the wind
    if (W->rainParticles != NULL) {
        W->rainParticles->randVec.x = 20.0f;
        W->rainParticles->vel.x = gCamera.rotationXZ.x * 5.0f;
        W->rainParticles->vel.z = gCamera.rotationXZ.y * 5.0f;
        W->rainParticles->vel.y = 7.0f - (W->timer - 2.0f);
        W->rainParticles->particles->colorB.x = TerrainPointer->windVelocity.x;
        W->rainParticles->particles->colorB.y = TerrainPointer->windVelocity.y;
        W->rainParticles->particles->colorB.z = TerrainPointer->windVelocity.z;
        switch (W->rainShortB) {
            case PRECIP_RAIN: {
                // rain falls faster, more drops when stronger
                W->rainParticles->particles->colorB.y += -0.075;
                s32 count = 6.0f - W->timer * 4.0f;
                W->rainParticles->partLifespan = 240;
                W->rainParticles->count = count;
                if (W->rainParticles->link) W->rainParticles->link->count = count - 2;
                break;
            }
            case PRECIP_SNOW:
                // snow falls slower, and lives longer when weaker
                W->rainParticles->count = 6.0f - W->timer * 7.0f;
                W->rainParticles->particles->colorB.y -= W->timer * 0.02 + 0.03;
                W->rainParticles->partLifespan = 360.0f - W->timer * 60.0f;
                break;
        }
    }

    // fade the old weather out, or the new one in (up to its strength)
    if (W->rainShortB != W->rainShortA) {
        W->timer -= (float)delta * (1.0 / 300);
        FLOOR(W->timer, 0.0f);
    } else if (W->rainShortB != PRECIP_CLEAR) {
        if (W->rainParticles) {
            W->rainParticles->lifespan = 300;
            if (W->rainParticles->link) W->rainParticles->link->lifespan = 300;
        }
        if (W->timer < TerrainPointer->PrecipScale) W->timer += (float)delta * (1.0 / 300);
        else W->timer = TerrainPointer->PrecipScale;
        CIEL(W->timer, 1.0f);
    }

    // the rain sound: louder with stronger rain
    if (!noWeather && W->Sfx == NULL && W->rainShortB == PRECIP_RAIN) {
        W->Sfx = loadBorg12(BORG12_RainAmbient);
        DCM::Add(&W->sfxIndex, &W->sfxID, &W->Sfx->dat->sub, 0, 0x80, 1, -1, 0);
    }
    if (W->Sfx != NULL && !noWeather) {
        u16 volume = W->timer * 1.5 * 255.0;
        if (volume > 255) volume = 255;
        DCM::Start(W->sfxIndex, W->sfxID, volume * gGlobals.VolSFX);
    }

    // fade the fog towards the wanted amount
    float fogDiff = W->fogTime - TerrainPointer->FogFloat;
    IABS(fogDiff);
    if (fogDiff < 0.01) W->fogTime = TerrainPointer->FogFloat;
    else if (W->fogTime < TerrainPointer->FogFloat) W->fogTime += (float)delta * (1.0 / 900);
    else W->fogTime -= (float)delta * (1.0 / 900);

    // no weather with this sky: remove everything
    if (noWeather) {
        if (W->rainParticles) {
            if (W->rainParticles->link) {
                Particle::ResetEmmiter(&gGlobals.gameVars.particleHead, W->rainParticles->link);
                W->rainParticles->link = NULL;
            }
            Particle::ResetEmmiter(&gGlobals.gameVars.particleHead, W->rainParticles);
            W->rainParticles = NULL;
        }
        RemoveSFX(W);
        W->fogTime = 0.0f;
    }
}
