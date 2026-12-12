Ship Of Amann: a test build
===========================

Aidyn Chronicles: The First Mage (N64) running natively on Windows. This build is for testing: it
has no game data in it, so you need your own copy of the game.

Setting up
----------
1. Put this folder anywhere you can write to (your Desktop or Documents, not Program Files).
2. Copy your US ROM of Aidyn Chronicles (Rev 1, v1.1) into this folder and name it
       baserom.us.z64
   (.n64 and .v64 dumps work too, renamed to that name.) If the ROM is missing or a different
   version, the game says so in a box when it starts.
3. Run ship-of-amann.exe. Windows may say "Windows protected your PC" because the exe isn't signed:
   click "More info", then "Run anyway".
4. The game starts full screen. Alt+Enter switches to a window and back.

Updating to a newer build
-------------------------
Unzip the new build INTO THIS SAME FOLDER and let it replace the files. The zip never contains saves,
settings, the ROM or reports, so yours stay. (Unzipping into a new folder starts you with no saves:
copy the old folder's saves\ across if you do.)

The zip's name says which build it is: ShipOfAmann-<date>-<commit>.zip.

When something goes wrong
-------------------------
Send reports to:   Email: jeremymarkwilcox@gmail.com      Discord: jerichoblack

- A crash: the game writes a report folder in crashes\ and a box tells you where it is. Press OK
  and that folder opens. Zip it and send it.
- Something looks wrong (a hole in the floor, a wall you walk through, a floating object, a quest
  hint that makes no sense): stand right on the spot and press F11. A note at the top of the screen
  shows the report's name and a box asks what happened: pick a type and how bad, type a line,
  Enter (Escape skips). Then keep playing. When you quit, the reports folder opens: zip the report
  folders and send them, with a line about what you saw.
- A freeze of 10 seconds also writes a report in crashes\.
- F12 takes a plain screenshot into screens\.
Every report says which build it came from.

What's in this folder
---------------------
ship-of-amann.exe        the game
ship-of-amann.pdb        lets crash reports name the code that crashed (keep it next to the exe)
f3d.o2r                  the renderer's shaders (the game won't start without it)
CHANGES.md               everything this version changes from the N64 game: bug fixes, settings, controls
LICENSE, THIRD_PARTY.md, THIRD_PARTY_LICENSES.txt
                         the licences

Made by the game, next to the exe: saves\ (your saves and autosaves), logs\, crashes\, reports\,
screens\, mods\, and ship-of-amann.cfg.json (your settings).
