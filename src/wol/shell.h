#pragma once

// A page shown in the system's own web browser (wave 23w, WOL pass, fork
// C1), and the platform calls that takes.

namespace WOL {

// Platform shim, not a conversion (MERGE: platform/ is the place; the WOL
// pass may not add files there): the C runtime, SHELL32, KERNEL32 and
// USER32 calls with which the online code starts the system's browser.
// The host starts no other program and has no other windows: each call
// goes to the handler a test installs; without one the answer is the
// one given.
//   tmpnam (0x7CD460): a fresh temporary file name into `buffer` (at
//   least 260 characters). Without a handler a name in the host's
//   temporary directory (TMPDIR, else /tmp) made unique by the process
//   and a count; the file is not made. MSVC's names ("\s1c8.") are
//   relative to the current drive's root; nothing here depends on the
//   form.
//   FindExecutableA (0x7E138C): the program that opens `file` (an
//   existing file) into `program` (260 characters); above 32 when found,
//   else an error at most 32. Without a handler 31 (SE_ERR_NOASSOC: no
//   program for .html files).
//   WaitForInputIdle (0x7E1418): 0 without a handler.
//   GetExitCodeProcess (0x7E1188): the program's exit code into `*code`
//   (0x103, STILL_ACTIVE, while it runs); nonzero when that worked.
//   Without a handler the program has ended with 0.
//   GetTopWindow (0x7E141C) of the desktop (null) and
//   GetForegroundWindow (0x7E1420): null without a handler.
//   The program itself starts through Platform::Process_Create
//   (platform/process.h, CreateProcessA 0x7E10DC).
char * Shell_Temporary_Name(char * buffer);
extern char * (*ShellTemporaryNameHandler)(char * buffer);
int Shell_Find_Executable(char const * file, char const * directory, char * program);
extern int (*ShellFindExecutableHandler)(char const * file, char const * directory, char * program);
unsigned Shell_Wait_For_Input_Idle(void * process, unsigned milliseconds);
extern unsigned (*ShellWaitForInputIdleHandler)(void * process, unsigned milliseconds);
int Shell_Get_Exit_Code(void * process, unsigned * code);
extern int (*ShellGetExitCodeHandler)(void * process, unsigned * code);
void * Shell_Get_Top_Window(void * parent);
extern void * (*ShellGetTopWindowHandler)(void * parent);
void * Shell_Get_Foreground_Window();
extern void * (*ShellGetForegroundWindowHandler)();
//   CreateEventA (0x7E1168; flowinit.cpp's comment says 0x7E1190, which is
//   HeapDestroy) of an auto-reset event, not signalled, without a name:
//   without a handler a fresh non-null handle (the online code's events
//   are only waited on, set and reset through their own shims).
// Wave 28d: on Windows (_WIN32), without a handler, each is the real call
// with the executable's arguments (the C runtime's tmpnam, FindExecutableA,
// WaitForInputIdle, GetExitCodeProcess, GetTopWindow, GetForegroundWindow,
// CreateEventA), so the system's browser really starts; what is said
// above of no handler is the host's. The definitions are in shellshim.cpp.
void * Shell_Create_Event();
extern void * (*ShellCreateEventHandler)();

// (?) `url` shown in the system's own browser. The program that opens
// .html files is looked for (a temporary file of that name with ".html"
// holding "<title>Hi there.</title>" written, FindExecutableA asked, the
// file removed). Without one TXT_NOBROWSER in NetShare's message box
// (kind 0, the online pump as its service), nothing else. Unless
// `confirmed`, TXT_LAUNCHBROWSER asked first (kind 4): any answer but 6
// (yes) ends it. Then the program started with the command line
// "[open] " and the url; when it started, the online pump run, its input
// idle waited for (5 seconds), and every 500 ms (the pump run around each
// wait) until the program has ended (its exit code not STILL_ACTIVE), the
// game's window is focused (DSurface::IsFocused) or is the desktop's top
// or the foreground window. The game's window then brought to the front
// and restored (SW_RESTORE) unless it is the top window already, and ten
// more pumps 100 ms apart. The process handles are never closed. A
// __fastcall (`url` in ECX, `confirmed` in EDX). Named by behavior.
void Launch_Browser(char const * url, bool confirmed);

} // namespace WOL
