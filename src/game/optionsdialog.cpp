// The options menu of the main menu (game/optionsdialog.h), wave 23b,
// middle range.

#include "game/optionsdialog.h"

#include "game/globals.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

namespace {

char const * Template(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

} // namespace

// gamemd 0x55F970 OptionsBackup initializer (?)
GameOptionsClass OptionsBackup; // 0xABCE70; the constructor 0x5FA350 (a tail call)

// gamemd 0x55FC80 Options_Dialog() (?)
void Options_Dialog()
{
	bool const active = Game::IsActive; // 0xA8E9A0
	Game::IsActive = false;
	while (true) {
		void * dialog = nullptr;
		int answer = -1;
		do {
			OptionsBackup = GameOptionsClass::Instance; // rep movs of 0x2E words, 0xA8EB60 to 0xABCE70
			answer = -1;
			dialog = UI::BeginDialog(Template(0xD5), &Options_Dialog_Procedure, 0); // 0x622650; 0x55FDB0
		} while (dialog == nullptr);
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470
		UI::FocusOnWindow(dialog); // 0x622800
		while (answer < 0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		Apply_Options_Dialog(dialog); // 0x55FAA0
		UI::EndDialog(dialog);        // 0x622720
		if (answer == 0x5CD) {
			int other = -1;
			SessionClass::Instance.Read_Settings(); // 0x6980C0 on 0xA8B238
			void * const network = UI::BeginDialog(Template(0xD7), &Options_Network_Dialog_Procedure, 0); // 0x560480
			if (network != nullptr) {
				Platform::Set_Window_Long(network, 8, reinterpret_cast<std::intptr_t>(&other));
				UI::FocusOnWindow(network);
				while (other < 0 && !UI::Updated()) {
					Refresh_Dialog_Frame(false);
				}
				UI::EndDialog(network);
			}
			continue;
		}
		if (answer == 0x5CE) {
			GameOptionsClass::Instance.Run_Keyboard_Dialog(); // 0x5FBEF0
			continue;
		}
		break;
	}
	GameOptionsClass::Instance.Save_Settings(); // 0x5FAD10
	Game::IsActive = active;
}

// The options dialog's procedure (0x55FDB0) is not in the ledger: pending,
// no marker.
std::intptr_t Options_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x55FDB0, dialog, message, wParam, lParam);
}

// The procedure of dialog 0xD7 (0x560480) is not in the ledger: pending, no
// marker.
std::intptr_t Options_Network_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x560480, dialog, message, wParam, lParam);
}
