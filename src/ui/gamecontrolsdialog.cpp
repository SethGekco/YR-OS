// The in-game "Game Controls" options dialog (wave 18, lower range).

#include "ui/gamecontrolsdialog.h"

#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "pending/seams_lower.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "ui/titlepicture.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"

#include <cstdint>

namespace {

unsigned const TrackBarGetPos = 0x400; // TBM_GETPOS
unsigned const ButtonGetCheck = 0xF0;  // BM_GETCHECK

// A slider's position.
int Position(void * control)
{
	return static_cast<int>(Platform::Send_Message(control, TrackBarGetPos, 0, 0));
}

// Whether a check box is checked (BM_GETCHECK answers 1).
bool Checked(void * control)
{
	return Platform::Send_Message(control, ButtonGetCheck, 0, 0) == 1;
}

} // namespace

// gamemd 0x4E1D00 GameControlsDialog::Run() (?)
void GameControlsDialog::Run()
{
	// "GameControls: GameSpeed = %d, ScrollRate = %d, Detail = %d\n"
	// (0x82280C) with +0x00, +0x10 and +0x18 of the options goes to the
	// compiled-out debug print (0x4068E0) here and at the end.
	int answer = -1;
	unsigned const resource = Game::IsActive ? 0xBBBu : 0xF5u; // 0xA8E9A0, compared with 1
	Window = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(resource)),
		&Seam::GameControls_Procedure, 0); // 0x622650; the procedure at 0x4E1FE0; +0x00
	if (Window == nullptr) {
		return;
	}
	Platform::Set_Window_Long(Window, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
	UI::FocusOnWindow(Window); // 0x622800
	while (answer == -1) {
		if (UI::Updated()) { // 0x623120
			answer = 2;
		}
		if (!Game::IsActive) {
			Refresh_Dialog_Frame(false); // 0x532100
		}
	}
	if (answer == 1) {
		Apply();                                    // 0x4E1DE0
		GameOptionsClass::Instance.Save_Settings(); // 0x5FAD10
	}
	UI::EndDialog(Window); // 0x622720
}

// gamemd 0x4E1DE0 GameControlsDialog::Apply() (?)
void GameControlsDialog::Apply()
{
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	if (void * const speed = Platform::Get_Dialog_Item(Window, 0x529)) { // +0x00
		int const chosen = 6 - Position(speed);
		if (options.GameSpeed != chosen) { // +0x00, 0xA8EB60
			int const mode = SessionClass::Instance.GameMode; // 0xA8B238
			if (Game::IsActive && mode != 0 && mode != 5) { // 0xA8E9A0, compared with 1
				// A network game: the change goes out as an event; the
				// speed itself is left for the event (also when the queue
				// is full and the event is dropped).
				EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::GameSpeed, chosen); // 0x4C6720; 0xA83D4C, +0x30
				EventClass::OutList.Add(event); // QueueClass::Add, inlined (0xA802C8)
			} else {
				options.GameSpeed = chosen;
			}
		}
	}
	if (void * const rate = Platform::Get_Dialog_Item(Window, 0x52A)) {
		options.ScrollRate = 6 - Position(rate); // +0x10, 0xA8EB70
	}
	if (void * const detail = Platform::Get_Dialog_Item(Window, 0x52B)) {
		int const level = Position(detail);
		if (options.DetailLevel != level) { // +0x18, 0xA8EB78
			options.DetailLevel = level;
			DisplayClass::Instance.ResetAllLighting(); // 0x87F7E8; 0x4AE450
		}
	}
	if (void * const lines = Platform::Get_Dialog_Item(Window, 0x601)) {
		options.UnitActionLines = Checked(lines); // +0x1E, 0xA8EB7E
		TechnoClass::Set_843108(options.UnitActionLines); // 0x70D180, the value in CL
	}
	if (void * const hidden = Platform::Get_Dialog_Item(Window, 0x604)) {
		options.ShowHidden = Checked(hidden); // +0x1F, 0xA8EB7F
	}
	if (void * const tips = Platform::Get_Dialog_Item(Window, 0x602)) {
		options.Tooltips = Checked(tips); // +0x20, 0xA8EB80
		ToolTipManager * const manager = ToolTipManager::GameInstance; // 0x887368
		if (manager != nullptr && Game::IsActive) {
			manager->SetState(options.Tooltips); // 0x7241A0
		}
	}
	if (!Game::IsActive) {
		if (void * const difficulty = Platform::Get_Dialog_Item(Window, 0x50F)) {
			// 0xA8EB64: GameOptionsClass's Difficulty (+0x04) is the same
			// word; this tree's readers (the scenario start, HouseClass::
			// Read_INI) read it as Campaign::Difficulty, so both are set
			// (MERGE).
			int const level = Position(difficulty);
			options.Difficulty = level;
			Campaign::Difficulty = level;
		}
	}
}
