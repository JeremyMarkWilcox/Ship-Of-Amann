// =============================================================================
// Borg: the free queue
//
// Freeing something that may still be drawn this frame is unsafe, so the
// game puts it in this queue instead. Each request says what kind of thing
// it is (a Borg asset, a widget, plain heap memory) and how many frames to
// wait. Every frame ProcessFreeQueue counts the waits down and frees what is
// due.
//
// Used by: everything that unloads assets or widgets (the FREEQ... macros in
// freeQueue.h), and the game loop, which runs the queue each frame.
//
// ROM: 0xCCCB0-0xCCF20 (Rev 1; first part of splat's other/freequeue)
// =============================================================================
// BUILD: other/freequeue cccb0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "borg/freeQueue.h"
#include "borg/n64Borg.h"
#include "borg/borg8.h"
#include "borg/borg12.h"
#include "borg/borg13.h"
#include "ui/widgets/BaseWidget.h"
#include "engine/heapN64.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

#define FILENAME "src/freequeue.cpp"

// Empty the free queue (may only be called once).
void InitFreeQueueHead(QueueStructA *queue) {
    if (queueHeadFreeFlag) CRASH("InitFreeQueueHead", "called more than once");
    queueHeadFreeFlag = true;
    queue->items = 0;
    CLEAR(&queue->array);
}

// Does nothing.
void NOOP_800d6194() {}

// Add a free request for *ptr (of <type>), to be freed after <wait> frames.
// *ptr is set to NULL right away, so nobody uses it any more.
void AllocFreeQueueItem(QueueStructA *queue, void **ptr, u16 type, u16 wait) {
    QueueStructAItem *entry = &queue->array[queue->items++];
    if (queue->items >= FREEQUEUE_QUEUESIZE)
        CRASH("AllocFreeQueueItem", "Too Many Items!\nIncrease FREEQUEUE_QUEUESIZE\n");
    if (type > QueueType_Borg12) CRASH("AllocFreeQueueItem", "Unknown Type");

    entry->pri = wait;
    entry->BorgSwitch = type;
    entry->BorgPointer = *ptr;
    *ptr = NULL;
}

// Run the free queue once (every frame): free everything that is due, and
// move the rest (one frame closer) to the front of the queue.
void ProcessFreeQueue(QueueStructA *queue) {
    int kept = 0;
    if (queue->items == 0) return;

    for (u16 i = 0; i < queue->items; i++) {
        QueueStructAItem *entry = &queue->array[i];
        if (entry->pri != 0) {
            entry->pri--;
            queue->array[kept++] = *entry;
            continue;
        }
        switch (entry->BorgSwitch) {
        default:
            CRASH("ProcessFreeQueue", "Unknown Item Type");
            break;
        case QueueType_Borg7:
            Borg7_Free((Borg7Header *)entry->BorgPointer);
            break;
        case QueueType_Scene:
            borganim_free((SceneData *)entry->BorgPointer);
            break;
        case QueueType_Borg6:
            passto_borg_6_free((Borg6Header *)entry->BorgPointer);
            break;
        case QueueType_Borg1:
            borg1_free((Borg1Header *)entry->BorgPointer);
            break;
        case QueueType_Borg8:
            borg8_free((Borg8Header *)entry->BorgPointer);
            break;
        case QueueType_Borg13:
            passto_borg13_free((Borg13Header *)entry->BorgPointer);
            break;
        case QueueType_Widget:
            delete (BaseWidget *)entry->BorgPointer;
            break;
        case QueueType_Other:
            HFREE(entry->BorgPointer, 170);
            break;
        case QueueType_Borg12:
            free_borg_12((Borg12Header *)entry->BorgPointer);
            break;
        }
    }
    queue->items = kept;
}
