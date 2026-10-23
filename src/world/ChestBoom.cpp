// =============================================================================
// World: chest explosions and smoke (particle effects)
//
// When a trapped chest explodes, chest_explode_particles throws sparks in all
// directions and lights up the place with a red dynamic light. The other
// effects here are an (unused) smoke column blown by the wind, and a burst
// of glowing embers with a fiery light (alloc_explosion_light). Each effect
// is a particle emitter: its first particle holds the movement for all
// particles (colorB = change per frame), the next ones the colour fades.
// (The original file name was probably ./src/chestBoom.cpp.)
//
// Used by: chests (traps), spell and combat visuals.
//
// ROM: 0x17700-0x18520 (Rev 1); yaml name "voxelObjects"
// BUILD: voxelObjects 17700
// =============================================================================

#include "globals.h"
#include "world/vobjects.h"
#include "engine/particle.h"

// Throw `count` sparks out of an exploding chest (and light it up red if `addLight`).
void chest_explode_particles(voxelObject* chest, float height, vec4f* color, s16 lifespan, s16 texture,
                             s16 count, float velLo, float velHi, float gravity, u16 addLight) {
    ParticleHeadStruct* head = &gGlobals.gameVars.particleHead;
    ParticleEmmiter* emmi = Particle::AllocParticleEmitter(head, lifespan,
                                                           texture, 0, NULL, NULL, NULL, NULL, NULL);
    if (emmi) {
        Particle::SetEmmiterHeight(emmi, height);
        // first particle: gravity for all
        Particle_s* p = emmi->particles;
        Particle::SetFlag(p, PARTICLE_0100);
        Particle::SetColorB(p, 0.0f, gravity, 0.0f, 1.0f);
        // second: the colour fades out over the lifespan
        p = Particle::AddChangerParticle(head, emmi, lifespan);
        Particle::SetFlag(p, PARTICLE_0200);
        Particle::SetColorB(p, color->x, color->y, color->z, color->w);
        Vec4Neg(&p->colorB);
        Vec4Scale(&p->colorB, Particle::OneOverLifespan(p));
        // the sparks
        for (s16 i = 0; i < count; i++) {
            p = Particle::AddParticle(head, emmi, lifespan);
            Particle::SetScale(p, 0.25f, 0.25f);
            Particle::SetPos(p, chest->header.pos.x, chest->header.pos.y, chest->header.pos.z);
            Particle::SetColorA(p, color->x, color->y, color->z, color->w);
            RAND.GetVec3(&p->vel, RAND.GetFloatRange(velLo, velHi));
        }
        Color32 red;
        STACK_PAD(red);
        Color32 none;
        STACK_PAD(none);
        red.R = 0xFF;
        red.G = 0x80;
        red.A = 0;
        red.B = 0;
        none.A = 0;
        none.B = 0;
        none.G = 0;
        none.R = 0;
        if (addLight)
            AllocDynamicLight(&gGlobals.gameVars.DynamicLights, 120, &chest->header.pos, 10.0f, 1, 4.0f, red, none);
    }
}

// (unused) Each frame of the smoke: a new puff that drifts up and with the wind.
void SmokeUnusedPartFuncB(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    vec3f* pos = &((voxelHeader*)emmi->object)->pos;
    if (emmi->flags & PARTEMMI_2000) pos = &emmi->collision.pos;
    Particle_s* p = Particle::AddParticle(head, emmi, 120);
    Particle::SetScale(p, 0.25f, 0.25f);
    Particle::SetPos(p, pos->x + emmi->vel.x, pos->y + emmi->vel.y, pos->z + emmi->vel.z);
    Particle::SetColorA(p, emmi->colvec4.x, emmi->colvec4.y, emmi->colvec4.z, emmi->colvec4.w);
    RAND.GetVec3(&p->vel, RAND.GetFloatRange(0.01f, 0.02f));
    Vec3Sum(&p->vel, &TerrainPointer->windVelocity, &p->vel);
    // the smoke rises up to maxHeight above its source
    float top = pos->y + emmi->maxHeight;
    emmi->height = (emmi->height < top) ? emmi->height : top;
}

// (unused) Start a smoke column at a map object.
void SmokeUnusedPart(voxelHeader* vox, vec3f* vel, vec4f* color, float maxHeight, s16 lifespan, s16 texture,
                     float rise) {
    ParticleEmmiter* emmi = Particle::AllocParticleEmitter(&gGlobals.gameVars.particleHead, lifespan, texture, 0,
                                                           NULL, SmokeUnusedPartFuncB, NULL, vox, NULL);
    if (emmi) {
        Particle::SetEmmiterHeight(emmi, vox->pos.y - 0.5);
        Vec4Copy(color, &emmi->colvec4);
        Vec3Copy(vel, &emmi->vel);
        Particle_s* p = emmi->particles;
        emmi->maxHeight = maxHeight;
        Particle::SetFlag(p, PARTICLE_0100);
        Particle::SetColorB(p, 0.0f, rise, 0.0f, 1.0f);
        p = Particle::AddChangerParticle(&gGlobals.gameVars.particleHead, emmi, lifespan);
        Particle::SetFlag(p, PARTICLE_0200);
        Particle::SetColorB(p, color->x, color->y, color->z, color->w);
        Vec4Scale(&p->colorB, -(1.0f / 120));
    }
}

// Each frame of an ember burst: a new ember near the source (which may be a
// moving light), with a random speed and a random fade.
void EmberBurstTick(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    vec4f fade;
    STACK_PAD(fade);
    vec2f offset;
    STACK_PAD(offset);

    Particle_s* p = Particle::AddParticle(head, emmi, emmi->partLifespan);
    Particle::SetScale(p, 0.1f, 0.1f);
    vec3f* pos = &emmi->pos;
    if (emmi->flags & PARTEMMI_2000) pos = &emmi->collision.pos;
    // the light that goes with it follows the source, until the light is gone
    voxelObject* light = (voxelObject*)emmi->object;
    if (light) {
        if (((dynaLightEntry*)light->header.ptr0x24)->active) Vec3Copy(pos, &light->header.pos);
        else emmi->object = NULL;
    }
    Vec3Copy(pos, &p->pos);
    RAND.GetVec2(&offset, RAND.GetFloat0ToX(emmi->vel.x));
    p->pos.x += offset.x;
    p->pos.z += offset.y;
    RAND.GetVec2(&offset, RAND.GetFloat0ToX(emmi->vel.z));
    Particle::SetVel(p, offset.x, RAND.GetFloat0ToX(emmi->vel.y / (float)emmi->partLifespan), offset.y);
    Vec4Copy(&emmi->colvec4, &p->colorA);
    fade.x = RAND.GetFloat0ToX(emmi->randVec.x / (float)emmi->partLifespan);
    fade.y = RAND.GetFloat0ToX(emmi->randVec.y / (float)emmi->partLifespan);
    fade.z = RAND.GetFloat0ToX(emmi->randVec.z / (float)emmi->partLifespan);
    fade.w = RAND.GetFloat0ToX(emmi->randVec.w / (float)emmi->partLifespan);
    Vec4Copy(&fade, &p->colorB);
    p->changer = p->id;
    Particle::SetFlag(p, PARTICLE_0200);
}

// Start an ember burst at `pos`; returns the emitter (or NULL).
ParticleEmmiter* StartEmberBurst(vec3f* pos, s16 lifespan, s16 texture, s16 count, s16 emberLife, float grow,
                              vec4f* colorStart, vec4f* colorEnd, vec4f* colorRandom, vec3f* vel,
                              vec3f* unused) {
    ParticleEmmiter* emmi = Particle::AllocParticleEmitter(&gGlobals.gameVars.particleHead, lifespan, texture,
                                                           count, NULL, EmberBurstTick, NULL, NULL, NULL);
    if (!emmi) return NULL;
    Vec3Copy(pos, &emmi->pos);
    Vec4Copy(colorStart, &emmi->colvec4);
    Vec4Copy(colorRandom, &emmi->randVec);
    Vec3Copy(vel, &emmi->vel);
    Particle_s* p = emmi->particles;
    emmi->partLifespan = emberLife;
    // a slight lift for all
    Particle::SetFlag(p, PARTICLE_0100);
    Particle::SetColorB(p, 0.0f, 6e-05f, 0.0f, 1.0f);
    // they grow
    p = Particle::AddChangerParticle(&gGlobals.gameVars.particleHead, emmi, lifespan);
    Particle::SetFlag(p, PARTICLE_0400);
    float life = emberLife;
    float scale = grow / life;
    Particle::SetColorB(p, scale, scale, scale, 0.0f);
    // and change colour from colorStart to colorEnd
    p = Particle::AddChangerParticle(&gGlobals.gameVars.particleHead, emmi, lifespan);
    Particle::SetFlag(p, PARTICLE_0200);
    scale = -1.0 / life;
    Vec4Sub(&p->colorB, colorStart, colorEnd);
    Vec4Scale(&p->colorB, scale);
    return emmi;
}

// An ember burst with a flickering red-yellow light at `pos` (drifting up if `moving`).
void alloc_explosion_light(vec3f* pos, float size, s16 lifespan, u16 moving) {
    vec4f colorStart;
    STACK_PAD(colorStart);
    vec4f colorEnd;
    STACK_PAD(colorEnd);
    vec4f colorRandom;
    STACK_PAD(colorRandom);
    vec3f unused;
    STACK_PAD(unused);
    vec3f vel;
    STACK_PAD(vel);
    Color32 lightA;
    STACK_PAD(lightA);
    Color32 lightB;
    STACK_PAD(lightB);
    vec2f drift;
    STACK_PAD(drift);

    Vec4Set(&colorStart, 1.0f, 1.0f, 0.0f, 1.0f);
    Vec4Set(&colorEnd, 0.5f, 0.0f, 0.0f, 0.0f);
    Vec4Set(&colorRandom, 0.2f, 0.1f, 0.0f, 0.0f);
    Vec3Set(&vel, 0.05f, 0.4f, 0.0025f);
    Vec3Set(&unused, 0.25f, 0.0f, 0.25f);
    ParticleEmmiter* emmi = StartEmberBurst(pos, lifespan, 2, -2, 120, size, &colorStart, &colorEnd, &colorRandom,
                                         &vel, &unused);
    if (emmi) {
        if (moving) {
            Particle::SetEmmiterFlags(emmi, PARTEMMI_2000);
            Vec3Copy(pos, &emmi->collision.pos);
            RAND.GetVec2(&drift, 0.036f);
            Vec3Set(&emmi->collision.vel, drift.x, 0.12f, drift.y);
        }
        // (set in the same order as the original)
        lightA.R = 0x60;
        lightA.A = 0;
        lightA.B = 0;
        lightA.G = 0;
        lightB.R = 0xFF;
        lightB.G = 0xFF;
        lightB.A = 0;
        lightB.B = 0;
        emmi->object = AllocDynamicLight(&gGlobals.gameVars.DynamicLights, lifespan, pos, 5.0f, 3, 0.75f,
                                         lightA, lightB);
    }
}

// (unused) A trail of 12 ember bursts going back along `dir` from `pos`.
void EmberTrail(vec3f* pos, vec2f* dir, s16 lifespan) {
    vec4f colorStart;
    STACK_PAD(colorStart);
    vec4f colorEnd;
    STACK_PAD(colorEnd);
    vec4f colorRandom;
    STACK_PAD(colorRandom);
    vec3f unused;
    STACK_PAD(unused);
    vec3f vel;
    STACK_PAD(vel);
    vec3f at;
    STACK_PAD(at);

    Vec4Set(&colorStart, 0.0f, 1.0f, 0.8f, 1.0f);
    Vec4Set(&colorEnd, 0.4f, 0.0f, 0.4f, 0.0f);
    Vec4Set(&colorRandom, 0.6f, 0.3f, 0.2f, 0.0f);
    Vec3Set(&vel, 0.5f, 1.0f, 0.0f);
    Vec3Set(&unused, 0.0f, 0.0f, 0.0f);
    Vec3Copy(pos, &at);
    for (s16 i = 0; i < 12; i++) {
        at.x = at.x - dir->x * 0.75;
        at.z = at.z - dir->y * 0.75;
        StartEmberBurst(&at, lifespan, 0, 0, 90, 1.5f, &colorStart, &colorEnd, &colorRandom, &vel, &unused);
    }
}

// (empty: only its stack frame is left in the game)
void UNK_NOOP(void* unusedA, u16 unusedB) {
    u8 unused[0x130];
}

// Move all particles by `delta` (when the map shifts under the player).
void ShiftAllParticles(ParticleHeadStruct* head, vec3f* delta) {
    WeatherStruct* weather = &gGlobals.gameVars.weather;
    for (s16 i = 0; i < ParticleEmmiMAX; i++) {
        ParticleEmmiter* emmi = &head->Emmiter[i];
        Particle_s* part = emmi->particles;
        if (emmi->lifespan > 0) {
            while (part) {
                Vec3Sum(&part->pos, &part->pos, delta);
                // rain drops also move their landing point
                if (weather->rainParticles == emmi)
                    Vec3Sum((vec3f*)&part->precipPos, (vec3f*)&part->precipPos, delta);
                if (part->next == -1) part = NULL;
                else part = head->particles + part->next;
            }
        }
    }
}
