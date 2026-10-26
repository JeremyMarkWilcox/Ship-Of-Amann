// =============================================================================
// UI widgets: the combat radar
//
// The small round radar in the bottom right corner during combat. Every
// fighter is a 2x2 dot, placed around the centre (the fighter the camera
// follows) as seen from the camera's direction:
//   yellow = the focused fighter, green = allies, red = enemies.
// In some combat states, fighters who may still act pulse (the glow), the
// others are dimmed. Dots further than 20 pixels stay on the edge, dimmed.
//
// Used by: the combat screen.
//
// ROM: 0x8E920-0x8EFB0 (Rev 1; splat name unk_8e920)
// =============================================================================
// BUILD: unk_8e920 8e920   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/CombatRadar.h"
#include "combat/CombatStruct.h"
#include "port/image2d.h"   // PORT (stage F)

#define RADAR_RADIUS 20.0f   // dots further out stay on the edge
#define DOT_BRIGHT 150

// The game's compiler gave every local array or struct a 64-byte stack slot.
// GCC 2.95.2 doesn't, so each one is followed by padding up to 64 bytes.
// PORT: a matching aid (reserved the rest of the 64-byte stack slot the game's compiler gave a
// local); a no-op on PC, like STACK_PAD. (With 8-byte pointers the size went negative.)
#define SLOT_PAD(var)

// The radar with its compass ring, at the bottom right of the screen.
WidgetCombatRadar::WidgetCombatRadar() : BaseWidget() {
    posX = SCREEN_WIDTH - 46;
    posY = SCREEN_HEIGHT - 41;
    portSide = 1;   // PORT (stage H5): at the window's right side when wide
    col.A = 164;
    glow = 0;
    glowDelta = -4;
    compass = WidgetB8(BORG8_CompassRing);
    compass->posX = posX - (compass->GetWidth() / 2) + 1;
    compass->posY = posY - (compass->GetHeight() / 2) + 1;
    compass->col.A = col.A;
    BaseWidget::Link(compass);
}

// Destructor: nothing of its own to free.
WidgetCombatRadar::~WidgetCombatRadar() {}

// Let the glow pulse between -150 and 0.
u8 WidgetCombatRadar::Tick() {
    glow += glowDelta;
    if (glow < -150) {
        glow = -150;
        glowDelta = -glowDelta;
    }
    else if (glow > 0) {
        glow = 0;
        glowDelta = -glowDelta;
    }
    compass->col.A = col.A;
    return TickChildren();
}

// Is this fighter one of the spell's chosen targets (non-zero: yes)?
int IsChosenSpellTarget(playerData *actor) {
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        if (gGlobals.combatActors[i] == actor) return gCombatP->substruct2[1].chosen[i];
    }
    return 0;
}

// Draw the compass ring, then one dot per fighter.
Gfx *WidgetCombatRadar::Render(Gfx *g, s16 x0, s16 y0, s16 x1, s16 y1) {
    Port_Image2DScope port2d(PORT_2D_COMBAT);   // PORT (stage F): the 2D filter's kind (the radar's picture)
    Gfx *gfx = RenderChildren(g, x0, y0, x1, y1);
    Camera_struct *camera = &gCamera;   // (a pointer, as in the ROM)
    vec3f centre = PHANDLE.combatActors[PHANDLE.cameraFocus].collision.pos;
    SLOT_PAD(centre);
    vec2f centre2d;
    SLOT_PAD(centre2d);
    vec2f cameraDir;
    SLOT_PAD(cameraDir);
    vec2f offset;
    SLOT_PAD(offset);
    vec2f dot;
    SLOT_PAD(dot);
    centre2d.x = centre.x;
    centre2d.y = centre.z;
    cameraDir.x = -camera->rotationXZ.y;
    cameraDir.y = camera->rotationXZ.x;
    for (u16 i = 0; i < PHANDLE.max_player; i++) {
        playerData *actor = &PHANDLE.combatActors[i];
        if (actor == NULL || actor->state == 0) continue;

        if (i == PHANDLE.cameraFocus) {
            col.R = DOT_BRIGHT;
            col.G = DOT_BRIGHT;
        }
        else if (actor->combatAlly) {
            col.R = 0;
            col.G = DOT_BRIGHT;
        }
        else {
            col.R = DOT_BRIGHT;
            col.G = 0;
        }
        col.B = 0;
        if (gGlobals.combatBytes[0] == CombatState_18 || gGlobals.combatBytes[0] == CombatState_10 ||
            gGlobals.combatBytes[0] == CombatState_11) {
            if (IsChosenSpellTarget(actor)) {
                if (col.R) col.R += glow;
                if (col.G) col.G += glow;
                if (col.B) col.B += glow;
            }
            else {
                col.R >>= 1;
                col.G >>= 1;
                col.B >>= 1;
            }
        }

        // the fighter's place on the ground, turned to the camera's view
        offset.x = actor->collision.pos.x - centre2d.x;
        offset.y = actor->collision.pos.z - centre2d.y;
        dot.x = (offset.x * cameraDir.x + offset.y * cameraDir.y) * 0.5f;
        dot.y = (offset.x * cameraDir.y - offset.y * cameraDir.x) * 0.5f;
        if (Vec2Length(&dot) > RADAR_RADIUS) {
            col.R >>= 1;
            col.G >>= 1;
            col.B >>= 1;
            Vec2Normalize(&dot);
            dot.x *= RADAR_RADIUS;
            dot.y *= RADAR_RADIUS;
        }
        u16 dotX = posX + (u16)dot.x;
        u16 dotY = posY - (u16)dot.y;
        float bright = gGlobals.brightness;
        gfx = DrawRectangle(gfx, dotX, dotY, dotX + 2, dotY + 2,
                            (u8)(col.R * bright), (u8)(col.G * bright),
                            (u8)(col.B * bright), (u8)(col.A * bright));
    }
    return gfx;
}

// The widget's type number.
u32 WidgetCombatRadar::GetNumber() { return WidgetN_Other; }
