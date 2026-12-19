#pragma once

#include "platform/systemcall.h"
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

// (?) The automation server taken out of the registry (0x6BB760, the
// counterpart of Register_Server): under HKEY_CLASSES_ROOT the keys
// WW.TiberianSun\CurVer, WW.TiberianSun\CLSID, WW.TiberianSun,
// WW.TiberianSun.1\CLSID and WW.TiberianSun.1 deleted, then the
// application class id's ProgID, VersionIndependentProgID,
// NotInsertable, InprocServer32 and Typelib subkeys and the class id's key
// itself, each answer not looked at. 0. Nothing calls it. Named by
// behavior.
int Unregister_Server();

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

// (?) The game window's procedure (0x7775C0, a __stdcall WNDPROC; not in
// the ledger: no marker; wave 24a), the class's (Create hands its address
// on, as ui/dialogshims.h's WNDCLASSA takes the procedures). In order:
// - the network's messages (WinsockInterfaceClass::Instance's socket
//   message, slot 14 with -1, or 0x475) go to its slot 16 and then to
//   DefWindowProcA, or answer 0 when the slot answers 0;
// - every other message: the battlefield's mouse handling
//   (ScrollClass::WindowMessage), GetMenu of Game::hWnd (not used), then
//   the input method's (OwnerDraw::ServiceIMEMessage), whose handled
//   messages answer IMEResult;
// - WM_SHOWWINDOW answers 0, WM_ERASEBKGND 1, WM_MOVING the answer of
//   Game::OnWindowMoving; WM_DESTROY deletes the tool tips
//   (ToolTipManager::GameInstance), forgets Game::hWnd, sets a ShutdownState
//   that is not 0 to 2, and answers 0; WM_ACTIVATEAPP to the game's window
//   with a change of focus (DSurface::IsFocused) loses it (Focus_Loss) or
//   restores it (Focus_Restore), asks for a redraw (MSEngine::
//   RedrawPending) and answers 0, as it does for any other window or no
//   change; WM_SYSCOMMAND SC_CLOSE and SC_SCREENSAVE answer 0;
// - the rest go on: WM_CREATE makes the tool tips (a CCToolTip);
//   WM_PAINT, unless a special dialog is up, with the focus or a window,
//   a mouse and the primary, hidden and composite surfaces, shows the
//   composite surface and the sidebar once the scenario has started, else
//   the movie playing, else (no web browser shown) the hidden surface,
//   and validates the window; WM_MOVE in a window confines the mouse
//   again (Calc_Confining_Rect); SC_MINIMIZE and SC_RESTORE set and clear
//   Minimized; WM_RBUTTONUP clears ScrollClass's right drag flag
//   (unknown_byte_554C); WM_MOUSEWHEEL (unless one is being handled,
//   WheelBusy) runs the command SidebarDown for a turn towards the user,
//   SidebarUp otherwise;
// - then the keyboard and mouse buttons go to the input queue
//   (InputManagerClass::Message_Handler; 0 when it takes them),
//   WM_IME_CHAR's character is appended to OwnerDraw::IMEResultString (0),
//   and anything else goes to DefWindowProcA.
std::intptr_t OPENYR_CALLBACK Main_Window_Procedure(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The focus lost (0x7773C0; nothing calls it: the window procedure
// has the same steps in line; here it calls this copy):
// "Focus_Loss()" logged, the in-game movie paused (Game::PauseInGameMovie
// with 1), the primary sound buffer held (Audio::HoldPrimary), and with a
// mouse whether the game had it captured kept in MouseCaptured (logged)
// and the mouse given back to the system (WWMouseClass slot 5).
void Focus_Loss();

// (?) The focus restored (0x777420): "Focus_Restore()" logged, a hold
// on the primary sound buffer let go (Audio::ReleasePrimary), the
// capture logged, and the mouse captured again (WWMouseClass slot 6)
// when there is one, Focus_Loss found it captured and Armageddon mode is
// off. Full screen (not DSurface::WindowedMode) each surface there is is
// restored if lost (DSurface::RestoreIfLost: Alternate, Hidden,
// Composite, Game::TileSurface, Sidebar, Primary); once restored the
// Composite, tile and Sidebar surfaces are filled with 0 and Primary's
// WindowBounds too, outside a started scenario or after its 16th frame,
// and a restored Sidebar sets SidebarClass::CameosChanged whatever the
// frame. Then the sidebar is redrawn (RedrawSidebar(2)), the game window
// invalidated whole, Game::PauseInGameMovie given 0, and the dialog on
// top (UI::GetTopDialog), if any, made the active window and given the
// keyboard focus. Named after its log line.
void Focus_Restore();

// (?) The keyboard command named `name` (compared with each command's
// GetName, case and all) run with key 0 (slot 8); nothing when none has
// that name. The mouse wheel's only (0x533F50, a __fastcall: `name` in
// ECX). Named by behavior.
void Execute_Command(char const * name);

// (?) Whether the game had the mouse captured when the focus was lost
// (Focus_Loss sets it; Focus_Restore reads it; "_MouseCaptured" in their
// log lines). Zero in the image.
extern bool MouseCaptured; // 0xB73560

// (?) Set while the procedure handles a mouse wheel turn, which is then
// not handled again. Zero in the image. Named by behavior.
extern bool WheelBusy; // 0xB73561

// (?) Set by SC_MINIMIZE, cleared by SC_RESTORE; nothing in the ledger
// reads it. Zero in the image. Named by behavior.
extern bool Minimized; // 0xA8ED81

} // namespace MainWindow
