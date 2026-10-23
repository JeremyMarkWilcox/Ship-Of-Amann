// =============================================================================
// Global variables that used to be defined in party.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game classes. Globals: equip_error_labels, task_failure_labels, price_strings.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   equip_error_labels at 0x800E2ED0 (ROM 0xE3AD0)
//   task_failure_labels at 0x800E2ED4 (ROM 0xE3AD4)
//   price_strings at 0x800E2F74 (ROM 0xE3B74)
// =============================================================================

#include "gameclasses/party.h"

char** equip_error_labels=NULL;

char** task_failure_labels=NULL;

char** price_strings=NULL;
