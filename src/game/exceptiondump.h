#pragma once

// (?) The crash report's text (the executable's exception handling,
// 0x4C83E0 .. 0x4C8FE0): what the game knows about an exception, written
// into one 64 KB text the crash dialog shows, the exception filter that
// writes it to except.txt and the dialog that shows it. Names by behavior.

#include <cstddef>
#include <cstdint>

#include "platform/systemcall.h"

namespace Exceptions {

// The parts of the Win32 EXCEPTION_RECORD the dump reads, at their places.
struct Record32
{
	unsigned Code = 0;           // +0x00  ExceptionCode
	unsigned Flags = 0;          // +0x04
	unsigned Next = 0;           // +0x08  a 32-bit pointer, not read
	unsigned Address = 0;        // +0x0C  not read
	unsigned ParameterCount = 0; // +0x10  not read
	unsigned Information[2] = {}; // +0x14  for an access violation: 0 read / else written, the address
};

// The x86 CONTEXT's registers the dump reads, at their offsets (the
// floating-point area before them is not read).
struct Context32
{
	unsigned char Unread[0x8C] = {};
	unsigned SegGs = 0;  // +0x8C
	unsigned SegFs = 0;  // +0x90
	unsigned SegEs = 0;  // +0x94
	unsigned SegDs = 0;  // +0x98
	unsigned Edi = 0;    // +0x9C
	unsigned Esi = 0;    // +0xA0
	unsigned Ebx = 0;    // +0xA4
	unsigned Edx = 0;    // +0xA8
	unsigned Ecx = 0;    // +0xAC
	unsigned Eax = 0;    // +0xB0
	unsigned Ebp = 0;    // +0xB4
	unsigned Eip = 0;    // +0xB8
	unsigned SegCs = 0;  // +0xBC
	unsigned EFlags = 0; // +0xC0
	unsigned Esp = 0;    // +0xC4
	unsigned SegSs = 0;  // +0xC8
};

// EXCEPTION_POINTERS.
struct Pointers32
{
	Record32 const * Record = nullptr;   // +0x00
	Context32 const * Context = nullptr; // +0x04
};

// IMAGEHLP_SYMBOL as the dump hands it over: the header and a name buffer
// filling the executable's 0x100-byte local.
struct Symbol
{
	unsigned SizeOfStruct = 0;  // +0x00
	unsigned Address = 0;       // +0x04
	unsigned Size = 0;          // +0x08
	unsigned Flags = 0;         // +0x0C
	unsigned MaxNameLength = 0; // +0x10
	char Name[0xEC] = {};       // +0x14
};

// The IMAGEHLP functions the dump calls, as GetProcAddress gives them
// (__stdcall on 32-bit Windows: platform/systemcall.h).
using SymCleanupProc = int (OPENYR_SYSTEM_CALL *)(void * process);
using SymGetSymFromAddrProc = int (OPENYR_SYSTEM_CALL *)(void * process, unsigned address, unsigned * displacement,
	Symbol * symbol);
using SymInitializeProc = int (OPENYR_SYSTEM_CALL *)(void * process, char const * searchPath, int invadeProcess);
using SymLoadModuleProc = unsigned (OPENYR_SYSTEM_CALL *)(void * process, void * file, char const * imageName,
	char const * moduleName, unsigned baseOfDll, unsigned sizeOfDll);
using SymSetOptionsProc = unsigned (OPENYR_SYSTEM_CALL *)(unsigned options);
using SymUnloadModuleProc = int (OPENYR_SYSTEM_CALL *)(void * process, unsigned baseOfDll);

// (?) The table GetProcAddress fills, in the order of the names at
// 0x820E64 (the global at 0x8B3A88): SymCleanup, SymGetSymFromAddr,
// SymInitialize, SymLoadModule, SymSetOptions, SymUnloadModule,
// StackWalk, SymFunctionTableAccess, SymGetModuleBaseType. The last three
// are never called. Zero at start; left as they are when IMAGEHLP.DLL
// does not load.
extern void * ImageHelp[9];

// (?) The report's text (the 64 KB at 0x8A3A08; YRpp except_txt_content).
inline constexpr std::size_t TextSize = 0x10000;
extern char Text[TextSize];

// (?) The report of the exception `pointers` describes (a __fastcall,
// `pointers` in ECX; the log lines go to Debug::Log, empty in the
// release build): Text cleared; IMAGEHLP.DLL loaded and the table filled
// (SymSetOptions 4; SymInitialize of this process; then SymSetOptions 6
// and SymLoadModule of the game's own file). Then, each piece appended to
// Text only while the two lengths together stay under 0xFFFF: the code's
// description (the table at 0x7E8838 / 0x820E8C, "Unknown exception" when
// it is not listed) and "\r\n"; for an access violation "Access
// address:%08X " and whether it "was read from." or "was written to.";
// where it happened ("Exception occurred at %08X", with " - name +
// displacement" when the symbol helper knows EIP); the version, internal
// version, build and processor lines; "Details:" with the registers; the
// 32 bytes at EIP ("??" for unreadable ones); and 1,024 dwords of the stack
// from ESP, each unreadable ("????????"), not code ("DATA_PTR") or code
// (with its symbol when the symbols loaded, " *" otherwise). Finally
// SymCleanup, SymUnloadModule (quirk kept: of base 0, not the module
// loaded) and FreeLibrary, and "\r\n\r\n". Quirk kept: when EIP is not
// code the line before is appended again (for an access violation the
// address line; otherwise the executable appends uninitialized stack,
// which is an empty line here). The memory is read through the platform
// shim (platform/crashprobe.h).
void Dump_Exception_Info(Pointers32 const * pointers);

// (?) The exceptions met so far, less one (0x820E5C, -1 at start): the
// filter counts one up on its way in, and only the first (0) writes the
// report; the dialog takes 1 for a recursive exception, 2 and 3 for the
// ones after. Named by behavior.
extern int Depth;

// (?) A flag the filter clears once the dialog answered 0x481 (0x820E60,
// true at start); nothing converted reads it. Named by its address.
extern bool Flag_820E60;

// (?) The exception filter (0x4C8FE0, a __fastcall: `code` in ECX is not
// read, `pointers` in EDX): "Exception!" logged; the session recorder's
// buffer written out (Game::StreamerThreadFlush); Depth one up, and when
// it is 0 the report made (Dump_Exception_Info) and written to
// "except.txt" (CreateFileA for writing, no sharing, always created; the
// text's length written; nothing when the file cannot be made). Then, when
// one of DSurface's surfaces (Primary, Hidden, Composite, the tile
// surface, Sidebar, Alternate, in that order) is locked (slot 27) on
// Windows 9x (OSVersionClass::IsWin9x), or the thread is not the main one
// (Game::MainThreadId), no dialog: 0 (EXCEPTION_CONTINUE_SEARCH). Else the
// dialog (Exception_Dialog): any answer but 0x481 gives 0; 0x481 clears
// Flag_820E60, turns a Depth of 0 back to -1, gives 0 for a Depth of 2,
// and otherwise ends the dialog on top of the dialog stack (UI::TopDialog,
// UI::EndDialog) when there is one and gives 1 (EXCEPTION_EXECUTE_HANDLER).
int Exception_Handler(unsigned code, Pointers32 const * pointers);

// (?) The exception dialog (0x4C84E0, "Exception_Dialog()" in its
// caller's log): the session recorder's buffer written out first. By
// Depth: 1, a recursive exception: a console (AllocConsole; when that
// fails FreeConsole and AllocConsole again) shows "Error - Recursive
// exception detected. Program halted." with a pointer to EXCEPT.TXT
// (_cprintf), then Sleep(4000), a key read (_getch) and FreeConsole;
// 0x481. 2: 0x481 at once. 3: the program ends (ExitProcess 0; 0x481
// should a test's handler return). Otherwise the system cursor shown
// (ShowCursor 1), the modal dialog 0xF7 run with Exception_Dialog_Proc
// from its template (UI::GetResource, DialogBoxIndirectParamA) or, when
// the resource is not found, by its id (DialogBoxParamA), over the game's
// window (Game::hWnd, Game::hInstance); the cursor hidden again (ShowCursor
// 0); the dialog's answer.
std::intptr_t Exception_Dialog();

// (?) The exception dialog's procedure (0x4C83E0, a __stdcall DLGPROC).
// WM_INITDIALOG (0x110): the report (Text) into control 0x484
// (SetDlgItemTextA), the dialog focused, centred in the game's window when
// there is one (Game::CenterWindowIn), shown (SW_SHOWNORMAL) and listed
// with the session recorder (SessionIpb::RegisterHwnd). WM_CLOSE (0x10):
// EndDialog 0x481 and the recorder told (UnregisterHwnd). WM_COMMAND
// (0x111), by the low word: 0x47D, the emergency save, a message box
// ("Sorry, you can only attempt an emergency save ...", "Bummer",
// MB_ICONEXCLAMATION); 0x481 EndDialog 0x481. WM_MOVING (0x216): the
// rectangle kept on the screen (Game::OnWindowMoving), its answer. 0
// otherwise.
std::intptr_t OPENYR_CALLBACK Exception_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace Exceptions
