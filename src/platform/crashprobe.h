#pragma once

// Platform shim, not a conversion (wave 22b, for Exceptions::
// Dump_Exception_Info 0x4C85E0): the KERNEL32 calls with which the crash
// report loads the symbol helper and looks at the crashed process's own
// memory. A handler a test installs answers first. On Windows, without
// one, every call below is the real one (the memory probed and read is
// this program's own; a dialog procedure is reached through a __stdcall
// trampoline). The host has no such module and no 32-bit address space of
// the game's: without a handler, no module loads, no address is readable
// and none is code, and the rest answers as said at each.
//   LoadLibraryA (0x7E1220): the module `name`; null when it cannot load.
//   GetProcAddress (0x7E1250): the function `name` of `module`; null when
//   it has none.
//   GetCurrentProcess (0x7E11A4): the pseudo-handle -1; no handler.
//   GetLastError (0x7E1200): the thread's last error; 0 on the host.
//   IsBadReadPtr (0x7E115C) / IsBadCodePtr (0x7E11B4): whether `size`
//   bytes at the 32-bit `address` cannot be read, whether the address is
//   not code; both true on the host. The memory read behind them (the
//   dump's *p) goes through the same read handler; on Windows without one
//   it is a plain read of what IsBadReadPtr passes.
// And the calls of the exception filter (0x4C8FE0) and its dialog
// (0x4C84E0, 0x4C83E0), each with a handler a test installs:
//   AllocConsole (0x7E1218) / FreeConsole (0x7E1210): nonzero on success;
//   on the host both succeed and change nothing (its own standard streams
//   stand for the console).
//   _cprintf (0x7DD4F4, the CRT's console print; only a plain text is
//   printed) and _getch (0x7DD1D7): on the host the text goes to standard
//   error and no key is waited for (0).
//   ExitProcess (0x7E1214): on the host the program ends at once
//   (std::_Exit, no clean-up, as the call does); a test's handler returns.
//   DialogBoxIndirectParamA (0x7E13D8) / DialogBoxParamA (0x7E13D4): the
//   modal dialog run to its end, the result its EndDialog gave; -1 (no
//   dialog) on the host.
//   EndDialog (0x7E13C8) and SetDlgItemTextA (0x7E13D0): nonzero on
//   success; 1 on the host.
//   GetCurrentThreadId (0x7E11D0): the calling thread's id; 1 on the host
//   (its one thread).

#include "platform/windowops.h"

#include <cstdint>

namespace Platform {

void * Load_Library(char const * name);
extern void * (*LoadLibraryHandler)(char const * name);

void * Get_Proc_Address(void * module, char const * name);
extern void * (*GetProcAddressHandler)(void * module, char const * name);

void * Current_Process();

unsigned Last_Error();
extern unsigned (*LastErrorHandler)();

// FormatMessageA (0x7E1204) with FORMAT_MESSAGE_FROM_SYSTEM (0x1000), no
// source, language 0 and no arguments (wave 23b, for the mouse thread's
// start 0x7B84F0): the system's text of `error` into `buffer` (`size`
// bytes); its length, 0 when there is none. On Windows the real call; the
// host has no system texts: without a handler the buffer holds an empty
// text and 0 is answered.
unsigned Format_Message(unsigned error, char * buffer, unsigned size);
extern unsigned (*FormatMessageHandler)(unsigned error, char * buffer, unsigned size);

// Copies `size` bytes at `address` into `out`: false (nothing copied)
// when any of them cannot be read.
bool Read_Process_Memory(unsigned address, void * out, unsigned size);
extern bool (*ReadProcessMemoryHandler)(unsigned address, void * out, unsigned size);

bool Is_Bad_Read_Ptr(unsigned address, unsigned size);

bool Is_Bad_Code_Ptr(unsigned address);
extern bool (*IsCodeHandler)(unsigned address);

int Alloc_Console();
extern int (*AllocConsoleHandler)();
int Free_Console();
extern int (*FreeConsoleHandler)();

void Console_Print(char const * text);
extern void (*ConsolePrintHandler)(char const * text);
int Console_Get_Key();
extern int (*ConsoleGetKeyHandler)();

void Exit_Process(unsigned exitCode);
extern void (*ExitProcessHandler)(unsigned exitCode);

std::intptr_t Dialog_Box_Indirect(void * instance, void const * dialogTemplate, void * parent, DialogProc proc,
	std::intptr_t param);
extern std::intptr_t (*DialogBoxIndirectHandler)(void * instance, void const * dialogTemplate, void * parent,
	DialogProc proc, std::intptr_t param);
// `id` is the template's resource id (MAKEINTRESOURCE).
std::intptr_t Dialog_Box(void * instance, unsigned id, void * parent, DialogProc proc, std::intptr_t param);
extern std::intptr_t (*DialogBoxHandler)(void * instance, unsigned id, void * parent, DialogProc proc,
	std::intptr_t param);

int End_Modal_Dialog(void * dialog, std::intptr_t result);
extern int (*EndModalDialogHandler)(void * dialog, std::intptr_t result);

int Set_Dialog_Item_Text(void * dialog, int id, char const * text);
extern int (*SetDialogItemTextHandler)(void * dialog, int id, char const * text);

unsigned Current_Thread_Id();
extern unsigned (*CurrentThreadIdHandler)();

} // namespace Platform
