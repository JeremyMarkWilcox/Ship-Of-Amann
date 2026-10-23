// =============================================================================
// Combat: small number helpers
//
// - sub_square_add_ / sub_square_add_sqrt: distance between two cells of the
//   combat grid (squared, and the real distance).
// - warrior_dividing: divide a skill level, with optional rounding up and
//   limits (the Warrior skill's armor bonus uses it).
//
// Used by: combat (AI, combat entities, path finding).
//
// ROM: 0x67FD0-0x680F0 (Rev 1); yaml name "combat/combatMath"
// =============================================================================
// BUILD: combat/combatMath 67fd0

#include "globals.h"
#include "combat/CombatStruct.h"

// Squared distance between grid cells (x1, y1) and (x2, y2).
u16 sub_square_add_(u8 x1, u8 y1, u8 x2, u8 y2) {
    u16 dx = x1 - x2;
    u16 dy = y1 - y2;
    u16 dx2 = dx * dx;
    u16 dy2 = dy * dy;
    return dx2 + dy2;
}

// Distance between grid cells (x1, y1) and (x2, y2).
u16 sub_square_add_sqrt(u8 x1, u8 y1, u8 x2, u8 y2) {
    return _sqrtf(sub_square_add_(x1, y1, x2, y2));
}

// x / divisor, rounded up if `roundUp`, then kept between `min` and `max`
// (0 means no limit).
u32 warrior_dividing(u8 x, u8 divisor, bool roundUp, u8 min, u8 max) {
    u8 result = x / divisor;
    if (roundUp && x % divisor) result++;
    if (min && result < min) result = min;
    if (max && max < result) result = max;
    return result;
}
