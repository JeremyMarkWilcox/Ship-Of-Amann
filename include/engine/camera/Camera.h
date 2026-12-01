// Cameras: following the player, held and script cameras.
// Code: src/engine/camera/Camera.cpp, src/engine/camera/CameraVoxel.cpp

#pragma once

#include "engine/collision/collide.h"

// Forward declarations: these types are used below before their definitions.
struct playerData;

// Camera Data struct
struct Camera_struct {
    vec3f pos; 
    vec3f aim; /* position to aim camera */
    vec3f posTarget;
    vec3f aimTarget;
    vec2f rotationXZ;
    vec3f rotation;
    u16 camera_mode_prev;
    u16 camera_mode;
    float pitch;           // up/down angle in degrees (kept between pitchMin and pitchMax)
    float pitchDefault;    // the pitch it goes back to
    float pitchMin;
    float pitchMax;
    float yaw;             // turn around the aim in degrees (the player turns the camera)
    float distance;        // how far behind the aim it stays
    float distanceDefault; // the distance it goes back to
    float distanceMin;     // never closer than this on the ground
    s16 distanceTimer;     // frames until distance goes back to distanceDefault
    u16 holdCamera;
    float camHeight;
    vec3f restPoint;       // where the aim was when the camera settled
    s16 leftRest;          // the aim has moved more than restRadius from restPoint
    s16 restRadius;        // how far the aim may move from restPoint
    s16 snapCount;         // fast moves left before the angles reset
    s16 canSeeAim;         // no wall between the camera and the aim
    s16 wallTimer;         // frames before it tries again to get out from behind a wall (signed: the ROM uses lh)
    Borg9Data *borg_9; /* current map data */
    collisionSphere collide; /* only pos updated in 1 func, otherwise unused */
    EnvProp envProp; /* only a guess - unused */
    collisionTypeA colTypeA; /* unused */
    SpeedProperty colTypeB; /* unused */
};

struct ScriptCam {
    u16 active; // (lhu in the ROM)
    u16 index;
    u16 timer;
    s16 flag;
    vec3f *aim;
    float height;
    voxelObject voxel;
};

struct ScriptCamera_struct {
    ScriptCam *cameras; /* 0x7c size */
    s16 cameraIndecies[8];
    u16 cameraCount; /* up to 8 */
    u16 dataActive; // (lhu in the ROM)
    u16 counter0; // (lhu in the ROM)
    u16 counter1;
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Camera {
    static void SetPos(Camera_struct *cam,vec3f *pos);
    static void SetAim(Camera_struct *cam,vec3f *pos);
    static void Init(Camera_struct *cam,Borg9Data *map,vec3f *pos,u16 mode);
    static void Orient(Camera_struct *cam);
    static void Lerp(vec3f *arg,vec3f *target,float f);
    static void AdjustAim(vec3f *pos,vec3f *target,float speed,s16 steps,float maxStep);
    static void SetRestPoint(Camera_struct *cam,vec3f *pos);
    static void ResetAngles(Camera_struct *cam);
    static void GetFollowPos(Camera_struct *cam, vec3f *out);
    static void GetTurnedFollowPos(Camera_struct *cam,vec3f *out,vec3f *dir);
    static void Mode1(Camera_struct *cam,vec3f *aim,vec3f *dir,s16 steps,float minDist,
               float maxDist,float minHeight,float maxHeight,float height,float wallDist,
               float aimSpeed,float posSpeed,float aimMaxStep,float posMaxStep,u16 turn,
               u16 keepDistance);
    static void Mode0(Camera_struct *cam, vec3f *aim, vec3f *dir, s16 steps, u16 checkWalls);
    static void HeldCamera(Camera_struct *CAM, vec3f* dir, s16 steps, float distance, float minHeight, float maxHeight);
    static void SetMode(Camera_struct *cam,u16 mode);
    static void RevertMode(Camera_struct *cam);
    static void ProcessGameCamera(Camera_struct *cam, vec3f *aim, vec3f* dir, s16 steps, u16 checkWalls);
    static float CreateFocusFromMultiple(vec3f *outV3, vec2f *outV2, vec3f **arr, s16 numFoci, float angle);
    static void ApplyVelocity(Camera_struct *cam,vec3f *vel);
    static void AddPosToList(vec3f *pos);
    static void CopyPosAim(Camera_struct *cam, u16 flag, vec3f *out);
    static void CopyPosAim2(Camera_struct *cam, u16 flag, vec3f *v);
    
};

void NOOP_800b134c(Camera_struct *cam);

// The voxel camera started by set_camera_voxel_pointer (src/engine/CameraVoxel.cpp).
extern voxelObject* cameraVoxelPointer;
extern vec3f* cameraVec3Ptr;
extern s16 camera_dat; // frames left
void set_camera_voxel_pointer(voxelObject *vox, vec3f *pos);
void clear_camera_voxel_pointer();
void passto_camera_init(Camera_struct *cam,Borg9Data *map,vec3f *pos,u16 dat);
void ClearPlayerCamFocus(void);
void TakeCameraFromPlayer(playerData *player);
void GiveCameraToPlayer(playerData *player);
void processVoxelCamera(vec3f *target,voxelObject *vox,Camera_struct *cam,float delta);
void InitScriptCameras(ScriptCamera_struct *sc);
void FreeScriptCameras(ScriptCamera_struct *sc);
ScriptCam * AllocScriptCamera(ScriptCamera_struct *sc, s16 time);
void freeScriptCamera(ScriptCamera_struct *sc, ScriptCam *cam);
void ProcessScriptCamera(ScriptCamera_struct *sc, float delta);
// PORT (U35f, B89): where the picture is drawn from: indoors short of the walls and over the player's head (Camera.cpp)
void Port_CameraViewPos(Camera_struct *cam, float delta, vec3f *out);
// PORT (U81, Jeremy 2026-11-30: "Free camera, always"): walking the map (no scene's camera), the follow camera stays
// where it was turned: Actor.cpp follows from the camera's own side instead of behind the player's facing, ActorMove.cpp
// keeps the tilt when the camera stick is let go, Mode0 doesn't reset its angles and Mode1 doesn't jump behind him.
bool Port_CameraFree();
// (U82) degrees a frame the free camera turns round Alaron to get out from behind something (0: nothing in the way);
// Actor.cpp turns the side it follows from by it.
float Port_CameraAvoidTurn();


#define gCamera gGlobals.gameVars.camera //shorthand for camera object