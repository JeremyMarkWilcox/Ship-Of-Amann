// =============================================================================
// World: lights (light voxel objects and dynamic lights)
//
// A light is a voxel object with up to three colours. Static lights keep one
// colour; the others blend between two colours over time (alternating, along
// a sine wave, or towards random points). Each frame, InitLight() adds the
// lights near a position to a scene, dimmed by distance and screen brightness.
// Dynamic lights are 16 extra light objects that can be switched on for a
// while (the exploding chest uses them).
//
// Used by: the zone engine (scene lights, dynamic lights), voxel objects,
// actors (light_init_func).
//
// ROM: 0x4D9B0-0x4E880 (Rev 1; split off splat's unk_4ce80, which is PlaneObj)
// BUILD: light 4d9b0
// =============================================================================

#include "globals.h"
#include "world/vobjects.h"

extern u16 light_count;

// Set up light object <vox> at <pos>: size, type, blend speed <f1> and colours.
void InitLight_(voxelObject *vox, vec3f *pos, float size, u16 type, float f1, Color32 colB, Color32 colC) {
    CLEAR(vox);
    vox->header.type = VOXEL_Light;
    vox->header.Bitfeild = VOXEL_Active;
    Vec3Copy(pos, &vox->header.pos);
    vox->light.lightType = type;
    vox->header.size = size;
    vox->light.cols[1] = colB;
    vox->light.cols[2] = colC;
    switch (vox->light.lightType) {
    case Light_Static:
        vox->light.cols[0] = vox->light.cols[1];
        return;
    case Light_Alternate:
        vox->light.f1 = f1;
        return;
    case Light_Sine:
        vox->light.f1 = f1;
        return;
    case Light_Random:
        vox->light.f1 = f1;
        return;
    default:
        CRASH("InitLight", "Unknown Light Type");
    }
}

// Set colour <out> to cols[0] moved towards cols[1] by <amp> (0..1).
void color_magnitude(Color32 *cols, Color32 *out, float amp) {
    if (amp < 0.0f) amp = 0.0f;
    if (amp > 1.0f) amp = 1.0f;
    out->R = cols[0].R + (u8)(((float)cols[1].R - (float)cols[0].R) * amp);
    out->G = cols[0].G + (u8)(((float)cols[1].G - (float)cols[0].G) * amp);
    out->B = cols[0].B + (u8)(((float)cols[1].B - (float)cols[0].B) * amp);
    out->A = cols[0].A + (u8)(((float)cols[1].A - (float)cols[0].A) * amp);
}

// Wrap <x> into the range 0..<range>.
float WrapIntoRange(float x, float range) {
    if (x < 0.0f) x += range;
    if (range < x) x -= range;
    return x;
}

// Swap two colours (with the XOR trick).
void color_XOR(Color32 *colA, Color32 *colB) {
    colA->R ^= colB->R;
    colB->R ^= colA->R;
    colA->R ^= colB->R;
    colA->G ^= colB->G;
    colB->G ^= colA->G;
    colA->G ^= colB->G;
    colA->B ^= colB->B;
    colB->B ^= colA->B;
    colA->B ^= colB->B;
    colA->A ^= colB->A;
    colB->A ^= colA->A;
    colA->A ^= colB->A;
}

// Scale a colour by <fade> (0..1).
void tint_color_with_screenfade(Color32 *col, float fade) {
    col->R *= fade;
    col->G *= fade;
    col->B *= fade;
    col->A *= fade;
}

// Unused: set flags on a voxel object.
void SetVoxelObjFlags(voxelObject *v, u16 flags) { v->header.Bitfeild |= flags; }

// Unused: clear flags on a voxel object.
void ClearVoxelObjFlags(voxelObject *v, u16 flags) { v->header.Bitfeild &= ~flags; }

// Add the <count> lights from <lights> that reach <pos> to <scene>,
// animating their colours by <delta> ticks.
void InitLight(SceneData *scene, Borg9Data *borg9, vec3f *pos, voxelObject *lights, s16 count, s16 delta) {
    for (s16 i = 0; i < count; i++) {
        voxelObject *light = &lights[i];
        if (light->header.type != VOXEL_Light) continue;
        if (!(light->header.Bitfeild & VOXEL_Active)) continue;
        // a dynamic light waiting for its timer is off
        if (light->header.ptr0x24 && ((dynaLightEntry *)light->header.ptr0x24)->timer >= 1) continue;
        // some lights are blocked by walls
        if ((light->header.Bitfeild & VOXEL_Flag1000) &&
            CheckCollision(borg9, &light->header.pos, pos, 0.25f, NULL, NULL, 1))
            continue;
        float dist = Vec3Dist(pos, &light->header.pos);
        float size = light->header.size;
        if (dist >= size) continue;
        float strength = (size - dist) / size;   // 1 at the light, 0 at its edge
        if (light->header.timestamp < gGlobals.ticker) {
            // once per tick: the light's own colour animation
            light->header.timestamp = gGlobals.ticker;
            switch (light->light.lightType) {
            case Light_Static:
                light->light.cols[0] = light->light.cols[1];
                break;
            case Light_Alternate:
                light->light.f0 += (1.0f / (light->light.f1 * 30.0f)) * delta;
                if (light->light.f0 > 1.0f) color_XOR(&light->light.cols[1], &light->light.cols[2]);
                light->light.f0 = WrapIntoRange(light->light.f0, 1.0f);
                color_magnitude(&light->light.cols[1], &light->light.cols[0], light->light.f0);
                break;
            case Light_Sine: {
                light->light.f0 = light->light.f0 + (360.0 / (light->light.f1 * 60.0f)) * (float)delta;
                float angle = WrapIntoRange(light->light.f0, 360.0f);
                light->light.f0 = angle;
                color_magnitude(&light->light.cols[1], &light->light.cols[0],
                                (__sinf(angle * (float)dtor) + 1.0f) * 0.5f);
                break;
            }
            case Light_Random: {
                // move f0 towards the random target f2 (f1 seconds for the whole range);
                // pick a new target when there
                float diff = light->light.f0 - light->light.f2;
                float step = (1.0f / (light->light.f1 * 60.0f)) * delta;
                if (diff < 0.0f ? step > -diff : diff < step) {
                    light->light.f0 = light->light.f2;
                    light->light.f2 = RAND.GetFloatRange(0.0f, 1.0f);
                }
                else {
                    // written this way to match the original: the fields are read again and the
                    // step is written out again, not kept in locals
                    if (light->light.f2 < light->light.f0) light->light.f0 -= (1.0f / (light->light.f1 * 60.0f)) * delta;
                    else light->light.f0 += (1.0f / (light->light.f1 * 60.0f)) * delta;
                }
                color_magnitude(&light->light.cols[1], &light->light.cols[0], light->light.f0);
                break;
            }
            default:
                Gsprintf("Unknown Light Type: %d\n", light->light.lightType);   // PORT: \n escapes (were raw newlines inside the string)
                CRASH("InitLight", gGlobals.text);
            }
            tint_color_with_screenfade(&light->light.cols[0], strength);
        }
        vec3f dir;
        STACK_PAD(dir);
        if (light->header.Bitfeild & 1) Vec3Sub(&dir, &gCamera.pos, pos);
        else Vec3Sub(&dir, &light->header.pos, pos);
        Vec3Normalize(&dir);
        tint_color_with_screenfade(&light->light.cols[0], gGlobals.brightness);
        Scene::addLight(scene, strength * 250.0f, dir.x, dir.y, dir.z, light->light.cols[0].R,
                        light->light.cols[0].G, light->light.cols[0].B, light->light.cols[0].A, light_count);
    }
}

// Add the lights of the map section that <player> stands in to <scene>.
void light_init_func(playerData *player, SceneData *scene, s16 delta) {
    Borg9Data *map = GetCollisionZone(player->zoneDatByte);
    if (map) {
        s16 x, y;
        getZonePositionShorts(map, &player->collision.pos, &x, &y);
        CollideSection *section = getCollideSection(map, x, y);
        if (player->combatAlly) {
            for (s16 i = 0; i < section->voxelSceneCount; i++) {
                voxelObject *light = &map->voxelObjs[section->voxelIndecies[i]];
                if (light->header.type == VOXEL_Light) InitLight(scene, map, &player->collision.pos, light, 1, delta);
            }
        }
    }
}

// Add all the lights of map <map> that reach <obj> to <scene>.
void passto_initLight(SceneData *scene, Borg9Data *map, voxelObject *obj, s16 delta) {
    InitLight(scene, map, &obj->header.pos, map->voxelObjs, map->voxelObjCount, delta);
}

// Add the dynamic lights that reach <pos> to <scene>.
void passto_InitLight_2(DynamicLightHead *head, SceneData *scene, vec3f *pos, s16 delta) {
    InitLight(scene, gGlobals.gameVars.borg9DatPointer, pos, head->lights, 16, delta);
}

// Set up the 16 dynamic lights, all free.
void init_dynamic_light(DynamicLightHead *head) {
    CLEAR(head);
    head->initFlag = 1;
    for (s16 i = 0; i < 16; i++) {
        head->shortsB[i] = i;
        head->shortsA[i].index = i;
        head->lights[i].header.ptr0x24 = &head->shortsA[i];
    }
}

// Switch off all dynamic lights.
void dynamic_lights_free_all(DynamicLightHead *head) {
    head->initFlag = 0;
    for (s16 i = 0; i < 16; i++) {
        dynaLightEntry *entry = (dynaLightEntry *)head->lights[i].header.ptr0x24;
        if (entry->active) FreeDynamicLight(head, entry->index);
    }
}

// Switch on a dynamic light for <lifespan> ticks (only the exploding chest
// uses this).
voxelObject *AllocDynamicLight(DynamicLightHead *head, s16 lifespan, vec3f *pos, float size, u16 type, float f1,
                               Color32 colB, Color32 colC) {
    if (head->dynamicLightCount >= 16) {
        CRASH("AllocDynamicLight", "Out of Dynamic Lights");
        return NULL;
    }
    voxelObject *light = &head->lights[head->dynamicLightCount];
    dynaLightEntry *entry = (dynaLightEntry *)light->header.ptr0x24;
    head->dynamicLightCount++;
    entry->active = true;
    entry->lifespan = lifespan;
    InitLight_(light, pos, size, type, f1, colB, colC);
    light->header.ptr0x24 = entry;  // (InitLight_ cleared it)
    return light;
}

// Switch off dynamic light number <index>.
void FreeDynamicLight(DynamicLightHead *head, s16 index) {
    voxelObject *light = &head->lights[index];
    dynaLightEntry *entry = (dynaLightEntry *)light->header.ptr0x24;
    if (head->dynamicLightCount < 1) CRASH("FreeDynamicLight", "Trying to free too many lights!");
    entry->lifespan = 0;
    entry->active = false;
    light->header.Bitfeild = 0;
    head->shortsB[--head->dynamicLightCount] = index;
}

// Count down the dynamic lights' start timers and lifespans by <delta> ticks.
void DymanicLightTimers(DynamicLightHead *head, s16 delta) {
    for (s16 i = 0; i < 16; i++) {
        dynaLightEntry *entry = (dynaLightEntry *)head->lights[i].header.ptr0x24;
        if (!entry->active) continue;
        if (entry->timer >= 1) {
            entry->timer -= delta;
            if (entry->timer < 0) entry->timer = 0;
        }
        else if (entry->lifespan > 0) {
            entry->lifespan -= delta;
            if (entry->lifespan < 1) FreeDynamicLight(head, entry->index);
        }
    }
}
