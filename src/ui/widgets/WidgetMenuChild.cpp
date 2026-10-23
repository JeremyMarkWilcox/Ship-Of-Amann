// =============================================================================
// UI widgets: the sliding list of save files (WidgetMenuChild, WidgetSaveFile)
//
// The save file chooser. The save files (WidgetSaveFile subclasses, e.g.
// ControllerPakSliders) form a linked list; one is on screen, and
// ShiftLeft/ShiftRight slide the next one in from the side while the current
// one slides out (with GuiAnimatorS16 animations).
//
// Used by: the controller pak and save menus.
//
// ROM: 0x2C360-0x2CBE0 (Rev 1). A file of its own: it starts on a 16-byte
//   border right after WidgetGroup, and its constants start on a 16-byte
//   border too (8 zero bytes of padding after WidgetGroup's vtable). Only
//   WidgetGroup's functions use WidgetGroup's "" string.
// Data: the vtables of WidgetMenuChild (0x800CEE90) and WidgetSaveFile
//   (0x800CEF60).
// =============================================================================
// BUILD: widget/MenuChild 2c360

#include "globals.h"
#include "ui/widgets/WidgetChild6.h"
#include "ui/widgets/Utilities.h"

// How many frames a save file takes to slide in or out.
#define SLIDE_FRAMES 60

// Slide back to the left edge of the clip box (boundX0), children too.
void WidgetSaveFile::SnapToLeft() {
    s16 dx = posX - boundX0;
    if (dx != 0) {
        posX = boundX0;
        Utilities::MoveWidget(this, dx, 0);
    }
}

// Make an empty save file chooser that shows its files in the given box.
WidgetMenuChild::WidgetMenuChild(u16 x0, u16 y0, u16 x1, u16 y1)
    : WidgetMenu(), firstFile(NULL), currFile(NULL), prevFile(NULL), aniManage(8) {
    boundX0 = x0;
    boundY0 = y0;
    boundX1 = x1;
    currFileIndex = 0;
    fileCount = 0;
    canRender = false;
    boundY1 = y1;
}

// Delete all files.
WidgetMenuChild::~WidgetMenuChild() {
    FreeMenu();
}

// Draw the menu inside both clip boxes (once MoveWidgets has run).
Gfx* WidgetMenuChild::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (!canRender) return g;
    u16 left = boundX0;
    u16 top = boundY0;
    u16 right = boundX1;
    u16 bottom = boundY1;
    if (left < x0) left = x0;
    if (x1 < right) right = x1;
    if (top < y0) top = y0;
    if (y1 < bottom) bottom = y1;
    return WidgetMenu::Render(g, left, top, right, bottom);
}

// Run the slide animations; drop the old file once they are over.
u8 WidgetMenuChild::Tick() {
    if (currFile) currFile->SnapToLeft();
    if (prevFile) prevFile->SnapToLeft();
    // written this way to match the original: the animation manager through a pointer
    GuiAnimationManager* anims = &aniManage;
    anims->Tick(1);
    if (prevFile && anims->present == 0) RemovePrevFile();
    return WidgetMenu::Tick();
}

// Add a file at the end of the list (the first one is shown). Returns its
// index, or 0 for no file.
s32 WidgetMenuChild::AddFileWidget(WidgetSaveFile* file) {
    if (file == NULL) return 0;
    s32 index = fileCount++;
    if (currFile == NULL) {
        firstFile = file;
        currFile = file;
        file->next = NULL;
        file->prev = NULL;
        Link(currFile);
        currFile->OnShown();
    }
    else {
        WidgetSaveFile* last = currFile;
        while (last->next != NULL) last = last->next;
        last->next = file;
        file->prev = last;
        file->next = NULL;
        return index;   // (written this way to match the original: a return in each branch)
    }
    return index;
}

// Delete all files: the ones after the current one, the ones before it,
// then the current one.
void WidgetMenuChild::FreeMenu() {
    if (currFile == NULL) return;
    aniManage.Clear();
    RemovePrevFile();
    currFile->UpdateArrows();
    // written this way to match the original: both loops as `while ((del = f) != NULL)`,
    // so neither is turned around by the compiler
    WidgetSaveFile* del;
    WidgetSaveFile* f = currFile->next;
    while ((del = f) != NULL) {
        del->prev = NULL;
        f = del->next;
        delete del;
    }
    f = currFile->prev;
    while ((del = f) != NULL) {
        del->next = NULL;
        f = del->prev;
        delete del;
    }
    Unlink(currFile);
    delete currFile;
    currFile = NULL;
    firstFile = NULL;
    fileCount = 0;
    canRender = false;
}

// Show the next file: the current one slides out to the left, the next one
// slides in from the right.
void WidgetMenuChild::ShiftRight() {
    if (currFile == NULL) return;
    WidgetSaveFile* next = currFile->next;
    if (next == NULL) return;
    s16 width = currFile->boundX1 - boundX0;   // slide out by one box width
    aniManage.AddItem(new GuiAnimatorS16(&currFile->posX, currFile->posX - width, SLIDE_FRAMES, &double_array_1));
    prevFile = currFile;
    currFile = next;
    next->OnShown();
    Link(currFile);
    Utilities::MoveWidget2(currFile, boundX1, currFile->posY);
    aniManage.AddItem(new GuiAnimatorS16(&currFile->posX, boundX0, SLIDE_FRAMES, &double_array_1));
    currFileIndex++;
}

// Show the previous file: the current one slides out to the right, the
// previous one slides in from the left.
void WidgetMenuChild::ShiftLeft() {
    if (currFile == NULL) return;
    WidgetSaveFile* prev = currFile->prev;
    if (prev == NULL) return;
    aniManage.AddItem(new GuiAnimatorS16(&currFile->posX, boundX1, SLIDE_FRAMES, &double_array_1));
    prevFile = currFile;
    currFile = prev;
    s16 inX = prevFile->posX - (boundX1 - prevFile->posX);
    prev->OnShown();
    Link(currFile);
    Utilities::MoveWidget2(currFile, inX, currFile->posY);
    aniManage.AddItem(new GuiAnimatorS16(&currFile->posX, boundX0, SLIDE_FRAMES, &double_array_1));
    if (currFileIndex) currFileIndex--;
}

// The file on screen.
WidgetSaveFile* WidgetMenuChild::getCurrFile() {
    return currFile;
}

// Is a file still sliding away?
bool WidgetMenuChild::HasPrevFile() {
    return prevFile != NULL;
}

// Put the files in place: the ones before file number currFileIndex off
// screen to the left, that one on screen, the ones after it to the right.
void WidgetMenuChild::MoveWidgets() {
    s32 i = 0;
    if (firstFile == NULL) return;
    currFile->UpdateArrows();
    Unlink(currFile);
    s32 leftX = boundX0 - (boundX1 - boundX0);
    WidgetSaveFile* f = firstFile;
    while (f->next != NULL) {
        Utilities::MoveWidget2(f, leftX, f->posY);
        if (i == currFileIndex) break;
        i++;
        f = f->next;
    }
    currFileIndex = i;
    currFile = f;
    f->OnShown();
    Link(currFile);
    Utilities::MoveWidget2(f, boundX0, f->posY);
    for (f = f->next; f != NULL; f = f->next) Utilities::MoveWidget2(f, boundX1, f->posY);
    canRender = true;
}

// Set the number of the file to show.
void WidgetMenuChild::SetIndex(s32 index) {
    currFileIndex = index;
}

// Take the file that slid away off the menu.
void WidgetMenuChild::RemovePrevFile() {
    if (prevFile) {
        prevFile->UpdateArrows();
        Unlink(prevFile);
        prevFile = NULL;
    }
}


// Make an unlinked save file widget.
// (WidgetSaveFile has no destructor of its own: the ROM has the compiler-made one,
// right here before this constructor. `inline` makes GCC emit this constructor after
// it, at the end of the file, like the ROM; it is still a normal global function.)
inline WidgetSaveFile::WidgetSaveFile() : WidgetMenu() {
    prev = NULL;
    next = NULL;
}
