// The "insert the disc" dialog (wave 22a foundation): UI::InsertCDDialog
// (0x623CD0) and its dialog procedure (0x623DA0).

#include "platform/systemcall.h"
#include "ui/ui.h"

#include "game/mainloop.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"

#include <cstdint>

// gamemd 0x623CD0 UI::InsertCDDialog(WideChar const *) (?)
bool UI::InsertCDDialog(WideChar const * text)
{
	int answer = -1;
	void * const dialog = BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x10D)),
		&InsertCDDialogProc, 0); // 0x622650; 0x623DA0
	if (dialog != nullptr) {
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B0), 0x4B2, 0,
			reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
		Platform::Show_Window(dialog, 1);       // 0x7E1498; SW_SHOWNORMAL
		Platform::Set_Foreground_Window(dialog); // 0x7E14D0
		if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770 (see FIX UIFocusNoInputManager)
			InputManagerClass::Instance->DoSomething(); // 0x54F720
		}
		while (answer < 0) {
			Message_Pump(); // 0x5D4D50
			SessionClass const & session = SessionClass::Instance;
			int const mode = session.GameMode; // 0xA8B238
			if (mode != 0 && mode != 5 && !session.InLobby && session.Suspended == 0 // 0xA8D60E, 0xA8DAB4
				&& !Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
				break;
			}
		}
		EndDialog(dialog); // 0x622720
	}
	return answer == 0x5C1;
}

// gamemd 0x623DA0 UI::InsertCDDialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK UI::InsertCDDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	if (message == 0x111) { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		// FIX InsertCDAnswerNull: the executable stores the button through
		// the dialog's value (0x623DA0) unchecked, through null for a dialog
		// without one; this stores nothing then.
		if (id >= 0x5C0 && id <= 0x5C1 && (!Fixes::Enabled || answer != nullptr)) {
			*answer = id;
		}
	}
	return 0;
}
