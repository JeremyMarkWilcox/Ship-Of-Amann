// PORT: scripted runs (stage A4 M8): timed controller input from a text file, for testing the game without
// looking at it. Code: src/port/script.cpp. `ship-of-amann --script <file>` (and the Linux boot test) runs one.
//
// One command per line ('#' starts a comment). Waits count retraces (60 a second); the pad is port 1.
//   wait N                                   do nothing for N retraces
//   wait-until <what> <value> [timeout N]    until the state is reached (default timeout 3600); failing if not
//   press <buttons> [for N]                  hold the buttons for N reads (default 5), then release them for 5
//   press-until <what> <value> <buttons> [every N] [timeout N]
//                                            press them every N retraces (default 120) until the state is reached
//                                            (<buttons> may be a sequence pressed in turn: A,A,Z)
//   walk-to <x> <z> [within N] [timeout N]   steer the stick towards (x, z) on the whole map (as the debug panel
//                                            shows the player) until within N (default 3); it also ends, without
//                                            failing, when the game stops walking (a cutscene, a conversation, a fight)
//   hold <buttons>                           hold them from now on (with any other presses) until `release`
//   release                                  let go of the held buttons
//   stick <x> <y> [for N]                    hold the stick (-80..80 each) for N reads (default 30)
//   expect <what> <value>                    fail (and go on) if the state isn't that now
//   expect audio loud|heard|silent [last N]  fail if the sound of the last N retraces (default 60, at most 600)
//                                            isn't loud (RMS above -60 dBFS), heard (some sound: peak above -50 dBFS,
//                                            for places with only sparse sounds) or silent (peak below -80 dBFS)
//   save-test                                the save round trip (port/save_order.h): save, pak, load, save
//   state-dump <name>                        U28: the live game as text, saves/dumps/<name>.txt (port/state_dump.h)
//   state-compare <name> [ignore <prefix>...] U28: the same now against that dump; a failure for each difference a
//                                            save shouldn't make (the clock running on, the camera, ... allowed)
//   pak keep [new]                           U28 (read at load): the script's paks kept between runs (`new`: emptied
//                                            first), so the next run loads this one's saves (port/contpak.h)
//   autosave due                             U28: the ten minutes counted as gone (the game still decides: walking)
//   drink <member> <hex potion>              U28: a potion from the pack on the map, as the pause menu's pack
//   screenshot <name>                        save this retrace's picture as screens/<name>.png (port/screenshot.h;
//                                            A-Z a-z 0-9 - _; logged with numbers about the picture)
//   audio-dump <name>|stop                   record the sound handed to the DAC as audio/<name>.wav until `audio-dump
//                                            stop` or the script's end; logged with its length, levels and SHA-1 (the
//                                            fixed clock makes it the same on every machine; port/audio_out.h, A6 S4)
//   video <0|1|2>                            the video mode, as the options menu sets it: 0 Normal Resolution,
//                                            1 High Resolution (512x240), 2 32 Bit Color (A5 G7)
//   filter-2d <crisp|smooth|sharp> [<kind>]  the 2D texture filter (port/image2d.h, stage F): the setting, or the
//                                            override of one kind (text menu hud combat logo picture); crisp is the
//                                            default, smooth the N64 filter stretched, sharp a CVar-only extra
//   expect stat <member> <stat> <n>          a member's base stat is n; expect flag <n|name> on|off (stage T6)
//   cheat <name> [<n>]                       one of the game's cheats (stage T8: balloon bigw flea slashing darkside
//                                            crawdaddy fatboy tweety version exp gold; n the exp or gold amount)
//   god on|off                               the party takes no damage (stage T9)
//   heap-poison on|off                       (the test audit, B83) every block the game frees is filled with 0xA5, so a
//                                            read of freed memory crashes every run (port/game_heap.h)
//   time <hour>[:<minute>]                   the world's clock (stage T10; 0-23); weather clear|fog|rain|snow [<scale>]
//   noclip on|off                            the player walks through walls, height kept (stage T11)
//   encounter <name> [<name>...]             a battle here with those enemies (stage T7; up to 12; GiantRat, Wolf...)
//   flag <n|name> on|off                     an event flag (stage T6; the names of include/game/Flagindecies.h)
//   recruit <name>                           a character joins the party (Alaron ... Sholeh)
//   stat <member> <stat> <n>                 a member's (0-3) base stat (INT WIL DEX END STR STAM LV) set, no cap
//   warp <map> <cellX> <cellY> [<x> <z> [<y>]]  teleport as a loaded game does (stage T4; x, z within the cell, the centre
//                                            if left out); only while walking; verification only (story flags skipped)
//   save-as <name> | load <name>             the save library (stage T5): the game's save record as a file, loaded as
//                                            the pause menu's Load Game does; only while walking on a map
//                                            (M23: load also takes last-report, or a .sav path, spaces and all)
//   win-battle | lose-battle                 the other side dies, the battle ends the game's way (stage T3)
//   skip on|off                              presses through cinematics, dialogue and the after-battle screens (stage T2)
//   turbo <n>                                n game retraces per drawn frame, silent (port/tools.h, stage T1); 1 normal
//   report [note words]                      a bug report with a screenshot, as F11 (port/report.h, stage J; M23: the
//                                            set flags, a save of the moment, the note)
//   sprint on|off                            sprinting (port/sprint.h, stage I0), as the Sprint button toggles it
//   camera <x> <y> [for N]                   hold the camera stick (the gamepad's right stick, port/pad.h, stage I2)
//   camera <x> <y> held                      (P1) push it and leave it pushed until the next camera line
// (`screenshot <name>` waits for the frame it is taken from before the next line runs: 2026-11-02; where nothing is
// drawn, as in the Linux check, the next line waits the same retrace, so a script runs alike everywhere: 2026-11-23)
//   controls [pad|keyboard]                  (S11) a press of View / Tab (the controls pop-up), that device's labels
//                                            there for N retraces (30), as `stick`
//   picture 4:3|wide                         the picture's shape (port/picture.h, stage H), as the options line
//                                            sets it (saved to the config when a program runs the script)
//   render <height>|window                   draw the frames <height> pixels high (4:3) whatever the window's
//                                            size, for screenshots at several sizes (240-4320); `window` goes
//                                            back to the window's size. Windows only (Linux draws nothing)
//   place <x> <y> <z>                        (K11a) put the player there in his cell, as it is (no ground snap)
//   where [<note>]                           (K11a) log the map, cell, position, velocity and the cells beside
//   dismiss <name>                           (K11c) the member leaves (Party::removeAliveMemberByID, as dialogue)
//   expect-standing                          (K11b) the player isn't falling (and is above y -50)
//   expect popup-text <words> [timeout <n>]  (the test audit, B62) the walking message popup (a trap's damage, a lock,
//                                            a sign) shows the words (any case) now or within n retraces; `expect
//                                            text` the same for the battle text box (N5)
//   mouse <x> <y> [click | wheel up | wheel down]  (U45, Q48) the pointer at the game's screen pixel (x, y), with a
//                                            left click or a wheel notch; `mouse off` takes it away; `hold` presses
//                                            the left button and keeps it down, `release` lets it go (U46a: a
//                                            slider's drag). The condition
//                                            `pointer` is 1 while the pointer is up for a menu (port/mouse_menu.h)
//                                            (`master`: the MASTER volume in hundredths, U46a)
//                                            (`menu-pick`: the shop's line k, the pack's 100 + k, a trainer's lesson;
//                                            `menu-fresh`: 1 while the value / cost lines show it, U46b; also
//                                            the party page's line; `menu-list`, `member`, `weapon`: U46c;
//                                            `calendar`: CAMP 0, HUNT 1, JOURNAL 2, U46d; `target`: the fighter
//                                            chosen while a battle target is chosen, -1 not, U46e;
//                                            `marker`: the battle's marker, where an area spell is aimed, as
//                                            x * 100 + z, -1 outside a battle, 2026-12-22;
//                                            `stage`: the reference point a conversation's shots and walks count from,
//                                            0 the map's first one, -1 outside one, B143)
//   use <object>                             (K11k) use the cell's map object <object> as A beside it does
//   talk <hex entity>                        (K11j) start that talking NPC's conversation, as A beside it does
//   gold <n>                                 (K11j) the party's gold set to n; `expect gold <n>`
//   skip-splash                              (K11g) the splash screens skipped (anywhere in the file; read at load)
//   start-game                               (K11g) from the start to walking on the first map: New Game, the
//                                            default name, the cinematic skipped, the first conversation pressed
//                                            through, at turbo 8 with the skip tool (the same game state, fast)
//   story-run [from <step>] [to <step>] [slow]  (M16, M17) the story path played, checked and saved step by step
//   story-point <step> [profile <name>]      (M16) a game at that step's story point (port/story.h, docs/STORY_RUN.md)
//   record-steps start|stop                  (M20) what is played from here written as a story step's lines
//                                            (port/record_steps.h; logs/recorded-step.txt), as F4 does
//   quit                                     end the run (the end of the file does too)
// <what>: app (gGlobals.appstate), game (gameStateA), title (the title menu's state), pause (the pause menu's page:
// 0 options, 1 party, 2 calendar; -1 closed), options (the options page's sub-page: 0 list, 1 settings, 2 theatre,
// 3 Controller Pak), widgets (how many are open: a popup adds one), combat (the fight's state, -1 outside one), music
// or effects (the options' volumes, 0-100; A6 S5), filter2d (the options' 2D filter: 0 smooth, 1 sharp, 2 crisp; stage G), picture (0 4:3, 1 wide; stage H);
// quit (S9: how many times Quit Game's Quit was chosen; a script never closes on it); continue (S10: the save the
// title's Continue would load: 0 none, else pak * 100 + note + 1, the autosaves' pak 1; use with expect only);
// controls (S11: the controls pop-up's page, -1 closed: 0 title, 1 map, 2 battle, 3 menu, 4 shop, 5 trainer,
// 6 conversation, 7 cinematic); last-battle-save (the autosave kept from before the last battle, port/last_battle.h: its
// note + 1 in the autosaves' pak, 0 none);
// see port/boot.h.
// <buttons>: A B Z Start L R CUp CDown CLeft CRight DUp DDown DLeft DRight RStick (P1: the right stick pressed in),
// joined with '+' (A+B).
// While a script runs, the real controller is ignored, so a run goes the same way every time.
// Every frame's display list is walked (port/gfx_walk.h: the program sets the walker as the graphics handler); at the
// end the walk is logged, and any finding counts as one failure.

#pragma once

#include <string>
#include <vector>
#include "port/boot.h"
#include "libultraship/libultra/controller.h"

// Read a script. False (and *why, with the line) if it can't be read or a line isn't a command.
bool Port_ScriptLoad(const std::string& path, std::string* why);
bool Port_ScriptActive();
// (E5, the editor's "Play here") A lead-in: script lines run as a script's (`start-game`, `warp`...), then the player
// takes over and the program goes on (the window stays open). Unlike Port_ScriptLoad, the player's enhancements and
// config are kept. `name` is for the log.
bool Port_ScriptLoadLeadIn(const std::vector<std::string>& lines, const char* name, std::string* why);
// (E5) The "Play here" lead-in's lines: New Game, then `warp <warpArgs>` ("<region> <cellX> <cellY> [<x> <z>]").
std::vector<std::string> Port_PlayHereLines(const std::string& warpArgs);
// K11g: the loaded script asked for the splash screens to be skipped (`skip-splash`).
bool Port_ScriptSkipSplash();
// Once per retrace, before it: runs the commands that are due and sets the pad for this retrace's read.
// Returns false once the script has ended.
bool Port_ScriptStep(const Port_GameStatus& status, u32 retrace);
// How the run went: 0 if every wait, expect and save-test passed.
int Port_ScriptFailures();
// The line of the command running now (0 when none), for the debug window.
int Port_ScriptLine();
// Controller::ReadInput: replace port 1's pad with the script's (only while a script runs).
void Port_ScriptPads(OSContPad* pads);
