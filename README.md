# Ship Of Amann

**A native PC port of *Aidyn Chronicles: The First Mage*, the 2001 Nintendo 64 RPG.**

Ship Of Amann runs at your screen's resolution and 60 frames a second, in widescreen, with
mouse, keyboard and controller support. It fixes 98 of the original's bugs and adds more than
20 optional improvements.

**Status:** early playtest, Windows only.

<p align="center">
  <img src="docs/images/ship_of_aman.png" alt="Ship of Amann logo" width="240">
</p>


![Gwernia Castle at sunset, in widescreen](docs/images/castle.jpg)

| | |
|---|---|
| ![Aiming at a Giant Bat, with the turn order along the top](docs/images/battle-aim.jpg) | ![New battle HUD](docs/images/battle_system.jpg) | 
| ![New Inventory system](docs/images/updated_inventory_system.jpg) | ![Comparing a ring with your gear before equipping it](docs/images/gear-compare.jpg) |
| ![New Hunt Option](docs/images/new_hunt_option.jpg) | ![New quest marker](docs/images/new_quest_marker.jpg)

## What's new

- **Bugs fixed.** Crashes, frozen battles, corrupted saves and quests that couldn't be finished.
- **Modern controls.** A camera you can turn, mouse support in menus and battle, and buttons you can rebind.
- **Safer saves.** 16 slots instead of 4, autosaves, and a backup every time you save.
- **Help when you're lost.** An optional quest guide, with markers on the compass and maps.
- **Battles you can follow.** Optional turn order, hit chances, and messages that say why an attack missed.
- **Less busywork.** Faster enemy turns, cart travel between towns, gear comparison and a sorted inventory.
- **Mods.** Drop in `.o2r` files to replace maps, models and pictures.

The story and game balance stay as they were in 2001. Nearly every gameplay change has an
ORIGINAL setting. [CHANGES.md](CHANGES.md) has the full list.

## Playing

**The game itself isn't included.** The download has redrawn and cleaned-up menu art, but you need your own ROM to play.

You need 64-bit Windows 10 or 11.

1. Download the latest zip from [Releases](../../releases) and unzip it somewhere you can write
   to, such as Documents.
2. Run `ship-of-amann.exe` and choose your ROM when it asks: the US version 1.1, often labelled
   "Rev 1" (`.z64`, `.n64`, `.v64` or `.zip`). The game keeps a copy, so it only asks once.

After you name Alaron, you choose how to play. Everything starts as the original 2001 game:
press C-up to turn every improvement on, or pick them one by one.

Windows may warn you that the program isn't signed. Click **More info**, then **Run anyway**.

<details>
<summary>Check that you have the right ROM</summary>

The SHA-1 of a `.z64` dump should be `f80e135e7e962308f51bb9f7600b25213549c688`.
</details>

### Found a bug?

Press **F11** where it happens. The game saves a report with a screenshot, and opens the reports
folder when you quit. Zip the report and send it to me. [Known issues](docs/KNOWN_ISSUES.md) lists what is already known.

Where to send it:

- **Email:** jeremymarkwilcox@gmail.com
- **Discord:** jerichoblack

## How it's tested

An RPG this size is too big to replay by hand after every change, so the game tests itself:

- **More than 500 data checks** cover saves, items, maps, dialogue, graphics and audio.
- **More than 150 scripts** play the game with real button presses. Many reproduce a bug that was
  fixed, so it can't come back unnoticed.
- **A story run** plays the main quest up to the last chapter and checks 66 steps on the way. The last
  battle, the ending and the credits have scripts of their own.
- **Crash and bug reports** record where the player was and what the code was doing.

[How the checks work](docs/CHECK_EVERYTHING.md) · [Bug tracker](docs/BUGS.md) · [File formats](docs/formats)

## Building

You need Windows x64, Visual Studio 2022 with the C++ workload, Git, Python 3 and CMake 3.24 or newer.

```
git clone --recursive https://github.com/JeremyMarkWilcox/ship-of-amann.git
cd ship-of-amann
```

Then, from an **x64 Native Tools Command Prompt for VS 2022**:

```
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/release --target ship-of-amann
```

The first build downloads its libraries and can take half an hour. Put your ROM in the main folder
as `baserom.us.z64` and run `build\release\ship-of-amann.exe` from there.

## Credits

- **Jeremy Wilcox:** C++ Programmer, game designer, QA unit and manual tester.
- **Ken (TallGaming):** the decompilation this port is built on. This repository's first commit is his work.
- **[blackgamma7](https://github.com/blackgamma7/Aidyn):** the original Aidyn Chronicles decompilation
  project: the ROM layout, symbol tables, headers and decompiled code that Ken's decompilation and this
  port are built on. Used with permission.
- **[Kenix3 and Harbour Masters](https://github.com/HarbourMasters):**
  [libultraship](https://github.com/Kenix3/libultraship), the library the port runs on.
- **halibabica, TiberGuy, Zoinkity, Wiseguy and example6**, whose earlier work on Aidyn and the N64
  made the decompilation possible.

And thank you to H2O Entertainment, who made the original.

## Licence

[GPL-3.0](LICENSE). See [THIRD_PARTY.md](THIRD_PARTY.md) for the other projects used here.

This is a fan project. It isn't affiliated with or endorsed by THQ, H2O Entertainment or Nintendo.
