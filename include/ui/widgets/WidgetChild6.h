// Save file entries, menu children and the Controller Pak sliders.
// Code: src/save/contpak/ContPakSliders.cpp, src/ui/widgets/WidgetMenuChild.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "save/savefiles.h"
#include "ui/GuiAnimation.h"
class WidgetClipText;
class WidgetBorg8;

class WidgetSaveFile : public WidgetMenu {
    public:
    WidgetSaveFile* prev;
    WidgetSaveFile* next;
    WidgetSaveFile();
    // (no destructor declared: the ROM has the compiler-made one, which doesn't set the
    // vtable first; WidgetGroup.cpp emits it)
    virtual void OnShown() = 0;    // pure in the ROM's vtable (0x800CEF60)
    virtual void UpdateArrows() = 0;
    virtual void SnapToLeft();       // slide back to the left edge (boundX0)
};
class WidgetMenuChild:public WidgetMenu {
    public:
    WidgetSaveFile *firstFile; // first file of the list (was field1_0x7c)
    WidgetSaveFile *currFile;  // the file on screen
    WidgetSaveFile *prevFile;  // the file sliding away, until its animation ends
    GuiAnimationManager aniManage; // constructed as GuiAnimationManager(8) in Rev 1
    u32 currFileIndex;
    u32 fileCount;
    u32 canRender;
    WidgetMenuChild(u16 x0,u16 y0,u16 x1,u16 y1);
    ~WidgetMenuChild();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    s32 AddFileWidget(WidgetSaveFile *file);
    void FreeMenu();
    void ShiftRight();
    void ShiftLeft();
    WidgetSaveFile* getCurrFile();
    bool HasPrevFile();
    void MoveWidgets();
    void SetIndex(s32 index);
    void RemovePrevFile();

};

class ControllerPakSliders: public WidgetSaveFile {
    public:
    SaveDatPointers *saveDat;
    WidgetBorg8 *screenshotWidget;
    Borg8Header *screenshotBorg8;
    WidgetClipText *PlayerName;
    WidgetClipText* TimePlayed;
    u32 isEntrySet;
    WidgetBorg8 *PartyPortraits[4];
    u16 fileBounds[4]; // the slider's area x0, y0, x1, y1
    Color32 childCol;
    WidgetBorg8 *arrows;
    WidgetClipText* moreFiles;   // PORT (N10c): the "More Files" label left of the arrow, above the picture
    bool kept;                   // PORT: the autosave from before the last battle (port/last_battle.h): says so
    WidgetClipText* keptLabel;   // PORT: "Before the last battle", above the name
    ControllerPakSliders(SaveDatPointers *dat,s16 *bounds,Color32 *color);
    ~ControllerPakSliders();
    void Free();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    void OnShown();
    void UpdateArrows();
    void SetArrow(u32 index, s16 x, s16 y);
    void SetEntry();
    WidgetBorg8 * GetPortrait(int index);
};
// (Defined after ControllerPakSliders: GCC 2.95 writes vtables in reverse order of
// definition, and the ROM has WidgetBlankFile's vtable first.)
// Widget for showing blank save slot (?)
class WidgetBlankFile: public WidgetSaveFile {
    public:
    BaseWidget* clipTxt;
    const char *str;   // PORT: const (the text it was made with; only read)
    u16 newBoundX0;
    u16 newBoundY0;
    u16 newBoundX1;
    u16 newBoundY1;
    Color32 col94;
    u16 offsetX;   // where the file's contents sit inside its box
    u16 offsetY;
    WidgetBorg8* arrows;
    WidgetClipText* moreFiles;   // PORT (N10c)
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);   // PORT (U65): More Files for the mouse
    WidgetBlankFile(const char* text,u16 (*bounds)[4],Color32 *color,u16 offsetX,u16 offsetY);
    ~WidgetBlankFile();
    void Free();
    void SetArrow(u32 index);
    void SetEntry();
    void OnShown();
    void UpdateArrows();
};
