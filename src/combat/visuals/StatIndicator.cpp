// =============================================================================
// Combat: damage and healing numbers
//
// The numbers that float up over an actor when it takes damage (yellow) or is
// healed (blue). Each one is a small textured plane: its 64x16 IA8 bitmap is
// built from the digit textures, and it fades and rises for 120 frames.
//
// Used by: the combat code (AddItem on a hit or a heal), the combat loop
// (Init / Tick each frame / Free).
//
// The global combatStatIndicatorDat belongs to this file but stays in the data
// block for now.
//
// ROM: 0x8AB30-0x8B550 (Rev 1); yaml name "combat/statIndicator"
// =============================================================================
// BUILD: combat/statIndicator 8ab30
// Status: all 4 functions match.

#include "globals.h"
#include "combat/CombatStat.h"

#define FILENAME "./src/combatstatindicator.cpp"

extern CombatStatIndicatorHandler combatStatIndicatorDat;

// Clears the handler and loads the digit textures 0-9.
void CombatStatIndicator::Init(){
  CLEAR(&combatStatIndicatorDat);
  combatStatIndicatorDat.borg1Digits[0] = (Borg1Header *)getBorgItem(BORG1_StatNum0);
  combatStatIndicatorDat.borg1Digits[1] = (Borg1Header *)getBorgItem(BORG1_StatNum1);
  combatStatIndicatorDat.borg1Digits[2] = (Borg1Header *)getBorgItem(BORG1_StatNum2);
  combatStatIndicatorDat.borg1Digits[3] = (Borg1Header *)getBorgItem(BORG1_StatNum3);
  combatStatIndicatorDat.borg1Digits[4] = (Borg1Header *)getBorgItem(BORG1_StatNum4);
  combatStatIndicatorDat.borg1Digits[5] = (Borg1Header *)getBorgItem(BORG1_StatNum5);
  combatStatIndicatorDat.borg1Digits[6] = (Borg1Header *)getBorgItem(BORG1_StatNum6);
  combatStatIndicatorDat.borg1Digits[7] = (Borg1Header *)getBorgItem(BORG1_StatNum7);
  combatStatIndicatorDat.borg1Digits[8] = (Borg1Header *)getBorgItem(BORG1_StatNum8);
  combatStatIndicatorDat.borg1Digits[9] = (Borg1Header *)getBorgItem(BORG1_StatNum9);
  ALLOCS(combatStatIndicatorDat.Indicators,MAXSTATDIGITS*sizeof(PlaneObj),135);
  N64memset(combatStatIndicatorDat.Indicators,0,MAXSTATDIGITS*sizeof(PlaneObj));
  ALLOCS(combatStatIndicatorDat.array,MAXSTATDIGITS,138);
  for (u32 i = 0; i < MAXSTATDIGITS; i++) combatStatIndicatorDat.array[i] = i;
  combatStatIndicatorDat.index = 0;
}

// Shows number `num` over an actor: type 0 damage (yellow), 1 healing (blue).
// Returns the indicator's slot.
u32 CombatStatIndicator::AddItem(playerData *actor,int type,int num){
  void *digits[MAXSTATDIGITS];   // each digit's bitmap
  u32 index;
  Borg1Header *head;
  int count;
  index = combatStatIndicatorDat.array[combatStatIndicatorDat.index];
  combatStatIndicatorDat.index++;
  PlaneObj *x = &combatStatIndicatorDat.Indicators[index];
  if (num >= 100) {
    count = 3;
    digits[0] = combatStatIndicatorDat.borg1Digits[num / 100]->dat->bmp;
    num %= 100;
    digits[1] = combatStatIndicatorDat.borg1Digits[num / 10]->dat->bmp;
    num %= 10;
    digits[2] = combatStatIndicatorDat.borg1Digits[num]->dat->bmp;
  }
  else if (num >= 10) {
    count = 2;
    digits[0] = combatStatIndicatorDat.borg1Digits[num / 10]->dat->bmp;
    num %= 10;
    digits[1] = combatStatIndicatorDat.borg1Digits[num]->dat->bmp;
  }
  else {
    count = 1;
    digits[0] = combatStatIndicatorDat.borg1Digits[num]->dat->bmp;
  }
  // a 64x16 IA8 bitmap, the digits centred in it
  head = &x->Statborg1Head;
  Borg1Data *bd = &x->datStatBorg1Data;
  head->dat = bd;
  bd->type = B1_IA8;
  bd->flag = 0;
  // PORT FIX: one level (the original said lods = 1, two mipmap levels, but only allocates and fills the first,
  // 0x400 bytes): the texture load read 0x100 bytes past the bitmap as a second level. The N64 never showed them
  // (the tile clamps at 16 rows, and the planes draw with texture LOD off); Fast3D imports the whole load as one
  // 64x20 texture and its filtering blended the garbage rows in above the number (A5 G6).
  bd->lods = 0;
  head->dat->Width = 0x40;
  head->dat->Height = 0x10;
  ALLOCS(head->dat->bmp,0x400,209);
  head->dat->pallette = NULL;
  head->dat->dList = NULL;
  head->bitmapA = NULL;
  head->bitmapB = NULL;
  N64memset(head->dat->bmp,0,0x400);
  u8 *row = head->dat->bmp;
  int start = 0x20 - count * 8;
  for (u8 y = 0; y < 16; y++) {
    u8 *dst = row + start;
    for (u8 k = 0; k < count; k++) {
      void **src = &digits[k];
      memcpy(dst,*src,0x10);
      *src = (u8 *)*src + 0x10;
      dst += 0x10;
    }
    row += 0x40;
  }
  x->borg1p = &x->Statborg1Head;
  x->UScale = 1;
  float growth;
  switch (type) {
  case 0: // damage: yellow, fading out
    x->vertCols[0].R = 0xff;
    x->vertCols[0].G = 0xff;
    x->vertCols[1].R = 0xff;
    x->vertCols[1].G = 0xff;
    x->vertCols[2].R = 0xff;
    x->vertCols[2].G = 0xff;
    x->vertCols[3].R = 0xff;
    x->vertCols[3].G = 0xff;
    x->vertCols[0].B = 0x80;
    x->vertCols[1].B = 0x80;
    x->vertCols[2].B = 0x80;
    x->vertCols[3].B = 0x80;
    (x->statStartPos).x = (actor->collision).pos.x;
    (x->statStartPos).y = ((actor->collision).pos.y - actor->scaleRad) + gEntityDB->GetHeight(actor->ent_ID);
    (x->statStartPos).z = (actor->collision).pos.z;
    (x->statStartScale).x = 0.5f;
    (x->statStartScale).y = 0.2f;
    if (Vec3Dist(&x->statStartPos,&gCamera.pos) < 0.0f)
      growth = -Vec3Dist(&x->statStartPos,&gCamera.pos) * 0.15f;
    else growth = Vec3Dist(&x->statStartPos,&gCamera.pos) * 0.15f;
    x->statGrowth = growth;
    x->statAlpha = 0xff;
    x->statAlphaDelta = 1;
    break;
  case 1: // healing: blue, fading in
    x->vertCols[0].R = 0x80;
    x->vertCols[0].G = 0x80;
    x->vertCols[1].R = 0x80;
    x->vertCols[1].G = 0x80;
    x->vertCols[2].R = 0x80;
    x->vertCols[2].G = 0x80;
    x->vertCols[3].R = 0x80;
    x->vertCols[3].G = 0x80;
    x->vertCols[0].B = 0xff;
    x->vertCols[1].B = 0xff;
    x->vertCols[2].B = 0xff;
    x->vertCols[3].B = 0xff;
    (x->statStartPos).x = (actor->collision).pos.x;
    (x->statStartPos).y = ((actor->collision).pos.y - actor->scaleRad) + gEntityDB->GetHeight(actor->ent_ID) + 0.5f;
    (x->statStartPos).z = (actor->collision).pos.z;
    (x->statStartScale).x = 1.5f;
    (x->statStartScale).y = 0.6f;
    if (Vec3Dist(&x->statStartPos,&gCamera.pos) < 0.0f)
      growth = -Vec3Dist(&x->statStartPos,&gCamera.pos) * 0.15f;
    else growth = Vec3Dist(&x->statStartPos,&gCamera.pos) * 0.15f;
    x->statGrowth = growth;
    x->statAlpha = 0;
    x->statAlphaDelta = -1;
    break;
  }
  x->statVisible = 1;
  x->statTime = 0;
  return index;
}


// Moves, fades and draws the numbers; frees the finished ones.
Gfx * CombatStatIndicator::Tick(Gfx *g,int delta){
  vec3f pos;
  STACK_PAD(pos);
  vec3f rot;
  STACK_PAD(rot);
  vec2f scale;
  STACK_PAD(scale);
  // PORT (Q52, the art audit's pick 2; Jeremy: "the smallest change"): drawn without the depth test (flag 1 off: 8,
  // was 9), so the fighter's own model, or one in front, no longer cuts part of a number off. Nothing else changes.
  g = PlaneObj_SetupGfx(g,8);
  for (u32 i = 0; i < MAXSTATDIGITS; i++) {
    PlaneObj *x = &combatStatIndicatorDat.Indicators[i];
    if (x->statVisible) {
      if (x->statTime >= 120) {
        // done: free its bitmap and give the slot back
        Borg1Data *dat = (x->Statborg1Head).dat;
        N64memset(dat->bmp,0,(u32)dat->Width * (u32)dat->Height);
        HFREE(((x->Statborg1Head).dat)->bmp,351);
        CLEAR(x);
        combatStatIndicatorDat.index--;
        combatStatIndicatorDat.array[combatStatIndicatorDat.index] = i;
      }
      else {
        float f = (float)x->statTime / 120.0f;
        f = __sinf(f * 1.5708f) * x->statAlphaDelta; // 1.5708: 90 degrees in radians
        u8 fade = f * 255.0f;
        int alpha = x->statAlpha - fade;
        x->vertCols[0].A = alpha;
        x->vertCols[1].A = alpha;
        x->vertCols[2].A = alpha;
        x->vertCols[3].A = alpha;
        float rise = f * 0.5f * x->statGrowth;
        pos.x = (x->statStartPos).x;
        pos.y = (x->statStartPos).y + rise;
        pos.z = (x->statStartPos).z;
        // (pins, last resort: the ROM loads the growth into $f0 and the product into
        // $f4, and the camera z/y into $f2/$f0; source orders didn't change it)
        float growth IN_REG("$f0") = x->statGrowth;
        float grow IN_REG("$f4") = f * growth;
        scale.x = (x->statStartScale).x + grow;
        scale.y = (x->statStartScale).y + f * 0.4f * x->statGrowth;
        rot.x = pos.x - gCamera.pos.x;
        float camZ IN_REG("$f2") = gCamera.pos.z;   // (pin to match the ROM, see above)
        rot.z = pos.z - camZ;
        float camY IN_REG("$f0") = gCamera.pos.y;   // (pin to match the ROM, see above)
        rot.y = pos.y - camY;
        guNormalize(&rot.x,&rot.y,&rot.z);
        g = PlaneObj_Render(PlaneObj_GetTexture(g,x),x,&pos,&rot,&scale);
        x->statTime += delta;
      }
    }
  }
  return g;
}

// Frees the numbers and the digit textures.
void CombatStatIndicator::Free(void){
  Borg1Data *dat;
  PlaneObj *x;
  u32 i;

  for (i = 0; i < MAXSTATDIGITS; i++) {
    x = &combatStatIndicatorDat.Indicators[i];
    if (x->statVisible) {
      dat = (x->Statborg1Head).dat;
      N64memset(dat->bmp,0,(u32)dat->Width * (u32)dat->Height);
      HFREE(((x->Statborg1Head).dat)->bmp,415);
      CLEAR(x);
    }
  }
  N64memset(combatStatIndicatorDat.Indicators,0,MAXSTATDIGITS*sizeof(PlaneObj));
  HFREE(combatStatIndicatorDat.Indicators,422);
  N64memset(combatStatIndicatorDat.array,0,MAXSTATDIGITS);
  HFREE(combatStatIndicatorDat.array,425);
  for (i = 0; i < 10; i++) {
    FREEQB1(combatStatIndicatorDat.borg1Digits[i]);
  }
  CLEAR(&combatStatIndicatorDat);
}
