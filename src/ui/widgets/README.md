# UI widgets (`src/ui/widgets/`)

Everything the player sees in a menu is a **widget**: a line of text, a
picture, a list, a whole menu. This folder has the widget classes. The menus
built from them are in `src/ui/menus/` (and in other systems, such as
`save/contpak/` and `combat/ui/`).

All files here match the Rev 1 ROM byte for byte. The few functions that
don't match yet are listed under "Still parked" at the end.

## BaseWidget: what every widget has

`BaseWidget` (`include/ui/widgets/BaseWidget.h`, `BaseWidget.cpp`) is the base
class. Its main fields:

| Field | Meaning |
|---|---|
| `posX`, `posY` | where the widget is on the screen |
| `width`, `height` | its size |
| `boundX0/Y0/X1/Y1` | its clip box: nothing is drawn outside it |
| `col` | its colour (`Color32`: R, G, B, A); A is used for fading |
| `borg8` | an optional picture (a Borg8 image) |
| `substruct` | extra data that depends on the widget type (for example `WSMSub` for a scroll menu) |
| `varU8`, `varU16` | free values a menu uses as it likes (often the item or entry a line stands for) |
| `parent`, `child`, `siblingL`, `siblingR`, `link4` | the widget tree: a widget's children are drawn and updated with it |
| `state` | where it is in its life (see "The handler" below) |
| `fadeIn`, `fadeOut` | optional functions that run the fade |
| `UpButtonFunc` ... `CRightButtonFunc` | one *button function* per button (see below) |

### The virtual functions (vtable order)

The order of the virtual functions must be exactly the ROM's, because the
game calls them through the vtable (BaseWidget's vtable is at `0x800D5C10`
in Rev 1). The order is:

1. `~BaseWidget` (destructor)
2. `GetNumber` (the widget type, `WidgetNumber`; pure)
3. `GetWidth`, `GetHeight`
4. `Tick` (update once per frame; pure)
5. `Link`, `Unlink` (add or remove a child)
6. `Render` (draw; pure)
7. `SetColor`
8. `Control` (handle the controller)
9. `UpFunc`, `DownFunc`, `LeftFunc`, `RightFunc`, `AFunc`, `BFunc`
10. `ZFunc`, `LFunc`, `RFunc`, `StartFunc`
11. `CUpFunc`, `CDownFunc`, `CLeftFunc`, `CRightFunc`

Subclasses add their own virtual functions after these. Change this order
only together with whoever keeps `BaseWidget.h`.

### Buttons

`Control()` reads the controller and calls the matching virtual function
(`AFunc()` for A, and so on). By default that calls the widget's *button
function* for that button, if the menu set one:
`BaseWidget* func(BaseWidget* self, BaseWidget* menu)`. That's how menus
react to buttons without a subclass for every screen. The widget a button
function returns tells the caller what happened (often the chosen entry, or
the menu itself to say "close me").

## The handler (`WidgetHandler.cpp`, `WHANDLE`)

The handler keeps the list of open top-level widgets (menus, message boxes),
oldest first. Only the newest one gets the controller. Each frame it moves
every widget through its states (`WidgetS_...`):

- `Init`, `FadedIn`: fading in; then `Running`
- `Running`: `Tick()` every frame
- `Closing`, `Closed`: fading out; once closed it is taken off the list and
  handed to the free queue, which deletes it a little later

Every widget that isn't closed is drawn (`Render()`) each frame.

Menus are opened with `WHANDLE->AddWidget(w)` and closed with
`WHANDLE->FreeWidget(w)`.

## The widget classes

| File | Class | What it is |
|---|---|---|
| `BaseWidget.cpp` | `BaseWidget` | the base class (above) |
| `WidgetMenu.cpp` | `WidgetMenu` | an empty widget that only holds children; the base of every menu |
| `WidgetText.cpp` | `WidgetText` | a block of text that wraps at the clip box |
| `WidgetClipText.cpp` | `WidgetClipText` | one line of text cut off at a left and right edge |
| `WidgetShadowText.cpp` | `WidgetShadowText` | text with a drop shadow (dialogue boxes) |
| `WidgetBorg8.cpp` | `WidgetBorg8` | a picture (icons, portraits, backgrounds) |
| `WidgetDebugBG.cpp` | `WidgetDebugBG` | a plain coloured rectangle (boxes behind menus) |
| `WidgetGroup.cpp` | `WidgetGroup` | a group of widgets that move together |
| `WidgetScrollMenu.cpp`, `WSMControl.cpp` | `WidgetScrollMenu` | a vertical list with a pulsing highlight; the most used list |
| `ScrollMenuGray.cpp` | `WidgetScrollMenuGray` | a scroll menu with grayed-out entries (unused in the game) |
| `FastScrollMenu.cpp` | `WidgetFastScrollMenu` | a quicker scroll menu for long lists of same-height entries |
| `WidgetScrollList.cpp` | `WidgetScrollList` | a list that scrolls smoothly to the highlighted entry |
| `WidgetArrayMenu.cpp` | `WidgetArrayMenu` | a grid of entries (the name entry's letters) |
| `BufferedMenu.cpp` | `WidgetBufferedMenu` | a list too long to build at once; asks for the texts as it scrolls (debug event flag menu) |
| `WidgetScrollArrows.cpp` | `WidgetScrollArrows` | the up and down arrows beside a scrolling list |
| `WidgetMenuChild.cpp` | `WidgetMenuChild`, `WidgetSaveFile` | the sliding list of save files |
| `WidgetTimed.cpp` | `WidgetTimed` | a message that closes itself after some frames |
| `TextPopup.cpp` | (functions) | a message in a dark box, closed with A/B/C (`ErrPopup`) |
| `ChoiceDia.cpp` | `WidgetChoiceDia` + helpers | a box with a question and a list of choices; helpers that build icons and backgrounds |
| `Utilities.cpp` | `Utilities` | helpers that work on any widget: text, colours, bounds, making common widgets |

## How a menu is built

A typical menu is a `WidgetMenu` subclass. In its constructor it:

1. makes its child widgets (titles as `WidgetBorg8`, lines as text widgets,
   a `WidgetScrollMenu` for the choices) and `Link`s them to itself,
2. sets its button functions (`AButtonFunc = ...`),
3. calls `Tick()` once so everything is placed.

Then it is opened with `WHANDLE->AddWidget(menu)`. Each frame the handler
calls the menu's `Tick` and `Render`, which pass on to the children
(`TickChildren`, `RenderChildren`). For examples, see
`src/ui/menus/title/IntroMenu.cpp` (the title menu) and
`src/ui/menus/title/TheatreMenu.cpp` (a list of cinematics).

## Still parked

These functions are built from the ROM's own bytes for now (see
the maintainers' STUCK notes (not in this repository) for what was tried):

- `WidgetFastScrollMenu::AdjustItemsX` (register choices in its second loop)

The scroll menus' `Tick` functions, which compute the highlight's colour pulse,
all match now.
