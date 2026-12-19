#include "platform/systemcall.h"
#include "ui/gameoptionsdialog.h"

#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/loadoptionsclass.h"
#include "ui/specialdialog.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>

namespace {

unsigned const TrackBarSetPos = 0x405;   // TBM_SETPOS
unsigned const TrackBarSetRange = 0x406; // TBM_SETRANGE

// A slider given the range 0 to `top` and the position `position`, both
// redrawn (wParam 1).
void Set_Slider(void * slider, int top, int position)
{
	Platform::Send_Message(slider, TrackBarSetRange, 1, static_cast<std::intptr_t>(top) << 16); // 0x7E14A4
	Platform::Send_Message(slider, TrackBarSetPos, 1, position);
}

unsigned const TrackBarGetPos = 0x400; // TBM_GETPOS

char const * const SourceFile = "D:\\ra2mdpost\\GOptions.CPP"; // 0x8240BC

// The sliders' labels. Speed (0x822730, 7) as the executable keeps it,
// with the scroll rate (0x82274C, 7), detail (0x822768, 3) and difficulty
// (0x822774, 3) tables after it (GameControlsDialog's copy); connection
// (0x823FD4, 4).
char const * const SpeedLabels[20] = {
	"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER", "TXT_FASTEST",
	"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER", "TXT_FASTEST",
	"TXT_LOW", "TXT_MEDIUM", "TXT_HIGH",
	"TXT_EASY", "TXT_NORMAL", "TXT_HARD",
};
char const * const ConnectionLabels[4] = {
	"TXT_WORST_CONNECTION", "TXT_POOR_CONNECTION", "TXT_GOOD_CONNECTION", "TXT_BEST_CONNECTION",
};

// swprintf (0x7CA564) into `out`, at most `capacity` characters with the
// NUL.
int Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	int const written = Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
	return written;
}

// A system-clock timer with `timeLeft` left (0x4F1B00 on a stack timer,
// which the caller then copies whole; its clock word, which the
// constructor does not write, is 0 here).
CDTimerClass Started_Timer(int timeLeft)
{
	CDTimerClass timer{};
	ConstructSystemTimer(timer, timeLeft); // 0x4F1B00
	return timer;
}

// The dialog shown again (ShowWindow 5, 0x7E1498) and painted now
// (UpdateWindow, 0x7E146C) after a load, save or delete dialog.
void Show_Again(void * dialog)
{
	Platform::Show_Window(dialog, 5);
	Platform::Update_Window(dialog);
}

} // namespace

// gamemd 0x4F1720 GameOptionsDialog::Set_Controls(HWND) (?)
void GameOptionsDialog::Set_Controls(void * dialog)
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	int const mode = session.GameMode;
	if (mode == 0 || mode == 5) {
		bool loadable = false;
		{
			LoadOptionsClass options;           // 0x558740, on the stack
			loadable = options.HasLoadableFile(); // 0x559C20
		} // 0x558790
		if (void * const control = Platform::Get_Dialog_Item(dialog, 0x51E)) { // 0x7E14A8
			Platform::Enable_Window(control, loadable ? 1 : 0); // 0x7E14A0
		}
		if (void * const control = Platform::Get_Dialog_Item(dialog, 0x520)) {
			Platform::Enable_Window(control, loadable ? 1 : 0);
		}
		return;
	}
	if (mode != 4 || session.MultiplayerObserver != 0) { // +0x300, 0xA8B538
		return;
	}
	if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x3EF)) {
		Set_Slider(slider, 3, 3 - Game::Network::LatencyFudge); // 0xA8DB9C
	}
	if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x529)) {
		Set_Slider(slider, 6, 6 - GameOptionsClass::Instance.GameSpeed); // 0xA8EB60
	}
}

// gamemd 0x4F10E0 GameOptionsDialog::Run() (?)
void GameOptionsDialog::Run()
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	int answer = 0;
	unsigned resource = 0xBBA;
	if (session.GameMode == 0 || session.GameMode == 5) {
		resource = 0xB5;
	} else if (session.GameMode == 4) {
		resource = session.MultiplayerObserver != 0 ? 0xBBAu : 0xFFu; // +0x300, 0xA8B538
	}
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(resource)),
		&Procedure, 0); // 0x622650; the procedure 0x4F11B0
	if (dialog != nullptr) {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
		UI::FocusOnWindow(dialog); // 0x622800
		while (answer == 0) {
			if (UI::Updated()) { // 0x623120
				answer = 1;
			}
		}
		UI::EndDialog(dialog); // 0x622720
	}
	if (answer == 0x3EC) {
		RestateDialog::Run(ScenarioClass::Instance); // 0xA8B230; 0x65F520
	}
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
}

// gamemd 0x4F11B0 GameOptionsDialog::Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK GameOptionsDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	unsigned const word = static_cast<unsigned>(wParam); // a 32-bit WPARAM
	if (message == 0x497) {
		Set_Controls(dialog); // 0x4F1720
		return 0;
	}
	if (message == 0x114) { // WM_HSCROLL
		if ((word & 0xFFFF) != 5) { // TB_THUMBTRACK
			return 0;
		}
		unsigned const position = word >> 16;
		void * const bar = reinterpret_cast<void *>(lParam);
		bool const speed = bar == Platform::Get_Dialog_Item(dialog, 0x529); // 0x7E14A8
		if (!speed && bar != Platform::Get_Dialog_Item(dialog, 0x3EF)) {
			return 0;
		}
		// The label is read before its control is looked for. Modelling:
		// past the speed labels the executable reads on through the three
		// tables after them (as GameControlsDialog's), past the four
		// connection labels it takes the bytes of the strings after them
		// for an address; nothing is shown here past what is modelled.
		bool inside = speed ? position < 20 : position < 4;
		if constexpr (Fixes::Enabled) {
			// FIX OptionsSliderLabelBound: a thumb position past its slider's labels (7 speeds, 4 connections) reads past the table (the next tables' labels, or string bytes taken for an address); this shows nothing for it.
			inside = speed ? position < 7 : position < 4;
		}
		if (!inside) {
			return 0;
		}
		char const * const label = speed ? SpeedLabels[position] : ConnectionLabels[position]; // 0x822730, 0x823FD4
		void * const text = Platform::Get_Dialog_Item(dialog, speed ? 0x671 : 0x672);
		if (text == nullptr) {
			return 0;
		}
		WideChar const * const shown = StringTable::LoadString(label, nullptr, SourceFile, 0xC4); // 0x734E60
		Platform::Send_Message(text, 0x4B2, 0, reinterpret_cast<std::intptr_t>(shown)); // 0x7E14A4
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	unsigned const code = word >> 16;
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	auto const reply = [answer](int value) {
		bool store = true; // the executable stores through the value unchecked
		if constexpr (Fixes::Enabled) {
			// FIX OptionsDialogNoValue: the executable stores the answer through a dialog's null value (DWL_USER) and faults; this stores nothing without one.
			store = answer != nullptr;
		}
		if (store) {
			*answer = value;
		}
	};
	// The two change timers (guard bits 0 and 1 of 0xA8EDF8), made on the
	// first command: the speed one started on the system clock with no
	// time left, its clock word not written (0x6C8C40 in line); the
	// latency one by the timer constructor (0x4F1B00) with 0 left.
	// gamemd 0x4F1710 GameOptionsDialog::Procedure speed timer exit routine (?)
	static CDTimerClass speedTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xA8EE30
	// gamemd 0x4F1700 GameOptionsDialog::Procedure latency timer exit routine (?)
	static CDTimerClass latencyTimer = Started_Timer(0); // 0xA8EE40
	if (code != 0) {
		return 0;
	}
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	switch (word & 0xFFFF) {
	case 0x3EC: // restate the mission
		reply(0x3EC);
		return 0;
	case 0x51E: { // load
		Platform::Show_Window(dialog, 0); // 0x7E1498
		bool loaded = false;
		{
			LoadOptionsClass options; // 0x558740, on the stack
			loaded = options.LoadDialog(); // 0x5587F0
		} // 0x558790
		if (loaded) {
			reply(0x51E);
			return 0;
		}
		Show_Again(dialog);
		return 0;
	}
	case 0x51F: { // save
		int const mode = session.GameMode;
		if (mode != 0 && mode != 5) {
			EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::SaveGame); // 0xA83D4C, +0x30; 0x4C66C0
			EventClass::OutList.Add(event); // 0xA802C8; 0x4F1AA0
			reply(0x51F);
			return 0;
		}
		Platform::Show_Window(dialog, 0);
		ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
		WideChar description[0x200] = {}; // on the stack
		Format(description, 0x200, u"%s", mode == 0 ? scenario->UINameLoaded : scenario->Name); // 0x7CA564; +0x13DA, +0x1360
		{
			LoadOptionsClass options;
			options.SaveDialog(description); // 0x558810
		}
		Set_Controls(dialog);
		Show_Again(dialog);
		return 0;
	}
	case 0x520: { // delete
		Platform::Show_Window(dialog, 0);
		{
			LoadOptionsClass options;
			options.DeleteDialog(); // 0x558840
		}
		Set_Controls(dialog);
		Show_Again(dialog);
		return 0;
	}
	case 0x521: // abort the mission
		Game::SpecialDialog = 5; // 0xA8EDA0
		reply(1);
		return 0;
	case 0x522: // leave the game
		Game::SpecialDialog = session.GameMode == 4 && WOL::Tournament != 0 ? 2 : 3; // 0xB779C4
		reply(2);
		return 0;
	case 0x675:
	case 0x686: // back to the game
		if (session.GameMode == 4 && session.MultiplayerObserver == 0) { // +0x300, 0xA8B538
			if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x3EF)) {
				int const fudge = 3 - static_cast<int>(Platform::Send_Message(slider, TrackBarGetPos, 0, 0));
				if (fudge != Game::Network::LatencyFudge) { // 0xA8DB9C
					if (latencyTimer.GetSystemTimeLeft() == 0) { // 0x4F1B20
						latencyTimer = Started_Timer(900); // its clock word copied too
						EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::LatencyFudge,
							fudge); // 0x4C6720
						EventClass::OutList.Add(event);
					}
					// The debug log lines (0x4068E0: "LATENCYFUDGE event
					// created - %d", "Ignoring latency change to avoid
					// cheating") are compiled out.
				}
			}
			if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x529)) {
				int const speed = 6 - static_cast<int>(Platform::Send_Message(slider, TrackBarGetPos, 0, 0));
				if (GameOptionsClass::Instance.GameSpeed != speed) { // 0xA8EB60
					if (speedTimer.GetSystemTimeLeft() == 0) {
						speedTimer = Started_Timer(900);
						EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::GameSpeed, speed);
						EventClass::OutList.Add(event);
					}
					// ("Ignoring speed change to avoid cheating", compiled
					// out.)
				}
			}
		}
		reply(1);
		return 0;
	default:
		return 0;
	}
}
