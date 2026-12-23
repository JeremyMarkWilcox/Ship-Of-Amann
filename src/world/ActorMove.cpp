// =============================================================================
// World: moving actors (player input, the AI walk queue, turning)
//
// Actor::Move turns the controller (the player's pad, or the fake controller of
// an AI actor) into walking, running, sneaking and turning, and drives the
// camera keys (R held: turn the camera; the free combat camera). AI actors
// walk through a queue of up to 16 destinations: Actor::MoveTo steers them to
// the current one by writing their fake controller, and takes the next one
// when they arrive (or teleports them when they get stuck).
// (The original file name was ./src/playerMove.cpp.)
//
// Used by: ProcessPlayers (Actor.cpp), wanderers, combat, dialogue and the
// scripted cinematics.
//
// ROM: 0x15A20-0x16870 (Rev 1)
// =============================================================================
// BUILD: actorMove 15a20

#include "globals.h"
#include "world/vobjects.h"
#include "combat/CombatStruct.h"
#include "port/pad.h"   // PORT (stage I2): the camera stick

u16 gCombatFreeCamera = 0;

// Turn a stick direction (x, y) into a world direction, using the camera's
// facing `view`.
void camera_control_update_(float x, float y, vec2f *view, vec2f *out) {
    vec2f axis;
    STACK_PAD(axis);
    axis.x = 0.0f;
    axis.y = 1.0f;
    float forward = Vec2Dot(&axis, view);
    axis.x = 1.0f;
    axis.y = 0.0f;
    float side = Vec2Dot(&axis, view);
    out->x = -(forward * x + side * y);
    out->y = -(forward * y - side * x);
}

// Unused: the free combat camera mode.
u16 Ofunc_GetCombatCameraMode() {
    return gCombatFreeCamera;
}

// Turn the free combat camera on (1) or off (0).
void setCombatCameraMode(u16 mode) {
    gCombatFreeCamera = mode;
}

// Apply one frame of controller input to the actor: camera keys, the flea
// jump cheat, the B button map, and walking/running/sneaking with turning.
void Actor::Move(playerData *p, controller_aidyn *controller) {
    PlayerHandler *handler = &PHANDLE;
    player_char_struct *player = &gGlobals.playerCharStruct;
    vec2f jump;
    STACK_PAD(jump);
    vec2f aimMove;
    STACK_PAD(aimMove);
    vec3f feet;
    STACK_PAD(feet);
    if (p->borg7 == -1) return;
    if (gGlobals.screenFadeMode != ScreenFade_None) {
        if (p->ani_type != AniType_Dying) p->ani_type = 0;
        return;
    }
    if (gGlobals.scene.scriptcamera.counter1) {
        // a script moves the camera: R can't take it over
        controller->held &= ~R_BUTTON;
        if (handler->camera->holdCamera) handler->camera->holdCamera = 3;
    }
    if (_flea_flag && p->isAlaron && (controller->pressed & A_BUTTON) && p->collision.hits) {
        // "!flea" cheat: A jumps
        jump = p->facing;
        Vec2Scale(&jump, -0.06f);
        p->collision.vel.x += jump.x;
        p->collision.vel.y += 0.084;
        p->collision.vel.z += jump.y;
    }
    if (controller->pressed & B_BUTTON) {
        // B shows or hides the portraits and the map
        if (player->show_portaits == 0) {
            player->show_portaits = 1;
            MINIMAP.Toggle(1);
        } else {
            player->show_portaits = 0;
            MINIMAP.Toggle(0);
        }
    }
    if (p->ani_type != AniType_Dying) p->ani_type = 0;
    if (gCombatFreeCamera) {
        // the free combat camera: R + stick turns and tilts, the stick moves the aim
        if (gCombatFreeCamera == 1) {
            gCombatFreeCamera++;
            handler->camera->pitch = 4.0f;
        }
        if (controller->held & R_BUTTON) {
            handler->camera->yaw = -controller->joy_x * 8.0f;
            handler->camera->pitch += controller->joy_y * 0.5;
            return;
        }
        camera_control_update_(controller->joy_x, -controller->joy_y, &handler->camera->rotationXZ, &aimMove);
        handler->camera->aimTarget.x += aimMove.x * 0.25;
        handler->camera->aimTarget.z += aimMove.y * 0.25;
        handler->camera->yaw = 0.0f;
        return;
    }
    if (controller->held & R_BUTTON) {
        // R + stick turns and tilts the camera around the player
        if ((p->flags & ACTOR_ISPLAYER) == 0) return;
        if (gGlobals.screenFadeMode != ScreenFade_None) return;
        if (handler->camera->holdCamera == 0) handler->camera->holdCamera = 1;
        Camera::SetRestPoint(handler->camera, &p->collision.pos);
        handler->camera->yaw -= controller->joy_x * 3.0f;
        handler->camera->pitch += controller->joy_y;
        return;
    }
    // PORT (stage I2): the camera stick (the gamepad's right stick, port/pad.h) turns and tilts the camera as R + the
    // stick does, and the walk goes on below
    bool portCamera = (p->flags & ACTOR_ISPLAYER) && Port_PadCameraHeld() && gGlobals.screenFadeMode == ScreenFade_None;
    if (portCamera) {
        if (handler->camera->holdCamera == 0) handler->camera->holdCamera = 1;
        Camera::SetRestPoint(handler->camera, &p->collision.pos);
        handler->camera->yaw -= Port_PadCameraX() * 3.0f;
        handler->camera->pitch += Port_PadCameraY();
    }
    if ((p->flags & ACTOR_ISPLAYER) && !portCamera) {   // (not while the camera stick holds the camera)
        if (handler->camera->holdCamera) handler->camera->holdCamera = 3;
        handler->camera->yaw = 0.0f;
        if (Port_CameraFree()) {}   // PORT (U81): the tilt stays where the camera stick left it
        else if (handler->camera->camera_mode)
            handler->camera->pitch = 0.0f;
        else
            handler->camera->pitch = handler->camera->pitchDefault;
    }
    float x = -controller->joy_x;
    float y = controller->joy_y;
    float push = _sqrtf(x * x + y * y);
    if (0.05 < push) {
        if (p->combatAlly) {
            player->show_portaits = 0;
            MINIMAP.Toggle(0);
        }
        if (!(controller->held & Z_BUTTON)) {
            p->ani_type = AniType_Walk;
            if (0.8 <= push) p->ani_type = AniType_Run;
        } else
            p->ani_type = AniType_Sneak;
        camera_control_update_(x, y, &handler->camera->rotationXZ, &p->facingMirror);
        // turn towards the stick, at most 20 degrees a frame (10 for allies)
        if (p->combatAlly)
            some_trig_func_2(&p->facing, &p->facingMirror, 10 * dtor);
        else
            some_trig_func_2(&p->facing, &p->facingMirror, 20 * dtor);
        // keep facing.x away from 0 (one store for both signs)
        if (0.0f < p->facing.x ? p->facing.x < NORMALIZE_MIN : -p->facing.x < NORMALIZE_MIN)
            p->facing.x = NORMALIZE_MIN;
        Vec2Normalize(&p->facing);
    } else if (p->flags & ACTOR_ISPLAYER)
        Camera::SetRestPoint(handler->camera, &p->collision.pos);
    if (p->ani_type != 0 && p->borg7P && p->borg7P->currentAni == 0) {
        Vec3Copy(&p->collision.pos, &feet);
        feet.y -= 0.475;
        UNK_NOOP(&feet, p->Ground_type);
    }
}

// Clear a controller.
void Actor::MemsetController(ControllerFull *controller) {
    CLEAR(controller);
}

// Clear the actor's input (unless it is walking by itself).
void Actor::ClearInput(playerData *p) {
    if (!(p->flags & ACTOR_2)) {
        p->controller.contAidyn.held = 0;
        p->controller.contAidyn.pressed = 0;
        p->controller.contAidyn.joy_x = 0.0f;
        p->controller.contAidyn.joy_y = 0.0f;
        p->buttonMask = 0;
    }
}

// Turn a world direction into a stick direction for the camera's view.
void Actor::setMoveBasedOnCamera(vec2f *out, vec2f *in) {
    vec2f axis;
    STACK_PAD(axis);
    vec2f view;
    STACK_PAD(view);
    view.x = PHANDLE.camera->rotationXZ.x;
    view.y = PHANDLE.camera->rotationXZ.y;
    axis.x = 0.0f;
    axis.y = 1.0f;
    Vec2Normalize(&axis);
    float forward = Vec2Dot(&axis, &view);
    axis.x = 1.0f;
    axis.y = 0.0f;
    Vec2Normalize(&axis);
    float side = Vec2Dot(&axis, &view);
    out->x = -(forward * in->x + side * in->y);
    out->y = -(forward * in->y - side * in->x);
    Vec2Normalize(out);
}

// Push the fake stick half way towards a world direction (walk).
void Actor::SetControllerWalk(ControllerFull *controller, vec2f *dir) {
    vec2f stick;
    STACK_PAD(stick);
    setMoveBasedOnCamera(&stick, dir);
    controller->contAidyn.joy_x = stick.x * 0.5;
    controller->contAidyn.joy_y = stick.y * 0.5;
}

// Push the fake stick nearly all the way towards a world direction (run).
void Actor::SetControllerRun(ControllerFull *controller, vec2f *dir) {
    vec2f stick;
    STACK_PAD(stick);
    setMoveBasedOnCamera(&stick, dir);
    controller->contAidyn.joy_x = stick.x * 0.95;
    controller->contAidyn.joy_y = stick.y * 0.95;
}

// Hand the actor to the AI: clear its input and its walk and turn orders.
void Actor::ClearInputMoveFlags(playerData *p) {
    ClearInput(p);
    SetFlag(p, ACTOR_2);
    UnsetFlag(p, ACTOR_CANROTATE | ACTOR_CANMOVE | ACTOR_WALKONLY);
}

// Send the actor to (x, y); it stops within `rad`. With `walk` set it walks.
void Actor::SetAiDest(playerData *p, float x, float y, float rad, u16 walk) {
    if (p->flags & ACTOR_CANMOVE) ResetMoveQueue(p);
    ClearInputMoveFlags(p);
    SetFlag(p, ACTOR_CANMOVE);
    if (walk) SetFlag(p, ACTOR_WALKONLY);
    p->aiDest.x = x;
    p->aiDest.y = y;
    p->wanderRadius = rad;
    p->aiTravelTime = 0;
    p->aiTicks = 0;   // PORT: a new three ticks (Actor::MoveTo)
    p->aiCloser = 0;
    p->aiDestDist = 1000.0f;
}

// Add a destination to the actor's walk queue.
void SetPlayerMoveToQueue(playerData *p, float x, float y, float rad, u16 walk) {
    MoveQueueEntry *entry = &p->moveQueue[p->moveQueueIndex];
    if (entry->active)
        N64PRINT("SetPlayerMoveToQueue Full\n");
    else {
        p->moveQueueIndex = (p->moveQueueIndex + 1) % 16;
        entry->active = true;
        entry->pos2d.x = x;
        entry->pos2d.y = y;
        entry->rad = rad;
        entry->flag = walk;
        NextQueuedDestination(p);
    }
}

// Empty the actor's walk queue.
void Actor::ResetMoveQueue(playerData *p) {
    UnsetFlag(p, ACTOR_CANMOVE);
    N64memset(p->moveQueue, 0, sizeof(p->moveQueue));
    p->moveQueueIndex = 0;
    p->moveQueueIndex2 = 0;
}

// If the actor has arrived, send it to the next destination in its queue.
void NextQueuedDestination(playerData *p) {
    MoveQueueEntry *entry = &p->moveQueue[p->moveQueueIndex2];
    if (entry->active && !(p->flags & ACTOR_CANMOVE)) {
        entry->active = false;
        p->moveQueueIndex2 = (p->moveQueueIndex2 + 1) % 16;
        Actor::SetAiDest(p, entry->pos2d.x, entry->pos2d.y, entry->rad, entry->flag);
    }
}

// Make the actor face (x, y): at once if ACTOR_1000 is set, else by turning.
void Actor::SetFacing(playerData *p, float x, float y) {
    if (p->flags & ACTOR_1000) {
        p->flags &= ~ACTOR_1000;
        p->facing.x = x;
        p->facing.y = y;
    } else {
        ClearInputMoveFlags(p);
        SetFlag(p, ACTOR_CANROTATE);
        p->faceTarget.x = x;
        p->faceTarget.y = y;
        Vec2Normalize(&p->faceTarget);
    }
}

// Unused: press buttons on the actor's fake controller.
void PressFakeButtons(playerData *p, u32 buttons) {
    Actor::ClearInput(p);
    p->controller.contAidyn.held |= buttons;
}

// One AI step: steer towards the destination, turn, and work out which buttons
// were just pressed. With nothing left to do, give the actor back.
void Actor::MoveTo(playerData *p) {
    vec2f toDest;
    STACK_PAD(toDest);
    s16 busy = 0;
    if (p->flags & ACTOR_CANMOVE) {
        toDest.x = p->aiDest.x - p->collision.pos.x;
        toDest.y = -(p->aiDest.y - p->collision.pos.z);
        float dist = Vec2Length(&toDest);
        busy = 1;
        // PORT FIX: the time in which it doesn't get closer is counted three ticks at a time, a frame of the N64: three
        // ticks count only if it got closer in none of them. At one tick a frame the walk animations' pauses between two
        // steps (three ticks) and a slow walker's steps under 0.01 were counted tick by tick and added up to the second
        // below: many of the computer's fighters gave up their way after a cell or two (boars, wights, a Chaos Major), and
        // an actor in a scene was put at the end of its way. The steering is as it was, every tick.
        if (0.01 < p->aiDestDist - dist) {
            // still getting closer
            p->aiDestDist = dist;
            p->aiCloser = 1;
            if (p->flags & ACTOR_WALKONLY)
                SetControllerWalk(&p->controller, &toDest);
            else
                SetControllerRun(&p->controller, &toDest);
        }
        p->aiTicks += (u8)gGlobals.delta;
        if (p->aiTicks >= 3) {
            if (!p->aiCloser && gGlobals.playerCharStruct.gameStateB != GameStateB_3) {
                // not getting closer: after 1 second (10 in dialogue) give up
                int limit = 30;
                if (dialoug_active) limit = 300;
                p->aiTravelTime += p->aiTicks;
                if (p->aiTravelTime >= limit) {
                    if (gCombatP) {
                        gCombatP->waitTimer = 0;
                        ResetMoveQueue(p);
                    } else {
                        FinishOrders(p);
                        dist = 0.0f;
                    }
                }
            }
            p->aiTicks = 0;
            p->aiCloser = 0;
        }
        if (dist < p->wanderRadius) {
            // arrived
            UnsetFlag(p, ACTOR_CANMOVE);
            NextQueuedDestination(p);
        }
    } else {
        p->controller.contAidyn.joy_x = 0.0f;
        p->controller.contAidyn.joy_y = 0.0f;
    }
    if (p->flags & ACTOR_CANROTATE) {
        busy++;
        if (some_trig_func_2(&p->facing, &p->faceTarget, 10 * dtor)) UnsetFlag(p, ACTOR_CANROTATE);
    }
    u32 held = p->controller.contAidyn.held;
    u32 pressed = (held & p->buttonMask) ^ held;
    p->controller.contAidyn.pressed = pressed;
    p->buttonMask = held;
    if (held || pressed) busy++;
    if (busy == 0) {
        ClearInputMoveFlags(p);
        UnsetFlag(p, ACTOR_2);
    }
}

// Move a combat actor to `pos` at `speed` (ProcessPlayers does the steps).
void Actor::SetCombatMove(playerData *p, vec3f *pos, float speed) {
    p->combat_vec3.x = pos->x;
    p->combat_vec3.y = pos->y;
    p->combat_vec3.z = pos->z;
    p->combatMoveSpeed = speed;
    SetFlag(p, ACTOR_4);
}

// Stop a combat move.
void Actor::UnsetFlag4(playerData *p) {
    UnsetFlag(p, ACTOR_4);
}

// Finish the actor's AI orders at once: put it on its last queued destination
// (or its current one) and give it its final facing.
void FinishOrders(playerData *p) {
    if (p->flags & ACTOR_2) {
        if (p->flags & ACTOR_CANMOVE) {
            MoveQueueEntry *last = &p->moveQueue[(p->moveQueueIndex + 15) % 16];
            if (last->active) {
                p->collision.pos.x = last->pos2d.x;
                p->collision.pos.z = last->pos2d.y;
            } else {
                p->collision.pos.x = p->aiDest.x;
                p->collision.pos.z = p->aiDest.y;
            }
            Actor::CheckCollision(p, 0.0f, 0, 0);
        }
        if (p->flags & ACTOR_CANROTATE) Vec2Copy(&p->facingMirror, &p->facing);
        Actor::ResetMoveQueue(p);
    }
}

// Finish the AI orders of all actors.
void debug_sub_3() {
    PlayerHandler *handler = &PHANDLE;
    for (u16 i = 0; i < handler->max_player; i++) {
        playerData *p = &handler->combatActors[i];
        if (p->state != 0) FinishOrders(p);
    }
    handler->counter = 30;
}
