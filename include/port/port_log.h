// PORT: the port's own log (stage A4 M2). Code: src/port/port_log.cpp.
//
// Lines from the port itself (stub calls, CRASH, boot progress) go to stderr and, once a file is opened, to
// logs/ship-of-amann-port.txt next to the exe, so they can be read after a run. libultraship keeps its own log
// (logs/Ship Of Amann.log).

#pragma once

// Open the log file (truncated each run). Without it, lines go to stderr only.
void Port_OpenLog(const char* path);
void Port_CloseLog(void);
// One line ("[amann] " is added in front, a newline at the end), printf style.
void Port_Log(const char* fmt, ...);
// What the program is doing now ("the game's retrace", "drawing (Fast3D)"...), for the crash line: a string
// literal (kept, not copied). Port_Phase gives it back.
void Port_SetPhase(const char* phase);
const char* Port_Phase(void);
// The stubs the game has reached (ultra_stubs.cpp's PORT_STUB notes each one once; the debug window lists them).
void Port_NoteStub(const char* name);
int Port_StubCount(void);
const char* Port_StubName(int i);
