// =============================================================================
// Combat: finding a path across the battlefield grid
//
// A path is a list of grid cells (x, y). FindPath walks from a start
// cell towards a goal, each time to the free neighbour cell nearest the
// goal, and backs up when it gets stuck. Then the path is made shorter:
// loops are cut out, and runs of steps in the same direction become one
// step. Directions are numbered 0-7, clockwise from "y - 1":
//   7 0 1
//   6 . 2
//   5 4 3
//
// Used by: the combat AI and moving fighters (with the grid in CombatGrid.cpp).
//
// ROM: 0x69230-0x69B10 (Rev 1); yaml name "combat/substructPath"
// All 8 functions match.
// =============================================================================
// BUILD: combat/substructPath 69230

#include "globals.h"
#include "combat/CombatStruct.h"

// Move (x, y) one cell in direction `dir`.
void StepInDirection(CombatSubstructA* grid, u8 dir, s8* x, s8* y) {
    s8 stepX[] = {0, 1, 1, 1, 0, -1, -1, -1};
    STACK_PAD(stepX);
    s8 stepY[] = {-1, -1, 0, 1, 1, 1, 0, -1};
    STACK_PAD(stepY);
    *x += stepX[dir];
    *y += stepY[dir];
}

// Cut loops out of `path` (`count` cells, starting next to (x, y)): when a
// later cell is a neighbour of the cell before path[i], everything between
// is dropped. Returns the new count.
s16 CutPathLoops(CombatSubstructA* grid, s8 x, s8 y, s16 count, s8 (*path)[2]) {
    s8 curX = x;   // the cell before path[i]
    s8 curY = y;
    for (s16 i = 0; i < count - 1; i++) {
        bool cut = false;
        for (u8 dir = 0; dir < 8; dir++) {
            s8 nextX = curX;
            s8 nextY = curY;
            StepInDirection(grid, dir, &nextX, &nextY);
            for (s16 j = count - 1; i < j; j--) {
                if (path[j][0] == nextX && path[j][1] == nextY) {
                    // written this way to match the original: j is reused for the number of cells cut
                    j -= i;
                    count -= j;
                    for (s16 k = i; k < count; k++) {
                        path[k][0] = path[k + j][0];
                        path[k][1] = path[k + j][1];
                    }
                    cut = true;
                    break;
                }
            }
            if (cut) break;
        }
        curX = path[i][0];
        curY = path[i][1];
    }
    return count;
}

// Shorten `path` (`count` cells, starting next to (x, y)): cut its loops,
// then merge each run of steps in the same direction into one step.
// Returns the new count.
s16 ShortenPath(CombatSubstructA* grid, s8 x, s8 y, s16 count, s8 (*path)[2]) {
    count = CutPathLoops(grid, x, y, count, path);
    for (s16 i = 0; i < count - 1; i++) {
        s8 fromX = path[i][0];
        s8 fromY = path[i][1];
        u32 dir = DirectionTo(grid, x, y, fromX, fromY);
        s16 j = i;
        while (j < count - 1 &&
               dir == DirectionTo(grid, fromX, fromY, path[j + 1][0], path[j + 1][1])) {
            j++;
            dir = DirectionTo(grid, fromX, fromY, path[j][0], path[j][1]);
            fromX = path[j][0];
            s32 cellY = path[j][1];  // (the y values go through an int: written this way to match the original)
            fromY = cellY;
        }
        count += i - j;
        s16 from = j;
        for (s16 k = i; k < count; k++, from++) {
            path[k][0] = path[from][0];
            path[k][1] = path[from][1];
        }
        x = path[i][0];
        s32 cellY = path[i][1];
        y = cellY;
    }
    return count;
}

// Score the 8 neighbours of (x, y) for a fighter of `size` cells walking to
// (goalX, goalY): choices[dir] = {squared distance to the goal, dir}, or
// distance 0xFFFF if that cell is taken, already visited or too steep.
// Returns true if no neighbour can be used.
bool RateNeighbours(CombatSubstructA* grid, s8 x, s8 y, s8 goalX, s8 goalY, u16* choices, u8 size) {
    u16* choice = choices;
    s8 nextX, nextY;
    bool stuck = true;
    u32 dir = 0;
    do {
        nextX = x;
        nextY = y;
        StepInDirection(grid, dir, &nextX, &nextY);
        choice[0] = 0xFFFF;
        if (SquareIsFree(grid, nextX, nextY, size) && grid->visited[nextX][nextY] == 0 &&
            CanWalkStep(grid, x, y, nextX, nextY)) {
            stuck = false;
            choice[0] = sub_square_add_(nextX, nextY, goalX, goalY);
            choice[1] = dir;
        }
        dir++;
        choice += 2;
    } while (dir < 8);
    return stuck;
}

// The direction with the smallest distance in `choices` (see RateNeighbours).
u32 BestDirection(CombatSubstructA* grid, u16* choices) {
    u32 best = 0;
    u16 distance = choices[0];
    for (u32 dir = 1; dir < 8; dir++) {
        choices += 2;
        if (*choices < distance) {
            distance = *choices;
            best = dir;
        }
    }
    return best;
}

// Find a path for a fighter of `size` cells from (x, y) to (goalX, goalY).
// The cells go into `path`; returns their number, 0 if there is no way, or
// the grid's diagonal if it took too long.
s16 FindPath(CombatSubstructA* grid, s8 x, s8 y, u8 goalX, u8 goalY, u8 size, s8 (*path)[2]) {
    s16 count = 0;
    u16 choices[8][2];
    STACK_PAD(choices);
    s8 posX = x;
    s8 posY = y;
    u32 i = 0;   // (set twice, written this way to match the original: i starts as a copy of count)
    for (i = 0; i < grid->sizeX; i++) N64memset(grid->visited[i], 0, grid->sizeY);
    // the walkers themselves don't block the way
    MarkSquareFree(grid, x, y, size);
    MarkSquareFree(grid, goalX, goalY, size);
    while ((posX != goalX || posY != goalY) && count < grid->diagonal) {
        if (RateNeighbours(grid, posX, posY, goalX, goalY, choices[0], size)) {
            // stuck: back up one cell (no way at all from the start)
            if (count == 0) count = grid->diagonal;
            else count--;
        }
        else {
            u32 best = BestDirection(grid, choices[0]);
            StepInDirection(grid, choices[best][1], &posX, &posY);
            path[count][0] = posX;
            path[count][1] = posY;
            count++;
            grid->visited[posX][posY] = 1;
        }
    }
    RebuildGrid(grid);
    if (count == grid->diagonal) return count;
    if (count == 0) return 0;
    return ShortenPath(grid, x, y, count, path);
}

// The direction (0-7, see above) from (x0, y0) to (x1, y1); 0 if the same.
u32 DirectionTo(CombatSubstructA* grid, u8 x0, u8 y0, u8 x1, u8 y1) {
    u32 dir = 0;
    if (x0 < x1) {
        if (y0 < y1) dir = 3;
        else if (y1 < y0) dir = 1;
        else dir = 2;
    }
    else if (x1 < x0) {
        if (y0 < y1) dir = 5;
        else if (y1 < y0) dir = 7;
        else dir = 6;
    }
    else if (y0 < y1) dir = 4;
    return dir;
}

// Move (*x, *y) one cell towards (toX, toY).
void StepTowardsCell(CombatSubstructA* grid, u8* x, u8* y, u8 toX, u8 toY) {
    u8 newX = *x;
    u8 newY = *y;
    if (newX < toX) newX++;
    else if (toX < newX) newX--;
    if (newY < toY) newY++;
    else if (toY < newY) newY--;
    *x = newX;
    *y = newY;
}
