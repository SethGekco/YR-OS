#include "ui/ui.h"

#include "game/game.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "shell/gamewindow.h"
#include "sidebar/sidebarclass.h"
#include "session/sessionclass.h"
#include "ui/dialogcontrolclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

// The static constructor builds the empty list (vtable 0x7EEC8C; no items,
// IsInitialized set, growth 10); its atexit destructor is 0x5D4C90.
// gamemd 0x5D4C50 UI::ModelessDialogs initializer (?)
DynamicVectorClass<void *> UI::ModelessDialogs;
void * UI::ResourceModule = nullptr; // 0x89F974
UI::DialogStackEntry UI::DialogStack[66];   // 0xB72D28
int UI::DialogCount = 0;                    // 0xB72F50
void * UI::TopDialog = nullptr;             // 0xB72F44
int UI::TopDialogValue = 0;                 // 0xB72F48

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

// gamemd 0x775B10 UI::GetTopDialog() (?)
void * UI::GetTopDialog()
{
	return TopDialog; // 0xB72F44
}

int UI::DialogResult = 0; // 0xB72F4C

// gamemd 0x775B20 UI::GetTopDialogValue() (?)
int UI::GetTopDialogValue()
{
	return TopDialogValue; // 0xB72F48
}

// gamemd 0x775940 UI::FindDialog(int) (?)
void * UI::FindDialog(int value)
{
	for (int i = DialogCount - 1; i >= 0; --i) { // 0xB72F50
		if (DialogStack[i].Value == value) { // 0xB72D2C
			return DialogStack[i].Window;
		}
	}
	return nullptr;
}

// gamemd 0x7757E0 UI::CloseDialog(HWND, int) (?)
bool UI::CloseDialog(void * window, int result)
{
	int const count = DialogCount; // 0xB72F50
	if (window == nullptr) {
		if (count == 0) {
			return false;
		}
		window = DialogStack[count - 1].Window; // 0xB72D20 + count * 8
		if (window == nullptr) {
			return false;
		}
	}
	int index = 0;
	while (index < count && DialogStack[index].Window != window) {
		++index;
	}
	if (index >= count) {
		return false; // (the test for -1 after the search never holds)
	}
	OwnerDraw::FadeDialog(window); // 0x608070; its answer unused
	for (int i = DialogCount - 1; i >= index; --i) { // the count read again
		RemoveModelessDialog(DialogStack[i].Window); // 0x5D4ED0
		Platform::Destroy_Window(DialogStack[i].Window); // 0x7E13F4
		--Unsorted::WSDialogCount; // 0xA8ED8C
	}
	DialogCount = index;
	if (index == 0) {
		TopDialog = nullptr; // 0xB72F44
		TopDialogValue = 0;  // 0xB72F48
		Platform::Set_Focus(Game::hWnd); // 0x7E13CC; 0xB73550
		DialogResult = result; // 0xB72F4C
		return true;
	}
	void * const top = DialogStack[index - 1].Window;
	int const value = DialogStack[index - 1].Value;
	Platform::Set_Foreground_Window(top); // 0x7E14D0
	Platform::Invalidate_Rect(top, nullptr, 0); // 0x7E149C
	Platform::Update_Window(top); // 0x7E146C
	TopDialog = top;
	TopDialogValue = value;
	Platform::Set_Focus(top);
	Platform::Send_Message(TopDialog, 0x4B0, 0, 0); // 0x7E14A4; TopDialog read again
	DialogResult = result;
	return true;
}

// gamemd 0x7759B0 UI::GetDialogBelow(HWND) (?)
void * UI::GetDialogBelow(void * window)
{
	for (int i = DialogCount - 1; i >= 0; --i) { // 0xB72F50
		// A match at the bottom does not end the search (quirk kept); none
		// below it can match, so the answer is null.
		if (DialogStack[i].Window == window && i > 0) {
			return DialogStack[i - 1].Window;
		}
	}
	return nullptr;
}

// gamemd 0x622650 UI::BeginDialog(LPCTSTR, Callback, DWORD)
void * UI::BeginDialog(char const * name, Platform::DialogProc proc, std::intptr_t param)
{
	unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
	void const * const dialogTemplate = GetResource(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id)),
		reinterpret_cast<char const *>(static_cast<std::uintptr_t>(5))); // 0x4A3B40; RT_DIALOG
	if (dialogTemplate == nullptr) {
		return nullptr;
	}
	// The entry is taken (and cleared) before the dialog is made.
	int const index = DialogCount; // 0xB72F50
	++DialogCount;
	DialogStack[index] = DialogStackEntry{}; // 0xB72D28
	// What WM_INITDIALOG's lParam points at: the id as a word, then
	// `param`. The word between is not written in the original (whatever
	// the stack held); 0 here. Packed so that `param` (pointer-sized on
	// the host) stays at +4.
#pragma pack(push, 4)
	struct InitData
	{
		unsigned short Id;
		unsigned short Unset;
		std::intptr_t Param;
	} init{static_cast<unsigned short>(id), 0, param};
#pragma pack(pop)
	static_assert(offsetof(InitData, Param) == 4);
	void * const dialog = Platform::Create_Dialog_Indirect(Game::hInstance, dialogTemplate, Game::hWnd, proc,
		reinterpret_cast<std::intptr_t>(&init)); // 0x7E1450; 0xB732F0, 0xB73550
	if (dialog == nullptr) {
		--DialogCount; // read again
		return nullptr;
	}
	DialogStack[index].Window = dialog;
	DialogStack[index].Value = static_cast<int>(id);
	AddModelessDialog(dialog); // 0x5D4E70
	TopDialog = dialog;                    // 0xB72F44
	TopDialogValue = static_cast<int>(id); // 0xB72F48
	return dialog;
}

// gamemd 0x622720 UI::EndDialog(HWND)
void UI::EndDialog(void * window)
{
	// Deliberate guard: see FocusOnWindow.
	if (InputManagerClass::Instance != nullptr) { // 0x87F770
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
	OwnerDraw::FadeDialog(window); // 0x608070; its answer unused
	Platform::Destroy_Window(window); // 0x7E13F4
	int const count = DialogCount; // 0xB72F50
	if (count <= 0) {
		return;
	}
	int index = 0;
	while (DialogStack[index].Window != window) {
		++index;
		if (index >= count) {
			return;
		}
	}
	// memcpy (0x7CA090, which copies overlapping blocks as memmove does) of
	// the entries above it one place down; the top entry is cleared.
	std::memmove(&DialogStack[index], &DialogStack[index + 1],
		static_cast<std::size_t>(count - (index + 1)) * sizeof(DialogStackEntry));
	DialogStack[DialogCount - 1] = DialogStackEntry{};
	--DialogCount;
	if (DialogCount > 0) {
		TopDialog = DialogStack[DialogCount - 1].Window;
		TopDialogValue = DialogStack[DialogCount - 1].Value;
		Platform::Set_Foreground_Window(TopDialog); // 0x7E14D0
		Platform::Set_Focus(TopDialog);             // 0x7E13CC; TopDialog read again
		return;
	}
	TopDialog = nullptr;
	TopDialogValue = 0;
	Platform::Set_Foreground_Window(Game::hWnd); // 0xB73550
	Platform::Set_Focus(Game::hWnd);
}

// gamemd 0x623230 UI::BeginStatusDialog(wchar_t const *, wchar_t const *, bool *) (?)
void * UI::BeginStatusDialog(WideChar const * text, WideChar const * button, bool * cancelled)
{
	void * const dialog = BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xF0)),
		&StatusDialogProc, 0); // 0x622650; the procedure at 0x6232B0
	if (dialog == nullptr) {
		return nullptr;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(cancelled)); // 0x7E1470; DWL_USER
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B0), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	if (button != nullptr) {
		void * const control = Platform::Get_Dialog_Item(dialog, 0x5C0);
		Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(button));
		Platform::Enable_Window(control, 1); // 0x7E14A0
		Platform::Show_Window(control, 5);   // 0x7E1498; SW_SHOW
	}
	return dialog;
}

// gamemd 0x6241F0 UI::RunDialog(LPCTSTR, Callback, OwnerDraw::DialogControl *) (?)
int UI::RunDialog(char const * name, Platform::DialogProc proc, OwnerDraw::DialogControl * control)
{
	void * const dialog = BeginDialog(name, proc, reinterpret_cast<std::intptr_t>(control)); // 0x622650
	if (dialog == nullptr) {
		control->End(nullptr, 0); // slot 1
		return 0;
	}
	Platform::Show_Window(dialog, 1);        // 0x7E1498; SW_SHOWNORMAL
	Platform::Set_Foreground_Window(dialog); // 0x7E14D0
	// Deliberate guard: see FocusOnWindow.
	if (InputManagerClass::Instance != nullptr) { // 0x87F770
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
	if (!control->IsDone()) { // slot 2
		while (!control->ShouldStop()) { // slot 4
			Message_Pump(); // 0x5D4D50
			SessionClass const & session = SessionClass::Instance;
			int const mode = session.GameMode; // 0xA8B238
			if (mode == 0 || mode == 5 || session.InLobby || session.Suspended != 0) { // 0xA8D60E, 0xA8DAB4
				Game::CallBack(); // 0x48D080
			} else if (!Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
				break;
			}
			Refresh_Dialog_Frame(false); // 0x532100
			if (control->IsDone()) {
				break;
			}
		}
	}
	EndDialog(dialog);           // 0x622720
	return control->GetResult(); // slot 3
}

// gamemd 0x623120 UI::Updated()
bool UI::Updated()
{
	Message_Pump(); // 0x5D4D50
	SessionClass const & session = SessionClass::Instance;
	int const mode = session.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5 || session.InLobby || session.Suspended != 0) { // 0xA8D60E, 0xA8DAB4
		Game::CallBack(); // 0x48D080
	} else if (!Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
		return true;
	}
	return false;
}

// (0x6232B0 is not in the ledger: converted without a marker.)
std::intptr_t UI::StatusDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	if (message == 0x111 && wParam == 0x5C0) { // WM_COMMAND, the whole wParam
		auto * const cancelled = reinterpret_cast<bool *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
		if (cancelled != nullptr) {
			// Deliberate guard: see the declaration.
			if (InputManagerClass::Instance != nullptr) { // 0x87F770
				InputManagerClass::Instance->Put_Element(0x1B); // 0x54F1C0; Escape
			}
			*cancelled = true;
		}
	}
	return 0;
}

// pending 0x622B50 UI::StandardWndProc(HWND, UINT, WPARAM, LPARAM)
std::intptr_t UI::StandardWndProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x622B50, window, message, wParam, lParam);
}
