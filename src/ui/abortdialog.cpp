#include "platform/systemcall.h"
#include "ui/abortdialog.h"

#include "house/houseclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

namespace AbortDialog {

int LeaveAnswer = 0; // 0xA8EE7C; no initializer (zero at start)
int OtherAnswer = 0; // 0xA8EE80; no initializer (zero at start)

} // namespace AbortDialog

namespace {

char const File[] = "D:\\ra2mdpost\\GOptions.CPP"; // 0x8240BC

void Set_Text(void * control, char const * label, int line)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, File, line); // 0x734E60
	Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
}

} // namespace

// gamemd 0x4F1840 AbortDialog::Run() (?)
int AbortDialog::Run()
{
	int answer = 0;
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xB6)),
		&Procedure, 0); // 0x622650; the procedure at 0x4F18B0
	if (dialog == nullptr) {
		return answer;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
	UI::FocusOnWindow(dialog); // 0x622800
	while (answer == 0) {
		if (UI::Updated()) { // 0x623120
			answer = 1;
			break;
		}
	}
	UI::EndDialog(dialog); // 0x622720
	return answer;
}

// gamemd 0x4F18B0 AbortDialog::Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK AbortDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	if (message == 0x497) {
		void * const leave = Platform::Get_Dialog_Item(dialog, 0x6C9); // 0x7E14A8
		Set_Text(leave, "GUI:Leave", 0x223); // 0x8240F0
		LeaveAnswer = 2;
		void * const other = Platform::Get_Dialog_Item(dialog, 0x712);
		OtherAnswer = 0;
		int const mode = SessionClass::Instance.GameMode; // 0xA8B238
		bool hide = false;
		if (mode == 0) {
			Set_Text(other, "GUI:Restart", 0x22E); // 0x8240E4
			OtherAnswer = 5;
		} else if (mode == 5) {
			hide = true;
		} else if (mode == 3 || mode == 4) {
			int humans = 0;
			for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238, 0xA8022C
				HouseClass const * const house = HouseClass::ArrayItems[i];
				if (house->IsHumanPlayer && !house->Defeated) { // +0x1EC, +0x1F5
					++humans;
				}
			}
			if (humans >= 2 && !HouseClass::CurrentPlayer->Defeated) { // 0xA83D4C
				LeaveAnswer = 3;
				Set_Text(other, "GUI:Observe", 0x24A); // 0x8240D8
				OtherAnswer = 4;
			} else {
				hide = true;
			}
		}
		if (hide) {
			Platform::Show_Window(other, 0); // 0x7E1498; SW_HIDE
		}
		OwnerDraw::SetTooltipVariant(leave, LeaveAnswer); // 0x603E40
		OwnerDraw::SetTooltipVariant(other, OtherAnswer);
		return 0;
	}
	if (message == 0x111) { // WM_COMMAND
		auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
		unsigned const command = static_cast<unsigned>(wParam); // a 32-bit WPARAM
		if ((command >> 16) != 0) {
			return 0;
		}
		int value = 0;
		switch (command & 0xFFFF) {
		case 0x6C9:
			value = LeaveAnswer;
			break;
		case 0x712:
			value = OtherAnswer;
			break;
		case 1:
		case 0x686:
			value = 1;
			break;
		default:
			return 0;
		}
		bool store = true; // the executable stores through the value unchecked
		if constexpr (Fixes::Enabled) {
			// FIX AbortDialogNoValue: the executable stores the answer through a dialog's null value (DWL_USER) and faults; this stores nothing without one.
			store = answer != nullptr;
		}
		if (store) {
			*answer = value;
		}
	}
	return 0;
}
