// The in-game "Game Controls" options dialog (wave 18, lower range).

#include "platform/systemcall.h"
#include "ui/gamecontrolsdialog.h"

#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "audio/audiocontroller.h"
#include "game/mainloop.h"
#include "pending/seams_lower.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "library/library.h"
#include "library/performance.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "ui/titlepicture.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"

#include <cstdint>

namespace {

unsigned const TrackBarGetPos = 0x400; // TBM_GETPOS
unsigned const ButtonGetCheck = 0xF0;  // BM_GETCHECK
unsigned const ButtonSetCheck = 0xF1;  // BM_SETCHECK
unsigned const TrackBarSetPos = 0x405;   // TBM_SETPOS
unsigned const TrackBarSetRange = 0x406; // TBM_SETRANGE

// The sliders' labels, the four tables the executable keeps one after the
// other: speed (0x822730, 7), scroll rate (0x82274C, 7), detail (0x822768,
// 3) and difficulty (0x822774, 3). A thumb position is not checked: one past
// a table reads the next table's labels, as in the executable.
char const * const SliderLabels[20] = {
	"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER", "TXT_FASTEST",
	"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER", "TXT_FASTEST",
	"TXT_LOW", "TXT_MEDIUM", "TXT_HIGH",
	"TXT_EASY", "TXT_NORMAL", "TXT_HARD",
};

// A slider prepared: message 0x4AC, the range 0..`top` (redrawn) and the
// position.
void Prepare_Slider(void * slider, int top, int position)
{
	Platform::Send_Message(slider, 0x4AC, 0, 0); // 0x7E14A4
	Platform::Send_Message(slider, TrackBarSetRange, 1, static_cast<std::intptr_t>(top) << 16);
	Platform::Send_Message(slider, TrackBarSetPos, 1, position);
}

// LIBRARY Performance: the speed slider's value (0x671) as the plugin's
// speed number for slider position `position` (0 to 20).
void Speed_Label(void * dialog, int position)
{
	if (void * const text = Platform::Get_Dialog_Item(dialog, 0x671)) {
		Platform::Send_Message(text, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Library::Performance::Level_Label(position)));
	}
}

// The speed slider, its label (0x714) and its value (0x671) hidden.
void Hide_Speed(void * dialog)
{
	Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x529), 0); // 0x7E14A8, 0x7E1498
	Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x714), 0);
	Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x671), 0);
}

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
		&Seam::GameControls_Procedure, 0); // 0x622650; the procedure 0x4E1FE0 (Procedure; the lower range's
	// forwarder, which the foundation closes onto it); +0x00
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
		// LIBRARY Performance (Udo's Revenge): its 21 speeds (the original's
		// setting nearest to the speed kept for the original's code).
		int const chosen = Library::Points && Library::Performance::Slider()
			? Library::Performance::Select(Position(speed) + 1)
			: 6 - Position(speed);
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

// gamemd 0x4E1FE0 GameControlsDialog::Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK GameControlsDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	switch (message) {
	case 0x111: { // WM_COMMAND
		auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
		unsigned const id = static_cast<unsigned>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16) & 0xFFFF;
		// The executable writes the answer through the value unchecked
		// (Run always sets it).
		int * target = answer;
		int ignored = 0;
		if constexpr (Fixes::Enabled) {
			// FIX GameControlsNoValue: the executable writes the answer through a dialog's null value (DWL_USER) and faults; this stores no answer without one.
			if (target == nullptr) {
				target = &ignored;
			}
		}
		int & result = *target;
		if (id == 0x52C) { // the keyboard button
			if (code == 0 && Game::IsActive) { // 0xA8E9A0 compared with 1
				Game::SpecialDialog = 4; // 0xA8EDA0
				result = 1;
			}
		} else if (id == 0x52D) { // the sound button
			if (code == 0 && Game::IsActive) {
				Game::SpecialDialog = 6;
				result = 1;
			}
		} else if (id == 0x686) { // back to the game
			result = 1;
		}
		return 0;
	}

	case 0x114: { // WM_HSCROLL
		if ((wParam & 0xFFFF) != 5) { // TB_THUMBTRACK, the low word
			return 0;
		}
		unsigned const position = static_cast<unsigned>(wParam >> 16) & 0xFFFF;
		auto * const slider = reinterpret_cast<void *>(lParam);
		int label = 0;
		int table = 0;
		if (slider == Platform::Get_Dialog_Item(dialog, 0x529)) {
			if (Library::Points && Library::Performance::Slider()) {
				// LIBRARY Performance: the speed's number ("21 MAX").
				Speed_Label(dialog, static_cast<int>(position));
				return 0;
			}
			label = 0x671;
			table = 0;
		} else if (slider == Platform::Get_Dialog_Item(dialog, 0x52A)) {
			label = 0x672;
			table = 7;
		} else if (slider == Platform::Get_Dialog_Item(dialog, 0x52B)) {
			label = 0x673;
			table = 14;
		} else if (!Game::IsActive && slider == Platform::Get_Dialog_Item(dialog, 0x50F)) {
			label = 0x670;
			table = 17;
		} else {
			return 0;
		}
		// A position past the last table reads beyond the labels (in the
		// executable the label strings' own bytes taken as pointers).
		if constexpr (Fixes::Enabled) {
			// FIX GameControlsLabelBound: the executable reads a label pointer past the last table (the strings after it taken as pointers, e.g. 0x5F545854 for difficulty 3) and hands it to LoadString; C++ cannot reproduce those words (the default reads past this table); this sends nothing.
			if (position >= static_cast<unsigned>(20 - table)) {
				return 0;
			}
		}
		if (void * const text = Platform::Get_Dialog_Item(dialog, label)) {
			char const * const * const labels = SliderLabels; // unchecked: past the last table reads on
			WideChar const * const name = StringTable::LoadString(labels[table + position], nullptr,
				"D:\\ra2mdpost\\GameDlg.CPP", 0x1B2); // 0x822848; 0x734E60
			Platform::Send_Message(text, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
		}
		return 0;
	}

	case 0x497: { // the dialog prepared
		void * const speed = Platform::Get_Dialog_Item(dialog, 0x529);
		// LIBRARY Performance (Udo's Revenge): its slider, 21 speeds, in a
		// campaign too.
		bool const levels = Library::Points && Library::Performance::Slider();
		if (!levels && SessionClass::Instance.GameMode == 0 && !Game::SpeedControl) { // 0xA8B238, 0xA8EDDC
			Platform::Show_Window(speed, 0);
			Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x714), 0);
			Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x671), 0);
		} else if (speed != nullptr) {
			if (levels) {
				Prepare_Slider(speed, 20, Library::Performance::Level() - 1);
				Speed_Label(dialog, Library::Performance::Level() - 1);
			} else {
				Prepare_Slider(speed, 6, 6 - options.GameSpeed); // +0x00
			}
		}
		if (SessionClass::Instance.MultiplayerObserver != 0) { // +0x300, 0xA8B538
			// Quirk kept: the same three hidden twice over.
			Hide_Speed(dialog);
			if (SessionClass::Instance.MultiplayerObserver != 0) {
				Hide_Speed(dialog);
			}
		}
		if (void * const rate = Platform::Get_Dialog_Item(dialog, 0x52A)) {
			Prepare_Slider(rate, 6, 6 - options.ScrollRate); // +0x10
		}
		if (void * const detail = Platform::Get_Dialog_Item(dialog, 0x52B)) {
			Prepare_Slider(detail, 2, options.DetailLevel); // +0x18
		}
		if (void * const lines = Platform::Get_Dialog_Item(dialog, 0x601)) {
			Platform::Send_Message(lines, ButtonSetCheck, options.UnitActionLines ? 1 : 0, 0); // +0x1E
		}
		if (void * const hidden = Platform::Get_Dialog_Item(dialog, 0x604)) {
			Platform::Send_Message(hidden, ButtonSetCheck, options.ShowHidden ? 1 : 0, 0); // +0x1F
		}
		if (void * const tips = Platform::Get_Dialog_Item(dialog, 0x602)) {
			Platform::Send_Message(tips, ButtonSetCheck, options.Tooltips ? 1 : 0, 0); // +0x20
		}
		if (Game::IsActive) {
			if (void * const sound = Platform::Get_Dialog_Item(dialog, 0x52D)) {
				Platform::Enable_Window(sound, Audio::HasDevice() ? 1 : 0); // 0x407000; 0x7E14A0
			}
		} else if (void * const difficulty = Platform::Get_Dialog_Item(dialog, 0x50F)) {
			Prepare_Slider(difficulty, 2, options.Difficulty); // +0x04, 0xA8EB64
		}
		return 0;
	}

	default:
		return 0;
	}
}

// gamemd 0x4E23C0 GameControlsDialog::On_Command(HWND, int, HWND, unsigned) (?)
void GameControlsDialog::On_Command(void * dialog, int id, void * control, unsigned code)
{
	(void)control;
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	int * target = answer;
	int ignored = 0;
	if constexpr (Fixes::Enabled) {
		// FIX GameControlsNoValue: as in Procedure, no answer is stored
		// without a dialog value (the executable writes through null).
		if (target == nullptr) {
			target = &ignored;
		}
	}
	if (id == 0x52C) { // the keyboard button
		if (code == 0 && Game::IsActive) { // 0xA8E9A0 compared with 1
			Game::SpecialDialog = 4; // 0xA8EDA0
			*target = 1;
		}
	} else if (id == 0x52D) { // the sound button
		if (code == 0 && Game::IsActive) {
			Game::SpecialDialog = 6;
			*target = 1;
		}
	} else if (id == 0x686) { // back to the game
		*target = 1;
	}
}
