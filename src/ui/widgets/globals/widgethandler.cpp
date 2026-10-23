// =============================================================================
// Global variables of widget/handler (src/ui/widgets/WidgetHandler.cpp)
//
// WidgetHandler.cpp only declares them (extern) because build_rom.sh can't
// place a file's .data/.bss yet. Move these definitions there once it can.
// This file is not built yet.
// ROM: no code here; these variables live in the ROM's data block (.data/.bss).
// =============================================================================

#include "ui/widgets/handler.h"

FontStruct* gWidgetHandlerFont = NULL;   // the font WidgetHandler::Init was given
QueueStructA* queue_struct_pointer = NULL;
