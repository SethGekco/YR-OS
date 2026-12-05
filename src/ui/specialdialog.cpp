// The in-game dialogs Game::SpecialDialog opens (ui/specialdialog.h),
// wave 23a, dialog pass.

#include "ui/specialdialog.h"

#include "audio/audiocontroller.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "lobby/modemdialogs.h"
#include "map/mapclass.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/netsharelobby.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/abortdialog.h"
#include "ui/gamecontrolsdialog.h"
#include "ui/gameoptionsdialog.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "wol/setupprocs.h"
#include "wol/waitdialog.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>

bool Game::SpecialDialogsAllowed = true; // 0x822CFC

WideChar const * RestateDialog::Text = nullptr; // 0xB04CA0

bool SoundControlsDialog::Prepared = false; // 0xB0B800

namespace {

// A resource id in BeginDialog's name argument.
char const * Resource(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// The player's house has won, lost or is out.
bool Is_Done(HouseClass const * house)
{
	return house->IsLoser || house->IsWinner || house->IsGameOver; // +0x1F8, +0x1F7, +0x1F6
}

// A Destruct event (EventType 8) of the player's house queued on OutList
// (QueueClass::Add inlined: nothing when it holds 128).
void Queue_Destruct()
{
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::Destruct); // 0xA83D4C, +0x30; 0x4C66C0
	EventClass::OutList.Add(event); // 0xA802C8; the time from timeGetTime (0x7E1530)
}

// The input manager's message pump, unchecked (see FIX
// UIFocusNoInputManager).
void Pump()
{
	if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
}

// The answer loop of the restate and diplomacy dialogs: the answer is the
// dialog's value, the dialog focused, the answer set to 0 and the wait
// round run until it is set (0x423 when the game is over); the dialog
// ended.
void Run_Until_Answer(void * dialog)
{
	int answer;
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
	UI::FocusOnWindow(dialog); // 0x622800
	answer = 0;
	do {
		if (UI::Updated()) { // 0x623120
			answer = 0x423;
			break;
		}
	} while (answer == 0);
	UI::EndDialog(dialog); // 0x622720
}

// The input lock back to the scenario's and the sidebar redrawn, after a
// dialog that locked it.
void Unlock_Input()
{
	Unsorted::UserInputLocked = ScenarioClass::Instance->UserInputLocked; // 0xA8ED9C; 0xA8B230, +0x35A2
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
}

} // namespace

// gamemd 0x48C8B0 Game::ShowSpecialDialog()
void Game::ShowSpecialDialog()
{
	if (SpecialDialog == 0) { // 0xA8EDA0
		return;
	}
	if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
		HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
		if (Is_Done(player)) {
			SpecialDialog = 0;
			return;
		}
		if (!SpecialDialogsAllowed) { // 0x822CFC
			if (!player->Defeated) { // +0x1F5
				SpecialDialog = 0;
				return;
			}
			SpecialDialogsAllowed = true;
		}
	}
	ScenarioClass::PauseGame(); // 0x683EB0
	WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
	// FIX SpecialDialogNoMouse: the executable calls the mouse (slots 5, 10,
	// 4, then 3 and 6) unchecked, through null without one; this skips the
	// mouse steps then.
	if (!Fixes::Enabled || mouse != nullptr) {
		mouse->ReleaseMouse(); // slot 5
		while (mouse->GetRefCount() != 0) { // slot 10
			mouse->ShowCursor(); // slot 4
		}
	}

	bool clear = true;
	bool more = true;
	while (more && SpecialDialog != 0) {
		switch (SpecialDialog) {
		case 1:
			GameOptionsDialog::Run(); // 0x4F10E0
			more = SpecialDialog != 1;
			break;

		case 2:
			if (ObserverMode != 0) { // 0xAC10C8
				EventClass::Queue_Exit(); // 0x6471A0
			} else {
				HouseClass const * const player = HouseClass::CurrentPlayer;
				if (!player->Defeated && !Is_Done(player)) {
					WideChar const * const text =
						StringTable::LoadString("TXT_SURRENDER", nullptr, "D:\\ra2mdpost\\Conquer.CPP", 0x1E7); // 0x81D4E8, 0x81D4F8; 0x734E60
					if (MPLayer::OK_Cancel_Box(text)) { // 0x5C60D0
						Queue_Destruct();
						EventClass::Queue_Exit();
						SpecialDialogsAllowed = false;
					}
				}
			}
			more = false;
			break;

		case 3:
			switch (AbortDialog::Run()) { // 0x4F1840
			case 2:
				EventClass::Queue_Exit();
				break;
			case 3:
				Queue_Destruct();
				SpecialDialogsAllowed = false;
				EventClass::Queue_Exit();
				break;
			case 4:
				Queue_Destruct();
				SpecialDialogsAllowed = false;
				break;
			case 5:
				RestartRequested = true; // 0x8B41C0
				break;
			default:
				break;
			}
			more = false;
			break;

		case 4:
			GameOptionsClass::Instance.Run_Keyboard_Dialog(); // 0x5FBEF0 on 0xA8EB60
			SpecialDialog = 5;
			break;

		case 5: {
			GameControlsDialog controls; // on the stack
			controls.Run(); // 0x4E1D00
			if (SpecialDialog == 5) {
				SpecialDialog = 1;
			}
			break;
		}

		case 6:
			SoundControlsDialog::Run(); // 0x6B6230
			SpecialDialog = 5;
			break;

		case 7:
			ChatDialog::Run(); // 0x77D840
			more = false;
			break;

		case 8:
			DiplomacyDialog::Run(); // 0x6586D0 on 0x87F7E8
			more = SpecialDialog != 8;
			break;

		case 9:
			RestateDialog::Run(ScenarioClass::Instance); // 0x65F520 on 0xA8B230
			more = SpecialDialog != 9;
			break;

		default:
			// FIX SpecialDialogUnknownValue: the executable loops on a
			// value above 9 forever (nothing changes it); this ends the
			// loop, SpecialDialog as it was.
			if constexpr (Fixes::Enabled) {
				more = false;
				clear = false;
			}
			break;
		}
		if (SpecialDialog == 0) {
			clear = false; // left by the dialog: nothing more to clear
		}
	}
	if (clear) {
		SpecialDialog = 0;
	}

	Platform::Update_Window(hWnd); // 0xB73550; 0x7E146C
	if (!Fixes::Enabled || mouse != nullptr) { // (see FIX SpecialDialogNoMouse)
		if (ScenarioClass::Instance->UserInputLocked) { // 0xA8B230, +0x35A2
			mouse->HideCursor(); // slot 3
		}
		mouse->CaptureMouse(); // slot 6
	}
	SessionClass::Instance.Resume(); // 0x69BAB0
	ScenarioClass::ResumeGame();     // 0x683FB0
}

// gamemd 0x65F520 RestateDialog::Run(ScenarioClass const *) (?)
void RestateDialog::Run(ScenarioClass const * scenario)
{
	bool const started = Game::ScenarioStarted; // 0xA8ED5C
	Game::ScenarioStarted = false;
	CCFileClass file; // 0x473A80, on the stack
	CCINIClass ini;   // GenericList 0x52ACE0, IndexClass 0x49EA10, the CCINIClass vtable 0x7E1AF4
	file.Close();     // 0x473CE0
	file.SetFileName("MISSIONMD.INI"); // 0x839710 -> 0x839724; 0x473FC0
	if (file.Exists(false)) { // 0x473C50
		ini.ReadCCFile(&file, false, false); // 0x4741F0
		char const * const section = scenario->FileName; // +0x125C
		char const * const key = "Briefing"; // 0x839714 -> 0x839718, never null
		// The executable asks GetSection when the key pointer is null; the
		// pointer is a constant, so only GetEntry is reached.
		bool const present = ini.GetEntry(section, key) != nullptr; // 0x526B10
		if (present) {
			char label[0x100];
			ini.ReadString(section, key, "", label, sizeof label); // 0x889F64; 0x528A10
			Text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\Restate.cpp", 0x87); // 0x839740; 0x734E60
		} else {
			Text = StringTable::LoadString("Brief:Error", nullptr, "D:\\ra2mdpost\\Restate.cpp", 0x8A); // 0x839734
		}
		void * const dialog = UI::BeginDialog(Resource(0x10C), &Procedure, 0); // 0x622650; 0x65F710
		Unsorted::UserInputLocked = true; // 0xA8ED9C
		Pump();
		if (dialog != nullptr) {
			Run_Until_Answer(dialog);
		}
		Pump();
		Unlock_Input();
	}
	Game::ScenarioStarted = started;
	// The INI's and the file's destructors (0x5256F0; 0x43AE50, 0x431B80).
}

// gamemd 0x65F710 RestateDialog::Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t RestateDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	if (message == 0x111) { // WM_COMMAND
		if (Platform::Get_Dialog_Control_Id(reinterpret_cast<void *>(lParam)) == 0x423 // 0x7E13B4
			&& (static_cast<std::uint32_t>(wParam) >> 16) == 0) {
			auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
			// FIX RestateAnswerNull: the executable stores through the
			// dialog's value unchecked, through null for a dialog without
			// one; this stores nothing then.
			if (!Fixes::Enabled || answer != nullptr) {
				*answer = 0x423;
			}
		}
	} else if (message == 0x497) {
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6E7), 0x4B2, 0,
			reinterpret_cast<std::intptr_t>(Text)); // 0x7E14A8, 0x7E14A4; 0xB04CA0
	}
	return 0;
}

// gamemd 0x6B6230 SoundControlsDialog::Run() (?)
void SoundControlsDialog::Run()
{
	// "SoundControls: GameSpeed = %d, ScrollRate = %d, Detail = %d\n"
	// (0x840030) with the options' +0x00, +0x10 and +0x18 to the compiled-out
	// debug print (0x4068E0), here and at the end.
	int answer = -1;
	Prepared = false; // 0xB0B800
	void * const dialog = UI::BeginDialog(Resource(Game::IsActive ? 0xB8 : 0xD6), &Procedure, 0); // 0xA8E9A0; 0x622650; 0x6B6300
	if (dialog == nullptr) {
		return;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470
	UI::FocusOnWindow(dialog); // 0x622800
	while (answer == -1) {
		if (UI::Updated()) { // 0x623120
			answer = 2;
		}
		if (!Game::IsActive) {
			Refresh_Dialog_Frame(false); // 0x532100
		}
	}
	UI::EndDialog(dialog); // 0x622720
}

namespace {

// The sound controls' messages (Win32 values) and controls.
unsigned const TrackBarGetPos = 0x400;   // TBM_GETPOS
unsigned const TrackBarSetPos = 0x405;   // TBM_SETPOS
unsigned const TrackBarSetRange = 0x406; // TBM_SETRANGE
unsigned const ButtonGetCheck = 0xF0;    // BM_GETCHECK
unsigned const ButtonSetCheck = 0xF1;    // BM_SETCHECK
unsigned const ListResetContent = 0x184; // LB_RESETCONTENT
unsigned const ListSetCurSel = 0x186;    // LB_SETCURSEL
unsigned const ListGetCurSel = 0x188;    // LB_GETCURSEL
unsigned const ListSetTopIndex = 0x197;  // LB_SETTOPINDEX
unsigned const ListGetItemData = 0x199;  // LB_GETITEMDATA
unsigned const ListSetItemData = 0x19A;  // LB_SETITEMDATA
unsigned const ListAddText = 0x4CD;      // the owner-drawn list's add of a wide text

int const MusicSlider = 0x52F;  // MovieVolume, which the options call ScoreVolume
int const ThemeList = 0x530;
int const PlayButton = 0x531;
int const SoundSlider = 0x532;
int const ShuffleBox = 0x533;
int const RepeatBox = 0x534;
int const StopButton = 0x535;
int const VoiceSlider = 0x536;
int const DoneButton = 0x686;

// swprintf (0x7CA564) into a buffer of `capacity` characters.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

} // namespace

// Ledger name FUN_006b6300, a __stdcall DLGPROC reached only through
// Run's BeginDialog. Converted in w26c14 from the disassembly.
// gamemd 0x6B6300 SoundControlsDialog::Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t SoundControlsDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	ThemeClass & theme = ThemeClass::Instance;               // 0xA83D10
	void * const control = reinterpret_cast<void *>(lParam);
	// A slider's position x 0.1 (0x7E3860) stored to a float, both chopped.
	auto const volume = [](std::intptr_t position) {
		return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(static_cast<int>(position)), 0.1));
	};
	// The theme the music player stands at: LastTheme (+0x04), QueuedTheme
	// (+0x08) when that is -1.
	auto const standing = [&theme]() { return theme.LastTheme != -1 ? theme.LastTheme : theme.QueuedTheme; };

	if (message == 0x497) {
		// The dialog prepared. Prepared is cleared from AL, the standard
		// procedure's answer (0).
		Prepared = false; // 0xB0B800
		int const enable = Audio::HasDevice() ? 1 : 0; // 0x407000
		// The three sliders: message 0x4AE, the range 0..10 (redrawn) and
		// the position volume x 10 (0x7E44A8) + 0.5 (0x7E1738), chopped
		// and truncated (_ftol), each enabled only with a sound device.
		struct Slider
		{
			int Id;
			float Volume;
		};
		Slider const sliders[3] = {
			{MusicSlider, options.MovieVolume}, // +0x40, 0xA8EBA0
			{SoundSlider, options.SoundVolume}, // +0x38, 0xA8EB98
			{VoiceSlider, options.VoiceVolume}, // +0x3C, 0xA8EB9C
		};
		for (Slider const & slider : sliders) {
			void * const item = Platform::Get_Dialog_Item(dialog, slider.Id); // 0x7E14A8
			if (item == nullptr) {
				continue;
			}
			Platform::Send_Message(item, 0x4AE, 0, 0); // 0x7E14A4
			Platform::Send_Message(item, TrackBarSetRange, 1, 0xA0000);
			int const position = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(slider.Volume), 10.0),
				0.5)); // 0x7C5F00
			Platform::Send_Message(item, TrackBarSetPos, 1, position);
			Platform::Enable_Window(item, enable); // 0x7E14A0
		}
		// In a game, the two check boxes and the list of themes too.
		if (Game::IsActive) { // 0xA8E9A0
			if (void * const shuffle = Platform::Get_Dialog_Item(dialog, ShuffleBox)) {
				Platform::Send_Message(shuffle, ButtonSetCheck, options.IsScoreShuffle ? 1 : 0, 0); // +0x46
				Platform::Enable_Window(shuffle, enable);
			}
			if (void * const repeat = Platform::Get_Dialog_Item(dialog, RepeatBox)) {
				Platform::Send_Message(repeat, ButtonSetCheck, options.IsScoreRepeat ? 1 : 0, 0); // +0x44
				Platform::Enable_Window(repeat, enable);
			}
			if (void * const list = Platform::Get_Dialog_Item(dialog, ThemeList)) {
				int number = 1;
				std::uintptr_t selected = 0;
				Platform::Send_Message(list, ListResetContent, 0, 0);
				// Every available theme (the count, +0x24, read again each
				// round) as "%02d - %s [%d:%02d]" (0x840070): its number
				// among the available ones from 1, its UIName and its
				// length in minutes and seconds (signed divisions by 60).
				// The number goes up even when the list refuses the line.
				for (int index = 0; index < theme.Themes_Count; ++index) {
					if (!theme.IsAvailable(index)) { // 0x721140
						continue;
					}
					int const length = theme.GetLength(static_cast<unsigned>(index));            // 0x720E50
					WideChar const * const name = theme.GetUIName(static_cast<unsigned>(index)); // 0x7209B0
					// The 200-byte stack buffer; unbounded there, but the
					// longest line (ten digits, a UIName of at most 63
					// characters, nine digits of minutes, "-59") is 93
					// characters with the NUL.
					WideChar text[100];
					Format(text, 100, u"%02d - %s [%d:%02d]", number, name, length / 60, length % 60);
					++number;
					std::intptr_t const position = Platform::Send_Message(list, ListAddText, 0,
						reinterpret_cast<std::intptr_t>(text));
					if (static_cast<int>(position) == -1) {
						continue;
					}
					Platform::Send_Message(list, ListSetItemData, static_cast<std::uintptr_t>(position), index);
					if (standing() == index) {
						selected = static_cast<std::uintptr_t>(position);
					}
				}
				Platform::Send_Message(list, ListSetCurSel, selected, 0);
				Platform::Send_Message(list, ListSetTopIndex, selected, 0);
				Platform::Enable_Window(list, enable);
			}
		}
		Prepared = true;
		return 0;
	}

	if (message == 0x114) { // WM_HSCROLL
		// Nothing until the dialog is prepared. A slider moved sets its
		// volume with the second argument true (the sound and the voice
		// play the beep). The slider is the one GetDlgItem answers, so a
		// scroll bar's own message (lParam null) counts as a missing
		// slider's.
		if (!Prepared) {
			return 0;
		}
		if (control == Platform::Get_Dialog_Item(dialog, MusicSlider)) {
			options.SetScoreVolume(volume(Platform::Send_Message(control, TrackBarGetPos, 0, 0)), true); // 0x5FA4A0
			return 0;
		}
		if (control == Platform::Get_Dialog_Item(dialog, SoundSlider)) {
			options.SetSoundVolume(volume(Platform::Send_Message(control, TrackBarGetPos, 0, 0)), true); // 0x5FA510
			return 0;
		}
		if (control == Platform::Get_Dialog_Item(dialog, VoiceSlider)) {
			options.SetVoiceVolume(volume(Platform::Send_Message(control, TrackBarGetPos, 0, 0)), true); // 0x5FA590
			return 0;
		}
		return 0;
	}

	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	bool const plain = (static_cast<std::uint32_t>(wParam) >> 16) == 0; // the notification 0
	switch (id) {
	case ShuffleBox:
		// Any notification (the code is not read): shuffle as checked; a
		// check clears repeat, box and option.
		options.SetScoreShuffle(Platform::Send_Message(control, ButtonGetCheck, 0, 0) == 1); // 0x5FA440
		if (Platform::Send_Message(control, ButtonGetCheck, 0, 0) == 1) {
			Platform::Send_Dialog_Item_Message(dialog, RepeatBox, ButtonSetCheck, 0, 0); // 0x7E1490
			options.SetScoreRepeat(false); // 0x5FA470
		}
		return 0;

	case RepeatBox:
		// The other way round.
		options.SetScoreRepeat(Platform::Send_Message(control, ButtonGetCheck, 0, 0) == 1);
		if (Platform::Send_Message(control, ButtonGetCheck, 0, 0) == 1) {
			Platform::Send_Dialog_Item_Message(dialog, ShuffleBox, ButtonSetCheck, 0, 0);
			options.SetScoreShuffle(false);
		}
		return 0;

	case PlayButton: {
		// The theme chosen in the list played: InGameMusic set once the
		// list answers a choice, then, unless the player stands at that
		// theme, the music stopped with a fade and the theme queued.
		if (!plain) {
			return 0;
		}
		void * const list = Platform::Get_Dialog_Item(dialog, ThemeList);
		if (list == nullptr) {
			return 0;
		}
		std::intptr_t const chosen = Platform::Send_Message(list, ListGetCurSel, 0, 0);
		if (static_cast<int>(chosen) == -1) {
			return 0;
		}
		int const index = static_cast<int>(Platform::Send_Message(list, ListGetItemData,
			static_cast<std::uintptr_t>(chosen), 0));
		options.InGameMusic = true; // +0x45, 0xA8EBA5
		if (standing() == index) {
			return 0;
		}
		theme.Stop(true);   // 0x720EA0
		theme.Queue(index); // 0x720B20
		return 0;
	}

	case StopButton:
		// The music stopped with a fade, -3 queued, InGameMusic cleared.
		if (!plain) {
			return 0;
		}
		theme.Stop(true);
		theme.Queue(-3);
		options.InGameMusic = false;
		return 0;

	case DoneButton: {
		// The three volumes taken over (nothing played). A music volume of
		// 0 (an fcomp: unordered counts as equal) queues the theme the
		// player stands at and stops the music at once. The answer 1.
		if (!plain) {
			return 0;
		}
		if (void * const music = Platform::Get_Dialog_Item(dialog, MusicSlider)) {
			options.SetScoreVolume(volume(Platform::Send_Message(music, TrackBarGetPos, 0, 0)), false);
			if (!(options.MovieVolume < 0.0f) && !(options.MovieVolume > 0.0f)) { // 0xA8EBA0; 0x7E1748
				theme.Queue(standing());
				theme.Stop(false);
			}
		}
		if (void * const sound = Platform::Get_Dialog_Item(dialog, SoundSlider)) {
			options.SetSoundVolume(volume(Platform::Send_Message(sound, TrackBarGetPos, 0, 0)), false);
		}
		if (void * const voice = Platform::Get_Dialog_Item(dialog, VoiceSlider)) {
			options.SetVoiceVolume(volume(Platform::Send_Message(voice, TrackBarGetPos, 0, 0)), false);
		}
		auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
		// FIX SoundControlsAnswerNull: the executable stores through the
		// dialog's value unchecked, through null for a dialog without
		// one; this stores nothing then.
		if (!Fixes::Enabled || answer != nullptr) {
			*answer = 1;
		}
		return 0;
	}

	default:
		return 0;
	}
}

// gamemd 0x6586D0 DiplomacyDialog::Run() (?)
void DiplomacyDialog::Run()
{
	void * const dialog = UI::BeginDialog(Resource(0x73), &Procedure, 0); // 0x622650; 0x657DA0
	Unsorted::UserInputLocked = true; // 0xA8ED9C
	Pump();
	if (dialog != nullptr) {
		Run_Until_Answer(dialog);
	}
	Pump();
	Unlock_Input();
}

// The diplomacy dialog's procedure (0x657DA0) is not in the ledger:
// pending, without a marker.
std::intptr_t DiplomacyDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x657DA0, dialog, message, wParam, lParam);
}

// gamemd 0x77D840 ChatDialog::Run() (?)
void ChatDialog::Run()
{
	void * const dialog = UI::BeginDialog(Resource(0xCF), &Procedure, 0); // 0x622650; 0x78D120
	Unsorted::UserInputLocked = true; // 0xA8ED9C
	Pump();
	Platform::Show_Window(dialog, 1); // 0x7E1498; SW_SHOWNORMAL
	bool (*const service)() = NetShare::Lobby_Dialog() != nullptr ? &Service : &UI::Updated; // 0x5E26C0; 0x77D820, 0x623120
	WOL::Run_Modal_Dialog(dialog, service, 0, true, true); // 0x7759E0
	Pump();
	Unlock_Input();
}

// Converted without a marker before wave 26; checked against the
// pseudocode and marked in w26b13 (WOL::Find_Page_Service is the same
// function, for the online procedures).
// gamemd 0x77D820 ChatDialog::Service() (?)
bool ChatDialog::Service()
{
	UI::Updated(); // 0x623120, its answer dropped
	if (void * const lobby = NetShare::Lobby_Dialog()) { // 0x5E26C0
		Platform::Invalidate_Rect(lobby, nullptr, 1); // 0x7E149C
	}
	return false;
}

// The chat dialog's procedure (0x78D120, not in the ledger) is the find
// page's, converted in wave 25a: WOL::Find_Page_Proc.
std::intptr_t ChatDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return WOL::Find_Page_Proc(dialog, message, wParam, lParam); // 0x78D120
}
