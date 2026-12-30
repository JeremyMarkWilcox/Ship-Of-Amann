Ship Of Amann v0.9.0
====================

Aidyn Chronicles: The First Mage (N64) running natively on Windows, with
98 of its bugs fixed and more than 20 optional improvements. This is an early playtest: the whole
story can be played, but expect rough edges, and please report them.

The game itself isn't included. The download has redrawn and cleaned-up menu art, but you need your
own ROM to play.

Setting up
----------
You need 64-bit Windows 10 or 11.

1. Put this folder anywhere you can write to (your Desktop or Documents, not Program Files).
2. Run ship-of-amann.exe. Windows may say "Windows protected your PC" because the exe isn't signed:
   click "More info", then "Run anyway".
3. Choose your ROM when it asks: the US version 1.1, often labelled "Rev 1" (.z64, .n64, .v64 or
   .zip). The game keeps a copy, so it only asks once.
4. The game starts full screen. Alt+Enter switches to a window and back.
5. Start a new game. After you name Alaron you choose how to play: everything starts as the 2001
   game. Press C-up (I on the keyboard, Y on a pad) to turn every improvement on, or pick them one
   by one. You can change them later in the pause menu's Options.

Controls
--------
                 Keyboard and mouse          Xbox-style pad
Move             W A S D                     Left stick
Camera           Mouse                       Right stick
A (talk, open)   X or left click             A
B (back)         C                           B
Pause menu       Space                       Start
Change page      Q / E                       LB / RB
Item details     Right click, or hold K      Hold X
Sprint           Shift                       Left stick click

Press Tab (View on a pad) on any screen to see its controls. Every button can be changed under
Options, Controls. Hold Start (Space) for a second and a half to skip a conversation.

An older USB pad, or an N64 pad or adapter, that does nothing: turn on OLD CONTROLLERS under Options,
Controls, and start the game again.

Updating to a newer version
---------------------------
Unzip the new version INTO THIS SAME FOLDER and let it replace the files. The zip never contains saves,
settings, the ROM or reports, so yours stay. (Unzipping into a new folder starts you with no saves:
copy the old folder's saves\ across if you do.)

The zip's name says which version it is: ShipOfAmann-v<version>-<build>.zip.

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
Every report says which version it came from.

What's in this folder
---------------------
ship-of-amann.exe        the game
ship-of-amann.pdb        lets crash reports name the code that crashed (keep it next to the exe)
f3d.o2r                  the renderer's shaders (the game won't start without it)
gamecontrollerdb.txt     the community's list of game controllers
cursor\                  the mouse pointer's two pictures
mods\00_Ship_Of_Amann_Art.o2r
                         the redrawn menu art. Take it out of mods\ to see the N64's own pictures
CHANGES.md               everything this version changes from the N64 game: bug fixes, settings, controls
LICENSE, THIRD_PARTY.md, THIRD_PARTY_LICENSES.txt
                         the licences

Made by the game, next to the exe: baserom.us.z64 (its copy of your ROM), saves\ (your saves and
autosaves), logs\, crashes\, reports\, screens\, ship-of-amann.cfg.json (your settings) and
ship-of-amann.cfg.json.bak (a copy of them, used if the settings file is ever damaged).

Mods: put .o2r files in mods\. Yours load after the art above, so where both replace a picture,
yours is the one you see.

Credits, the source code and the bug tracker: https://github.com/JeremyMarkWilcox/ship-of-amann
A fan project, not affiliated with or endorsed by THQ, H2O Entertainment or Nintendo.
