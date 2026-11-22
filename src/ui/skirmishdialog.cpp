// The skirmish set-up dialog (wave 22u, upper range; skirmishdialog.h).

#include "ui/skirmishdialog.h"

#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/sessionclass.h"
#include "ui/gdlgsupp.h"
#include "ui/ui.h"

#include <cstdint>

// gamemd 0x6ADC20 SkirmishDialog::Computer_Choice_Changed(HWND, int) (?)
void SkirmishDialog::Computer_Choice_Changed(void * dialog, int id)
{
	int place;
	switch (id) {
	case 0x50B: place = 0; break;
	case 0x50E: place = 1; break;
	case 0x516: place = 2; break;
	case 0x51A: place = 3; break;
	case 0x51B: place = 4; break;
	case 0x51C: place = 5; break;
	case 0x51D: place = 6; break;
	default: place = -1; break;
	}
	int const row = place + 1;
	int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
	int const sideId = GDlgSupp::ControlAId(row);  // 0x4E37D0
	int const startId = GDlgSupp::ControlCId(row); // 0x4E4E60
	int const teamId = GDlgSupp::ControlDId(row);  // 0x4E5940
	if (dialog != nullptr && SessionClass::Instance.MPGameMode != nullptr) { // 0xA8B23C
		int first = 1;
		int end = 8;
		if (row > 0 && row < 8) {
			first = row;
			end = row + 1;
		}
		for (int r = first; r < end; ++r) {
			int const team = GDlgSupp::ControlDId(r);
			MPGameModeClass const * const mode = SessionClass::Instance.MPGameMode; // read again
			GDlgSupp::SelectTeam(dialog, team, mode != nullptr && mode->AlliesAllowed ? 3 : -2); // +0x3C; 0x4E5ED0
		}
	}
	std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL; 0x7E1490
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
		static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
	bool enable = true;
	if (data != 0 && data != 1 && data != 2) {
		enable = false;
		GDlgSupp::SelectColor(dialog, colorId, -2); // 0x4E49A0
		GDlgSupp::SelectSide(dialog, sideId, -2);   // 0x4E3F70
		GDlgSupp::SelectStart(dialog, startId, -2); // 0x4E5480
	}
	void * const color = Platform::Get_Dialog_Item(dialog, colorId); // GetDlgItem 0x7E14A8
	void * const side = Platform::Get_Dialog_Item(dialog, sideId);
	void * const start = Platform::Get_Dialog_Item(dialog, startId);
	void * const team = Platform::Get_Dialog_Item(dialog, teamId);
	Platform::Enable_Window(color, enable ? 1 : 0); // EnableWindow 0x7E14A0
	Platform::Enable_Window(side, enable ? 1 : 0);
	Platform::Enable_Window(start, enable ? 1 : 0);
	Platform::Enable_Window(team, enable ? 1 : 0);
}

void * SkirmishDialog::Window = nullptr; // 0xB0B59C

namespace {

// The player combo of computer place `place` (0 to 6 are rows 1 to 7):
// inline in the executable, -1 for any other place (the sbb/and/add that
// turns 6 into 0x51D and anything else into -1).
int Player_Combo_Id(int place)
{
	switch (place) {
	case 0: return 0x50B;
	case 1: return 0x50E;
	case 2: return 0x516;
	case 3: return 0x51A;
	case 4: return 0x51B;
	case 5: return 0x51C;
	case 6: return 0x51D;
	default: return -1;
	}
}

// The item data of the choice in combo `id` (CB_GETCURSEL, then
// CB_GETITEMDATA; SendDlgItemMessageA 0x7E1490).
std::intptr_t Chosen_Data(void * dialog, int id)
{
	std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0);
	return Platform::Send_Dialog_Item_Message(dialog, id, 0x150, static_cast<std::uintptr_t>(selected), 0);
}

} // namespace

// gamemd 0x6ACD60 SkirmishDialog::Update_Team_Controls(HWND) (?)
void SkirmishDialog::Update_Team_Controls(void * dialog)
{
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0x102); // 0x775940
	}
	bool allies = false;
	if (MPGameModeClass const * const mode = SessionClass::Instance.MPGameMode) { // 0xA8B23C
		allies = mode->AlliesAllowed; // +0x3C
	}
	void * const first = Platform::Get_Dialog_Item(dialog, 0x76D); // GetDlgItem 0x7E14A8
	if (first == nullptr) {
		return;
	}
	Platform::Enable_Window(first, allies ? 1 : 0); // EnableWindow 0x7E14A0
	for (int place = 0; place < 7; ++place) {
		std::intptr_t const data = Chosen_Data(dialog, Player_Combo_Id(place));
		int const id = GDlgSupp::ControlDId(place + 1); // 0x4E5940
		if (id < 0) {
			continue;
		}
		if (void * const team = Platform::Get_Dialog_Item(dialog, id)) {
			Platform::Enable_Window(team, data != -1 && allies ? 1 : 0);
		}
	}
}

// gamemd 0x6ACCA0 SkirmishDialog::Any_Computer_From(int) (?)
bool SkirmishDialog::Any_Computer_From(int row)
{
	void * const dialog = Window; // 0xB0B59C, read once
	if (row >= 8) {
		return false;
	}
	for (int place = row - 1; place < 7; ++place) {
		std::intptr_t const data = Chosen_Data(dialog, Player_Combo_Id(place));
		if (data == 0 || data == 1 || data == 2) {
			return true;
		}
	}
	return false;
}
