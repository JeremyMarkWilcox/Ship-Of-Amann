// =============================================================================
// UI widgets: the widget handler (WHANDLE)
//
// The handler keeps the list of open top-level widgets (menus, text boxes),
// oldest first (head) to newest (tail, the one that gets the buttons). Each
// frame it runs every widget's state:
//   - WidgetS_Init / FadedIn: fade in; once faded in, start running
//   - WidgetS_Running: update
//   - WidgetS_Closing / Closed: fade out; once closed, take it off the list
//     and hand it to the free queue (it is deleted later)
// and draws every widget that isn't closed.
//
// Used by: the game modes (tick_and_render_widgets), and every menu that
// opens or closes widgets (WHANDLE->AddWidget ...).
//
// ROM: 0xADC50-0xAE100 (Rev 1)
// Data: Tick's jump table (0x800D5BF0); gWidgetHandlerFont, font_pointer and
//   queue_struct_pointer still wait in src/pending_globals.
// =============================================================================
// BUILD: widget/handler adc50

#include "globals.h"
#include "engine/crash.h"
#include "borg/freeQueue.h"
#include "ui/widgets/handler.h"
#include "port/picture.h"   // PORT (stage H5): the side scope
#include "port/mouse_menu.h"  // PORT (U64): BACK

// Start with no widgets; `font` is the font widgets draw text with.
u8 WidgetHandler::Init(FontStruct* font) {
    head = NULL;
    tail = NULL;
    gWidgetHandlerFont = font;
    font_pointer = font;
    return true;
}

// Hand every widget to the free queue.
WidgetHandler::~WidgetHandler() {
    BaseWidget* w = head;
    while (w) {
        BaseWidget* next = head->siblingR;
        head = next;
        if (next) next->siblingL = NULL;
        AllocFreeQueueItem(queue_struct_pointer, (void**)&w, QueueType_Widget, 0);
        w = head;
    }
}

// Run the widgets' states for `frames` frames (the widgets go once through
// the list; later frames only check for a closed one). Returns the last
// widget's state, or WidgetS_Closed as soon as a widget has closed.
u8 WidgetHandler::Tick(u8 frames) {
    u8 state = 0;
    BaseWidget* w = head;   // (in memory: the free queue gets its address)
    for (u8 i = 0; i < frames; i++) {
        while (w != NULL) {
            BaseWidget* next = w;   // (written this way to match the original: the next widget read in two steps)
            next = next->siblingR;
            state = w->state;
            switch (state) {
                case WidgetS_Init:
                case WidgetS_FadedIn:
                    if (w->RunFadeIn() == WidgetS_FadedIn) {
                        w->SetState(WidgetS_Running);
                        w->Tick();
                        state = w->state;
                        w = w->siblingR;
                    }
                    break;
                case WidgetS_Running:
                    w->Tick();
                    state = WidgetS_Running;
                    w = w->siblingR;
                    break;
                case WidgetS_Closing:
                case WidgetS_Closed:
                    if (w->RunFadeOut() == WidgetS_Closed) {
                        FreeWidget(w);
                        state = WidgetS_Closed;
                        AllocFreeQueueItem(queue_struct_pointer, (void**)&w, QueueType_Widget, 0);
                    }
                    else state = WidgetS_Closing;
                    break;
            }
            w = next;
        }
        if (state == WidgetS_Closed) return state;
    }
    return state;
}

// Start closing the widget `w`. Returns false if it isn't open.
u8 WidgetHandler::StopWidget(BaseWidget* w) {
    for (BaseWidget* x = head; x != NULL; x = x->siblingR) {
        if (x == w) {
            x->SetState(WidgetS_Closing);
            return true;
        }
    }
    return false;
}

// Pass the buttons to the newest widget, if it is running.
BaseWidget* WidgetHandler::Control(ControllerFull* input) {
    BaseWidget* w = tail;
    if (w != NULL && w->state == WidgetS_Running) return w->Control(&input->contAidyn);
    return NULL;
}

// Add `w` as the newest widget (it gets the buttons).
u8 WidgetHandler::AddWidget(BaseWidget* w) {
    if (w == NULL) return true;
    if (head == NULL) head = w;
    else {
        for (BaseWidget* x = tail; x != NULL; x = x->siblingL) {
            if (x == w) CRASH("Widget already added to the handler", "./src/widgethandler.cpp");
        }
        tail->siblingR = w;
        w->siblingL = tail;
    }
    tail = w;
    return true;
}

// Take the newest widget off the list and return it (NULL if there is none).
BaseWidget* WidgetHandler::RemoveWidget() {
    BaseWidget* w = tail;
    if (w == NULL) return NULL;
    BaseWidget* prev = w->siblingL;
    tail = prev;
    if (prev) prev->siblingR = NULL;
    else head = NULL;
    w->siblingL = NULL;
    return w;
}

// The newest widget.
BaseWidget* WidgetHandler::GetTail() {
    return tail;
}

// Take `w` off the list (it isn't deleted). Returns false if it isn't open.
u8 WidgetHandler::FreeWidget(BaseWidget* w) {
    for (BaseWidget* x = head; x != NULL; x = x->siblingR) {
        if (x == w) {
            if (x->siblingL) x->siblingL->siblingR = x->siblingR;
            else head = head->siblingR;
            if (x->siblingR) x->siblingR->siblingL = x->siblingL;
            else tail = tail->siblingL;
            return true;
        }
    }
    return false;
}

// Draw the widgets, oldest first, up to the first closed one.
Gfx* WidgetHandler::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    for (BaseWidget* w = head; w != NULL && w->state != WidgetS_Closed; w = w->siblingR) {
        Port_PictureSideScope side(w->portSide);   // PORT (stage H5): a piece at the window's side when wide
        g = w->Render(g, x0, y0, x1, y1);
    }
    // PORT (U64, U65): the menus' BACK, bottom-left, over them (the game's own handler only: a page's handler for its
    // message boxes draws in the middle of the menus)
    if (this == WHANDLE) g = Port_MouseBackDraw(g);
    return g;
}
