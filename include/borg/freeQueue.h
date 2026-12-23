// The free queue: assets to free a few frames later, once nothing draws them any more.
// Code: src/borg/FreeQueue.cpp

#pragma once

#include "typedefs.h"

struct QueueStructAItem {
    void* BorgPointer;
    u16 BorgSwitch; // u16 in the ROM (lhu)
    u16 pri;        // frames to wait before freeing; u16 in the ROM (lhu)
};
// PORT FIX: 0x2000 (0x100 in the ROM). A door, a load or a rescue drops the models of all nine cells at once, and DRAW
// DISTANCE keeps more of them loaded (scenery from two or three times as far, a ring or two of far cells): in the thick of
// a forest that was over 256, and the game stopped with "Too Many Items! Increase FREEQUEUE_QUEUESIZE".
#define FREEQUEUE_QUEUESIZE 0x2000
struct QueueStructA {
    QueueStructAItem array[FREEQUEUE_QUEUESIZE];
    u16 items;
    u16 unk802; // unused; was "field79_0x1e26" in GlobalsAidyn (it is part of this struct: gGlobals.CommonStrings is at 0x2050 in the ROM)
};

extern u16 queueHeadFreeFlag;

enum QueueTypes{
    QueueType_Borg7,
    QueueType_Scene,
    QueueType_Borg6,
    QueueType_Borg1,
    QueueType_Borg8,
    QueueType_Borg13,
    QueueType_Widget,
    QueueType_Other,
    QueueType_Borg12,
};

#define FREEQ(p,type) AllocFreeQueueItem(&gGlobals.QueueA,(void**)&p,QueueType_##type,0)
#define FREEQB7(p) FREEQ(p,Borg7) //Add Borg7 item to free queue
#define FREEQSCENE(p) FREEQ(p,Scene) //Add scene item to free queue
#define FREEQB6(p) FREEQ(p,Borg6) //Add Borg6 item to free queue
#define FREEQB1(p) FREEQ(p,Borg1) //Add Borg1 item to free queue
#define FREEQB8(p) FREEQ(p,Borg8) //Add Borg8 item to free queue
#define FREEQB13(p) FREEQ(p,Borg13) //Add Borg13 item to free queue
#define FREEQW(p) FREEQ(p,Widget) //Add widget to free queue
#define FREEQBP(p) FREEQ(p,Other) //Add some alloc'd item to free queue
#define FREEQB12(p) FREEQ(p,Borg12) //Add Borg12 item to free queue


void InitFreeQueueHead(QueueStructA *queue);
void NOOP_800d6194();
void AllocFreeQueueItem(QueueStructA *queue, void **ptr, u16 type, u16 wait);
void ProcessFreeQueue(QueueStructA *queue);