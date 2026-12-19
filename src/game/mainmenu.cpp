// The main menu (Init.CPP, wave 23a): dialog 0xE2 over the dialog frame,
// with the title animation, the version line, and the four cheats typed
// while it waits.

#include "platform/systemcall.h"
#include "game/init.h"

#include "audio/vocclass.h"
#include "cddrive/cddrivemanagerclass.h"
#include "game/gameoptionsclass.h"
#include "display/displayclass.h"
#include "drawing/videomodeset.h"
#include "game/buildinfo.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "graphics/surface.h"
#include "library/beta2.h"
#include "library/gamma2menu.h"
#include "library/library.h"
#include "platform/datetime.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomstraw.h"
#include "scenario/scenarioclass.h"
#include "shell/gamewindow.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <cctype>
#include <cstdio>
#include <cstring>

bool Game::PengoCheat = false;  // 0xA8ED90
bool & Game::HiResCheat = GameOptionsClass::Instance.AllowHiResModes; // 0xA8EB95, +0x35
char Game::CheatKeys[0x20] = {}; // 0xA8F7B8

Game::CheatData Game::OriginalCheats[4] = {
	{&Game::PengoCheat, "PENGO", " PG", 0},                    // 0x825CC8, 0x825CC4
	{&ScenarioClass::ReadSkirmishRules, "THETEAM", nullptr, 0}, // 0xA8ED91; 0x825CBC
	{&Game::HiResCheat, "HIRES", " RS", 0},                    // 0x825CB4, 0x825CB0
	{&Game::AllowModeToggle, "TOGGLE", nullptr, 1},            // 0xA8ED63; 0x825CA8
};

namespace {

// The cheat keys emptied (the 32 bytes zeroed, rep stos in line).
void Clear_Cheat_Keys()
{
	std::memset(Game::CheatKeys, 0, sizeof Game::CheatKeys);
}

// One key of the menu's wait: a pressed letter or digit other than '~'
// joins the cheat keys (upper case); any other pressed key empties them;
// a released key (0x800) does nothing. A cheat whose word is in the keys
// flips its flag (the first one found), empties the keys, plays the
// rules' OptionsChanged sound and redraws the frame.
void Cheat_Key(unsigned short key)
{
	if ((key & 0x800) != 0) {
		return;
	}
	char const c = static_cast<char>(key);
	// isalnum (0x7C9A31) of the sign-extended byte, in the C locale.
	bool letterOrDigit;
	if constexpr (Fixes::Enabled) {
		// FIX CheatKeyAlnumBound (named in Main_Menu): such a byte is
		// neither.
		letterOrDigit = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
	} else {
		letterOrDigit = std::isalnum(static_cast<int>(c)) != 0;
	}
	if (!letterOrDigit || c == '~') {
		Clear_Cheat_Keys();
		return;
	}
	// (The key as a string goes to Report_Video_Check, 0x4A4AC0, an empty
	// function: dropped.)
	std::size_t length = std::strlen(Game::CheatKeys); // repnz scas in line
	// Quirk kept: a full buffer (31 letters) is emptied only at its first
	// byte, so the old letters after it stay and each further key only
	// replaces that first one.
	if (length >= 0x1F) {
		length = 0;
		Game::CheatKeys[0] = 0;
	}
	Game::CheatKeys[length] = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); // 0x7C97D3
	for (Game::CheatData const & cheat : Game::OriginalCheats) { // 0x825C2C to 0x825C6C
		if (std::strstr(Game::CheatKeys, cheat.TriggerString) == nullptr) { // 0x7CA4B0
			continue;
		}
		*cheat.Destination = !*cheat.Destination;
		Clear_Cheat_Keys();
		VocClass::PlayGlobal(RulesClass::Instance->OptionsChanged, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0, +0x6B4
		Refresh_Dialog_Frame(true); // in line (0x532100)
		return;
	}
}

// The version line's text (swprintf 0x7CA564 of L"%s %s", 0x826960: the
// label, a space, the version) into the procedure's 128 characters,
// unbounded in the executable (FIX MainMenuVersionBound, named in
// MainMenuProc: cut there).
void Join_Version(WideChar (&out)[0x80], WideChar const * label, WideChar const * version)
{
	// FIX MainMenuVersionBound (named in MainMenuProc): the fix cuts at
	// 127 characters.
	std::size_t const limit = Fixes::Enabled ? 0x80 : static_cast<std::size_t>(-1);
	WideChar * const to = out;
	std::size_t at = 0;
	auto const put = [&](WideChar const * text) {
		for (; text != nullptr && *text != 0 && at + 1 < limit; ++text) {
			to[at++] = *text;
		}
	};
	put(label);
	if (at + 1 < limit) {
		to[at++] = u' ';
	}
	put(version);
	to[at] = 0;
}

} // namespace

// gamemd 0x531A00 Game::About_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t Game::About_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	if (message == 0x111) { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		if (id > 0 && id <= 2) {
			*answer = id;
		}
		return 0;
	}
	if (message != 0x497) {
		return 0;
	}
	void * const list = Platform::Get_Dialog_Item(dialog, 0x5B5); // 0x7E14A8
	WideChar const * const title = StringTable::LoadString("TXT_SHORT_TITLE", nullptr, "D:\\ra2mdpost\\Init.CPP",
		0x1630); // 0x734E60; 0x81D57C, 0x825FB8
	Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(title)); // 0x7E14A4
	// The executable's line is 0x100 bytes and its sprintf (0x7C8EF4) is
	// unbounded: a product version text (up to 0x1FF characters) or a
	// build line longer than 255 characters runs past it on the stack.
	// This line holds the longest; FIX AboutDialogLineBound cuts each at
	// 255 characters.
	char line[0x300];
	auto const addLine = [&]() {
		if constexpr (Fixes::Enabled) {
			line[0xFF] = 0;
		}
		Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(line));
	};
	std::sprintf(line, "Version %s", Product_Version_Text()); // 0x826954; 0x74FDC0
	addLine();
	std::sprintf(line, "Internal Version %s", VersionClass::Instance.Version_Name()); // 0x826940; 0xA8ECE0, 0x74FAE0
	addLine();
	char date[0x80];
	date[0] = 0;
	BuildInfo::Date(date, 0x80); // 0x777AC0
	char builder[0x80];
	char number[0x80];
	char const * const builderName = BuildInfo::Builder_Name(builder, 0x80); // 0x777B60
	char const * const numberText = BuildInfo::Number_Text(number, 0x80);    // 0x777B30
	std::sprintf(line, "Release Build: %s by %s - %s", numberText, builderName, date); // 0x826920
	addLine();
	Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(CPUText));     // 0xA8F314
	Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(RAMText));     // 0xA8F4A0
	Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(VRAMText));    // 0xA8F420
	Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(BlitText));    // 0xA8F520
	Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(ProfileText)); // 0xA8F394
	int family = 5;
	bool hasMMX = false;
	Game::IdentifyProcessor(&family, &hasMMX, nullptr, 0); // 0x4E6150
	std::sprintf(line, "MMX %s, Vendor: %s", hasMMX ? "Yes" : "No", "Not available"); // 0x82690C; 0x821F08, 0x821F04, 0x84E865
	addLine();
	Video_Description_Stub(line); // 0x4A3C00
	addLine();
	return 0;
}

// gamemd 0x531C30 Game::About_Dialog() (?)
void Game::About_Dialog()
{
	int answer = 0;
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xD4)),
		&Game::About_Dialog_Proc, 0); // 0x622650
	if (dialog == nullptr) {
		return;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470
	UI::FocusOnWindow(dialog); // 0x622800
	while (answer == 0 && !UI::Updated()) { // 0x623120
		if (DialogFrameDirty) { // 0x8A00A0
			DialogFrameDirty = false;
			Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
			DisplayClass::UpdatePrimarySurface(false, DSurface::Hidden, nullptr); // 0x4F4780; 0x88730C
		}
	}
	UI::EndDialog(dialog); // 0x622720
}

// gamemd 0x531CC0 Game::Main_Menu() (?)
int Game::Main_Menu()
{
	int answer = 0x12;
	CDDriveManagerClass::SetRequiredCD(-1); // 0x4790B0
	if constexpr (Library::Points) {
		// LIBRARY Beta2 UseNewMainMenu (NPatch SE): MainMenu.ini's menu,
		// the chosen item's ID the answer. As this menu ends: the random
		// straw seeded, the focus given back; the dialog frame drawn again
		// for the next screen (the graphic menu leaves the screen black).
		int const chosen = Library::Beta2::Run_Main_Menu();
		if (chosen != -1) {
			DialogFrameDirty = true;
			Platform::SystemTime now;
			Platform::Get_System_Time(&now);
			RandomStraw::CryptRandom.Seed_Byte(static_cast<char>(now.Milliseconds));
			Platform::Set_Focus(Game::hWnd);
			return chosen;
		}
	}
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xE2)),
		&MainMenuProc, 0); // 0x622650; 0x531F60
	if (dialog == nullptr) {
		answer = 7;
	} else {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
		Game::CenterWindowIn(dialog, Game::hWnd); // 0x777080; 0xB73550
		UI::FocusOnWindow(dialog);                // 0x622800
		Platform::Set_Focus(Game::hWnd);          // 0x7E13CC
		void * const title = Platform::Get_Dialog_Item(dialog, 0x71A); // 0x7E14A8
		if (title != nullptr) {
			// The title animation centred on a 800 by 600 area of the
			// render (at 0 for a smaller one): SWP_NOSIZE, SWP_NOZORDER,
			// SWP_NOREDRAW.
			int const width = Drawing::RenderWidth;   // 0x8A00A4
			int const height = Drawing::RenderHeight; // 0x8A00A8
			int const x = width > 800 ? (width - 800) / 2 : 0;
			int const y = height > 600 ? (height - 600) / 2 : 0;
			Platform::Set_Window_Pos(title, nullptr, x, y, -1, -1, 0xD); // 0x7E13F0
			Platform::Send_Message(title, 0x4E3, 1, 0);                  // 0x7E14A4
			char const * const name = width == 640 ? "Ra2ts_s" : "Ra2ts_l"; // 0x825CE8, 0x825CE0
			Platform::Send_Message(title, 0x4E4, 0, reinterpret_cast<std::intptr_t>(name));
		}
		do {
			if (UI::Updated()) { // 0x623120
				answer = 7;
			}
			Refresh_Dialog_Frame(false); // in line (0x532100); 0x8A00A0
			InputManagerClass * const input = InputManagerClass::Instance; // 0x87F770
			bool have = true;
			if constexpr (Fixes::Enabled) {
				// FIX MainMenuInputNull: the executable asks the input
				// manager through the pointer unchecked; this asks nothing
				// without one.
				have = input != nullptr;
			}
			// FIX CheatKeyAlnumBound: for a key byte of 0x80 or more the
			// executable's isalnum indexes the runtime's table with a
			// negative number (its data before the table, garbage C++
			// cannot reproduce); this takes such a byte as neither letter
			// nor digit (in Cheat_Key).
			if (have && input->Check() != 0) { // 0x54F000
				Cheat_Key(input->Get()); // 0x54F050
			}
		} while (answer == 0x12);
		UI::EndDialog(dialog); // 0x622720
		// The menu's end seeds the game's random straw with the low byte
		// of the clock's milliseconds.
		Platform::SystemTime now;
		Platform::Get_System_Time(&now); // 0x7E10D4
		RandomStraw::CryptRandom.Seed_Byte(static_cast<char>(now.Milliseconds)); // 0x661850; 0xA8E7B0
	}
	Platform::Set_Focus(Game::hWnd); // 0x7E13CC; 0xB73550
	return answer;
}

// gamemd 0x531F60 Game::MainMenuProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Game::MainMenuProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [UISettings] SinglePlayerButton= and the others (Ares 0.2): a button disabled,
		// hidden, a message, the credits or the sneak peek.
		if (Library::Gamma2::Menu_Hook(dialog, 0, message, wParam, answer)) {
			return 0;
		}
	}
	if (message == 0x0F) { // WM_PAINT: the title animation asked to draw
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x71A), 0x4F0, 0, 0); // 0x7E14A8, 0x7E14A4
		return 0;
	}
	if (message == 0x497) { // WM_USER + 0x97: the version line
		void * const line = Platform::Get_Dialog_Item(dialog, 0x71D);
		// 0x735120, 0x74FAE0; 0xA8ECE0
		WideChar const * const version = CharToWideRing(VersionClass::Instance.Version_Name());
		WideChar const * const label = StringTable::LoadString("GUI:Version", nullptr,
			"D:\\ra2mdpost\\Init.CPP", 0x1757); // 0x734E60; 0x82696C, 0x825FB8
		// FIX MainMenuVersionBound: the executable's swprintf writes a
		// label and version longer than 127 characters past the 128 on its
		// stack; this cuts them there (in Join_Version).
		WideChar text[0x80] = {};
		Join_Version(text, label, version);
		Platform::Send_Message(line, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int choice = 0;
	switch (wParam & 0xFFFF) {
	case 0x683: choice = 1; break;
	case 0x684: choice = 2; break;
	case 0x578: choice = 3; break;
	case 0x686: choice = 4; break;
	case 0x55C: choice = 5; break;
	case 0x3EE: choice = 6; break;
	default: return 0;
	}
	if constexpr (Fixes::Enabled) {
		// FIX MainMenuAnswerNull: the executable stores through the
		// window's value unchecked; this stores nothing without one.
		if (answer == nullptr) {
			return 0;
		}
	}
	*answer = choice;
	return 0;
}
