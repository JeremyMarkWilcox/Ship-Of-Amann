// =============================================================================
// Combat: the ground markers
//
// The ring of markers drawn on the ground around the active character during a
// battle, showing how far they can move. Each marker is placed on the map's
// surface with a downward collision test; markers that miss the ground take
// the average height of their two neighbours.
//
// Used by: combat controls (movement_checking_shadow), the combat loop
// (Init/RenderMarkers/Free).
//
// ROM: 0x85D70-0x865B0 (Rev 1); yaml name "combat/markers" (split from
// "combat/controls")
// =============================================================================
// BUILD: combat/markers 85d70   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "combat/markers.h"
#include "port/move_edge.h"   // PORT (N8): MOVEMENT EDGE

#define FILENAME "./src/combatmarkers.cpp"

// Drops a vertical ray (y 100 down to -100) at pos onto the map and puts pos
// on the surface it hits. If nothing is hit, retries up to 4 times with the
// ray moved a little in a random direction. Returns true if pos was set.
u8 CombatMarkers::SetMarker(Borg9Data *mapDat,vec3f *pos,float radius,u16 iter){
  u8 ret;
  if (iter == 0) {
    sMarkerTempV3A = sMarkerTempV3B = *pos;
    sMarkerTempV3A.y = 100.0f;
    sMarkerTempV3B.y = -100.0f;
  }

  if (CheckCollision(mapDat,&sMarkerTempV3A,&sMarkerTempV3B,radius,&sMarkerTempV3C,&sMarkerTempV3D,(s16)1)) {
    pos->x = sMarkerTempV3C.x + sMarkerTempV3D.x * radius;
    pos->y = (sMarkerTempV3C.y + 0.01 +(sMarkerTempV3D.y * radius));
    pos->z = sMarkerTempV3C.z + sMarkerTempV3D.z * radius;
    ret = true;
  }
  else if (iter < 4) { //retry with a random offset
    float angle = RAND.GetFloat0ToX(6.283186); //random angle 0-2pi rad
    float dist = RAND.GetFloat0ToX(0.25);
    float xoff = (__sinf(angle) + 1.0f) * 0.5f * dist;
    float zoff = (__cosf(angle) + 1.0f) * 0.5f * dist;
    Vec3Set(&sMarkerTempV3A,pos->x + xoff,sMarkerTempV3A.y,pos->z + zoff);
    Vec3Set(&sMarkerTempV3B,pos->x + xoff,sMarkerTempV3B.y,pos->z + zoff);
    ret = SetMarker(mapDat,pos,radius,iter + 1);
  }
  else ret = false;
  return ret;
}

// Allocates the markers and loads each one's model; remembers the map to
// place them on.
u8 CombatMarkers::Init(void){
  ALLOCS(gCombatMarkers,sizeof(CombatMarker)*PORT_MARKER_MAX,172);   // PORT (N8): room for a full ring (was MARKERMAX)
  for(u32 i = 0;i<PORT_MARKER_MAX;i++) {
    gCombatMarkers[i].borg = load_borg_5_func(BORG5_CombatMarker);
    gCombatMarkers[i].alpha = 0.0;
    gCombatMarkers[i].time = 0;
    gCombatMarkers[i].active = 0;
  }
  mapmarker_borg9 = &(MAPCENTER.mapPointer)->dat;
  return true;
}

// Places a ring of markers around ent at its movement range: the direction
// vector CombatMarkerVec2 is turned one step per marker. Markers that found no
// ground get the average height of their two neighbours afterwards.
// (Matching notes: two separate store blocks, not a flag variable; the same
// px/pz locals for the position and the rotation; count + (i - 1).)
void CombatMarkers::Create(CombatEntity *ent){
  vec3f pos;
  STACK_PAD(pos);
  int i;
  float px, pz;
  playerData *actor = gGlobals.combatActors[ent->index];
  ent->SetMovementRange();
  float range = (float)ent->moveRange + actor->scaleRad;
  if (ent->aiP != NULL) range += actor->scaleRad;
  int count = Port_MoveEdgeCount(range, SetCount(range));   // PORT (N8): DENSE fills the ring
  float angle = (360.0f / (float)count) * (float)dtor;
  float cosA = __cosf(angle);
  float sinA = __sinf(angle);
  for (i = 0; i < PORT_MARKER_MAX; i++) {   // PORT (N8): was MARKERMAX
    if (i < count) {
      px = ent->GetCoord2X() + CombatMarkerVec2.x * range;
      pz = ent->GetCoord2Y() + CombatMarkerVec2.y * range;
      pos.x = px;
      pos.z = pz;
      if (SetMarker(mapmarker_borg9,&pos,0.5f,0)) {
        Vec3Set(&gCombatMarkers[i].coords,pos.x,pos.y,pos.z);
        gCombatMarkers[i].alpha = 0;
        gCombatMarkers[i].time = 0;
        gCombatMarkers[i].active = CMarkSet;
      }
      else {
        Vec3Set(&gCombatMarkers[i].coords,pos.x,(actor->collision).pos.y,pos.z);
        gCombatMarkers[i].alpha = 0;
        gCombatMarkers[i].time = 0;
        gCombatMarkers[i].active = CMarkYAvg;
      }
      // turn the direction vector by one step
      px = CombatMarkerVec2.x;
      pz = CombatMarkerVec2.y;
      CombatMarkerVec2.x = cosA * px - sinA * pz;
      CombatMarkerVec2.y = cosA * pz + sinA * px;
    }
    else gCombatMarkers[i].active = 0;
  }
  // markers without ground: halfway between the previous and the next one
  for (i = 0; i < count; i++) {
    if (gCombatMarkers[i].active == CMarkYAvg) {
      float a = gCombatMarkers[(count + (i - 1)) % count].coords.y;
      float b = gCombatMarkers[(i + 1) % count].coords.y;
      gCombatMarkers[i].coords.y = a + (b - a) * 0.5f;
      gCombatMarkers[i].active = CMarkSet;
    }
  }
  Port_MoveEdgeBandCreate(ent, mapmarker_borg9);   // PORT (N8): RING's line at the true edge
}

// How many markers the ring gets for a movement range: 6, 16 or 20.
s8 CombatMarkers::SetCount(float range){
  s8 ret;
  if (range <= 3.0f) ret = 6;
  else if (range <= 7.0f) ret = 16;
  else ret = MARKERMAX;
  return ret;
}

// Updates and draws every active marker.
Gfx * CombatMarkers::RenderMarkers(Gfx *G,u16 delta){
  for(u32 i=0;i<PORT_MARKER_MAX;i++) {   // PORT (N8): was MARKERMAX
    if (gCombatMarkers[i].active) {
      Tick(&gCombatMarkers[i],delta);
      G = RenderMarker(G,&gCombatMarkers[i]);
    }
  }
  G = Port_MoveEdgeBandRender(G);   // PORT (N8)
  return G;
}

// Fades a marker in: full alpha at once, and its timer counts up to 60.
void CombatMarkers::Tick(CombatMarker *marker,u16 delta){
  if (marker->alpha < 1.0f) {
    marker->alpha = 1.0f;
    marker->time += delta;
    u32 t = marker->time;
    if (t > 60) t = 60;
    marker->time = t;
  }
}

// Draws one marker's model at its position.
Gfx * CombatMarkers::RenderMarker(Gfx *G,CombatMarker *marker){
  Scene::MatrixASetPos(marker->borg,(marker->coords).x,(marker->coords).y,(marker->coords).z);
  SetSceneColors(marker->borg,(marker->alpha * 255.0f),1,0x0);
  return BorgAnimDrawScene(G,marker->borg);
}

// Frees the markers' models and the marker array.
void CombatMarkers::Free(void){
  Port_MoveEdgeBandClear();   // PORT (N8)
  for(u32 i=0;i<PORT_MARKER_MAX;i++){   // PORT (N8): was MARKERMAX
    FREEQSCENE(gCombatMarkers[i].borg);
    gCombatMarkers[i].borg=NULL;
  }
  N64memset(gCombatMarkers,0,sizeof(CombatMarker)*PORT_MARKER_MAX);
  FREE(gCombatMarkers,394);
}
