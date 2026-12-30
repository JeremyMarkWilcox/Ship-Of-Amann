# Known issues in v0.9.0

Things already known, so you needn't report them. For anything else, press **F11** where it happens and send the
report (the [README](../README.md#found-a-bug) says where).

## Limits of this version

- **Windows only** (64-bit Windows 10 or 11). A Linux build comes when people ask for one.
- **Only the US version 1.1 ROM** ("Rev 1") works. Choose another file and the game says it isn't the right one.
- **Windows warns that the program isn't signed.** Click "More info", then "Run anyway".
- **An older USB pad, or an N64 pad or adapter, that does nothing:** turn on OLD CONTROLLERS under Options, Controls,
  and start the game again. On an N64 pad the C buttons turn the camera in battle instead of working as C buttons;
  fixing that needs someone with such a pad to test it.
- **The redrawn menu art isn't finished.** Icons that haven't been redrawn yet are the N64's own.
- **In full screen, if the screen's resolution or scaling changes while the game runs** (a laptop taken off its dock,
  say), the picture is too small or cut off. Start the game again.
- **On a screen narrower than 4:3** (a monitor turned upright) the sides of the menus are cut off.
- **The controls panel (Tab) says W A S D** for movement on every keyboard, also where those keys carry other letters
  (a French keyboard, for one).
- **If an autosave fails, the game doesn't tell you.**
- **A save file changed with outside tools** can crash the game when it loads.
- **If the game is closed in the split second a new save is being made**, that save is broken: it heads the list and
  the page asks to delete it.

## Not pinned down yet: reports wanted

Each of these needs someone standing on the spot. If you find one, press F11 right there.

- Walking through a wall or under the map in the desert northwest of Ugarit, and in the Jundar Desert canyon.
- A hole in the sky at the east edge of the Darkling Bog, looking east.
- Something unseen blocking the path by a tree and a rock wall on Chaos Island, near the Marquis.
- The N64 game's random lock-ups, and its crash in the Giant Rat battle, haven't happened on PC in any test. If the
  game ever freezes or crashes on you, it writes a report by itself (in `crashes\`): send that.

## The 2001 game's own ways, left as they were

Ship Of Amann fixes what was broken and leaves the rest as it shipped. These aren't bugs of the port:

- **Battles are slow and attacks miss a lot.** ENEMY TURNS and BATTLE FADES speed the turns up, and BATTLE TEXT says
  why an attack missed.
- **It's easy to get lost.** QUEST GUIDE says what to do next and marks it on the compass and the maps.
- **Most of the world has no music.** The game plays music by the towns' gates and in some regions only. Nothing is
  missing or failing to load.
- **Big monsters (Trolls, Ogres, Gryphons, Wyverns and the like) sometimes stand still**, for a turn or until you
  move. The game's path-finding gives up easily for big bodies. They still strike when you come within reach.
- **A battle is lost when the whole party is held** (Frozen Doom, Wall Of Bones, a Gorgon), even with everyone alive.
- **A flask hurts its target twice.** The message shows the damage once ("6 damage") and the target loses double.
- **Sounds from 15 to 30 steps away can play loud, or from the wrong side.**
- **Some conversations open on a wall, a cave face or plain grey:** the scene's camera sits inside the scenery in the
  game's own data. 19 are known.
- **Farris** stays with you after Shamsuk and leaves later without a word. **Sholeh** talks as if you rescued her even
  if you skipped the desert scene.
- **Hiring back a companion you left behind** puts their spare starting weapons in the pack again.
- **With 16 saves on the pak, the "Game saved" box closes with A only** (B brings it straight back).

## Small things on the list

- With DRAW DISTANCE at FAR or FARTHER, the lights on Oriana's path go out 10 or 15 steps away instead of 5, and a
  tree or a house near one can be missing for a while.
- A tiny click may be heard when the music changes.
- The sheep you can talk to shows a man's portrait.
