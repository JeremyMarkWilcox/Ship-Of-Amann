# The menus (src/ui/menus/) and the ui/ top files

This folder holds the game's menus: the pause menu with its three pages, the
shops and trainers, the crafting menus, the options, the title screen menu,
and a few smaller screens (journal, name entry, trap, credits). The files
directly in `src/ui/` are the 2D pieces the menus and the game screen share:
the font, icons, portraits, the sundial and the animation helpers.

Every `.cpp` here is one original file of the ROM. Its header block says what
it does and where it sits in the ROM. This guide is the map that connects them.

## How a menu is built

Menus are trees of **widgets**. A widget is anything on screen that can
draw itself and react to the controller: a picture, a line of text, a list,
or a whole menu page.

- **`BaseWidget`** (`include/ui/widgets/BaseWidget.h`) is the class all widgets
  derive from. It has:
  - a position (`posX`, `posY`), a size and a clip box (`bound*`), a colour
    `col` (its alpha is used for fading), and an optional Borg8 picture;
  - links to other widgets: `parent`, `child` and the siblings
    (`siblingL`/`siblingR`). `Link(w)` adds `w` as a child; a widget's
    `Render` and `Tick` usually just pass on to its children;
  - two kinds of button handlers:
    - **virtual functions** (`AFunc`, `BFunc`, `UpFunc`, ...), for classes
      that handle their own buttons (most menus override these);
    - **function pointers** (`AButtonFunc`, `UpButtonFunc`, ...), set at run
      time, for plain widgets that get their behaviour from the menu that
      made them (e.g. the options page's `options_func_*`, the calendar's
      `Calendar_*Func`);
  - `varU8`/`varU16`: two free values each widget type uses its own way
    (a list row's item id, a slot number, a party member...);
  - `substruct`: a pointer to a type-specific struct with more data
    (e.g. `OptionsConfigSubstruct`, `WCSub`, `WSMSub`);
  - `state`: running, fading in, fading out, closing. Widgets that close
    fade out first, then put themselves on the free queue.
- **`WidgetMenu`** (`include/ui/widgets/WidgetMenu.h`) is the base of the menu
  pages. Most menu classes here derive from it.
- **Building blocks** from `src/ui/widgets/`: Borg8
  pictures (`WidgetB8`), clipped text (`WClipTXT`, `WidgetClipText`), scrolling
  lists (`WidgetScrollMenu`, `WidgetFastScrollMenu`), choice boxes
  (`WidgetChoiceDia`), popups (`TextPopup`, `ErrPopup`), the Controller Pak
  screen.
- **`WidgetHandler`** (`WHANDLE`, `include/ui/widgets/handler.h`) owns every
  widget tree on screen. Once per frame `tick_and_render_widgets()`
  (`src/ui/WidgetTick.cpp`) lets each tree update itself (`Tick`) and then
  draws it (`Render`). A new popup is shown with `WHANDLE->AddWidget(w)`.
- **Animations** (`include/ui/GuiAnimation.h`): small objects that move a
  number from one value to another over some frames, such as a fade, a
  slide or a growing bar. Each one has `elapsed` and `spd` (the whole time).
  A `GuiAnimationManager` keeps a list of running ones and steps them every
  frame (`src/ui/GuiAniManager.cpp`). `GuiAnimatorL` (`GuiAnimationL.cpp`)
  runs another animator and frees a widget when it ends ("fade out, then
  free").
- **Shared pause-menu state** sits in `gGlobals.pause` (`PauseVars`): the
  page scroll position, the shop/trainer in use (`Shopkeep`, `ShopSpells`,
  `shopSkills`, `shopInv`) and the widgets the pages share.

A typical menu class has a constructor that makes its child widgets and
links them, an `InitMenu`/`Init` that fills it with data, a `Tick` that runs
its animations, button functions, and `GetNumber` (the widget kind; most
menu parts return `WidgetN_Other`). Button handlers often live in a second
file with a `Control` name (`DollMenuControl.cpp`, `OptionsControl.cpp`...).
Those were separate files in the original source too.

## The parts

### Pause menu: `party/`
The pause menu (`PauseWidget`, which the original code calls the
"BigAssMenu") has three pages side by side: options (0), the party menu (1)
and the calendar (2). L/R and the C buttons scroll between them, while a 3D
scene (a Borg7 animation) plays behind them.

| File | What it is |
|---|---|
| `BigAssMenu.cpp` | makes the pause menu and its pages |
| `BigAssMenuOpen.cpp` | the opening/closing fades and the page-scrolling buttons |
| `DollMenu.cpp`, `DollMenuControl.cpp` | the party ("doll") page: portraits, health/gold, equipment slots, the lists, and the trainer or barter part when there is one; C-left/C-right switch the member |
| `DollMenuPortraits.cpp` | the portraits row at the top (the chosen member big) |
| `HealthGold.cpp` | the health bar, HP, level and gold box |
| `DollEquipMenu.cpp` | the 15 equipment slot icons around the character |
| `DollMenuLists.cpp`, `DollMenuListsControl.cpp` | the four lists (inventory, spells, skills, stats); L/R slide between them; after a battle they show training costs |
| `MenuSpells.cpp`, `MenuSpellsControl.cpp` | the trainer part: the spells and skills a trainer teaches, with prices |
| `ItemDetail.cpp` | the C-down details panel for items, weapons, armour, spells, skills and stats |
| `SuperMenuClasses.cpp` | a small cache of loaded menu pictures (used by the dialogue menus) |

### Lists, shops and trainers: `shops/`
`WidgetTrainShop` (`TrainShop.cpp`) is the base: a scrolling list with a
title and arrows. The lists of the party page derive from it, and each has
its own row widget:

| List | Row widget | Notes |
|---|---|---|
| `WidgetInvShop` (`InvShop.cpp`, `InvShopControl.cpp`) | `SMIItem` | the inventory: carried items first, then the party's or the shop's; A equips/uses/takes off |
| `WidgetSpellTrain` (`SpellTrain.cpp`) | `WidgetSpellEntry` (`SpellEntry.cpp`) | the member's spells, or a trainer's |
| `WidgetSkillTrain` (`SkillTrain.cpp`) | `WidgetSkillInfo` (`SkillInfo.cpp`) | the member's skills, or a trainer's; crafting skills open their crafting menu |
| `WidgetStatTrain` (`StatTrain.cpp`) | `SMStatItem` | stats; after a battle A raises one for XP |

Training asks first (a `WidgetChoiceDia`), and "yes" (`WST_AButtonFunc`)
trains the lesson. The prices go through the globals `gold_train_price`,
`exp_train_price`, `gold_magic_price`, `exp_magic_price` and
`stat_EXP_price`. Lady Oriana trains for free.

`Barter.cpp` is the shop and loot screen: the other side's list next to the
party's, with the gold value of the highlighted item. `BarterConfirm.cpp` is
the "sell or drop how many?" box.

### Crafting: `crafting/`
`WidgetCrafting` (`Crafting.cpp`) is the shared popup: a list moved by
Up/Down, B to close, and a result message. On top of it:
- `PotionCraft.cpp`: alchemy, 15 recipes (`potionRecipies`);
- `ArmorCraft.cpp`: 5 recipes that turn hides into armour (`ArmorRecipies`);
- `HealerMenu.cpp`: Lay On Hands, Heal With Herbs, Restore.

### Options: `options/`
- `OptionsMenu.cpp` + `OptionsControl.cpp`: the options page of the pause
  and title menus. It shows one of four pages at a time and cross-fades
  between them: the main list, the settings page, the theatre and the
  Controller Pak screen.
- `OptionsConfig.cpp` + `OptionsConfigControl.cpp`: the settings page
  (sound and music volume with sliders, screen resolution, renaming the hero).

### Title screen: `title/`
- `IntroMenu.cpp` + `IntroMenuControl.cpp`: "Press Start", then New Game /
  Load Game / Options over the title flycam.
- `TheatreMenu.cpp` + `TheatreMenuControl.cpp`: replay the cinematics already
  seen.
- `Credits.cpp`: the credits, faded in group by group, then scrolling.

### Smaller screens (files directly in `menus/`)
- `Calendar.cpp` + `CampMenuController.cpp`: the pause menu's third page:
  today's date, the world map and the city markers, and "camp" / "journal".
- `WorldMap.cpp`: the world map pieces that appear as the party explores.
- `Journal.cpp`: the story entries unlocked so far (from an encrypted ROM text block).
- `InputMenu.cpp` + `InputMenuController.cpp`: the name entry screen.
- `TrapMenu.cpp`: "There's a dangerous trap!" with Disarm / Exit.
- `MenuPrompt.cpp`: a one-line hint in the side panel ("first potion / first spell").

### The ui/ top files
| File | What it is |
|---|---|
| `Font.cpp` | the font engine: Borg8 font sheets, per-character widths, word wrap and clipping |
| `MenuImages.cpp` | which icon to show for an item, skill or spell |
| `Portraits.cpp` | the party's faces at the bottom of the game screen |
| `Sundial.cpp` | the clock in the bottom-left corner (sun, moon, time-of-day colour) |
| `WidgetTick.cpp` | updates and draws all widgets once per frame |
| `GuiAniManager.cpp`, `GuiAnimationL.cpp` | the animation list and the "fade out, then free" animator |
| `GuiAnimationU1.cpp`, `GuiAnimationU234.cpp` | animators that move one value: in a straight line (combat portraits, crossbones) or along a sine curve (sliding menus and portraits, fading names and icons) |

## Key headers
- `include/ui/widgets/BaseWidget.h`, `WidgetMenu.h`, `handler.h`: the widget system.
- `include/ui/widgets/DollMenu.h` (party page classes), `WidgetTrainShop.h`
  (the lists and their rows), `WidgetBarter.h`, `WidgetCrafting.h`,
  `optionsMenu.h`, `Calendar.h`, `ItemDetails.h`: the menu classes.
- `include/ui/GuiAnimation.h`: the animators and their manager.
- `include/ui/menus/crafting/armor.h`, `potion.h`, `healer.h`: the recipe tables.
- `include/ui/widgets/PauseWidget.h`: the pause menu (`PauseWidget`); `PauseVars` (`gGlobals.pause`) is in `include/globals.h`.

The global variables these files use wait in `globals/` subfolders, one
file per header. They are not compiled yet, because the build can't place
a file's own `.data` yet. Each one's header block gives the variables' Rev 1
addresses.

## What is still parked
Nothing: the last one, `Font.cpp`'s SetupBorg8, matches since 2026-10-21 (its
loops are `for` loops; see the pattern below).

## Matching patterns that kept coming up in these files
- **Implicit destructors.** A 7-word destructor without a vtable store is
  the compiler's own. Write no destructor for that class (the build uses
  `-fno-weak`, so it lands in `.text` like the ROM's).
- **Array initializer temporaries.** When the ROM builds a local array in a
  64-byte temporary and copies it (temp at array + 0x40), wrap the array in a
  struct, fill a second one entry by entry, and copy it (`a = b`), with
  `STACK_PAD` after each (Calendar Init, PotionCraft AFunc).
- **Register choice** often follows the source: the order locals are declared
  (crash_print), reading a value in each branch instead of through a shared
  pointer (SpellTrain CDownFunc), or no local pointer at all (LRToggle).
- **Read the ROM's logic, not just its registers.** SpellTrain Confirm only
  matched once the "not enough" message tested `notOriana` (as the ROM does),
  not the gold price.
- **`gGlobals.x` directly vs a local pointer** decides which address the ROM
  rebuilds (DollMenu InitMenu mixes both).
- **Register pins** (`IN_REG`, last resort, with a comment) fixed GetGoldPrice,
  ArmorCraft AFunc and the PotionCraft message functions.
- **`PauseVars* pause = &gGlobals.pause;`** when the ROM reaches the pause
  fields from one base register.
- **`for (int i = 0; ...)` instead of `if (n > 0) { int i = 0; do ... while }`**
  when the ROM gives the loop counter an early register (Font SetupBorg8): the
  do-while's `i = 0` doubles i's life length in the register ranking, the
  for loop's does not.
