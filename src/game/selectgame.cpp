// The game's choice in the menus and its start (wave 23a, foundation):
// Game::Select_Game, from the executable's Init.CPP. See game/init.h.
#include "platform/systemcall.h"
#include "game/init.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "campaign/campaignclass.h"
#include "cddrive/cd.h"
#include "convert/bytepalette.h"
#include "convert/palettefade.h"
#include "display/displayclass.h"
#include "ego/credits.h"
#include "evade/evadeclass.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/gameclear.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "library/gamma10.h"
#include "library/gamma2campaign.h"
#include "library/gamma2menu.h"
#include "library/gamma7.h"
#include "lobby/lobbymain.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "movie/movie.h"
#include "pending/seams_foundation.h"
#include "planning/planningtokenclass.h"
#include "platform/dialogcontrol.h"
#include "platform/mouse.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "shell/gamewindow.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/loadoptionsclass.h"
#include "ui/ownerdraw.h"
#include "ui/netshare.h"
#include "ui/skirmishdialog.h"
#include "ui/titlepicture.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "ui/wwmouseclass.h"
#include "winsock/ipxinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/options.h"
#include "library/alpha5.h"
#include "library/delta6.h"
#include "library/library.h"

#include <cstdint>
#include <new>

// The recordings carry the options as their 0xB8 bytes.
static_assert(sizeof(GameOptionsClass) == 0xB8, "GameOptionsClass is 0xB8 bytes");

namespace Game {

int Unknown_A8EC90 = 0;                     // 0xA8EC90
AudioController CampaignMenuSound;          // 0xA8F300
unsigned long long CampaignMenuSoundTime = 0; // 0xA8F7A0
int CampaignMenuHover = 0;                  // 0xA8F7A8
int CampaignMenuSoundIndex = -1;            // 0x825C20
int CampaignMenuSovietSound = -1;           // 0x825C74
int CampaignMenuAlliedSound = -1;           // 0x825C78
int CampaignMenuBootCampSound = -1;         // 0x825C7C
char const * CampaignMenuCampaigns[3] = {"all1", "sov1", "tut1"}; // 0x825C68: 0x825CA0, 0x825C98, 0x825C90
bool CampaignMenuShowsList = false;         // 0xA8F7AD
void * CampaignMenuPressed = nullptr;       // 0xA8F7B0
int Unknown_825C84 = -1;                    // 0x825C84

int MovieListSelection = -1;                 // 0x825C80

// The menus' procedures (not in the ledger: no markers). The single
// player menu, the extras menu and the movie list were converted in wave
// 23b (middle range); the campaign menu (below Load_Recording_Values's
// helpers) in wave 24a.

// The single player menu (a __stdcall DLGPROC, dialog 0x100).
// gamemd 0x52D640 Game::Single_Player_Menu_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Single_Player_Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	// The answer is read for every message; it is not checked for null.
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [UISettings] CampaignButton=, SkirmishButton= (Ares 0.2): a button disabled,
		// hidden, a message, the credits or the sneak peek.
		if (Library::Gamma2::Menu_Hook(dialog, 1, message, wParam, answer)) {
			return 0;
		}
	}
	if (message == 0xF) { // WM_PAINT: the title picture redrawn
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x71A), 0x4F0, 0, 0); // GetDlgItem 0x7E14A8, SendMessageA 0x7E14A4
		return 0;
	}
	if (message == 0x111) { // WM_COMMAND, any notification
		switch (wParam & 0xFFFF) {
		case 0x686: *answer = 0x12; break; // back
		case 0x579: *answer = 0xB; break;  // skirmish
		case 0x688: *answer = 8; break;    // a new campaign
		case 0x689: *answer = 9; break;    // load
		case 0x68A: *answer = 0xA; break;
		default: break;
		}
		return 0;
	}
	if (message == 0x497) { // the dialog's start: load only with a game to load
		if (void * const load = Platform::Get_Dialog_Item(dialog, 0x689)) {
			bool found = false;
			{
				LoadOptionsClass options;            // 0x558740, on the stack
				found = options.HasLoadableFile();   // 0x559C20
			}                                        // 0x558790
			Platform::Enable_Window(load, found ? 1 : 0); // EnableWindow 0x7E14A0
		}
	}
	return 0;
}

// The extras menu (a __stdcall DLGPROC, dialog 0x101).
// gamemd 0x52D790 Game::Extras_Menu_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Extras_Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // not checked for null
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [UISettings] SneakPeeksButton=, PlayMoviesButton=, ViewCreditsButton= (Ares 0.2): a button disabled,
		// hidden, a message, the credits or the sneak peek.
		if (Library::Gamma2::Menu_Hook(dialog, 2, message, wParam, answer)) {
			return 0;
		}
	}
	if (message == 0xF) {
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x71A), 0x4F0, 0, 0);
		return 0;
	}
	if (message == 0x111) {
		// A jump table over 0x686 to 0x68F (0x52D848, its index bytes at
		// 0x52D85C); 0x687 to 0x68C and the rest do nothing.
		switch (wParam & 0xFFFF) {
		case 0x686: *answer = 0x12; break; // back
		case 0x68D: *answer = 0xD; break;  // the intro movie
		case 0x68E: *answer = 0xE; break;  // the movies
		case 0x68F: *answer = 0xF; break;  // the credits
		default: break;
		}
	}
	return 0;
}

// The movie list (a __stdcall DLGPROC, dialog 0x129).
// gamemd 0x52D870 Game::Movie_List_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Movie_List_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	bool choose = false;
	// The list is asked for before the common handling.
	void * const list = Platform::Get_Dialog_Item(dialog, 0x744); // GetDlgItem 0x7E14A8
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	if (message == 0x111) { // WM_COMMAND
		unsigned const id = wParam & 0xFFFF;
		if (id == 0x686) { // back
			if (answer != nullptr) {
				*answer = -1;
			}
		} else if (id == 0x744) { // the list, notification 0 only
			if ((wParam >> 16) == 0) {
				choose = true;
			}
		} else if (id == 0x745) { // play
			choose = true;
		}
	} else if (message == 0x497) { // the dialog's start
		if (list == nullptr) {
			// No list: back at once.
			if (answer != nullptr) {
				*answer = -1;
			}
			return 0;
		}
		GameOptionsClass::Instance.Fill_Movie_List(list); // 0x5FC000 on 0xA8EB60
		// The last entry chosen selected again, else the first.
		if (Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(MovieListSelection), 0) == -1) { // LB_SETCURSEL
			Platform::Send_Message(list, 0x186, 0, 0);
		}
	}
	if (list != nullptr && choose) {
		std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
		MovieListSelection = static_cast<int>(selected); // kept even when it is -1
		if (selected != -1) {
			std::intptr_t const data = Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(selected), 0); // LB_GETITEMDATA
			if (data != 0 && answer != nullptr) {
				*answer = static_cast<int>(data); // the movie table entry's address, as the executable keeps it
			}
		}
	}
	return 0;
}

// gamemd 0x5318C0 Game::Save_Recording_Values(CCFileClass &) (?)
bool Save_Recording_Values(CCFileClass & file)
{
	Debug::Log("Saving recording values for scenario : %s\n", ScenarioClass::Instance->FileName); // 0x8262A0; 0xA8B230 +0x125C
	ScenarioClass * const scenario = ScenarioClass::Instance; // read for each
	file.WriteBytes(&Unsorted::TechLevel, 4);                 // slot 12; 0x822CF4
	file.WriteBytes(&Unsorted::Seed, 4);                      // 0xA8ED94
	file.WriteBytes(&scenario->TechLevel, 4);                 // +0x1254
	file.WriteBytes(scenario->FileName, 0x104);               // +0x125C
	file.WriteBytes(&Unknown_A8EC90, 4);                      // 0xA8EC90
	file.WriteBytes(&EventClass::SpecialFlags, 4);            // 0xA8E960
	file.WriteBytes(&GameOptionsClass::Instance, 0xB8);       // 0xA8EB60
	return true;
}

// gamemd 0x531960 Game::Load_Recording_Values(CCFileClass &) (?)
bool Load_Recording_Values(CCFileClass & file)
{
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230, read for each
	file.ReadBytes(&Unsorted::TechLevel, 4);                  // slot 9; 0x822CF4
	file.ReadBytes(&Unsorted::Seed, 4);                       // 0xA8ED94
	file.ReadBytes(&scenario->TechLevel, 4);                  // +0x1254
	file.ReadBytes(scenario->FileName, 0x104);                // +0x125C
	file.ReadBytes(&Unknown_A8EC90, 4);                       // 0xA8EC90
	file.ReadBytes(&EventClass::SpecialFlags, 4);             // 0xA8E960
	file.ReadBytes(&GameOptionsClass::Instance, 0xB8);        // 0xA8EB60
	Debug::Log("Loaded recording values for scenario : %s\n", scenario->FileName); // 0x82637C
	return true;
}

} // namespace Game

namespace {

char const InitFile[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

// A dialog template named by its number (MAKEINTRESOURCE).
char const * Template(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// The intro theme played (ThemeClass::Play of FindIndex("INTRO")).
void Play_Intro_Theme()
{
	ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
	theme.Play(theme.FindIndex("INTRO")); // 0x720BB0, 0x721210; 0x8263A8
}

// The network interface deleted (its slot 0 with 1) and forgotten.
void Delete_Network_Interface()
{
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance;
	}
	WinsockInterfaceClass::Instance = nullptr;
}

// The typed cheats forgotten: every one but the fourth (its unknown2's
// low byte set) has its flag cleared.
void Reset_Cheats()
{
	for (Game::CheatData const & cheat : Game::OriginalCheats) { // 0x825C28 .. 0x825C68
		if (static_cast<unsigned char>(cheat.unknown2) == 0) { // +0x0C, a byte test
			*cheat.Destination = false;
		}
	}
}

// Every house type's rules read again (the count read each round).
void Read_House_Rules()
{
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) { // 0xA83CA8
		HouseTypeClass::Array.Items[i]->LoadFromINI(CCINIClass::INI_Rules); // 0xA83C9C; slot 25; 0x887048
	}
}

// The values a recording carries, in their order: read (slot 9) or written
// (slot 12) through the session's RecordFile.
void Read_Recording_Values(CCFileClass & file)
{
	Game::Load_Recording_Values(file); // the same steps inline (0x531960)
	ThemeClass::Instance.Stop(true); // 0x720EA0
}

void Write_Recording_Values(CCFileClass & file)
{
	ScenarioClass * const scenario = ScenarioClass::Instance;
	Debug::Log("Saving recording values for scenario : %s\n", scenario->FileName); // 0x8262A0
	file.WriteBytes(&Unsorted::TechLevel, 4);
	file.WriteBytes(&Unsorted::Seed, 4);
	file.WriteBytes(&scenario->TechLevel, 4);
	file.WriteBytes(scenario->FileName, 0x104);
	file.WriteBytes(&Game::Unknown_A8EC90, 4);
	file.WriteBytes(&EventClass::SpecialFlags, 4);
	file.WriteBytes(&GameOptionsClass::Instance, 0xB8);
}

// The movie the movie list's answer names. The list's item data is the
// address of an entry of the three movie tables (GameOptionsClass::
// Fill_Movie_List), which the procedure writes into the 32-bit answer word
// and the executable reads through. Here the word is matched against the
// low 32 bits of each entry's address, which is the same thing in a 32-bit
// build and finds the entry in a wider one. Modelling: a word that is
// none of them (nothing the list holds can give one; a wider build cannot
// read through a bare 32-bit word) answers null.
MovieUnlockableInfo const * Movie_Of_Answer(int answer)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): an entry of moviemd.ini's list.
		if (MovieUnlockableInfo const * const listed = Library::Gamma10::Listed_Movie(answer)) {
			return listed;
		}
	}
	auto const word = static_cast<std::uint32_t>(answer);
	auto const matches = [word](MovieUnlockableInfo const & movie) {
		return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&movie)) == word;
	};
	for (MovieUnlockableInfo const & movie : MovieUnlockableInfo::Common) { // 0x832C20
		if (matches(movie)) {
			return &movie;
		}
	}
	for (MovieUnlockableInfo const & movie : MovieUnlockableInfo::Allied) { // 0x832C30
		if (matches(movie)) {
			return &movie;
		}
	}
	for (MovieUnlockableInfo const & movie : MovieUnlockableInfo::Soviet) { // 0x832CA0
		if (matches(movie)) {
			return &movie;
		}
	}
	return nullptr;
}

// The response time plus two, at least `floor` (the time asked twice when
// it is the larger, as the executable does; unsigned).
int Response_Time_At_Least(unsigned floor)
{
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	if (ipx.Global_Response_Time() + 2 < floor) { // 0x5424C0
		return static_cast<int>(floor);
	}
	return static_cast<int>(ipx.Global_Response_Time() + 2);
}

// The mouse asked to hide or show the cursor (slots 3 and 4), through
// the pointer unchecked (FIX SelectGameMouseNull, named in Select_Game:
// nothing asked without a mouse).
void Hide_Mouse()
{
	if constexpr (Fixes::Enabled) {
		if (WWMouseClass::Instance == nullptr) { // FIX SelectGameMouseNull (named in Select_Game)
			return;
		}
	}
	WWMouseClass::Instance->HideCursor(); // 0x887640
}

void Show_Mouse()
{
	if constexpr (Fixes::Enabled) {
		if (WWMouseClass::Instance == nullptr) { // FIX SelectGameMouseNull (named in Select_Game)
			return;
		}
	}
	WWMouseClass::Instance->ShowCursor();
}

// The hidden surface cleared (slot 6, colour 0) and shown with the mouse
// captured.
void Clear_Screen()
{
	DSurface::Hidden->Fill(0); // 0x88730C
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
}

// What a round of the menus leads to: another round (the code at
// 0x52E446: a round again while the loop flag holds, else the start), the
// start with the internet player away first (0x52E5E3), the start at once
// (0x52E60E, a campaign) or the end of the game (false answered).
enum class Next
{
	Again,
	Start,
	StartNow,
	Quit,
};

// The campaign menu's controls and the owner-drawn buttons' messages.
int const CampaignList = 0x455;        // the campaign list (shown only with CampaignMenuShowsList)
int const CampaignOk = 0x40E;          // OK
int const CampaignBack = 0x686;        // back
int const DifficultySlider = 0x50F;    // the difficulty slider
int const DifficultyLabel = 0x670;     // its label
int const AlliedButton = 0x6EA;
int const BootCampButton = 0x6EB;
int const SovietButton = 0x6EC;
unsigned const ButtonLit = 0x4D3;      // a button lit (the mouse over it)
unsigned const ButtonUnlit = 0x4D4;    // its light out
unsigned const ButtonReset = 0x4D5;    // sent before either when the hover moves
unsigned const TrackBarGetPos = 0x400; // TBM_GETPOS

// The difficulty slider's labels (0x822774: 0x822798, 0x82278C, 0x822780).
// The thumb's position is not checked: the slider's range is 0..2 (set at
// the menu's start); one past the table would read the labels' own text
// as a pointer in the executable too.
char const * const DifficultyLabels[3] = {"TXT_EASY", "TXT_NORMAL", "TXT_HARD"};

// Whether `id` is one of the three campaign buttons.
bool Is_Campaign_Button(int id)
{
	bool own = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (0.2): the fourth campaign button too.
		own = Library::Gamma2::Campaign_Button_Slot(id) >= 0;
	}
	return own || id == AlliedButton || id == SovietButton || id == BootCampButton;
}

// The control of `dialog` under the mouse message's point: the low and
// high words of `lParam` (unsigned), the dialog's corner on the screen
// (GetWindowRect) taken off, then ChildWindowFromPointEx skipping hidden
// controls (CWP_SKIPINVISIBLE). Quirk kept: the window's corner is taken
// off for WM_LBUTTONDOWN and WM_LBUTTONUP too, whose points are already in
// the client area. Modelling: the rectangle is zero when GetWindowRect
// fails (the executable reads the stack it did not write).
void * Control_At(void * dialog, std::intptr_t lParam)
{
	auto const packed = static_cast<std::uint32_t>(lParam);
	LTRBStruct rect{}; // esp+0x10
	Platform::Get_Window_Rect(dialog, &rect); // 0x7E13BC
	Point2D const point{static_cast<int>(packed & 0xFFFF) - rect.Left, static_cast<int>(packed >> 16) - rect.Top};
	return Platform::Child_Window_From_Point(dialog, point, 1); // 0x7E13B8
}

// The hovered button's light put out: 0x4D5, then 0x4D4 (CampaignMenuHover
// read for each; not checked for 0).
void Put_Out_Hover(void * dialog)
{
	Platform::Send_Dialog_Item_Message(dialog, Game::CampaignMenuHover, ButtonReset, 0, 0); // 0x7E1490
	Platform::Send_Dialog_Item_Message(dialog, Game::CampaignMenuHover, ButtonUnlit, 0, 0);
}

// Campaign::Difficulty read from the slider (TBM_GETPOS), when there is one.
void Read_Difficulty(void * dialog)
{
	if (void * const slider = Platform::Get_Dialog_Item(dialog, DifficultySlider)) { // 0x7E14A8
		Campaign::Difficulty = static_cast<int>(Platform::Send_Message(slider, TrackBarGetPos, 0, 0)); // 0xA8EB64
	}
}

// The text of string table label `label` sent to `control` (0x4B2), from
// Init.CPP at `line`.
void Set_Label(void * control, char const * label, int line)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, InitFile, line); // 0x734E60
	Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
}

// The menu's start (0x497).
void Campaign_Menu_Start(void * dialog)
{
	Game::CampaignMenuSovietSound = VocClass::FindIndex("SovietCampaignSelect");     // 0x826408; 0x7514D0
	Game::CampaignMenuAlliedSound = VocClass::FindIndex("AlliedCampaignSelect");     // 0x8263F0
	Game::CampaignMenuBootCampSound = VocClass::FindIndex("BootCampSelect");         // 0x8263E0
	void * const list = Platform::Get_Dialog_Item(dialog, CampaignList);
	bool listed = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 CampaignList= (0.2): the battles put into the
		// list (not the debug ones without ShowDebugCampaigns=).
		listed = Library::Gamma2::Campaign_List_Start(dialog);
	}
	if (listed) {
	} else if (Game::CampaignMenuShowsList) {
		if (list != nullptr) {
			// The count read each round; each campaign's Description (+0x2A0).
			for (int i = 0; i < CampaignClass::Array.Count; ++i) { // 0xA83D08
				Platform::Send_Message(list, 0x4CD, 0,
					reinterpret_cast<std::intptr_t>(CampaignClass::Array.Items[i]->Description)); // 0xA83CFC
			}
			Platform::Send_Message(list, 0x186, 0, 0); // LB_SETCURSEL
		}
	} else {
		// The list hidden (asked even when there is none), OK hidden and
		// disabled.
		Platform::Show_Window(list, 0); // ShowWindow 0x7E1498, SW_HIDE
		void * const ok = Platform::Get_Dialog_Item(dialog, CampaignOk);
		Platform::Show_Window(ok, 0);
		Platform::Enable_Window(ok, 0); // 0x7E14A0
	}
	if (void * const allied = Platform::Get_Dialog_Item(dialog, 0x7A7)) {
		Set_Label(allied, "STT:AlliedCampaignIcon", 0x4A6); // 0x8263C8
	}
	if (void * const soviet = Platform::Get_Dialog_Item(dialog, 0x7A8)) {
		Set_Label(soviet, "STT:SovietCampaignIcon", 0x4AB); // 0x8263B0
	}
	if (void * const slider = Platform::Get_Dialog_Item(dialog, DifficultySlider)) {
		// Posted (PostMessageA 0x7E14AC): 0x4AC, TBM_SETRANGE 0..2 (redrawn),
		// TBM_SETPOS the difficulty (redrawn).
		Platform::Post_Message(slider, 0x4AC, 0, 0);
		Platform::Post_Message(slider, 0x406, 1, 0x20000);
		Platform::Post_Message(slider, 0x405, 1, Campaign::Difficulty);
	}
	for (int const button : {AlliedButton, SovietButton, BootCampButton}) {
		Platform::Send_Dialog_Item_Message(dialog, button, ButtonReset, 0, 0); // 0x7E1490
		Platform::Send_Dialog_Item_Message(dialog, button, ButtonUnlit, 0, 0);
	}
	// The allied and soviet buttons (not the boot camp's) posted 0x4D7
	// with the dialog.
	if (void * const allied = Platform::Get_Dialog_Item(dialog, AlliedButton)) {
		Platform::Post_Message(allied, 0x4D7, 0, reinterpret_cast<std::intptr_t>(dialog));
	}
	if (void * const soviet = Platform::Get_Dialog_Item(dialog, SovietButton)) {
		Platform::Post_Message(soviet, 0x4D7, 0, reinterpret_cast<std::intptr_t>(dialog));
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (0.2): the buttons' sublines, the added buttons
		// started, the list's summary.
		Library::Gamma2::Campaign_Menu_Started(dialog);
	}
}

// The hover follows the mouse (WM_NCHITTEST).
void Campaign_Menu_Hit_Test(void * dialog, std::intptr_t lParam)
{
	if (Game::CampaignMenuPressed != nullptr) { // 0xA8F7B0
		return;
	}
	void * const control = Control_At(dialog, lParam);
	if (control == nullptr) {
		// Quirk kept: the light goes out but the button stays hovered.
		if (Game::CampaignMenuHover != 0) { // 0xA8F7A8
			Put_Out_Hover(dialog);
		}
		return;
	}
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	if (Game::CampaignMenuHover != id) {
		// The light out (sent to id 0 when nothing was hovered), the sound
		// forgotten, its clock half a second on, nothing hovered.
		Put_Out_Hover(dialog);
		unsigned long long const now = Game::AudioGetTime(); // 0x4093B0
		Game::CampaignMenuSoundIndex = -1;            // 0x825C20
		Game::CampaignMenuSoundTime = now + 500;      // 0xA8F7A0
		Game::CampaignMenuHover = 0;
	}
	int const hover = Game::CampaignMenuHover;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (0.2): each button's battle's HoverSound=, the
		// fourth button too.
		int sound = -1;
		if (Library::Gamma2::Campaign_Button_Sound(id, &sound)) {
			if (hover != id) {
				Game::CampaignMenuSoundIndex = sound;
				Platform::Send_Dialog_Item_Message(dialog, id, ButtonLit, 0, 0);
				Game::CampaignMenuHover = id;
			}
			return;
		}
	}
	if (id == AlliedButton) {
		if (hover == id) {
			return;
		}
		Game::CampaignMenuSoundIndex = Game::CampaignMenuAlliedSound; // 0x825C78
		Platform::Send_Dialog_Item_Message(dialog, id, ButtonLit, 0, 0);
		Game::CampaignMenuHover = id;
	} else if (id == SovietButton) {
		if (hover == id) {
			return;
		}
		Game::CampaignMenuSoundIndex = Game::CampaignMenuSovietSound; // 0x825C74
		Platform::Send_Dialog_Item_Message(dialog, id, ButtonLit, 0, 0);
		Game::CampaignMenuHover = id;
	} else if (id == BootCampButton) {
		// Quirk kept: lit again on every hit-test while hovered (only the
		// sound is not asked for again).
		if (hover != id) {
			Game::CampaignMenuSoundIndex = Game::CampaignMenuBootCampSound; // 0x825C7C
		}
		Platform::Send_Dialog_Item_Message(dialog, BootCampButton, ButtonLit, 0, 0);
		Game::CampaignMenuHover = BootCampButton;
	}
}

// The mouse goes up (WM_LBUTTONUP).
void Campaign_Menu_Release(void * dialog, std::intptr_t lParam)
{
	void * const control = Control_At(dialog, lParam);
	if (control == nullptr) {
		if (Game::CampaignMenuHover != 0) {
			Put_Out_Hover(dialog);
			Game::CampaignMenuHover = 0;
		}
	} else {
		int const id = Platform::Get_Dialog_Control_Id(control);
		if (control == Game::CampaignMenuPressed) {
			// Released over the button it went down on: its campaign.
			auto * const choice = reinterpret_cast<Game::CampaignChoice *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
			if (choice != nullptr) {
				char const * campaign = nullptr;
				if (id == AlliedButton) {
					campaign = Game::CampaignMenuCampaigns[0]; // 0x825C68
				} else if (id == SovietButton) {
					campaign = Game::CampaignMenuCampaigns[1]; // 0x825C6C
				} else if (id == BootCampButton) {
					campaign = Game::CampaignMenuCampaigns[2]; // 0x825C70
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 CampaignX= (0.2): the button's battle.
					if (char const * const own = Library::Gamma2::Campaign_Button_Battle(id)) {
						campaign = own;
					}
				}
				if (campaign != nullptr) {
					choice->Selection = CampaignClass::FindIndex(campaign); // 0x46CC90
					choice->Done = true;
				}
				// Done (by this release or before).
				if (choice->Done) {
					ScenarioClass::WasGameSaved = false; // 0xABCE08
					Put_Out_Hover(dialog);
					Read_Difficulty(dialog);
					if (Game::CampaignMenuSoundIndex != -1) {
						Game::CampaignMenuSound.Stop(); // 0x405D40 on 0xA8F300
						VocClass::PlayGlobal(Game::CampaignMenuSoundIndex, 0x2000, 1.0F, &Game::CampaignMenuSound); // 0x750920
						Game::CampaignMenuSoundIndex = -1;
					}
				}
			}
		} else if (Is_Campaign_Button(id)) {
			// Over another button: the hover moves to it.
			if (Game::CampaignMenuHover != 0) {
				Put_Out_Hover(dialog);
			}
			Platform::Send_Dialog_Item_Message(dialog, id, ButtonReset, 0, 0);
			Platform::Send_Dialog_Item_Message(dialog, id, ButtonLit, 0, 0);
			Game::CampaignMenuHover = id;
		} else if (Game::CampaignMenuHover != 0) {
			Put_Out_Hover(dialog);
			Game::CampaignMenuHover = 0;
		}
	}
	if (Platform::Mouse_GetCapture() == dialog) { // GetCapture 0x7E13B0
		Platform::Mouse_ReleaseCapture();          // ReleaseCapture 0x7E13F8
	}
	Game::CampaignMenuPressed = nullptr;
}

} // namespace

// The campaign menu (a __stdcall DLGPROC, dialog 0x94; Select_Game passes
// it to UI::BeginDialog). See game/init.h. Checked against the disassembly
// in wave 26 (w26c05).
// gamemd 0x52EC00 Game::Campaign_Menu_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t Game::Campaign_Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	switch (message) {
	case 0x84: // WM_NCHITTEST: the hover
		Campaign_Menu_Hit_Test(dialog, lParam);
		break;
	case 0x111: { // WM_COMMAND
		unsigned const id = wParam & 0xFFFF;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 CampaignList= (0.2): a battle chosen in the
			// list: its summary shown, its HoverSound= played.
			int const sound = Library::Gamma2::Campaign_List_Command(dialog, wParam);
			if (sound != -2) {
				CampaignMenuSoundIndex = sound;
				CampaignMenuSoundTime = 0;
			}
		}
		if (id == CampaignOk) {
			if ((wParam >> 16) != 0) { // BN_CLICKED only
				break;
			}
			auto * const choice = reinterpret_cast<CampaignChoice *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
			if (choice != nullptr) {
				if (void * const list = Platform::Get_Dialog_Item(dialog, CampaignList)) {
					choice->Selection = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
					if constexpr (Library::Points) {
						// LIBRARY Gamma2 ShowDebugCampaigns= (0.2): the
						// row's campaign.
						choice->Selection = Library::Gamma2::Campaign_List_Index(choice->Selection);
					}
					choice->Done = true;
				}
			}
			Read_Difficulty(dialog);
		} else if (id == CampaignBack) { // any notification
			auto * const choice = reinterpret_cast<CampaignChoice *>(Platform::Get_Window_Long(dialog, 8));
			if (choice != nullptr) {
				choice->Selection = -1;
				choice->Done = true;
			}
		}
		break;
	}
	case 0x114: { // WM_HSCROLL: the slider's label follows its thumb
		void * const slider = Platform::Get_Dialog_Item(dialog, DifficultySlider);
		if (lParam != reinterpret_cast<std::intptr_t>(slider)) {
			break;
		}
		// Quirk kept: the high word is the position only for the thumb's
		// own notifications; for the others (keys, a page) it is 0 and the
		// label reads TXT_EASY.
		auto const position = static_cast<std::uint32_t>(wParam) >> 16;
		void * const label = Platform::Get_Dialog_Item(dialog, DifficultyLabel);
		Set_Label(label, DifficultyLabels[position], 0x4E5);
		break;
	}
	case 0x201: { // WM_LBUTTONDOWN over a button: pressed, the mouse captured
		void * const control = Control_At(dialog, lParam);
		if (control == nullptr) {
			break;
		}
		if (Is_Campaign_Button(Platform::Get_Dialog_Control_Id(control))) { // 0x7E13B4
			VocClass::PlayGlobal(RulesClass::Instance->GUIMainButtonSound, 0x2000, 1.0F, nullptr); // +0x188; 0x8871E0
			CampaignMenuPressed = control;
			Platform::Mouse_SetCapture(dialog); // SetCapture 0x7E13FC
		}
		break;
	}
	case 0x202: // WM_LBUTTONUP
		Campaign_Menu_Release(dialog, lParam);
		break;
	case 0x497: // the dialog's start
		Campaign_Menu_Start(dialog);
		break;
	case 0x4D8:
		if (wParam == 0) {
			Platform::Send_Dialog_Item_Message(dialog, CampaignMenuHover, ButtonUnlit, 0, 0);
		}
		break;
	default:
		break;
	}
	return 0;
}

// gamemd 0x52D9A0 Game::Select_Game() (?)
bool Game::Select_Game()
{
	Play_Intro_Theme();
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	for (;;) { // 0x52D9C9: the top again when a scenario does not start
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 ShowTechLevelSlider (1.08): the rules' tech
			// level back after a skirmish's.
			Library::Alpha5::Restore_Tech_Level();
		}
		IsActive = true;                      // 0xA8E9A0
		HouseClass::CurrentPlayer = nullptr;  // 0xA83D4C
		EventClass::DoList.Count = 0;         // 0x8B41F8
		EventClass::DoList.Head = 0;          // 0x8B41FC
		EventClass::DoList.Tail = 0;          // 0x8B4200
		EventClass::OutList.Count = 0;        // 0xA802C8
		EventClass::OutList.Head = 0;         // 0xA802CC
		EventClass::OutList.Tail = 0;         // 0xA802D0
		if constexpr (Library::Points) {
			Library::Delta6::Reset_Orders(); // LIBRARY Delta6: the orders waiting too
		}
		Unsorted::CurrentFrame = 0;           // 0xA8ED84
		{
			// The mission timer set to {0, a stack word, 0} and stopped in
			// line: started at 0 on frame 0, so no time has passed and
			// TimeLeft stays 0. (The Clock word carries no data; 0 here.)
			CDTimerClass & timer = ScenarioClass::Instance->MissionTimer; // +0x11E8
			timer.StartTime = 0;
			timer.Clock = 0;
			timer.TimeLeft = 0;
			if (timer.StartTime != -1) {
				int const passed = Unsorted::CurrentFrame - timer.StartTime;
				timer.TimeLeft = passed < timer.TimeLeft ? timer.TimeLeft - passed : 0;
				timer.StartTime = -1;
			}
		}
		bool keepLooping = true; // the loop flag (a stack byte)
		bool loaded = false;     // a saved game was loaded
		ScenarioClass::Instance->Difficulty2 = 1; // +0x610
		ScenarioClass::Instance->Difficulty1 = 1; // +0x60C
		PlayerWon = false;        // 0xA83D49
		PlayerLost = false;       // 0xA8ECD0
		RestartRequested = false; // 0x8B41C0
		ExitRequested = false;    // 0xA83D48
		HouseClass::MuteSWLaunches = 0; // 0xA8B538
		DisplayClass & display = DisplayClass::Instance; // 0x87F7E8
		display.SetActiveFoundation(nullptr);       // 0x4A8BF0
		display.CurrentBuilding = nullptr;          // 0x88098C
		display.CurrentBuildingType = nullptr;      // 0x880990
		display.CurrentBuildingOwnerArrayIndex = -1; // 0x880994
		session.ProcessTicks = 0;                   // 0xA8B560
		session.ProcessFrames = 0;                  // 0xA8B564
		Network::RequestedFPS = 0x1E;               // 0xA8B558
		EventClass::TimingFrame = 0;                // 0xA8B1F8
		EventClass::TimingDeferFrame = 0;           // 0xA8B1DC
		for (int line = 0; line < 4; ++line) {
			// ScoreColumn (0xA8D588) read for each line.
			session.Scores[line].Kills[session.ScoreColumn] = -1; // 0xA8D23C
		}
		display.SetCursor(0, false); // 0x5BDA80
		if (ToolTipManager::GameInstance != nullptr) { // 0x887368
			ToolTipManager::GameInstance->SetState(false); // 0x7241A0
		}
		int choice = session.GameMode == 0 ? 0x12 : session.GameMode == 4 ? 0x11 : 0x10; // 0xA8B238

		Next next = Next::Again;
		bool menus = true;
		if (Unsorted::ArmageddonMode) { // 0xA8ED6B
			next = Next::Start;
			menus = false;
		} else if ((Unsorted::RecordingFlag & 2) != 0 && session.RecordFile.Exists(false)) { // 0xA8D5F8; 0xA8D58C
			if (session.RecordFile.Open(FileAccessMode::Read)) {
				Read_Recording_Values(session.RecordFile);
				next = Next::Start;
				menus = false;
			} else {
				Unsorted::RecordingFlag &= ~2u;
			}
		}

		while (menus) { // 0x52DC40
			if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
				if (Network::UseRouteServer) { // 0xA8DBA0
					if (IPXManagerClass::Instance.IPXGlobalConn2 != nullptr) { // 0xA8EA0C
						OwnerTalkClass::Instance.Send_Shutdown(); // 0xB052D0; 0x664530
					}
					Network::UseRouteServer = false;
				}
				Delete_Network_Interface();
				NetShare::Init_Network(); // 0x52F3F0
			}
			if (choice == 0x12 && !DisplayClass::unknown_A8ED5D) { // 0xA8ED5D
				choice = Main_Menu(); // 0x531CC0 (ECX 0xE10, not read)
			}
			if (DisplayClass::unknown_A8ED5D) {
				choice = 8;
				Play_Intro_Theme();
			} else if (choice != 7) {
				Play_Intro_Theme();
			}
			CallBack(); // 0x48D080

			next = Next::Again;
			switch (choice) { // the table at 0x52EB58
			case -1: // a recording played back
				if ((Unsorted::RecordingFlag & 4) != 0 && session.RecordFile.Exists(false)) {
					Unsorted::RecordingFlag |= 2u;
					if (session.RecordFile.Open(FileAccessMode::Read)) {
						Read_Recording_Values(session.RecordFile);
						next = Next::Start;
						break;
					}
					Unsorted::RecordingFlag &= ~2u;
				}
				choice = 0x12;
				break;
			case 1: // the single player menu
				ObserverMode = 0; // 0xAC10C8
				choice = UI::RunModalDialog(Template(0x100), &Single_Player_Menu_Proc, true); // 0x60D380; 0x52D640
				break;
			case 2: // the internet
				choice = 0x10;
				session.GameMode = 4;
				IPXAddressClass::SetProtocol(2); // 0x53F1F0
				break;
			case 3: // the LAN
				choice = 0x10;
				session.GameMode = 3;
				IPXAddressClass::SetProtocol(1);
				break;
			case 4: // the extras menu
				choice = UI::RunModalDialog(Template(0x101), &Extras_Menu_Proc, true); // 0x52D790
				break;
			case 5: // the options
				choice = 0x12;
				Seam::Options_Dialog(); // 0x55FC80
				break;
			case 6: { // the quit question
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 [UISettings] QuickExit= (Ares 0.A): no question.
					if (Library::Gamma7::Quick_Exit()) {
						choice = 7;
						GameOptionsClass::Instance.Save_Settings();
						break;
					}
				}
				WideChar const * const text = StringTable::LoadString("GUI:ExitAreYouSure", nullptr, InitFile, 0x9C6); // 0x826368
				WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, InitFile, 0x9C7);                 // 0x825FB0
				WideChar const * const cancel = StringTable::LoadString("GUI:Cancel", nullptr, InitFile, 0x9C8);         // 0x82635C
				Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
				WWMessageBox box(u" ");           // the caption at 0x82083C
				if (box.Process(text, ok, cancel, nullptr, false) == 0) { // 0x5D3490
					choice = 7;
					GameOptionsClass::Instance.Save_Settings(); // 0xA8EB60; 0x5FAD10
				} else {
					Draw_Dialog_Frame(nullptr, true);
					choice = 0x12;
				}
				break;
			}
			case 7: { // the game ends (0x52E764)
				ThemeClass & theme = ThemeClass::Instance;
				theme.Stop(true);
				// The stopwatch (0x887338) read in line each time.
				int const deadline = TickStopwatch::Instance.Value() + 3000;
				while (theme.IsPlaying() && VoxClass::IsBusy() // 0x720FD0, 0x7529E0
					&& TickStopwatch::Instance.Value() < deadline) {
					CallBack();
				}
				theme.Stop(false);
				if (!Switch16) { // 0x8175B0
					Fade_Palette_To(FileSystem::BlackPalette, 0x1E, nullptr); // 0x4A3C30; 0x884E80
				}
				return false;
			}
			case 8: { // a campaign (0x52DF05)
				EvadeClass::Instance.Reset(); // 0x8A38E0; 0x4C6140
				CampaignChoice chosen; // DWL_USER's {-1, false}
				int index = -1;
				if (CampaignClass::Array.Count == 0) { // 0xA83D08
					Init_Campaigns(); // 0x52CB90
				}
				if (CampaignClass::Array.Count != 0) {
					Seam::OwnerDraw_Load_Campaign_Art(); // 0x72D9A0
					new (&CampaignMenuSound) AudioController(); // 0xA8F300; 0x405BE0 in place
					CampaignMenuSoundTime = 0; // 0xA8F7A0
					CampaignMenuHover = 0;     // 0xA8F7A8
					void * const dialog = UI::BeginDialog(Template(0x94), &Campaign_Menu_Proc, 0); // 0x622650; 0x52EC00
					if (dialog != nullptr) {
						Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&chosen)); // 0x7E1470
						CenterWindowIn(dialog, hWnd); // 0x777080; 0xB73550
						UI::FocusOnWindow(dialog);    // 0x622800
						while (!chosen.Done) {
							if (UI::Updated()) { // 0x623120
								break;
							}
							if (CampaignMenuSoundIndex != -1 && AudioGetTime() > CampaignMenuSoundTime) { // 0x825C20; 0x4093B0
								CampaignMenuSound.Stop(); // 0x405D40
								VocClass::PlayGlobal(CampaignMenuSoundIndex, 0x2000, 1.0F, &CampaignMenuSound); // 0x750920
								CampaignMenuSoundIndex = -1;
							}
							Refresh_Dialog_Frame(false); // in line (0x532100); 0x8A00A0
						}
						UI::EndDialog(dialog); // 0x622720
					}
					// The last sound may play out for up to 3,000 ms.
					CampaignMenuSoundTime = AudioGetTime() + 3000;
					while (CampaignMenuSound.GetEvent() != nullptr && AudioGetTime() < CampaignMenuSoundTime) { // 0x406130
						CallBack();
					}
					Seam::OwnerDraw_Unload_Campaign_Art(); // 0x72DAA0
					index = chosen.Selection;
				}
				ScenarioClass * const scenario = ScenarioClass::Instance;
				scenario->CampaignIndex = index; // +0x34CC
				if (scenario->CampaignIndex == -1) {
					// Straight back to the top of the menus (0x52DC40).
					keepLooping = true;
					choice = 1;
					continue;
				}
				switch (Campaign::Difficulty) { // 0xA8EB64; the table at 0x52EBE4
				case 0: scenario->Difficulty2 = 2; scenario->Difficulty1 = 0; break;
				case 1: scenario->Difficulty2 = 2; scenario->Difficulty1 = 1; break;
				case 2: scenario->Difficulty2 = 1; scenario->Difficulty1 = 1; break;
				case 3: scenario->Difficulty2 = 0; scenario->Difficulty1 = 1; break;
				case 4: scenario->Difficulty2 = 0; scenario->Difficulty1 = 2; break;
				default: break;
				}
				session.GameMode = 0;
				next = Next::StartNow;
				break;
			}
			case 9: { // a saved game
				++Unsorted::ScenarioInit; // 0xA8E7AC
				Init_Campaigns();
				--Unsorted::ScenarioInit;
				bool ok;
				{
					LoadOptionsClass options; // 0x558740
					ok = options.LoadDialog(); // 0x5587F0
				} // 0x558790
				if (ok) {
					loaded = true;
					next = Next::Start;
				} else {
					choice = 1;
				}
				break;
			}
			case 10:
				choice = 1;
				break;
			case 11: // the skirmish
				session.GameMode = 5;
				[[fallthrough]];
			case 16:
			case 17: { // a network game (0x52E119)
				session.Read_Settings(); // 0x6980C0
				Read_House_Rules();
				session.Suspended = 0; // 0xA8DAB4
				bool lobbies = true; // on to the lobbies' switch (0x52E344)
				switch (session.GameMode) { // the table at 0x52EBA4
				case 0:
					choice = 0x12;
					lobbies = false;
					break;
				case 1:
				case 2: // the modem
					Reset_Cheats();
					session.InLobby = true; // 0xA8D60E
					if (NullModemClass::Instance.Num_Connections() != 0) { // 0xA8EA70; 0x5F1950
						NullModemClass::Instance.Init_Send_Queue(); // 0x5F19C0
						bool const host = session.GameMode == 2 ? session.unknown_28F8 == 0 // 0xA8DB30
							: session.GameMode == 1 && session.unknown_28F8 == 2;
						// The executable's lobby objects are its stack, not
						// constructed; here they start zeroed.
						bool ok;
						if (host) {
							ModemHost lobby;
							ok = lobby.Dialog(); // 0x5B77E0
						} else {
							ModemGuest lobby;
							ok = lobby.Dialog(); // 0x5B49B0
						}
						if (!ok) {
							session.GameMode = 0;
							choice = 0x12;
						}
					} else {
						choice = 0x12;
						session.GameMode = 0;
						lobbies = false;
					}
					break;
				case 3:
					break;
				case 4: { // the internet
					Reset_Cheats();
					Debug::Log("Init.cpp - GAME_INTERNET\n"); // 0x826330
					for (unsigned & firewall : session.PlayerFirewall) { // 0xA8DC2C
						firewall = 0;
					}
					session.unknown_3070 = 0; // 0xA8E2A8
					bool const network = NetShare::Init_Network();
					int const result = Seam::WOL_Main(choice == 0x11); // 0x77B2A0
					choice = 0x10;
					session.InLobby = false;
					switch (result) { // the table at 0x52EBBC
					case -2:
					case 0: // back to the main menu
						Delete_Network_Interface();
						choice = 0x12;
						session.GameMode = 0;
						Play_Intro_Theme();
						break;
					case -1: // quit (0x52E817)
						ThemeClass::Instance.Stop(true);
						if (!Switch16) {
							Fade_Palette_To(FileSystem::BlackPalette, 0x1E, nullptr);
						}
						Delete_Network_Interface();
						return false;
					case 1: // a game to play
						Debug::Log("Return from WOL to play a %d player game\n", NodeNameType::Array.Count); // 0x826304; 0xA8DA84
						if (network) {
							keepLooping = false;
							Unknown_825C84 = 2;
						} else {
							session.GameMode = 0;
							choice = 0x12;
							Delete_Network_Interface();
							Unknown_825C84 = -1;
						}
						break;
					case 2: // the skirmish menu
						Delete_Network_Interface();
						session.GameMode = 0;
						choice = 0xB;
						break;
					default:
						break;
					}
					break;
				}
				case 5:
					if (!SkirmishDialog::Run()) { // 0x6AE2C0
						session.GameMode = 0;
						choice = 1;
					}
					break;
				default:
					break;
				}
				if (!lobbies) {
					break;
				}
				switch (session.GameMode) { // 0x52E344; the table at 0x52EBD0
				case 1:
				case 2:
				case 4:
				case 5:
					next = Next::Start;
					break;
				case 3: { // the LAN lobby
					Reset_Cheats();
					session.Read_Settings();
					Delete_Network_Interface();
					Read_House_Rules();
					session.GameMode = 3;
					session.CommProtocol = 2; // 0xA8B24C
					if (WinsockInterfaceClass::Instance != nullptr) {
						break; // (never: it was deleted just now)
					}
					// operator new (0x7C8E17) of 0x3F310 bytes, then the
					// constructor (0x7B0D90); null when that fails.
					WinsockInterfaceClass::Instance = new (std::nothrow) IPXInterfaceClass();
					if constexpr (Fixes::Enabled) {
						// FIX SelectGameIPXAllocNull: the executable
						// initializes through the null of a failed
						// allocation; this initializes nothing then.
						if (WinsockInterfaceClass::Instance != nullptr) {
							WinsockInterfaceClass::Instance->Init(); // 0x7B1DE0
						}
					} else {
						WinsockInterfaceClass::Instance->Init();
					}
					Draw_Dialog_Frame(nullptr, true);
					if (NetShare::Init_Lobby_Network() && NetShare::LAN_Lobby()) { // 0x5DB680, 0x5DC350
						next = Next::Start;
					} else {
						session.GameMode = 0;
						choice = 0x12;
						Delete_Network_Interface();
					}
					break;
				}
				default:
					break;
				}
				break;
			}
			case 13: // the intro movie
				choice = 4;
				PlayMovie("RENEGADE.BIK", -1, 1, 1, 1, 0); // 0x5BED40; 0x82634C
				Draw_Dialog_Frame(nullptr, true);
				break;
			case 14: { // the movie list; the choice stays, the list again
				int const answer = UI::RunModalDialog(Template(0x129), &Movie_List_Proc, true); // 0x52D870
				if (answer == -1 || answer == 0) {
					choice = 4;
					break;
				}
				MovieUnlockableInfo const * const movie = Movie_Of_Answer(answer);
				// The CD check (vtable 0x7E4C30) made on the stack.
				if (movie != nullptr && CD().ForceAvailable(movie->DiskRequired)) { // +0x08
					PlayMovie(movie->Filename, -1, 1, 1, 1, 0); // +0x00
					Draw_Dialog_Frame(nullptr, true);
				}
				break;
			}
			case 15: // the credits
				choice = 4;
				Show_Who_Was_Responsible(); // 0x4C3E30
				ThemeClass::Instance.Queue(ThemeClass::Instance.FindIndex("INTRO")); // 0x720B20
				Draw_Dialog_Frame(nullptr, true);
				break;
			default: // 0, 12 and anything outside -1 .. 17
				break;
			}
			if (next != Next::Again) {
				break;
			}
			// 0x52E446: another round while the loop flag holds.
			if (!keepLooping) {
				next = Next::Start;
				break;
			}
		}

		if (next == Next::Start) { // 0x52E5E3
			if (session.GameMode == 4) {
				WOL::Set_Away(true, StringTable::LoadString("TXT_AWAY_LOADING", nullptr, InitFile, 0xBB1)); // 0x78ABF0; 0x8262F0
			}
		}
		// 0x52E60E.
		if constexpr (Fixes::Enabled) {
			// FIX SelectGameInputNull: the executable asks the input
			// manager unchecked; this asks nothing without one.
			if (InputManagerClass::Instance != nullptr) { // 0x87F770
				InputManagerClass::Instance->DoSomething(); // 0x54F720
			}
		} else {
			InputManagerClass::Instance->DoSomething();
		}
		// FIX SelectGameMouseNull: the executable hides and shows the
		// cursor through the mouse unchecked (null before WinMain makes
		// it); this asks nothing without one (in Hide_Mouse, Show_Mouse).
		InitRandom();                   // 0x52FC20
		PlanningTokenClass::Clear_All(); // 0x6370B0
		if (!loaded && session.LoadGame == 0) { // 0xA8B8B8
			Debug::Log("About to load a %d player game.\n", NodeNameType::Array.Count); // 0x8262CC; 0xA8DA84
			Hide_Mouse();
			if (choice != 8) {
				if (!Switch16) {
					Fade_Palette_To(FileSystem::BlackPalette, 0xF, &CallBack);
				}
				Clear_Screen();
			}
			Show_Mouse();
			if (session.GameMode == 4) {
				for (int & time : session.PortProbeTimes) { // 0xA8E284
					time = TickStopwatch::Instance.Value(); // in line
				}
			}
			ScenarioClass * const scenario = ScenarioClass::Instance;
			bool started;
			if (session.GameMode == 0 && !DisplayClass::unknown_A8ED5D && (Unsorted::RecordingFlag & 2) == 0) {
				int const campaign = scenario->CampaignIndex;
				started = ScenarioClass::StartScenario(CampaignClass::ArrayItems[campaign]->Scenario, true, campaign); // 0xA83CFC; +0x9C; 0x683AB0
			} else {
				started = ScenarioClass::StartScenario(scenario->FileName, true, -1);
			}
			if (!started) {
				if (Unsorted::ArmageddonMode) {
					WOL::Set_Away(false, u""); // 0x887734
					return false;
				}
				continue; // 0x52D9C9
			}
			if ((Unsorted::RecordingFlag & 1) != 0) {
				if (session.RecordFile.Open(FileAccessMode::Write)) {
					Write_Recording_Values(session.RecordFile);
				} else {
					Unsorted::RecordingFlag &= ~1u;
				}
			}
			EventClass::SpecialFlags &= ~4u;
		}
		Debug::Log("IsTGrowth = %d\n", (EventClass::SpecialFlags >> 6) & 1); // 0x826290
		Debug::Log("IsTSpread = %d\n", (EventClass::SpecialFlags >> 7) & 1); // 0x826280
		if (session.GameMode != 0 && session.GameMode != 5 && (Unsorted::RecordingFlag & 2) == 0) {
			session.CreateConnections(); // 0x697B70
			IPXManagerClass & ipx = IPXManagerClass::Instance;
			if (session.GameMode == 3) {
				ipx.SetTiming(Response_Time_At_Least(15), -1, 600, true); // 0x540C60
				ipx.SetGlobalTiming(Response_Time_At_Least(60), -1, 600); // 0x540D10
			} else if (session.GameMode == 4 && session.PrecalcDesiredFrameRate == 0) { // 0xA8B570
				ipx.SetTiming(Response_Time_At_Least(60), -1, 600, true);
			}
		}
		CallBack();
		Hide_Mouse();
		if (!Switch16) {
			Fade_Palette_To(FileSystem::BlackPalette, 0xF, &CallBack);
		}
		Clear_Screen();
		Show_Mouse();
		DSurface::Temp = DSurface::Hidden; // 0x887314
		display.UpdateCursor(0x13, false); // 0x5BDC80
		display.RestoreCursor();           // 0x5BDAA0
		if (!Unsorted::ArmageddonMode) {
			TabClass::Instance.Activate(1); // 0x6D04F0
		}
		MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
		CallBack();
		Hide_Mouse();
		WOL::Set_Away(false, u"");
		return true;
	}
}
