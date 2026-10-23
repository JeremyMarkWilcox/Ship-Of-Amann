// The allocation queue: asset loads (Borg files, scenes) requested now and done a few frames later.
// Code: src/borg/AllocQueue.cpp

#pragma once

#include "borg/freeQueue.h" //reruse enums for datatype

#define ALLOCQUEUE_QUEUESIZE 0x20
struct QueueStructBItem {
    void **pBorg;
    void* extra; // passed to the loader (Borg7: its particle head)
    int BorgIndex;
    u16 BorgSwitch;
    u8 waitForQuiet;
    u8 unkf;
};

struct QueueStructB {
    QueueStructBItem array[ALLOCQUEUE_QUEUESIZE];
    u16 items;
};

// Counts down after a load; while it isn't 0, waiting requests stay waiting.
// (Defined in the data block, ROM 0xE71B0 in Rev 1, until that is split.)
extern u16 queue_b_flag;

void memset_QueueStructB(QueueStructB *queue);
void NOOP_800d5d24();
void AllocAllocQueueItem(QueueStructB *Q, void**p, void* extra, int index, u16 type, u16 waitForQuiet); // waitForQuiet: u16 in the ROM (lhu)
void processAllocQueue(QueueStructBItem *entry);
void Process_queue_B(QueueStructB *queue, u16 loadAll); // u16 in the ROM (andi 0xFFFF)
