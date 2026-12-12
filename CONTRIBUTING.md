# Contributing to Ship Of Amann

Thanks for wanting to help! Ship Of Amann is a native PC port of *Aidyn Chronicles:
The First Mage*. I maintain it in my spare time, so changes are reviewed at my own pace.

## What fits

- **Bug fixes**, in the original game or the port. These are always welcome.
- **Quality-of-life options**, as long as they follow the ORIGINAL rule below.
- **Art and sound** made by hand, delivered as mods (`.o2r` files) that players can choose.
- **Tests** for things the checks don't cover yet.

## What doesn't

- **Changes to the story, balance or rules.** The port plays the 2001 game, minus its bugs.
- **Any data from the ROM.** No extracted art, sound, text or tables, in code or in files. Players supply their own ROM.
- **AI-generated art or sound.**

## The ORIGINAL rule

Every option has ORIGINAL as its first setting, and that's the default: the game exactly as
it shipped. A new option goes on the right settings page, with a help line saying what it does.
A change that only adds a choice, and alters nothing unless the player picks it, needs no setting.

## Before you open a pull request

1. Build the game (see the README).
2. Run the data check. It should end with "0 failed":
   `start "" /wait build\dev44\ship-of-amann.exe --check-data`
3. Run `check-everything.bat quick` (about 40 minutes). Run the full list (about two hours)
   for anything that changes saves, battles or the story.
4. Fixing a bug? Add a script in `tools/port/scripts/` that would fail without your fix, and
   list it in `tools/port/check/everything.txt`.

Keep one change to each pull request, and explain what you changed and how you tested it.

## Licence

Ship Of Amann is GPL-3.0. Anything you contribute is under the same licence.
