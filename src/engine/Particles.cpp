// =============================================================================
// Engine: the particle system ("particle", struct Particle)
//
// Small textured squares (sparks, smoke, rain, splashes, magic) that fly
// around, change colour and size over time, and disappear. A "particle head"
// holds all particles, up to 16 "emitters" and the particle textures. Each
// emitter owns a chain of particles (linked through next/prev by index) and
// has three optional callbacks: A runs every frame, B spawns new particles,
// C runs for every living particle. The first particle of a chain is the
// emitter's own (hidden) particle; its colorB holds the changes applied to
// the whole chain each frame.
// Every frame ProcessAndRenderParticleHead moves, updates and draws them.
// (The original file name was ../src/Particles.cpp.)
//
// Used by: weather (rain, snow), Borg 5 scenes (model particle effects),
// spells and combat visuals, the game loop.
//
// ROM: 0xA8680-0xAAEA0 (Rev 1)
// BUILD: particle a8680
// All 46 functions match in C++.
// =============================================================================

#include "globals.h"
#include "unkStructs.h"

#define FILENAME "../src/Particles.cpp"

// The collision settings every emitter's collision sphere shares.
EnvProp gParticleEnvProps;  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
SpeedProperty gPartEmmiSpeedProp;  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
collisionTypeA gPartEmmiCollideA;  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
// The four corners of the square every particle is drawn with.
Vtx gParticleVerts[4];  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too

// Clear one particle and give it its index.
void Particle::InitParticle(Particle_s* part, s16 id) {
    CLEAR(part);
    part->id = id;
    part->changer = id;
    part->next = -1;
    part->prev = -1;
    part->scale.y = 1.0f;
    part->scale.x = 1.0f;
}

// Clear all particles and mark them all free.
void Particle::InitParticles(ParticleHeadStruct* head) {
    for (s16 i = 0; i < head->particleStructCount + 1; i++) {
        head->particleindecies[i] = i;
        InitParticle(&head->particles[i], i);
    }
    head->count1 = 0;
}

// Clear one emitter and give it its index and the shared collision settings.
void Particle::InitEmmiter(ParticleEmmiter* emmi, s16 id) {
    CLEAR(emmi);
    emmi->ID = id;
    set_collisionSphere(&emmi->collision, 0.25, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
    gParticleEnvProps.Speed = &gPartEmmiSpeedProp;
    gParticleEnvProps.colA = &gPartEmmiCollideA;
    init_collisionTypeA(&gPartEmmiCollideA);
    set_CollisionTypeB(&gPartEmmiSpeedProp);
    emmi->collision.envProps = &gParticleEnvProps;
    gPartEmmiSpeedProp.gravity.y = -0.006f;
}

// Clear all 16 emitters and mark them all free.
void Particle::InitEmmiters(ParticleHeadStruct* head) {
    for (s16 i = 0; i < ParticleEmmiMAX; i++) {
        head->emmitterIndecies[i] = i;
        InitEmmiter(&head->Emmiter[i], i);
    }
    head->count2 = 0;
}

// Load the particle textures (a Borg 1 image each; -1 = no texture).
void Particle::LoadTextures(ParticleHeadStruct* head, s16 count, s32* textures) {
    ALLOCS(head->ppTextures, count * sizeof(Borg1Header*), 167);
    head->TextureCount = count;
    for (s16 i = 0; i < count; i++) {
        if (textures[i] != -1) head->ppTextures[i] = (Borg1Header*)getBorgItem(textures[i]);
        else head->ppTextures[i] = NULL;
    }
}

// Free the particle textures.
void Particle::FreeTextures(ParticleHeadStruct* head) {
    for (s16 i = 0; i < head->TextureCount; i++) {
        if (head->ppTextures[i]) borg1_free(head->ppTextures[i]);
    }
    head->TextureCount = 0;
    FREE(head->ppTextures, 199);
}

// Set up a particle head: room for partCount particles, 16 emitters, and the textures.
void Particle::InitParticleHead(ParticleHeadStruct* head, Borg9Data* borg9, s16 partCount, s16 textCount,
                                s32* textures) {
    ALLOCS(head->Emmiter, ParticleEmmiMAX * sizeof(ParticleEmmiter), 218);
    if (partCount <= ParticleMAX) {
        head->particleStructCount = partCount;
        // one more than asked for: the last one is handed out when all others are taken
        ALLOCS(head->particles, (head->particleStructCount + 1) * sizeof(Particle_s), 223);
    } else {
        // PORT: built on PC too (the retail N64 build left these lines out; CRASH now shows the message)
        char message[152];
        sprintf(message, "Too Many Particles!!\nCall: %d - Max: %d\n", partCount, ParticleMAX);
        CRASH("InitParticleHead", message);
    }
    head->gray = 1.0f;
    InitEmmiters(head);
    InitParticles(head);
    LoadTextures(head, textCount, textures);
    head->borg9dat = borg9;
    PartRand.SetSeed(TIME_USEC);
}

// Free everything a particle head allocated.
void Particle::FreeEmmiters(ParticleHeadStruct* head) {
    HFREE(head->particles, 262);
    HFREE(head->Emmiter, 263);
    head->Emmiter = NULL;
    head->particles = NULL;
    FreeTextures(head);
}

// Apply one frame of change (scaled by delta) to a particle, or with flag
// PARTICLE_8000 to the whole chain starting there. The flag bits pick what
// changes: colorB, position, velocity, colorA (kept in 0..1) or scale (kept >= 0).
void Particle::UpdateParticle(ParticleHeadStruct* head, vec4f* change, u16 flag, s16 index, float delta) {
    while (index != -1) {
        Particle_s* part = &head->particles[index];
        index = part->next;
        if (!(flag & PARTICLE_8000)) index = -1;
        float scale = 1.0f;
        if (flag & PARTICLE_0040) scale = change->w;
        if (flag & PARTICLE_0800) {
            part->colorB.x += change->x * delta * scale;
            part->colorB.y += change->y * delta * scale;
            part->colorB.z += change->z * delta * scale;
            part->colorB.w += change->w * delta * scale;
        }
        if (part->flags & PARTICLE_4000) continue;
        if (flag & PARTICLE_0080) {
            part->pos.x += change->x * delta * scale;
            part->pos.y += change->y * delta * scale;
            part->pos.z += change->z * delta * scale;
        }
        if (flag & PARTICLE_0100) {
            part->vel.x += change->x * delta * scale;
            part->vel.y += change->y * delta * scale;
            part->vel.z += change->z * delta * scale;
        }
        if (flag & PARTICLE_0200) {
            part->colorA.x += change->x * delta * scale;
            part->colorA.y += change->y * delta * scale;
            part->colorA.z += change->z * delta * scale;
            part->colorA.w += change->w * delta * scale;
            CIEL(part->colorA.x, 1.0f);
            CIEL(part->colorA.y, 1.0f);
            CIEL(part->colorA.z, 1.0f);
            CIEL(part->colorA.w, 1.0f);
            FLOOR(part->colorA.x, 0.0f);
            FLOOR(part->colorA.y, 0.0f);
            FLOOR(part->colorA.z, 0.0f);
            FLOOR(part->colorA.w, 0.0f);
        }
        if (flag & PARTICLE_0400) {
            part->scale.x += change->x * delta * scale;
            part->scale.y += change->y * delta * scale;
            FLOOR(part->scale.x, 0.0f);
            FLOOR(part->scale.y, 0.0f);
        }
    }
}

// Move a particle by its velocity, bounce it off the emitter's floor, and
// apply its changes (its own, or its emitter's for the whole chain).
void Particle::ApplyVelocity(ParticleHeadStruct* head, ParticleEmmiter* emmi, s16 index, float delta) {
    Particle_s* part = &head->particles[index];
    part->pos.x += part->vel.x * delta;
    part->pos.y += part->vel.y * delta;
    part->pos.z += part->vel.z * delta;
    if ((emmi->flags & PARTEMMI_4000) && part->pos.y < emmi->height) {
        part->pos.y -= part->vel.y;
        part->vel.x *= 0.6;
        part->vel.y *= -0.6;
        part->vel.z *= 0.6;
    }
    if (part->flags & PARTICLE_8000)
        UpdateParticle(head, &part->colorB, part->flags, emmi->particles->id, delta);
    else if (part->changer != -1)
        UpdateParticle(head, &part->colorB, part->flags, part->changer, delta);
}

// Run every active emitter for one frame and draw its particles. It is called
// twice per frame: once for the emitters drawn with the depth buffer (zBuffer
// set) and once for those with PARTEMMI_1000 (drawn without it).
void Particle::ProcessAndRenderParticleHead(Gfx** gg, ParticleHeadStruct* head, vec3f* camera, s16 delta,
                                            u16 buffer, u16 zBuffer) {
    int started = false;
    Gfx* g = *gg;
    for (s16 i = 0; i < ParticleEmmiMAX; i++) {
        ParticleEmmiter* emmi = &head->Emmiter[i];
        if (!(emmi->flags & PARTEMMI_8000)) continue;
        if (zBuffer) {
            if (emmi->flags & PARTEMMI_1000) continue;
        } else if (!(emmi->flags & PARTEMMI_1000)) continue;
        // waiting to start
        if (emmi->lifespanemmiter > 0) {
            emmi->lifespanemmiter -= delta;
            if (emmi->lifespanemmiter < 0) emmi->lifespanemmiter = 0;
            continue;
        }
        if (!started) {
            started = true;
            g = GraphicsInit(g, head, camera, buffer);
            g = SetGeoMode(g, zBuffer, buffer);
        }
        if (emmi->lifespan >= 0) {
            if (emmi->funcA) emmi->funcA(head, emmi);
            if ((emmi->flags & PARTEMMI_2000) && head->borg9dat)
                ProcessCollisionSphere(head->borg9dat, &emmi->collision, delta);
            if (head->ppTextures[emmi->texture]) {
                g = PrepareTexture(g, head->ppTextures[emmi->texture], 0);
                g = loadTextureImage(g, head->ppTextures[emmi->texture], NULL);
            } else {
                CRASH(FILENAME, "pPH->ppTextures[pE->texture] == NULL\nParticle emitter tried to use an discarded texture!");
            }
            emmi->lifespan -= delta;
            // spawn new particles every `count` frames (count < 0: -count particles at once)
            if (emmi->funcB && emmi->lifespan > 0) {
                if (emmi->spawnTimer <= 0) {
                    emmi->spawnTimer = emmi->count;
                    if (emmi->count < 0) {
                        for (s16 j = 0; j < (emmi->count < 0 ? -emmi->count : emmi->count); j++)
                            emmi->funcB(head, emmi);
                    } else {
                        emmi->funcB(head, emmi);
                    }
                } else {
                    emmi->spawnTimer -= delta;
                }
            }
            if (emmi->particles) {
                s16 id = emmi->particles->id;
                while (id != -1) {
                    if (id < 0 || head->particleStructCount < id) {
                        // PORT: built on PC too (the retail N64 build left these lines out; CRASH now shows the message)
                        char message[64];
                        sprintf(message, "Particle ERROR: %d, %d", emmi->ID, id);
                        CRASH("ProcessAndRenderParticleHead", message);
                    }
                    Particle_s* part = &head->particles[id];
                    if (part->lifespan >= 0) {
                        part->lifespan -= delta;
                        ApplyVelocity(head, emmi, id, delta);
                        if ((part->flags & PARTICLE_0010) && part->lifespan > 0) {
                            // a new particle is shown from its second frame on
                            if (part->flags & PARTICLE_0020) UnsetFlag(part, PARTICLE_0020);
                            else RenderParticles(&g, head, part, head->ppTextures[emmi->texture], buffer);
                        }
                    }
                    id = part->next;
                    if (part->lifespan <= 0) {
                        if (part->flags & PARTICLE_0002) {
                            UnsetFlag(part, PARTICLE_0010);
                            part->lifespan = 0;
                        }
                        if (part->flags & PARTICLE_0001) FreeParticle(head, part);
                    } else if (part->id != emmi->particles->id && emmi->funcC) {
                        emmi->funcC(head, emmi, part);
                    }
                }
            } else {
                CRASH("ProcessAndRenderParticleHead", "We need a pE->pParticle!!");
            }
            if (emmi->lifespan > 0) continue;
        }
        // the emitter's time is up
        if (emmi->flags & PARTEMMI_0002) emmi->lifespan = 0;
        if (emmi->flags & PARTEMMI_0001) FreeParticleEmitter(head, emmi);
    }
    *gg = g;
}

// Add a particle to an emitter's chain, right after the emitter's own particle.
bool Particle::LinkParticle(ParticleHeadStruct* head, ParticleEmmiter* emmi, Particle_s* part) {
    if (part->id == head->particleStructCount) return true;  // the spare particle is never linked
    Particle_s* first = emmi->particles;
    if (first) {
        part->next = first->next;
        part->prev = first->id;
        first->next = part->id;
        if (part->next != -1) head->particles[part->next].prev = part->id;
        return true;
    }
    FreeParticle(head, part);
    return false;
}

// Take a particle out of its chain.
void Particle::UnlinkParticle(ParticleHeadStruct* head, Particle_s* part) {
    if (part->next != -1) head->particles[part->next].prev = part->prev;
    if (part->prev != -1) head->particles[part->prev].next = part->next;
    part->next = -1;
    part->prev = -1;
}

// Take a free particle (or the spare last one when none is free) and reset it.
Particle_s* Particle::TakeFreeParticle(ParticleHeadStruct* head, s16 lifespan) {
    Particle_s* part;
    if (head->count1 == head->particleStructCount) part = &head->particles[head->count1];
    else part = &head->particles[head->particleindecies[head->count1++]];
    InitParticle(part, part->id);
    part->flags = PARTICLE_0020 | PARTICLE_0010 | PARTICLE_0001;
    part->lifespan = lifespan;
    return part;
}

// Take a free particle and add it to an emitter.
Particle_s* Particle::AddParticle(ParticleHeadStruct* head, ParticleEmmiter* emmi, s16 lifespan) {
    Particle_s* part = TakeFreeParticle(head, lifespan);
    LinkParticle(head, emmi, part);
    return part;
}

// Take a free hidden "changer" particle (it changes the chain, like an
// emitter's own particle) and add it to an emitter.
Particle_s* Particle::AddChangerParticle(ParticleHeadStruct* head, ParticleEmmiter* emmi, s16 lifespan) {
    Particle_s* part = TakeFreeParticle(head, lifespan);
    part->flags = PARTICLE_8000 | PARTICLE_4000 | PARTICLE_0008 | PARTICLE_0002;
    LinkParticle(head, emmi, part);
    return part;
}

// Free a particle: take it out of its chain and give its index back.
void Particle::FreeParticle(ParticleHeadStruct* head, Particle_s* part) {
    UnlinkParticle(head, part);
    if (part->id != head->particleStructCount) head->particleindecies[--head->count1] = part->id;
    part->flags = 0;
    part->lifespan = 0;
}

// Move a particle to another emitter's chain.
bool Particle::MoveParticleToEmitter(ParticleHeadStruct* head, ParticleEmmiter* emmi, Particle_s* part) {
    UnlinkParticle(head, part);
    return LinkParticle(head, emmi, part);
}

// Start a new emitter with its callbacks (A: every frame, B: spawn a particle,
// C: for every particle). Returns NULL when no emitter or particle is free.
ParticleEmmiter* Particle::AllocParticleEmitter(ParticleHeadStruct* head, s16 lifespan, s16 texture, s16 count,
                                                ParticleFuncA funcA, ParticleFuncB funcB, ParticleFuncC funcC,
                                                void* object, ParticleEmmiter* link) {
    if (head->count2 >= ParticleEmmiMAX) return NULL;
    Particle_s* part = TakeFreeParticle(head, lifespan);
    if (part->id == head->particleStructCount) return NULL;  // no particle was free
    ParticleEmmiter* emmi = &head->Emmiter[head->emmitterIndecies[head->count2++]];
    InitEmmiter(emmi, emmi->ID);
    emmi->lifespan = lifespan;
    emmi->flags = PARTEMMI_8000 | PARTEMMI_0004 | PARTEMMI_0002 | PARTEMMI_0001;
    emmi->count = count;
    emmi->funcA = funcA;
    emmi->funcB = funcB;
    emmi->funcC = funcC;
    emmi->object = object;
    emmi->link = link;
    emmi->texture = texture;
    if (texture < 0 || head->TextureCount <= texture) {
        // PORT: built on PC too (the retail N64 build left these lines out; CRASH now shows the message)
        char message[160];
        sprintf(message, "Invalid Texture: %d\nRange: 0 - %d\n", texture, head->TextureCount - 1);
        CRASH("AllocParticleEmitter", message);
    }
    emmi->particles = part;
    part->flags = PARTICLE_8000 | PARTICLE_4000 | PARTICLE_0008 | PARTICLE_0002;
    return emmi;
}

// Stop an emitter and free its particles. With PARTEMMI_0004 it waits until
// only hidden particles are left.
void Particle::FreeParticleEmitter(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    s16 i;
    if (emmi->flags & PARTEMMI_0004) {
        for (i = emmi->particles->next; i != -1; i = head->particles[i].next) {
            if (!(head->particles[i].flags & PARTICLE_0008)) return;
        }
    }
    if (emmi->particles) {
        i = emmi->particles->next;
        while (i != -1) {
            s16 next = head->particles[i].next;
            FreeParticle(head, &head->particles[i]);
            i = next;
        }
        FreeParticle(head, emmi->particles);
    }
    emmi->particles = NULL;
    head->emmitterIndecies[--head->count2] = emmi->ID;
    emmi->lifespan = 0;
    emmi->flags = 0;
}

// Stop an emitter and free its particles right away.
void Particle::ResetEmmiter(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    UnsetEmmiterFlags(emmi, PARTEMMI_0004);
    FreeParticleEmitter(head, emmi);
}

// Stop every running emitter.
void Particle::ResetEmmiters(ParticleHeadStruct* head) {
    for (u16 i = 0; i < ParticleEmmiMAX; i++) {
        if (head->Emmiter[i].lifespan > 0) ResetEmmiter(head, &head->Emmiter[i]);
    }
}

// 1 / (lifespan - 1): the step that changes a value evenly over the particle's life.
float Particle::OneOverLifespan(Particle_s* part) {
    return 1.0f / (part->lifespan - 1);
}

// Set a particle's colour.
void Particle::SetColorA(Particle_s* part, float r, float g, float b, float a) {
    part->colorA.x = r;
    part->colorA.y = g;
    part->colorA.z = b;
    part->colorA.w = a;
}

// Set a particle's position.
void Particle::SetPos(Particle_s* part, float x, float y, float z) {
    part->pos.x = x;
    part->pos.y = y;
    part->pos.z = z;
}

// Set a particle's velocity.
void Particle::SetVel(Particle_s* part, float x, float y, float z) {
    part->vel.x = x;
    part->vel.y = y;
    part->vel.z = z;
}

// Set a particle's size.
void Particle::SetScale(Particle_s* part, float x, float y) {
    part->scale.x = x;
    part->scale.y = y;
}

// Set a particle's change values (colorB).
void Particle::SetColorB(Particle_s* part, float r, float g, float b, float a) {
    part->colorB.x = r;
    part->colorB.y = g;
    part->colorB.z = b;
    part->colorB.w = a;
}

// Turn on particle flags.
void Particle::SetFlag(Particle_s* part, u16 flag) {
    part->flags |= flag;
}

// Turn off particle flags.
void Particle::UnsetFlag(Particle_s* part, u16 flag) {
    part->flags &= ~flag;
}

// Turn on emitter flags.
void Particle::SetEmmiterFlags(ParticleEmmiter* emmi, u16 flag) {
    emmi->flags |= flag;
}

// Turn off emitter flags.
void Particle::UnsetEmmiterFlags(ParticleEmmiter* emmi, u16 flag) {
    emmi->flags &= ~flag;
}

// Give an emitter a floor its particles bounce off.
void Particle::SetEmmiterHeight(ParticleEmmiter* emmi, float height) {
    emmi->height = height;
    SetEmmiterFlags(emmi, PARTEMMI_4000);
}

// Remove an emitter's floor.
void Particle::UnsetEmmiterFlag4000(ParticleEmmiter* emmi) {
    UnsetEmmiterFlags(emmi, PARTEMMI_4000);
}

// Start drawing particles: make them face the camera and set the render state.
Gfx* Particle::GraphicsInit(Gfx* g, ParticleHeadStruct* head, vec3f* camera, u16 buffer) {
    guAlign(&head->alignMtx[buffer], 0.0, camera->x + NORMALIZE_MIN, camera->y, camera->z);
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_1CYCLE);
    gDPPipelineMode(g++, G_PM_NPRIMITIVE);
    gDPSetRenderMode(g++, G_RM_ZB_XLU_SURF, G_RM_ZB_XLU_SURF2);
    gDPSetCombineMode(g++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    gDPSetCombineKey(g++, G_CK_NONE);
    gDPSetColorDither(g++, G_CD_NOISE);
    gDPSetAlphaCompare(g++, G_AC_NONE);
    gDPSetAlphaDither(g++, G_AD_PATTERN);
    gDPSetTextureLOD(g++, G_TL_TILE);
    gDPSetTextureLUT(g++, G_TT_NONE);
    gDPSetTextureConvert(g++, G_TC_FILT);
    gDPSetTextureFilter(g++, G_TF_BILERP);
    gDPSetTexturePersp(g++, G_TP_PERSP);
    gDPSetTextureDetail(g++, G_TD_CLAMP);
    gSPTexture(g++, 0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON);
    return g;
}

// Set the geometry mode for particles, with or without the depth buffer.
Gfx* Particle::SetGeoMode(Gfx* g, u16 zBuffer, u8 unused) {
    gSPLoadGeometryMode(g++, 0);
    if (zBuffer) {
        gSPSetGeometryMode(g++, G_SHADING_SMOOTH | G_SHADE | G_ZBUFFER);
        gDPSetDepthSource(g++, G_ZS_PIXEL);
    } else {
        gSPSetGeometryMode(g++, G_SHADING_SMOOTH | G_SHADE);
        gDPSetDepthSource(g++, G_ZS_PRIM);
    }
    return g;
}

// Fill in one vertex (the position is stored 16 times bigger).
void SetVtx(Vtx_t* v, float x, float y, float z, u16 flag, u16 s, u16 t, u8 r, u8 g, u8 b, u8 a) {
    v->flag = flag;
    v->tc[0] = s;
    v->tc[1] = t;
    v->cn[0] = r;
    v->cn[1] = g;
    v->cn[2] = b;
    v->cn[3] = a;
    v->ob[0] = x * 16.0f;
    v->ob[1] = y * 16.0f;
    v->ob[2] = z * 16.0f;
}

// Draw one particle: a square facing the camera, with its colour and texture.
void Particle::RenderParticles(Gfx** gg, ParticleHeadStruct* head, Particle_s* part, Borg1Header* texture,
                               u16 buffer) {
    Color32 color;
    STACK_PAD(color);
    Gfx* g = *gg;
    // the four corners are filled in once
    u16* vertsNeedSet = &struct_unk_.vertsNeedSet;
    if (*vertsNeedSet) {
        *vertsNeedSet = false;
        SetVtx(&gParticleVerts[0].v, -353.55f, 353.55f, 0.0, 0, 0, 0x400, COLOR_WHITE);
        SetVtx(&gParticleVerts[1].v, 353.55f, 353.55f, 0.0, 0, 0x400, 0x400, COLOR_WHITE);
        SetVtx(&gParticleVerts[2].v, -353.55f, -353.55f, 0.0, 0, 0, 0, COLOR_WHITE);
        SetVtx(&gParticleVerts[3].v, 353.55f, -353.55f, 0.0, 0, 0x400, 0, COLOR_WHITE);
    }
    vec4f col = part->colorA;
    STACK_PAD(col);
    if (head->gray < 1.0f) Vec4Scale(&col, head->gray);
    color.R = col.x * 255.0f;
    color.G = col.y * 255.0f;
    color.B = col.z * 255.0f;
    color.A = col.w * 255.0f;
    guScale(&part->scaleMtx[buffer], part->scale.x * 0.001, part->scale.y * 0.001, 0.0);
    guTranslate(&part->translateMtx[buffer], part->pos.x * 16.0f, part->pos.y * 16.0f, part->pos.z * 16.0f);
    gSPMatrix(g++, &part->translateMtx[buffer], G_MTX_LOAD | G_MTX_NOPUSH);
    // face the camera (or keep the particle's own direction)
    if (part->flags & PARTICLE_0004) {
        gSPMatrix(g++, &part->alignMtx, G_MTX_MUL | G_MTX_NOPUSH);
    } else {
        gSPMatrix(g++, &head->alignMtx[buffer], G_MTX_MUL | G_MTX_NOPUSH);
    }
    gSPMatrix(g++, &part->scaleMtx[buffer], G_MTX_MUL | G_MTX_NOPUSH);
    // the texture size in 10.5 fixed point, for the corners' texture coordinates
    u32 width;
    u32 height;
    if (texture) {
        width = texture->dat->Width << 5;
        height = texture->dat->Height << 5;
    } else {
        CRASH(FILENAME, "Particle without texture!");
        width = 0;
        height = 0;
    }
    gSPVertex(g++, gParticleVerts, 4, 0);
    gSPModifyVertex(g++, 0, G_MWO_POINT_RGBA, *(u32*)&color);  // the colour as one RGBA word
    gSPModifyVertex(g++, 0, G_MWO_POINT_ST, height);
    gSPModifyVertex(g++, 1, G_MWO_POINT_RGBA, *(u32*)&color);  // the colour as one RGBA word
    gSPModifyVertex(g++, 1, G_MWO_POINT_ST, (width << 16) | height);
    gSPModifyVertex(g++, 2, G_MWO_POINT_RGBA, *(u32*)&color);  // the colour as one RGBA word
    gSPModifyVertex(g++, 2, G_MWO_POINT_ST, 0);
    gSPModifyVertex(g++, 3, G_MWO_POINT_RGBA, *(u32*)&color);  // the colour as one RGBA word
    gSPModifyVertex(g++, 3, G_MWO_POINT_ST, width << 16);
    gSP2Triangles(g++, 0, 1, 2, 0, 2, 1, 3, 0);
    *gg = g;
}

// Get a scene's locator scene: 0 = the scene itself, 1 or 2 = one of its two
// linked scenes (e.g. the model a weapon is held by).
SceneData* GetLocatorScene(SceneData* scene, u16 which) {
    SceneData* found = NULL;
    switch (which) {
        case 0:
            found = scene;
            break;
        case 1:
            found = scene->locatorScene1;
            break;
        case 2:
            found = scene->locatorScene2;
            break;
        default: {
            // PORT: built on PC too (the retail N64 build left these lines out; CRASH now shows the message)
            char message[128];
            sprintf(message, "GetLocatorScene:\nInvalid locatorScene: %d", which);
            CRASH(FILENAME, message);
        }
    }
    if (found == NULL) {
        // PORT: built on PC too (the retail N64 build left these lines out; CRASH now shows the message)
        char message[144];
        sprintf(message, "GetLocatorScene:\npRet == NULL locatorScene: %d", which);
        CRASH(FILENAME, message);
    }
    return found;
}

// A Borg 5 particle's locator number: bits 7-8 pick the scene (see
// GetLocatorScene), bits 0-2 the locator in it.
#define LOCATOR_SCENE(locator) (((locator) & 0x180) >> 7)
#define LOCATOR_INDEX(locator) ((locator) & 7)

// Callback A of a Borg 5 (model) particle emitter: follow the model's
// locators for the start point, the direction and the target point.
void BorgParticleEmitterCallback(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    SceneData* scene = emmi->sceneDat;
    Borg5_particle* dat = (Borg5_particle*)emmi->object;
    if (scene == NULL) CRASH("BorgParticleEmitterCallback", "No Scene attached to emmiter!");
    SceneData* locScene = GetLocatorScene(scene, LOCATOR_SCENE(dat->locator0));
    u32 locator = LOCATOR_INDEX(dat->locator0);
    if (!Scene::SceneGetLocatorPos(locScene, &dat->pos, locator)) {
        // the locator is gone: stop the emitter
        Vec3Set(&dat->pos, 0.0, 0.0, 0.0);
        Vec3Set(&dat->norm, 0.0, 1.0f, 0.0);
        Vec3Set(&dat->pos2, 1.0f, 1.0f, 1.0f);
        emmi->lifespan = 0;
    } else {
        if (dat->flagE & B5PART_0010) Scene::SceneGetLocatorNorm(locScene, &dat->norm, locator);
        if (dat->flagE & B5PART_2000) {
            Scene::SceneGetLocatorPos(GetLocatorScene(scene, LOCATOR_SCENE(dat->locator1)), &dat->pos2,
                                      LOCATOR_INDEX(dat->locator1));
        }
    }
}

// Callback B of a Borg 5 particle emitter: spawn one particle with random
// position, velocity, size and colour inside the ranges the model data gives.
void BorgParticleEmitterB(ParticleHeadStruct* head, ParticleEmmiter* emmi) {
    vec3f offset;
    STACK_PAD(offset);
    vec4f endColor;
    STACK_PAD(endColor);
    Borg5_particle* dat = (Borg5_particle*)emmi->object;
    Particle_s* part = Particle::AddParticle(head, emmi, dat->partLifespan2);
    if (dat->flagE & B5PART_0008) PartRand.GetVec3(&offset, dat->randRangeA);
    else PartRand.GetVec3(&offset, PartRand.GetFloatRange(0, dat->randRangeA));
    if (dat->flagE & B5PART_0200) Vec3Sum(&part->pos, &emmi->collision.pos, &offset);
    else Vec3Sum(&part->pos, &dat->pos, &offset);
    PartRand.GetVec3(&part->vel, dat->randRangeC);
    offset.x = dat->norm.x * dat->speed;
    offset.y = dat->norm.y * dat->speed;
    offset.z = dat->norm.z * dat->speed;
    Vec3Sum(&part->vel, &part->vel, &offset);
    Vec3Scale(&part->vel, 0.006f);
    float scale = PartRand.GetFloatRange(dat->scaleRangeLo, dat->scaleRangeHi);
    Particle::SetScale(part, scale, scale);
    part->colorA.x = PartRand.GetFloatRange((float)dat->colRandLo.R / 255.0, (float)dat->colRandHi.R / 255.0);
    part->colorA.y = PartRand.GetFloatRange((float)dat->colRandLo.G / 255.0, (float)dat->colRandHi.G / 255.0);
    part->colorA.z = PartRand.GetFloatRange((float)dat->colRandLo.B / 255.0, (float)dat->colRandHi.B / 255.0);
    part->colorA.w = PartRand.GetFloatRange((float)dat->colRandLo.A / 255.0, (float)dat->colRandHi.A / 255.0);
    if (dat->flagE & B5PART_2000) {
        // also fly toward the target point over the particle's life
        if (dat->flagE & B5PART_0004) PartRand.GetVec3(&offset, dat->randRangeB);
        else PartRand.GetVec3(&offset, PartRand.GetFloatRange(0, dat->randRangeB));
        Vec3Sum(&offset, &offset, &dat->pos2);
        Vec3Sub(&offset, &offset, &part->pos);
        Vec3Scale(&offset, 1.0 / (float)part->lifespan);
        Vec3Sum(&part->vel, &part->vel, &offset);
    }
    if (dat->flagE & B5PART_4000) {
        // fade to the blend colour over the particle's life
        endColor.x = (float)dat->colBlend.R / 255.0;
        endColor.y = (float)dat->colBlend.G / 255.0;
        endColor.z = (float)dat->colBlend.B / 255.0;
        endColor.w = (float)dat->colBlend.A / 255.0;
        Vec4Sub(&part->colorB, &endColor, &part->colorA);
        Vec4Scale(&part->colorB, 1.0 / (float)part->lifespan);
        part->changer = part->id;
        Particle::SetFlag(part, PARTICLE_0200);
    }
}

// Start a particle emitter for a Borg 5 model's particle data, with up to
// three hidden "changer" particles (colour changes, speed changes, growth).
// (Each failure exit is written out in its own block: with one shared `goto`
// label GCC kept 0.006f in a register, where the ROM loads it again.)
ParticleEmmiter* Particle::AllocBorg5Particle(ParticleHeadStruct* head, SceneData* scene, Borg5_particle* dat) {
    if (dat->partLifespan < 1) return NULL;
    if (dat->partLifespan2 < 1) return NULL;
    ParticleEmmiter* emmi = Particle::AllocParticleEmitter(head, dat->partLifespan, dat->texture, dat->spawnEvery,
                                                 BorgParticleEmitterCallback, NULL, NULL, dat, NULL);
    if (emmi == NULL) return NULL;
    emmi->sceneDat = scene;
    if (dat->spawnEvery) emmi->funcB = BorgParticleEmitterB;
    emmi->lifespanemmiter = dat->emmiLifespan;
    if (dat->flagE & B5PART_0001) Particle::SetEmmiterHeight(emmi, 0.0);
    Particle_s* part = emmi->particles;
    Particle::SetFlag(part, PARTICLE_0100 | PARTICLE_0040);
    Particle::SetColorB(part, dat->colVA.x, dat->colVA.y, dat->colVA.z, dat->colVA.w);
    Vec3Scale((vec3f*)&part->colorB, 0.006f);
    if (dat->flagE & B5PART_1000) {
        part = Particle::AddParticle(head, emmi, dat->partLifespan);
        if (part == NULL) {
            Particle::FreeParticleEmitter(head, emmi);
            return NULL;
        }
        Particle::SetFlag(part, PARTICLE_0800);
        Particle::UnsetFlag(part, PARTICLE_0010);
        part->changer = emmi->particles->id;
        Particle::SetColorB(part, dat->colVB.x, dat->colVB.y, dat->colVB.z, dat->colVB.w);
        Vec3Scale((vec3f*)&part->colorB, 0.006f);
    }
    if (dat->flagE & B5PART_0800) {
        part = Particle::AddChangerParticle(head, emmi, dat->partLifespan);
        if (part == NULL) {
            Particle::FreeParticleEmitter(head, emmi);
            return NULL;
        }
        u16 changer = part->id;
        Particle::SetFlag(part, PARTICLE_0100 | PARTICLE_0040);
        Particle::SetColorB(part, dat->colVC.x, dat->colVC.y, dat->colVC.z, dat->colVC.w);
        Vec3Scale((vec3f*)&part->colorB, 0.006f);
        if (dat->flagE & B5PART_0400) {
            part = Particle::AddParticle(head, emmi, dat->partLifespan);
            if (part == NULL) {
            Particle::FreeParticleEmitter(head, emmi);
            return NULL;
        }
            Particle::SetFlag(part, PARTICLE_0800);
            Particle::UnsetFlag(part, PARTICLE_0010);
            part->changer = changer;
            Particle::SetColorB(part, dat->colVD.x, dat->colVD.y, dat->colVD.z, dat->colVD.w);
            Vec3Scale((vec3f*)&part->colorB, 0.006f);
        }
    }
    if (dat->flagE & B5PART_8000) {
        part = Particle::AddChangerParticle(head, emmi, dat->partLifespan);
        if (part == NULL) {
            Particle::FreeParticleEmitter(head, emmi);
            return NULL;
        }
        Particle::SetFlag(part, PARTICLE_0400);
        float growth = (dat->scaleValC - dat->scaleRangeLo) / (float)dat->partLifespan2;
        Particle::SetColorB(part, growth, growth, growth, 0.0);
    }
    if (dat->flagE & B5PART_0200) {
        // the emitter itself moves from pos toward pos2
        Particle::SetEmmiterFlags(emmi, PARTEMMI_2000);
        Vec3Copy(&dat->pos, &emmi->collision.pos);
        vec3f* vel = &emmi->collision.vel;
        Vec3Sub(vel, &dat->pos, &dat->pos2);
        Vec3Normalize(vel);
        Vec3Scale(vel, dat->emmiSpeed * 0.006);
    }
    BorgParticleEmitterCallback(head, emmi);
    for (u16 i = 0; i < dat->count; i++) {
        BorgParticleEmitterB(head, emmi);
    }
    return emmi;
}

// Stop every emitter that belongs to a scene.
void Particle::UnsetSceneEmmiter(ParticleHeadStruct* head, SceneData* scene) {
    if (head && scene && head->Emmiter) {
        for (u16 i = 0; i < ParticleEmmiMAX; i++) {
            ParticleEmmiter* emmi = &head->Emmiter[i];
            SceneData* owner = emmi->sceneDat;
            if ((emmi->flags & PARTEMMI_8000) && scene == owner) ResetEmmiter(head, emmi);
        }
    }
}

// Does a scene have a running emitter?
bool Particle::SceneHasEmmiter(ParticleHeadStruct* head, SceneData* scene) {
    if (!head || !scene) return false;
    if (!head->Emmiter) return false;
    for (u16 i = 0; i < ParticleEmmiMAX; i++) {
        ParticleEmmiter* emmi = head->Emmiter + i;
        SceneData* owner = emmi->sceneDat;
        if ((emmi->flags & PARTEMMI_8000) && scene == owner) return true;
    }
    return false;
}

// Does nothing.
void noop_800b40a4(u16 x, u16 y) {
}

// Calls the function that does nothing (unused).
void passto_noop_800b40a4() {
    noop_800b40a4(1, 0xFFFF);
}
