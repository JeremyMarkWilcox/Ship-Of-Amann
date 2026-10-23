// =============================================================================
// Borg: the load queue ("alloc queue")
//
// Instead of loading game assets (Borg files: images, scenes, particles...)
// at once, the game can put load requests in a queue. Each request says what
// to load (type and index) and where to store the pointer when it's loaded.
// Every frame Process_queue_B works through the queue: urgent requests are
// loaded right away, the others one at a time when things are quiet, so the
// game doesn't stall.
//
// Used by: the game loop and anything that wants assets loaded in the
// background (with its partner, the free queue, which unloads them).
//
// ROM: 0xCC960-0xCCCB0 (Rev 1; splat name other/allocqueue)
// =============================================================================
// BUILD: other/allocqueue cc960   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "borg/allocQueue.h"
#include "borg/n64Borg.h"
#include "borg/borgHead.h"
#include "borg/borg8.h"
#include "borg/borg12.h"
#include "borg/borg13.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

// Empty the load queue.
void memset_QueueStructB(QueueStructB *queue) {
    queue->items = 0;
    CLEAR(&queue->array);
}

// Does nothing.
void NOOP_800d5d24() {}

// Add a load request: load asset <index> of <type> and store it in *dest.
// extra: only for Borg7 (its particle head). waitForQuiet: don't load it until
// the queue has had no other work for a while (see Process_queue_B).
void AllocAllocQueueItem(QueueStructB *queue, void **dest, void *extra, int index, u16 type, u16 waitForQuiet) {
    QueueStructBItem *entry = &queue->array[queue->items++];
    if (queue->items >= ALLOCQUEUE_QUEUESIZE)
        CRASH("AllocAllocQueueItem", "Too Many Items!\nIncrease ALLOCQUEUE_QUEUESIZE\n");
    if (type >= 9) CRASH("AllocFreeQueueItem", "Unknown Type");

    *dest = NULL;
    entry->BorgSwitch = type;
    entry->waitForQuiet = waitForQuiet;
    entry->pBorg = dest;
    entry->extra = extra;
    entry->BorgIndex = index;
    // (The debug build also checked here that no other request uses the same dest.)
}

// Load one queued asset and store the pointer where the request asked.
void processAllocQueue(QueueStructBItem *entry) {
    if (entry->BorgIndex == 0) return;

    switch (entry->BorgSwitch) {
    case QueueType_Borg7:
        *entry->pBorg = loadBorg7(entry->BorgIndex, (ParticleHeadStruct *)entry->extra);
        break;
    case QueueType_Scene:
        *entry->pBorg = BorgAnimLoadScene(entry->BorgIndex);
        break;
    case QueueType_Borg6:
        *entry->pBorg = loadBorg6(entry->BorgIndex);
        break;
    case QueueType_Borg1:
        *entry->pBorg = getBorgItem(entry->BorgIndex);
        break;
    case QueueType_Borg8:
        *entry->pBorg = loadBorg8(entry->BorgIndex);
        break;
    case QueueType_Borg13:
        *entry->pBorg = loadBorg13(entry->BorgIndex);
        break;
    case QueueType_Widget:
    case QueueType_Other:
        CRASH("src/allocqueue.cpp", "Generic allocations are not supported!");
        break;
    default:
        CRASH("ProcessAllocQueue", "Unknown Item Type");
        break;
    case QueueType_Borg12:
        *entry->pBorg = loadBorg12(entry->BorgIndex);
        break;
    }
}

// Run the load queue once (every frame).
//   urgentOnly == 0: only requests without waitForQuiet are loaded now.
//   Otherwise everything is loaded now.
// If nothing was loaded and the queue has been quiet for 3 frames, one waiting
// request is loaded. Requests not done yet are moved to the front.
void Process_queue_B(QueueStructB *queue, u16 loadAll) {
    u16 loadedNow = 0;
    u32 count = queue->items;
    u16 i;

    if (queue_b_flag) queue_b_flag--;
    if (queue->items == 0) return;
    queue->items = 0;

    for (i = 0; i < count; i++) {
        QueueStructBItem *entry = &queue->array[i];
        if (loadAll || !entry->waitForQuiet) {
            loadedNow++;
            processAllocQueue(entry);
            entry->waitForQuiet = 0;
            queue_b_flag = 3;
        }
    }

    if (loadedNow == 0 && queue_b_flag == 0) {
        for (i = 0; i < count; i++) {
            QueueStructBItem *entry = &queue->array[i];
            if (entry->waitForQuiet) {
                processAllocQueue(entry);
                entry->waitForQuiet = 0;
                queue_b_flag = 3;
                break;
            }
        }
    }

    for (i = 0; i < count; i++) {
        QueueStructBItem *entry = &queue->array[i];
        if (entry->waitForQuiet) {
            queue->array[queue->items++] = *entry;
            if (queue->items != i + 1) entry->waitForQuiet = 0;
        }
    }
}
