#pragma once

#include "platform/mainwindowshims.h"

#include <cstdint>

// The game's window and its automation server's registration (wave 23b,
// upper range). WinMain (game/winmain.cpp, the lower range's) calls
// Register_Server and Create directly since wave 23b. YRpp names none of
// these.
namespace MainWindow {

// (?) The registry key `key` (under HKEY_CLASSES_ROOT; `subkey`, when
// given, after a backslash) made, and its default value set to the text
// `value` (with its terminator) when one is given; the key closed. True
// when the key was made and the value, if any, set. A __fastcall (`key`
// ECX, `subkey` EDX) in the executable (0x6BB2E0). Named by behavior.
bool Set_Key_Value(char const * key, char const * subkey, char const * value);

// (?) The automation server written to the registry (0x6BB390): the
// program ids WW.TiberianSun.1 and WW.TiberianSun ("Tiberian Sun", their
// CLSID, CurVer), the application class id's key (its ProgID,
// VersionIndependentProgID, NotInsertable, InprocServer32 the module's
// file name, Typelib the type library's id), then RA2.TLB loaded (Windows
// registers it) and released. 0. Named by behavior.
int Register_Server();

// (?) The game's window (0x777C30): the common controls, the icon (0x5D of
// `instance`) and cursor (0x68 of the game's module), the class "Yuri's
// Revenge" registered, the window made (full screen: a topmost popup the
// screen's size; windowed: a captioned window then moved to the size whose
// client area is `width` x `height`), its input method context kept and
// taken from it, shown, updated, focused, Ctrl+Alt+Shift+M its hot key,
// the cursor set. A __fastcall (`instance` ECX, `show` EDX, `width` and
// `height` on the stack). Named by behavior.
void Create(void * instance, int show, int width, int height);

// The window's class name and title, "Yuri's Revenge" (0x849F48).
extern char const ClassName[];

// (?) The icon and the cursor Create loaded, and the show command it was
// handed (kept after the window is shown; nothing in the ledger reads it).
// Named by behavior.
extern void * Icon;      // 0xB7354C
extern void * Cursor;    // 0xB73548
extern int ShowCommand;  // 0xB73544

// The window procedure the class names: the code at 0x7775C0, which the
// ledger does not list and nothing has converted; handed on as its
// address, as ui/dialogshims.h's WNDCLASSA takes the procedures.
constexpr std::uintptr_t ProcedureAddress = 0x7775C0;

} // namespace MainWindow
