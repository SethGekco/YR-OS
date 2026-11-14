#pragma once

#include <cstdint>

// Platform shim, not a conversion: the pieces of the Windows message and
// shared-memory interfaces the converted code names.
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

} // namespace Platform
