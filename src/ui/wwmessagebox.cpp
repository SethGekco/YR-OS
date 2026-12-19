// The game's message box (ui/wwmessagebox.h), wave 18a.

#include "platform/systemcall.h"
#include "ui/wwmessagebox.h"

#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "shell/gamewindow.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdint>

namespace {

bool Given(WideChar const * text)
{
	return text != nullptr && *text != 0;
}

} // namespace

// gamemd 0x5D3490 WWMessageBox::Process(const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, bool)
int WWMessageBox::Process(WideChar const * message, WideChar const * button1, WideChar const * button2,
	WideChar const * button3, bool /*unused*/)
{
	int result = -1;
	WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
	// FIX MessageBoxMouseNull: the executable asks and moves the cursor
	// count through WWMouseClass::Instance unchecked (null before WinMain
	// makes the mouse); this leaves the cursor alone without one.
	bool const haveMouse = !Fixes::Enabled || mouse != nullptr;
	int const start = haveMouse ? mouse->GetRefCount() : 0; // slot 10
	bool const hasMessage = Given(message);
	bool const has1 = Given(button1);
	bool const has2 = Given(button2);
	bool const has3 = Given(button3);

	Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	std::uintptr_t const id = has3 ? 0x121 : (has2 ? 0x120 : 0xCE);
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(id), &DialogProc, 0); // 0x622650
	if (dialog != nullptr) {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&result)); // 0x7E1470; DWL_USER
		int buttons = 0;
		if (hasMessage) {
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B0), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(message)); // 0x7E14A8, 0x7E14A4
		}
		if (has1) {
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5AE), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(button1));
			buttons = 1;
		}
		if (has2) {
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 2), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(button2));
			buttons = 2;
		}
		if (has3) {
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5AF), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(button3));
			buttons = 3;
		}
		UI::FocusOnWindow(dialog); // 0x622800
		if (buttons > 0) {
			if (haveMouse) { // FIX MessageBoxMouseNull
				while (mouse->GetRefCount() != 0) { // slot 10
					mouse->ShowCursor(); // slot 4
				}
			}
			while (result < 0) {
				if (UI::Updated()) { // 0x623120
					break;
				}
				if (!Game::IsActive) { // 0xA8E9A0
					Refresh_Dialog_Frame(false); // 0x532100
				}
			}
		} else {
			result = 0;
		}
		UI::EndDialog(dialog); // 0x622720
	}
	if (haveMouse) { // FIX MessageBoxMouseNull
		while (start < mouse->GetRefCount()) {
			mouse->HideCursor(); // slot 3
		}
	}
	return result;
}

// gamemd 0x5D36A0 WWMessageBox::DialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WWMessageBox::DialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	if (message == 0x111) { // WM_COMMAND
		unsigned const notification = static_cast<unsigned>(wParam >> 16) & 0xFFFF;
		int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
		unsigned const id = static_cast<unsigned>(wParam) & 0xFFFF;
		bool store = notification == 0;
		if constexpr (Fixes::Enabled) {
			// FIX MessageBoxAnswerNull: the executable writes the answer
			// through the dialog's value unchecked; this sets nothing
			// without one.
			store = store && answer != nullptr;
		}
		if (store) {
			if (id == 0x5AE) {
				*answer = 0;
			} else if (id == 1 || id == 2) {
				*answer = 1;
			} else if (id == 0x5AF) {
				*answer = 2;
			}
		}
		return 0;
	}
	if (message == 0x216) { // WM_MOVING
		return Game::OnWindowMoving(reinterpret_cast<LTRBStruct *>(lParam)) ? 1 : 0; // 0x776D80; & 0xFF
	}
	return 0;
}

// gamemd 0x5D3760 WWMessageBox::On_Command(HWND, int, HWND, unsigned) (?)
void WWMessageBox::On_Command(void * dialog, int id, void * control, unsigned notification)
{
	static_cast<void>(control);
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	if (notification != 0) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX MessageBoxAnswerNull: as in DialogProc, nothing without a
		// value.
		if (answer == nullptr) {
			return;
		}
	}
	if (id == 0x5AE) { // signed compares
		*answer = 0;
	} else if (id > 0 && id <= 2) {
		*answer = 1;
	} else if (id == 0x5AF) {
		*answer = 2;
	}
}
