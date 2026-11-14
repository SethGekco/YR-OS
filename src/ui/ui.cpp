#include "ui/ui.h"

#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "shell/gamewindow.h"
#include "ui/inputmanagerclass.h"

#include <cstdint>

// The static constructor builds the empty list (vtable 0x7EEC8C; no items,
// IsInitialized set, growth 10); its atexit destructor is 0x5D4C90.
// gamemd 0x5D4C50 UI::ModelessDialogs initializer (?)
DynamicVectorClass<void *> UI::ModelessDialogs;
void * UI::ResourceModule = nullptr; // 0x89F974

// gamemd 0x4A3B40 UI::GetResource(LPCTSTR, LPCTSTR)
void * UI::GetResource(char const * name, char const * type)
{
	// and ecx, 0xFFFF: the name becomes MAKEINTRESOURCE of its low word.
	auto const id = reinterpret_cast<char const *>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
	void * const resource = Platform::Find_Resource(ResourceModule, id, type); // 0x7E122C
	if (resource == nullptr) {
		return nullptr;
	}
	void * const loaded = Platform::Load_Resource(ResourceModule, resource); // 0x7E1230
	if (loaded == nullptr) {
		return nullptr;
	}
	return Platform::Lock_Resource(loaded); // 0x7E1228
}

// gamemd 0x622800 UI::FocusOnWindow(HWND)
void UI::FocusOnWindow(void * window)
{
	Platform::Show_Window(window, 1);        // 0x7E1498; SW_SHOWNORMAL
	Platform::Set_Foreground_Window(window); // 0x7E14D0
	// Deliberate guard: see the declaration.
	if (InputManagerClass::Instance != nullptr) { // 0x87F770
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
}

// gamemd 0x777060 UI::CenterWindow(HWND)
void UI::CenterWindow(void * window)
{
	auto * const owner = reinterpret_cast<void *>(Platform::Get_Window_Long(window, -8)); // 0x7E1474; GWL_HWNDPARENT
	if (owner != nullptr) {
		Game::CenterWindowIn(window, owner); // 0x777080
	}
}

// gamemd 0x5D4E70 UI::AddModelessDialog(HWND) (?)
void UI::AddModelessDialog(void * window)
{
	ModelessDialogs.AddItem(window);
}

// gamemd 0x5D4ED0 UI::RemoveModelessDialog(HWND)
void UI::RemoveModelessDialog(void * window)
{
	int const index = ModelessDialogs.FindItemIndex(window); // through the vtable (slot 4)
	if (index != -1) {
		ModelessDialogs.RemoveItem(index);
	}
}

// gamemd 0x775690 UI::GetDisplayRect(HWND, LPRECT)
int UI::GetDisplayRect(void * window, LTRBStruct * rect)
{
	int const found = Platform::Get_Window_Rect(window, rect); // 0x7E13BC
	if (found == 0) {
		return 0;
	}
	LTRBStruct client{};
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
	// ClientToScreen on the rectangle's address: its first corner only.
	Point2D origin{client.Left, client.Top};
	Platform::Client_To_Screen(Game::hWnd, &origin); // 0x7E14B8
	rect->Left -= origin.X;
	rect->Right -= origin.X;
	rect->Top -= origin.Y;
	rect->Bottom -= origin.Y;
	return found;
}

// gamemd 0x623840 UI::ClearComboBox(HWND) (?)
int UI::ClearComboBox(void * window)
{
	// Quirk kept: CB_ERR (-1) counts as 0xFFFFFFFF items to delete.
	auto count = static_cast<unsigned>(Platform::Send_Message(window, 0x146, 0, 0)); // 0x7E14A4; CB_GETCOUNT
	while (count != 0) {
		--count;
		Platform::Send_Message(window, 0x144, count, 0); // CB_DELETESTRING
	}
	return 0;
}

// gamemd 0x623E00 UI::ClearListBox(HWND) (?)
int UI::ClearListBox(void * window)
{
	// Quirk kept: LB_ERR (-1) counts as 0xFFFFFFFF items to delete.
	auto count = static_cast<unsigned>(Platform::Send_Message(window, 0x18B, 0, 0)); // 0x7E14A4; LB_GETCOUNT
	while (count != 0) {
		--count;
		Platform::Send_Message(window, 0x182, count, 0); // LB_DELETESTRING
	}
	return 0;
}

// gamemd 0x623310 UI::SetDialogStatus(HWND, wchar_t const *) (?)
void UI::SetDialogStatus(void * dialog, WideChar const * text)
{
	void * const control = Platform::Get_Dialog_Item(dialog, 0x5B0); // 0x7E14A8
	Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	Platform::Update_Window(dialog); // 0x7E146C
}
