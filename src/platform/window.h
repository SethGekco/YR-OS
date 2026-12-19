#pragma once

#include <cstdint>

// Platform shim, not a conversion: the pieces of the Windows message and
// shared-memory interfaces the converted code names.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's. There the mutexes and events are the system's named
// kernel objects (the host's dummy mutex, made by no one before, and its
// missing events are stand-ins the game can tell apart: a second copy of
// the game sees ERROR_ALREADY_EXISTS only on Windows); the message boxes
// are shown and wait for a button (the host answers IDOK); the exception
// filter reaches the system through a __stdcall trampoline;
// SendDlgItemMessageA is the call itself unless a handler of either of
// its two steps is installed.
namespace Platform {

// The Windows MSG a message pump hands on (0x1C bytes in the executable:
// hwnd +0x00, message +0x04, wParam +0x08, lParam +0x0C, time +0x10,
// pt +0x14).
struct Message
{
	void * Window = nullptr;   // +0x00
	unsigned Id = 0;           // +0x04
	std::uintptr_t WParam = 0; // +0x08
	std::intptr_t LParam = 0;  // +0x0C
	unsigned Time = 0;         // +0x10
	int X = 0;                 // +0x14
	int Y = 0;                 // +0x18
};

// Stands in for MapViewOfFileEx(handle, FILE_MAP_ALL_ACCESS, 0, 0, 0,
// null): the address a shared section is mapped at, or null when it cannot
// be mapped. There are no Windows sections on the host: the answer is
// null unless a mapper is installed (the tests install one).
void * Map_Shared_Section(std::intptr_t handle);
extern void * (*SharedSectionMapper)(std::intptr_t handle);

// Stands in for UnmapViewOfFile (0x7E1238): goes to the unmapper a test
// installs; without one nothing is done. True when the view was let go.
bool Unmap_Shared_Section(void const * address);
extern bool (*SharedSectionUnmapper)(void const * address);

// Stands in for PeekMessageA (0x7E1484) on the thread's queue (no window):
// the first message with an id in [first, last], taken off the queue when
// `remove` (PM_REMOVE). There is no Windows queue on the host: the call
// goes to the handler a test installs; without one there is no message.
bool Peek_Message(Message * message, unsigned first, unsigned last, bool remove);
extern bool (*PeekMessageHandler)(Message * message, unsigned first, unsigned last, bool remove);

// Stands in for PeekMessageA (0x7E1484) with a window and the remove flags
// as given (PM_REMOVE is 1): nonzero when a message for `window` (null:
// any) with an id in [first, last] (both 0: any) was copied into
// `message`. There is no Windows queue on the host: the call goes to the
// handler a test installs; without one there is no message (0).
int Peek_Window_Message(Message * message, void * window, unsigned first, unsigned last, unsigned remove);
extern int (*PeekWindowMessageHandler)(Message * message, void * window, unsigned first, unsigned last, unsigned remove);

// The host's key repeat, made Windows' (true unless a test turns it off).
// Windows repeats a held key as more WM_KEYDOWNs with bit 30 of lParam set
// (the key was down before) and sends no WM_KEYUP until the key is let go;
// gamemd counts on that (InputManagerClass::Message_Handler drops a
// repeat, a command like the planning mode's acts on the release). Under
// Wine in a nested X server (Xephyr, tools/launch.sh OPENYR_NESTED) the
// outer server's repeat reaches the game as a real release and a real
// press with the same time, 25 a second while a key is held: holding the
// planning mode key left the mode and entered it again each time.
// Peek_Window_Message takes such a release (WM_KEYUP or WM_SYSKEYUP with
// the press of the same key at the same time behind it in the queue) off
// the queue unseen and hands the press on with bit 30 set, as Windows
// would. A real release then a real press of a key are never the same
// millisecond; on Windows and on a plain X display this never happens.
extern bool CollapseHostKeyRepeat;

// The host's answer to CB_GETDROPPEDCONTROLRECT (0x152), made Windows'
// (true unless a test turns it off). Windows answers from the combo box's
// top to its list's bottom: the box and the list. Wine 11 answers the
// box's top and the list's height alone, a box's height short. gamemd
// sizes every dialog combo box by that answer (OwnerDraw::ScaleControl,
// 0x775BC0: the box moved to the answer's height and one), and the host
// makes the list that height less the box's; under Wine each list lost a
// box's height (the skirmish players' lists showed three rows of four,
// with a scroll bar; the original executable does the same under Wine).
// Send_Message moves the answer's bottom down by the box's height when
// the host was found to leave the box out: asked once of a hidden
// drop-down list combo box (HostDroppedRectShort, -1 until asked; 1 the
// host leaves the box out, 0 it answers as Windows does). On Windows, or
// on a host that answers as Windows does, nothing changes.
extern bool CorrectHostDroppedRect;
extern int HostDroppedRectShort;

// Stand in for the kernel object calls: CreateMutexA (0x7E1248, no
// security, not owned) with GetLastError (0x7E1200) right after it,
// OpenEventA (0x7E123C, EVENT_MODIFY_STATE, inheritable), SetEvent
// (0x7E1234) and CloseHandle (0x7E11E0). The host has no named kernel
// objects: each goes to the handler a test installs; without one a mutex
// is made by no one before (a dummy handle, last error 0), no event of
// that name exists (null), SetEvent fails and CloseHandle does nothing.
void * Create_Mutex(char const * name, unsigned * lastError);
void * Open_Event(char const * name);
bool Set_Event(void * event);
void Close_Handle(void * handle);
extern void * (*CreateMutexHandler)(char const * name, unsigned * lastError);
extern void * (*OpenEventHandler)(char const * name);
extern bool (*SetEventHandler)(void * event);
extern void (*CloseHandleHandler)(void * handle);

// Stand-ins for the Windows dialog functions the dialog code calls through
// the import table: GetDlgItem (0x7E14A8), ShowWindow (0x7E1498),
// SendMessageA (0x7E14A4) and SendDlgItemMessageA (0x7E1490). There are no
// Windows dialogs on the host: each call goes to the handler a test
// installs; without one a dialog has no controls (null), no window was
// visible before (0) and every message answers 0.
void * Get_Dialog_Item(void * dialog, int id);
int Show_Window(void * window, int command);
std::intptr_t Send_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
// SendDlgItemMessageA: the message sent to the dialog's control `id`, as
// Windows does it (Get_Dialog_Item, then Send_Message).
std::intptr_t Send_Dialog_Item_Message(void * dialog, int id, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam);
extern void * (*DialogItemHandler)(void * dialog, int id);
extern int (*ShowWindowHandler)(void * window, int command);
extern std::intptr_t (*SendMessageHandler)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// Stands in for MessageBoxA (0x7E1460): a box over `window` with `text`
// and `caption` in style `type`, answering the button pressed. There is
// no Windows UI on the host: the call goes to the handler a test
// installs; without one nothing is shown and the answer is IDOK (1).
int Message_Box(void * window, char const * text, char const * caption, unsigned type);
extern int (*MessageBoxHandler)(void * window, char const * text, char const * caption, unsigned type);

// The MSGBOXPARAMSA MessageBoxIndirectA (0x7E1480) reads (0x28 bytes in
// the executable; `Size` says so).
struct MessageBoxParams
{
	unsigned Size = 0;                // +0x00 cbSize
	void * Owner = nullptr;           // +0x04 hwndOwner
	void * Instance = nullptr;        // +0x08 hInstance
	char const * Text = nullptr;      // +0x0C lpszText
	char const * Caption = nullptr;   // +0x10 lpszCaption
	unsigned Style = 0;               // +0x14 dwStyle
	char const * Icon = nullptr;      // +0x18 lpszIcon
	unsigned ContextHelpId = 0;       // +0x1C dwContextHelpId
	void * Callback = nullptr;        // +0x20 lpfnMsgBoxCallback
	unsigned LanguageId = 0;          // +0x24 dwLanguageId
};

// Stands in for MessageBoxIndirectA (0x7E1480; wave 23b, Game::Main_Game):
// the box `params` describes, answering the button pressed. As
// Message_Box: the handler a test installs; without one nothing is shown
// and the answer is IDOK (1).
int Message_Box_Indirect(MessageBoxParams const * params);
extern int (*MessageBoxIndirectHandler)(MessageBoxParams const * params);

// Stand-ins for the rest of the kernel and window calls the program's
// start (System::WinMain 0x6BB9A0, wave 23a) makes: OpenMutexA (0x7E114C,
// MUTEX_ALL_ACCESS 0x1F0001, not inheritable), WaitForSingleObject
// (0x7E11DC; the thread code reaches the same import through
// Platform::Thread_Wait, platform/thread.h) on such a mutex, FindWindowA
// (0x7E1448) by class name and title (either null), SetCurrentDirectoryA
// (0x7E1148) and SetUnhandledExceptionFilter (0x7E1144). Each goes to
// the handler a test installs. Without one: no mutex of that name exists
// (null), a wait ends at once with the object signalled (0,
// WAIT_OBJECT_0), no window is found (null), the directory is left as it
// is (the host program is started in the game's directory) with success
// (1), and the filter is only remembered (the host has no structured
// exceptions to hand it): Exception_Filter answers the last one set
// (null before any).
void * Open_Mutex(char const * name);
unsigned Wait_For_Object(void * handle, unsigned milliseconds);
void * Find_Window(char const * className, char const * title);
int Set_Current_Directory(char const * path);
using Unhandled_Filter = int (*)(void const * pointers);
void Set_Unhandled_Exception_Filter(Unhandled_Filter filter);
Unhandled_Filter Exception_Filter();
extern void * (*OpenMutexHandler)(char const * name);
extern unsigned (*WaitForObjectHandler)(void * handle, unsigned milliseconds);
extern void * (*FindWindowHandler)(char const * className, char const * title);
extern int (*SetCurrentDirectoryHandler)(char const * path);

} // namespace Platform
