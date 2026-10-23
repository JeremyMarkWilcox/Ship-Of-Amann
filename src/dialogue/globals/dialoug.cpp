// =============================================================================
// Global variables that used to be defined in dialoug.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: dialogue. Globals: dialoug_SFX, dialougemode_pointer, borg_13_pointer, borg13_flag, dialoug_chained, dialoug_next_gamestate, dialoug_active, dialoug_ended_to_state7, borg_short_list, whoDied_short, unusedDialougToggle.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   dialoug_SFX at 0x800DFDA0 (ROM 0xE09A0)
//   dialougemode_pointer at 0x800DFE40 (ROM 0xE0A40)
//   borg_13_pointer at 0x800DFE44 (ROM 0xE0A44)
//   borg13_flag at 0x800DFE48 (ROM 0xE0A48)
//   dialoug_chained at 0x800DFE4C (ROM 0xE0A4C)
//   dialoug_next_gamestate at 0x800DFE50 (ROM 0xE0A50)
//   dialoug_active at 0x800DFE54 (ROM 0xE0A54)
//   dialoug_ended_to_state7 at 0x800DFE58 (ROM 0xE0A58)
//   borg_short_list at 0x800DFE5C (ROM 0xE0A5C)
//   whoDied_short at 0x800DFE8C (ROM 0xE0A8C)
//   unusedDialougToggle at 0x800DFE90 (ROM 0xE0A90)
// =============================================================================

#include "dialogue/dialoug.h"

u32 dialoug_SFX[]={
    0x720,0x721,0x5e7,0x2e8,0x587,0x588,0x58a,0x722,0x723,0x576,
    0x577,0x578,0x57a,0x634,0x635,0x56c,0x56d,0x56e,0x56f,0x638,
    0x637,0x641,0x636,0x639,0x70e,0x70f,0x710,0x711,0x71c,0x71d,
    0x71e,0x71f,0x724,0x725,0x727,0x728,0x72d,0x72e,0x729,0x000};

dialougemode_struct* dialougemode_pointer=NULL;

Borg13Header* borg_13_pointer=NULL;

u32 borg13_flag=0;

u32 dialoug_chained=0;

u32 dialoug_next_gamestate=1;

u32 dialoug_active=0;

u32 dialoug_ended_to_state7=0;

borg_short borg_short_list[]={
    {BORG13_AlaronDies1,0,2},{BORG13_AlaronDies2,0,2},{BORG13_AlaronDies3,0,2},
    {0x4f4,0,3},{0x4fe,0,1},{-1,-1,-1}
};

u16 whoDied_short=0; //uses borg_short.some_num.

u32 unusedDialougToggle=0; //toggled, but not read.
