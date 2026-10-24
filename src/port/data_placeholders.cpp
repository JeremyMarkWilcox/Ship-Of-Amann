// Definitions for global data the N64 build took from the ROM's data block (never written as C++).
// Added in A2 task T6 so the game links. Values are zero, except where noted. The entries marked for
// initial values are filled from the player's ROM at start-up (A3 D4: tools/port/gen_data_table.py).
// ROM offset = N64 address - 0x7FFFF400 (data block 0x800CCEB0-0x800E6660 = ROM 0xCDAB0-0xE7260).

#include "audio/SFX.h"
#include "borg/allocQueue.h"
#include "combat/CombatGui.h"
#include "combat/CombatStruct.h"
#include "combat/Visuals.h"
#include "data/armordb.h"
#include "data/chestdb.h"
#include "data/dialougEnt.h"
#include "data/weapondb.h"
#include "debug/N64Print.h"
#include "dialogue/cinematics.h"
#include "dialogue/dialoug.h"
#include "engine/camera/Camera.h"
#include "engine/crash.h"
#include "game/cheats.h"
#include "game/commonstrings.h"
#include "game/eventFlag.h"
#include "game/game.h"
#include "gameclasses/PlayerData.h"
#include "gameclasses/entity.h"
#include "gameclasses/itemID.h"
#include "gameclasses/spells.h"
#include "globals.h"
#include "ui/font.h"
#include "ui/menuImages.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "world/MiniMap.h"
#include "world/borgMaps.h"
#include "world/wander.h"
#include "world/world.h"

// --- declared in include/audio/SFX.h ---
Audio_manager gAudioManager; // 0x800E3F00: zero in the ROM too (0xE4B00)
DCMManager gDCMManager; // 0x800E4230: zero in the ROM too (0xE4E30)

// --- declared in include/borg/allocQueue.h ---
u16 queue_b_flag; // 0x800E65B0: zero in the ROM too (0xE71B0)

// --- declared in include/combat/CombatGui.h ---
u32 gCombatGuiUnusedToggle; // 0x800E3180: initial values from ROM 0xE3D80, filled at start-up (port/data_image.h)

// --- declared in include/combat/CombatStruct.h ---
u16 gZoneEngineFreed; // no Rev 1 address known; zero assumed (bss), check in A3
u32 some_combat_flag_; // 0x800DB0E0: zero in the ROM too (0xDBCE0)

// --- declared in include/combat/Visuals.h ---
u8 gSpellVisualsActive; // 0x800E3250: zero in the ROM too (0xE3E50)

// --- declared in include/data/armordb.h ---
u8 ArmorList[80]; // 0x800E0C90: initial values from ROM 0xE1890, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/data/chestdb.h ---
ChestDB* gChestDBp; // 0x800E0CE0: zero in the ROM too (0xE18E0)
u8 lootList[64]; // 0x800E0CF0: initial values from ROM 0xE18F0, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/data/dialougEnt.h ---
u8 DialougEntList[48]; // 0x800E0D40: initial values from ROM 0xE1940, filled at start-up (port/data_image.h) (size from the N64 layout)
dialougeEntity_Info dailougEnt_info_array[34]; // 0x800E25B8: initial values from ROM 0xE31B8, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/data/weapondb.h ---
u8 weaponList[112]; // 0x800E2BD0: initial values from ROM 0xE37D0, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/debug/N64Print.h ---
N64PrintStruct* gN64PrintP; // 0x800DDBA0: zero in the ROM too (0xDE7A0)
u16 show_debug_queue; // 0x800DDBA4: zero in the ROM too (0xDE7A4)
u16 ofunc_value; // 0x800DDBA6: zero in the ROM too (0xDE7A6)

// --- declared in include/dialogue/cinematics.h ---
CinematicPointers gCinematicPointers[4]; // 0x800E07C0: initial values from ROM 0xE13C0, filled at start-up (port/data_image.h) (size from the N64 layout)
u8 cinematic_init_flag; // 0x800E0800: initial values from ROM 0xE1400, filled at start-up (port/data_image.h)
u8 cinematic_skip_flag; // 0x800E0801: zero in the ROM too (0xE1401)
CinematicFade *sCFadePs[4]; // 0x800E09D8: initial values from ROM 0xE15D8, filled at start-up (port/data_image.h) (size from the N64 layout)
CinematicFade *sCFadeP; // 0x800E09E8: zero in the ROM too (0xE15E8)
Color32 sCFadeCol; // 0x800E09EC: zero in the ROM too (0xE15EC)
s16 sCFades16; // 0x800E09F0: zero in the ROM too (0xE15F0)
float sCFadeFloat; // 0x800E09F4: zero in the ROM too (0xE15F4)
float sCFadeSpeed; // 0x800E09F8: zero in the ROM too (0xE15F8)
u16 sCFadeRuntime; // 0x800E09FC: zero in the ROM too (0xE15FC)
u16 sCFadeTally; // 0x800E09FE: zero in the ROM too (0xE15FE)
cinematictext_struct *gCinematicTextP; // 0x800E0A00: zero in the ROM too (0xE1600)
u32 cinematic_runtime; // 0x800E0A04: zero in the ROM too (0xE1604)

// --- declared in include/dialogue/dialoug.h ---
SuperMenuClass* supermenuclasses_pointer; // 0x800DF060: zero in the ROM too (0xDFC60)
u32 supermenuclasses_count; // 0x800DF064: zero in the ROM too (0xDFC64)
DialogCallback d_func_A_pointer; // 0x800E4B90: set at run time before use; NULL at start
DialogCallback2 d_func_B_pointer; // 0x800E4B94: set at run time before use; NULL at start
DialogCallback d_func_C_pointer; // 0x800E4B98: set at run time before use; NULL at start

// --- declared in include/engine/camera/Camera.h ---
voxelObject* cameraVoxelPointer; // 0x800DA500: zero in the ROM too (0xDB100)
vec3f* cameraVec3Ptr; // 0x800DA504: zero in the ROM too (0xDB104)
s16 camera_dat; // 0x800DA508: zero in the ROM too (0xDB108)

// --- declared in include/engine/crash.h ---
u8 gCrashFont[95][8]; // 0x800D7B70: initial values from ROM 0xD8770, filled at start-up (port/data_image.h) (size from the N64 layout)
u8 crash_framebuffer[sizeof(CrashBuff) + 0x40]; // 0x800F0EE0: zero-filled (bss) on the N64 too

// --- declared in include/game/cheats.h ---
u16 version_flag; // 0x800DACE6: zero in the ROM too (0xDB8E6)
char** cheatStrings_pointer; // 0x800DEAF0: zero in the ROM too (0xDF6F0)

// --- declared in include/game/commonstrings.h ---
char** commonstrings; // 0x800D79D0: zero in the ROM too (0xD85D0)

// --- declared in include/game/eventFlag.h ---
u16 gamestateShortBitfeild[16]; // 0x800E655C: initial values from ROM 0xE715C, filled at start-up (port/data_image.h)
u16 gamestateShortANDfeild[18]; // 0x800E657C: initial values from ROM 0xE717C, filled at start-up (port/data_image.h)

// --- declared in include/game/game.h ---
u32 gInTrek; // 0x800DB0C0: zero in the ROM too (0xDBCC0)

// --- declared in include/gameclasses/PlayerData.h ---
audioKeyEntryB audioKeyEntryB_ARRAY_800ee9d0[49]; // 0x800DFEA0: initial values from ROM 0xE0AA0, filled at start-up (port/data_image.h) (size from the N64 layout)
u8 audiokey_unk1[26][3]; // 0x800E0028: initial values from ROM 0xE0C28, filled at start-up (port/data_image.h) (size from the N64 layout)
u8 audiokey_unk2[26][3]; // 0x800E0078: initial values from ROM 0xE0C78, filled at start-up (port/data_image.h) (size from the N64 layout)
u8 audiokey_unk3[26][3]; // 0x800E00C8: initial values from ROM 0xE0CC8, filled at start-up (port/data_image.h) (size from the N64 layout)
u8 audiokey_unk4[26][3]; // 0x800E0118: initial values from ROM 0xE0D18, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 u32_ARRAY_800eec98[96]; // 0x800E0168: initial values from ROM 0xE0D68, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 u32_ARRAY_800eee18[126]; // 0x800E02E8: initial values from ROM 0xE0EE8, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 u32_ARRAY_800ef010[184]; // 0x800E04E0: initial values from ROM 0xE10E0, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/gameclasses/entity.h ---
EntityExtra gEntityExtras[222]; // 0x800E0D70: initial values from ROM 0xE1970, filled at start-up (port/data_image.h)
EntityDB* gEntityDB; // 0x800E2870: zero in the ROM too (0xE3470)
u8 entityList[221]; // 0x800E2880: initial values from ROM 0xE3480, filled at start-up (port/data_image.h)
u32 EXP_TNL[43]; // 0x800E2C44: initial values from ROM 0xE3844, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/gameclasses/itemID.h ---
u8 weapons_with_borg5[68]; // 0x800E2960: initial values from ROM 0xE3560, filled at start-up (port/data_image.h) (size from the N64 layout)
ItemID itemID_array[200]; // 0x800E29D0: initial values from ROM 0xE35D0, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/gameclasses/spells.h ---
SpellDB* gSpellDBp; // 0x800E2B70: zero in the ROM too (0xE3770)
u8 SpellList[64]; // 0x800E2B80: initial values from ROM 0xE3780, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/globals.h ---
u16 gDebugFlag; // 0x800D80C0: initial values from ROM 0xD8CC0, filled at start-up (port/data_image.h)
void* appStack_mirror; // 0x800DACE0: zero in the ROM too (0xDB8E0)
u16 doubleGlobalTickerFlag; // 0x800DACE4: zero in the ROM too (0xDB8E4)
void(*freeWidgetFunc)(BaseWidget*); // 0x800DE9E0: set at run time before use; NULL at start
BaseWidget* gPopupWidget; // 0x800DE9E4: zero in the ROM too (0xDF5E4)

// --- declared in include/ui/font.h ---
FontFace font_face[3]; // 0x800DA348: initial values from ROM 0xDAF48, filled at start-up (port/data_image.h)

// --- declared in include/ui/menuImages.h ---
IconDict ItemIcons[286]; // 0x800DEB40: initial values from ROM 0xDF740, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 ItemIconCount; // 0x800DEFB8: initial values from ROM 0xDFBB8, filled at start-up (port/data_image.h)
IconDict SkillIcons[12]; // 0x800DEFBC: initial values from ROM 0xDFBBC, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 SkillIconCount; // 0x800DEFEC: initial values from ROM 0xDFBEC, filled at start-up (port/data_image.h)
IconDict aspectIcons[3]; // 0x800DEFF0: initial values from ROM 0xDFBF0, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 aspectIconCount; // 0x800DEFFC: initial values from ROM 0xDFBFC, filled at start-up (port/data_image.h)
IconDict SchoolIcons[6]; // 0x800DF000: initial values from ROM 0xDFC00, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 SchoolIconCount; // 0x800DF018: initial values from ROM 0xDFC18, filled at start-up (port/data_image.h)
IconDict iconDictSpellSymbol[9]; // 0x800DF01C: initial values from ROM 0xDFC1C, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 iconDictSpellSymbolCount; // 0x800DF040: initial values from ROM 0xDFC40, filled at start-up (port/data_image.h)

// --- declared in include/ui/widgets/WidgetChoiceDia.h ---
void (*gChoiceDiaPrevFreeFunc)(BaseWidget*); // 0x800DF050: set at run time before use; NULL at start

// --- declared in include/world/MiniMap.h ---
MinimapSec_dat minimaps_Gwernia[51]; // 0x800DF120: initial values from ROM 0xDFD20, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat MinimapSec_dat_ARRAY_800edf0c[8]; // 0x800DF3EC: initial values from ROM 0xDFFEC, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat MinimapSec_erromon[13]; // 0x800DF45C: initial values from ROM 0xE005C, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat MinimapSec_ehud[77]; // 0x800DF514: initial values from ROM 0xE0114, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat minimap_sec_mageschool[11]; // 0x800DF94C: initial values from ROM 0xE054C, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat MinimapSec_dat_ARRAY_800ee508[6]; // 0x800DF9E8: initial values from ROM 0xE05E8, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat MinimapSec_dat_ARRAY_800ee55c[5]; // 0x800DFA3C: initial values from ROM 0xE063C, filled at start-up (port/data_image.h) (size from the N64 layout)
MinimapSec_dat minimap_sec_Barrows[25]; // 0x800DFA84: initial values from ROM 0xE0684, filled at start-up (port/data_image.h) (size from the N64 layout)

// --- declared in include/world/borgMaps.h ---
mapDataList mapDataList_Overworld[173]; // 0x800DB1D0: initial values from ROM 0xDBDD0, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_GoblinCamp[20]; // 0x800DB9EC: initial values from ROM 0xDC5EC, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_PortSaiid[22]; // 0x800DBADC: initial values from ROM 0xDC6DC, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Lighthouse[5]; // 0x800DBBE4: initial values from ROM 0xDC7E4, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_GwerniaCastle[43]; // 0x800DBC20: initial values from ROM 0xDC820, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_GwerniaInteriors[12]; // 0x800DBE24: initial values from ROM 0xDCA24, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_MiscInteriors[26]; // 0x800DBEB4: initial values from ROM 0xDCAB4, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Erromon[29]; // 0x800DBFEC: initial values from ROM 0xDCBEC, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Terminor[35]; // 0x800DC148: initial values from ROM 0xDCD48, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Barrow[17]; // 0x800DC2EC: initial values from ROM 0xDCEEC, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_RoogsCave[6]; // 0x800DC3B8: initial values from ROM 0xDCFB8, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_JundarInteriors[27]; // 0x800DC400: initial values from ROM 0xDD000, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_EhudTower[64]; // 0x800DC544: initial values from ROM 0xDD144, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Ugarit[37]; // 0x800DC844: initial values from ROM 0xDD444, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Ugarit2[8]; // 0x800DCA00: initial values from ROM 0xDD600, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_ChaosIsle[7]; // 0x800DCA60: initial values from ROM 0xDD660, filled at start-up (port/data_image.h) (size from the N64 layout)
mapDataList mapDataList_Battlefeild[29]; // 0x800DCAB4: initial values from ROM 0xDD6B4, filled at start-up (port/data_image.h) (size from the N64 layout)
u16 gLoadedMapIndecies[22][30][3]; // 0x800DCC10: zero in the ROM too (0xDD810)
mapDataList* MapDataList_pointer; // 0x800DDB88: zero in the ROM too (0xDE788)

// --- declared in include/world/wander.h ---
u16 enemyHostileFlag; // 0x800DA420: initial values from ROM 0xDB020, filled at start-up (port/data_image.h)

// --- declared in include/world/world.h ---
u8 sSeasonPrecipChance[8]; // 0x800E3080: initial values from ROM 0xE3C80, filled at start-up (port/data_image.h) (size from the N64 layout)
s8 sTerrainPrecipChance[28]; // 0x800E3088: initial values from ROM 0xE3C88, filled at start-up (port/data_image.h) (size from the N64 layout)
float sTerrainPrecipScale[31]; // 0x800E30A4: initial values from ROM 0xE3CA4, filled at start-up (port/data_image.h) (size from the N64 layout)
// --- N64 linker symbols (include/globals.h) ---
// romMain and clear_end marked the start of the code and the end of .bss; only CODESIZE and Boot's
// MemoryCheck use their addresses (memory layout and a debug display). Meaningless on PC; A4 replaces
// the boot memory setup. Defined so the game links.
#include "globals.h"
void* romMain;
void* clear_end;

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/port_data_placeholders.inc"
