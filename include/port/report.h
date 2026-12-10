// PORT: bug and crash reports (stage J). One folder per report, next to the exe:
//     crashes/<date-time>/   a crash: the game's CRASH, an uncaught exception, or an access violation; or a freeze
//                            (P5, port/watchdog.h: no frame for 10 seconds; kind "freeze")
//     reports/<date-time>/   F11 while playing (port/debug_window.cpp): the same, with a screenshot, and (M23) the
//                            set event flags (flags.txt), a note typed in the F2 panel, and a save of the moment
//                            (save.sav; also in the save library as report-<date-time>: F2's Save library loads it,
//                            `ship-of-amann --load-save report-<date-time>` starts there) when the game can save
//                            (walking on a map, no conversation)
// In it: report.txt (what happened, the stack when there is one, the game's state: app and game state, map and
// player, combat, the pause page, the script line, retrace and phase, the settings, the build; then the last lines
// of the port log), copies of the port log, the tail of libultraship's log and the config. Code: src/port/report.cpp.
#pragma once

#include <string>

// The places (port/main.cpp, at start): the folder the report folders go in, the port's log, libultraship's log,
// the config file, and the build's name (the commit).
void Port_ReportSetPaths(const std::string& base, const std::string& portLog, const std::string& lusLog,
                         const std::string& config, const std::string& build);
// Every port log line, kept in a ring for the report (port_log.cpp calls it).
void Port_ReportNote(const char* line);
// Write a report: `kind` "crash" or "report", `what` the one-line cause, `stack` the stack text (or null). Returns
// the folder (empty if it couldn't be made). Safe to call from a crash: no allocation it can avoid, no game code.
std::string Port_ReportWrite(const char* kind, const char* what, const char* stack);
// F11: a report with a screenshot, taken at the next frame. (U107, S5-E1) Ignored while the "What happened?" box is
// open: the note being typed belongs to the report that asked it.
void Port_ReportRequest();
// (U107) the data check opens and closes the box without drawing it (`folder`: its report's)
void Port_ReportNoteBoxForCheck(bool open, const char* folder);
void Port_ReportPendingClearForCheck();
// (M23) a line to go in the next F11 report (the F2 panel's box; used once)
void Port_ReportSetNote(const char* note);
bool Port_ReportPending();
// U59 (Jeremy, 2026-11-26): after F11's report is written, a box asks what happened (port/debug_window.cpp draws it):
// a type, how bad, a line of words. While it is open the pointer shows and the game gets no input (the pad, the keys,
// the mouse: src/engine/Controller.cpp, port/main.cpp); the game runs on (the report's screenshot and save are taken
// at its next frames). Not in a script, nor when the F2 panel's note box had a note.
bool Port_ReportNoteBoxOpen();
// The box's answer: `tag` ("bug", "feel", "ui", "art", "text", "idea") and `weight` (1-3) with `text` go in the report
// (report.txt's "note:" and note.txt, as "[bug 2] the words"); `tag` NULL: skipped. The box closes either way.
void Port_ReportNoteBoxDone(const char* tag, int weight, const char* text);
void Port_ReportTakePending();   // (the draw side, once the frame is there: writes the report and asks the screenshot)
const std::string& Port_ReportLastFolder();

// Who testers send reports to (the crash box, the F11 notice, README-TESTERS.txt).
#define PORT_REPORT_EMAIL "jeremymarkwilcox@gmail.com"
#define PORT_REPORT_DISCORD "jerichoblack"
// The on-screen notice after F11 (drawn by port/debug_window.cpp over every screen for a few seconds): the text, or
// nullptr when none is showing.
const char* Port_ReportNoticeText();
int Port_ReportsThisRun();   // F11 reports written this run (the reports folder opens at the quit when any were)
