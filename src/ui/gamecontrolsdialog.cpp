// The in-game "Game Controls" options dialog (wave 18, lower range).

#include "ui/gamecontrolsdialog.h"

#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "ui/tooltipmanager.h"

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
