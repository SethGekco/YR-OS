// The options menu of the main menu (game/optionsdialog.h), wave 23b,
// middle range.

#include "game/optionsdialog.h"

#include "audio/audiocontroller.h"
#include "drawing/videomodeset.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/videomode.h"
#include "ini/cciniclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "shell/gamewindow.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/ipxinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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

// ---- Wave 26 (w26c04): the network options' procedure.

int NetworkCardChoice = -1; // 0x82A280

namespace {

char const MainOptFile[] = "D:\\ra2mdpost\\MainOpt.cpp"; // 0x82A2A8

std::intptr_t Text_Param(void const * text)
{
	return reinterpret_cast<std::intptr_t>(text);
}

// A box with an empty caption (u" ", 0x82083C) and one button, TXT_OK
// (0x825FB0, loaded first, as the executable does).
void Ok_Box(char const * label, int line)
{
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, MainOptFile, line); // 0x734E60
	WideChar const * const text = StringTable::LoadString(label, nullptr, MainOptFile, line);
	WWMessageBox box(u" ");
	box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
}

// Message 0x497: the dialog's controls filled.
void Fill_Network_Options(void * dialog)
{
	void * const cards = Platform::Get_Dialog_Item(dialog, 0x5D4); // 0x7E14A8
	bool made = false;
	if (WinsockInterfaceClass::Instance == nullptr) { // 0x887628
		// Modelling: the executable's operator new (0x7C8E17) answers null
		// when it fails, and its code then calls Init on null and lists no
		// cards; C++ new throws instead.
		IPXInterfaceClass * const ipx = new IPXInterfaceClass; // 0x3F310 bytes; 0x7B0D90
		WinsockInterfaceClass::Instance = ipx;
		ipx->Init(); // 0x7B1DE0, its answer dropped
		made = true;
	}
	Debug::Log("Creating IPX Interface\n"); // 0x82A3C4
	// Quirk kept: the IPX interface's member is called directly on whatever
	// interface the game has (with the internet's UDP one, its card lookup
	// writes the network number over that interface's Port, +0x3F2FC).
	auto * const ipx = static_cast<IPXInterfaceClass *>(WinsockInterfaceClass::Instance);
	bool listed = true;
	if constexpr (Fixes::Enabled) {
		// FIX OptionsNetworkCardsNotIPX: the executable lists the cards
		// through the IPX interface's member whatever the interface is; this
		// lists none from any other (slot 13, the protocol, not 1).
		listed = ipx->Slot_13() == 1;
	}
	for (int card = 0; listed && card < 20; ++card) {
		char address[0x40];
		if (ipx->Get_Net_Card_Address_String(card, address, 0x40) != 0) { // 0x7B0F50
			Debug::Log("Got address for network card %d\n", card); // 0x82A3A0
			Debug::Log("Address is %s\n", address);                  // 0x82A390
			if (Platform::Send_Message(cards, 0x4B8, 0, Text_Param(address)) == -1) { // 0x7E14A4; (?) the text looked for
				Platform::Send_Message(cards, 0x4BC, 0, Text_Param(address));         // (?) the text added
			}
		}
	}
	if (made) {
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
		WinsockInterfaceClass::Instance = nullptr;
	}
	if (Platform::Send_Message(cards, 0x146, 0, 0) == 0) { // CB_GETCOUNT
		WideChar const * const none = StringTable::LoadString("TXT_NO_BOUND_NET_CARD", nullptr, MainOptFile, 0x37E); // 0x82A378
		Platform::Send_Message(cards, 0x4C2, 0, Text_Param(none)); // (?) the list's text without items
	}
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	int card = options.NetCard; // +0x54, 0xA8EBB4
	if (card < 0 || Platform::Send_Message(cards, 0x146, 0, 0) <= card) {
		card = 0;
	}
	Platform::Send_Message(cards, 0x14E, static_cast<std::uintptr_t>(card), 0); // CB_SETCURSEL
	Platform::Send_Message(dialog, 0x464, 0, 0);
	NetworkCardChoice = -1; // 0x82A280
	char number[16];
	void * const socket = Platform::Get_Dialog_Item(dialog, 0x5D1);
	unsigned short const socketNumber = static_cast<unsigned short>(options.Socket); // +0x4A, 0xA8EBAA
	if (socketNumber != 0xFFFF) {
		std::snprintf(number, sizeof number, "%d", socketNumber); // 0x7C8EF4; 0x817F6C
		Platform::Send_Message(socket, 0x4B4, 0, Text_Param(number)); // the text
	}
	Platform::Send_Message(socket, 0xC5, 5, 0); // EM_LIMITTEXT
	void * const destination = Platform::Get_Dialog_Item(dialog, 0x5D3);
	if (std::strlen(options.NetID) != 0) { // +0x58, 0xA8EBB8
		Platform::Send_Message(destination, 0x4B4, 0, Text_Param(options.NetID));
	}
	Platform::Send_Message(destination, 0xC5, 0xB, 0);
	SessionClass & session = SessionClass::Instance;
	Platform::Send_Dialog_Item_Message(dialog, 0x762, 0xF1, session.unknown_2F48 ? 1 : 0, 0); // 0x7E1490; BM_SETCHECK; SendDelay, 0xA8E180
	void * const port = Platform::Get_Dialog_Item(dialog, 0x5D7);
	// Quirk kept: the control is compared with -1, not null.
	if (port == reinterpret_cast<void *>(static_cast<std::intptr_t>(-1)) || session.unknown_301C == 0) { // PortNumberOverride, 0xA8E254
		return;
	}
	std::snprintf(number, sizeof number, "%d", session.unknown_301C);
	Platform::Send_Message(port, 0x4B4, 0, Text_Param(number));
}

// Button 1 (OK): the controls checked and taken over, RA2MD.INI written;
// false (and the dialog left open) after a box naming a bad entry.
// `answer` is the procedure's answer word pointer, which a fifth field of
// the destination overwrites (see below).
bool Take_Network_Options(void * dialog, int *& answer)
{
	// Each text buffer is filled by its control, which writes its
	// terminator first (the executable's buffers are not cleared before
	// but the port's).
	char socketText[16] = {};
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5D1), 0x4B5, 0x10, Text_Param(socketText)); // the text, narrow
	int socket = 0xFFFF; // none typed
	if (std::strlen(socketText) != 0) {
		socket = std::atoi(socketText); // 0x7C9BFD
		// Quirk kept: only the low word is compared (unsigned), so a number
		// above 0xFFFF can pass with its low word.
		if (std::strlen(socketText) > 5 || static_cast<unsigned short>(socket) > 0x3FFF) {
			Ok_Box("TXT_INVALID_SOCKET", 0x3D7); // 0x82A364
			return false;
		}
	}
	char destination[0x20] = {};
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5D3), 0x4B5, 0x20, Text_Param(destination));
	char kept[0x20];
	std::strncpy(kept, destination, 0x20); // 0x7C91D0
	if (std::strlen(destination) != 0) {
		// Four hexadecimal numbers ("%x", 0x825BD4) separated by "."
		// (0x826598), each a byte; a missing one stays -1. Quirk kept: the
		// executable stores every field, four ints on the stack and past
		// them: the fifth over the answer word's pointer (which the OK
		// button then writes through), the next ones over buffers already
		// used. Modelling: the fields past the fifth get room here (16,
		// the most 31 characters hold), as no later read sees those
		// buffers.
		unsigned fields[16];
		for (unsigned & field : fields) {
			field = 0xFFFFFFFFu;
		}
		unsigned * at = fields;
		for (char * token = std::strtok(destination, "."); token != nullptr; token = std::strtok(nullptr, ".")) { // 0x7C9CC2
			if constexpr (Fixes::Enabled) {
				// FIX OptionsNetworkDestNetBound: the executable stores every
				// field past the four on its stack (the fifth over the answer
				// word's pointer); this stores four.
				if (at == fields + 4) {
					break;
				}
			}
			std::sscanf(token, "%x", at); // 0x7CA530
			++at;
		}
		if constexpr (!Fixes::Enabled) {
			// The fifth field is the answer word's pointer from here on:
			// the OK button writes 2 through the address typed (a fault in
			// practice).
			if (at > fields + 4) {
				answer = reinterpret_cast<int *>(static_cast<std::uintptr_t>(fields[4]));
			}
		}
		for (int i = 0; i < 4; ++i) {
			if ((fields[i] & 0xFF) != fields[i]) {
				Ok_Box("TXT_DESTNET_ADDR_ERROR", 0x3F9); // 0x82A34C
				return false;
			}
		}
	}
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	options.NetCard = static_cast<int>(Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5D4), 0x147, 0, 0)); // +0x54; CB_GETCURSEL
	options.Socket = static_cast<short>(socket); // +0x4A, the low word
	std::strcpy(options.NetID, kept);            // +0x58
	void * const portBox = Platform::Get_Dialog_Item(dialog, 0x5D7);
	char portText[0x20] = {};
	Platform::Send_Message(portBox, 0x4B5, 8, Text_Param(portText));
	char portKept[0x20];
	std::strncpy(portKept, portText, 0x20);
	int const port = std::atoi(portKept);
	if (port > 0xFFFF) { // signed: a negative number passes
		Ok_Box("TXT_PORT_NUMBER_ERROR", 0x422); // 0x82A334
		return false;
	}
	SessionClass & session = SessionClass::Instance;
	if (Platform::Send_Dialog_Item_Message(dialog, 0x762, 0xF0, 0, 0) == 1) { // BM_GETCHECK
		if (!session.unknown_2F48) { // SendDelay, 0xA8E180
			Ok_Box("TXT_FIREWALL_SETTINGS_WARNING1", 0x42B); // 0x82A314
		}
		session.unknown_2F48 = true;
	} else {
		session.unknown_2F48 = false;
	}
	if (port > 0 && session.unknown_301C == 0) { // PortNumberOverride, 0xA8E254
		Ok_Box("TXT_FIREWALL_SETTINGS_WARNING2", 0x436); // 0x82A2F4
	}
	session.unknown_301C = port;
	FirewallHelperClass::Instance.Reset(); // 0x5D8FC0 on 0xABFEC8
	RawFileClass file("RA2MD.INI");        // 0x65CA80; 0x826444
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	ini.WriteBool("MultiPlayer", "SendDelay", session.unknown_2F48);                 // 0x529560; 0x82642C, 0x82A2E8
	ini.WriteInteger("MultiPlayer", "PortNumberOverride", session.unknown_301C, 0); // 0x5275C0; 0x82A2D4
	ini.WriteCCFile(&file, false); // 0x474430, its answer dropped
	return true;                   // the file closed (0x65CA00)
}

} // namespace

// gamemd 0x560480 Options_Network_Dialog_Procedure(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t Options_Network_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: // OK
			if (!Take_Network_Options(dialog, answer)) {
				return 0;
			}
			*answer = 2;
			return 0;
		case 2: // Cancel
			*answer = 2;
			return 0;
		case 0x5D4: // the card list
			NetworkCardChoice = static_cast<int>(Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5D4), 0x147, 0, 0)); // CB_GETCURSEL
			return 0;
		default:
			return 0;
		}
	case 0x497:
		Fill_Network_Options(dialog);
		return 0;
	case 0x4DB:
		OwnerDraw::Focus_Next_Tab_Item(reinterpret_cast<void *>(lParam), wParam != 0); // 0x600C70
		return 0;
	default:
		return 0;
	}
}

// ---- Wave 26 (w26c07): the options dialog's procedure.

char const * const OptionsSliderNames[13] = { // 0x82A248
	"TXT_LOW", "TXT_MEDIUM", "TXT_HIGH",                                                       // the detail level
	"TXT_EASY", "TXT_NORMAL", "TXT_HARD",                                                      // 0x82A254, the difficulty
	"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER", "TXT_FASTEST", // 0x82A260, the scroll rate
};
int * OptionsModeList = nullptr;   // 0xABCF58
bool OptionsSlidersReady = false;  // 0xABCF54
int OptionsModeSelection = -1;     // 0x82A27C

namespace {

void Free_Mode_List();
void Fill_Options(void * dialog);
void Track_Slider(void * dialog, void * slider, unsigned position);

} // namespace

// gamemd 0x55FDB0 Options_Dialog_Procedure(HWND, unsigned, WPARAM, LPARAM) (?)
// gamemd 0x560000 Options_Dialog_Procedure(HWND, unsigned, WPARAM, LPARAM) (no function starts there: part of 0x55FDB0)
// gamemd 0x560020 Options_Dialog_Procedure(HWND, unsigned, WPARAM, LPARAM) (no function starts there: part of 0x55FDB0)
std::intptr_t Options_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	// 0x560000 is the scroll rate's name in the WM_HSCROLL case, 0x560020
	// the music slider's volume (the executable's code runs on through
	// them).
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	std::uint32_t const word = static_cast<std::uint32_t>(wParam);
	switch (message) {
	case 0x2: // WM_DESTROY
		if (OptionsModeList != nullptr) {
			Free_Mode_List();
		}
		return 0;
	case 0x111: { // WM_COMMAND
		unsigned const id = word & 0xFFFF;
		unsigned const code = word >> 16;
		if (id == 0x5CD || id == 0x5CE) { // the network and keyboard buttons
			Free_Mode_List();
			*answer = static_cast<int>(id); // not checked
			return 0;
		}
		if (id == 0x686) {
			if (code == 0) { // BN_CLICKED
				Free_Mode_List();
				// The answer word is asked for again.
				*reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)) = 0x5CB;
			}
			return 0;
		}
		if (id == 0x6ED && code == 1) { // the mode list, CBN_SELCHANGE
			Game::CenterWindowIn(dialog, Game::hWnd); // 0x777080; 0xB73550
			void * const list = Platform::Get_Dialog_Item(dialog, 0x6ED);
			if (list != nullptr) {
				std::intptr_t const choice = Platform::Send_Message(list, 0x147, 0, 0); // CB_GETCURSEL
				int const mode = static_cast<int>(Platform::Send_Message(list, 0x150, static_cast<std::uintptr_t>(choice), 0)); // CB_GETITEMDATA
				// The list read unchecked, by the item's data.
				Game::ChosenModeWidth = OptionsModeList[mode * 2];
				Game::ChosenModeHeight = OptionsModeList[mode * 2 + 1];
				GameOptionsClass & options = GameOptionsClass::Instance;
				if (Game::ChosenModeWidth != options.ScreenWidth || Game::ChosenModeHeight != options.ScreenHeight) { // 0xA8EB84, 0xA8EB88
					options.ScreenHeight = Game::ChosenModeHeight;
					options.ScreenWidth = Game::ChosenModeWidth;
				}
			}
		}
		return 0;
	}
	case 0x114: // WM_HSCROLL
		if ((word & 0xFFFF) == 5) { // SB_THUMBTRACK, the position in the high word
			Track_Slider(dialog, reinterpret_cast<void *>(lParam), word >> 16);
		}
		return 0;
	case 0x497:
		Fill_Options(dialog);
		return 0;
	default:
		return 0;
	}
}

namespace {

// The mode list freed and cleared (::operator delete, 0x7C8B3D).
void Free_Mode_List()
{
	::operator delete(OptionsModeList);
	OptionsModeList = nullptr;
}

// A slider of the dialog filled: `first` (0x4AC), the range (TBM_SETRANGE,
// redrawn) and the position (TBM_SETPOS, redrawn). Nothing when the dialog
// has no such control.
void Fill_Slider(void * dialog, int id, unsigned first, std::intptr_t range, std::intptr_t position)
{
	void * const slider = Platform::Get_Dialog_Item(dialog, id); // 0x7E14A8
	if (slider != nullptr) {
		Platform::Send_Message(slider, first, 0, 0);       // 0x7E14A4
		Platform::Send_Message(slider, 0x406, 1, range);    // TBM_SETRANGE
		Platform::Send_Message(slider, 0x405, 1, position); // TBM_SETPOS
	}
}

// A volume (0.0 to 1.0) as a slider's position: x 10.0 (0x7E44A8) + 0.5
// (0x7E1738), truncated (_ftol, 0x7C5F00).
std::intptr_t Volume_Position(float volume)
{
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(volume), 10.0), 0.5));
}

// A slider's position as a volume: x 0.1 (0x7E3860), stored to a float.
float Position_Volume(std::intptr_t position)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(static_cast<int>(position)), 0.1));
}

// Message 0x497: the dialog's controls filled.
void Fill_Options(void * dialog)
{
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	OptionsSlidersReady = false;
	Fill_Slider(dialog, 0x52B, 0x4AC, 0x10000, options.DetailLevel != 0 ? 1 : 0); // +0x18
	void * const list = Platform::Get_Dialog_Item(dialog, 0x6ED); // not checked
	// 640 x 480 (in ECX and EDX) up to 1024 x 768, 4096 x 4096 under the
	// cheat; 16 bits.
	OptionsModeList = Game::HiResCheat ? Get_Display_Modes(0x280, 0x1E0, 0x1000, 0x1000, 0x10) // 0xA8EB95; 0x4A4900
									   : Get_Display_Modes(0x280, 0x1E0, 0x400, 0x300, 0x10);
	int selection = -1;
	if (OptionsModeList != nullptr && OptionsModeList[0] != 0) {
		int row = 0;
		int mode = 0;
		int const * modes = OptionsModeList;
		do {
			int const width = modes[0];
			int const height = modes[1];
			modes += 2;
			if (Game::HiResCheat || width == 0x280 || width == 0x320 || width == 0x400) {
				if (width == Game::ChosenModeWidth && height == Game::ChosenModeHeight) { // 0xABCE94, 0xABCE98
					selection = row;
				}
				char text[0x40];
				std::snprintf(text, sizeof text, "%d x %d x 16", width, height); // 0x7C8EF4; 0x82A2C4
				std::intptr_t const added = Platform::Send_Message(list, 0x4BC, 0, Text_Param(text));
				Platform::Send_Message(list, 0x151, static_cast<std::uintptr_t>(added), mode); // CB_SETITEMDATA
				++row;
			}
			++mode;
		} while (modes[0] != 0);
	}
	Platform::Send_Message(list, 0x14E, static_cast<std::uintptr_t>(selection), 0); // CB_SETCURSEL
	OptionsModeSelection = selection;
	Fill_Slider(dialog, 0x50F, 0x4AC, 0x20000, options.Difficulty); // +0x04
	unsigned const check = 0xF1; // BM_SETCHECK
	if (void * const box = Platform::Get_Dialog_Item(dialog, 0x601)) {
		Platform::Send_Message(box, check, options.UnitActionLines ? 1 : 0, 0); // +0x1E
	}
	if (void * const box = Platform::Get_Dialog_Item(dialog, 0x604)) {
		Platform::Send_Message(box, check, options.ShowHidden ? 1 : 0, 0); // +0x1F
	}
	if (void * const box = Platform::Get_Dialog_Item(dialog, 0x602)) {
		Platform::Send_Message(box, check, options.Tooltips ? 1 : 0, 0); // +0x20
	}
	Fill_Slider(dialog, 0x52A, 0x4AC, 0x60000, 6 - options.ScrollRate); // +0x10
	int const sound = Audio::HasDevice() ? 1 : 0; // 0x407000
	struct Volume
	{
		int Id;
		float const & Level;
	};
	Volume const volumes[3] = {
		{0x52F, options.MovieVolume}, // 0xA8EBA0 (+0x40)
		{0x532, options.SoundVolume}, // 0xA8EB98 (+0x38)
		{0x536, options.VoiceVolume}, // 0xA8EB9C (+0x3C)
	};
	for (Volume const & volume : volumes) {
		// The position is worked out only when the slider is there.
		void * const slider = Platform::Get_Dialog_Item(dialog, volume.Id);
		if (slider != nullptr) {
			Platform::Send_Message(slider, 0x4AE, 0, 0);
			Platform::Send_Message(slider, 0x406, 1, 0xA0000);
			Platform::Send_Message(slider, 0x405, 1, Volume_Position(volume.Level));
			Platform::Enable_Window(slider, sound); // 0x7E14A0
		}
	}
	OptionsSlidersReady = true;
}

// WM_HSCROLL with SB_THUMBTRACK from `slider` at `position`.
void Track_Slider(void * dialog, void * slider, unsigned position)
{
	int name = -1;
	int label = 0;
	if (slider == Platform::Get_Dialog_Item(dialog, 0x52B)) {
		name = position != 0 ? 2 : 0; // TXT_HIGH or TXT_LOW
		label = 0x673;
	} else if (slider == Platform::Get_Dialog_Item(dialog, 0x50F)) {
		name = 3 + static_cast<int>(position);
		label = 0x670;
	} else if (slider == Platform::Get_Dialog_Item(dialog, 0x52A)) {
		name = 6 + static_cast<int>(position);
		label = 0x672;
	}
	if (label != 0) {
		// Quirk kept: the position is not checked; past its slider's names
		// the executable reads the next slider's, then the words after the
		// table (a fault). The game's sliders never go past their range.
		if constexpr (Fixes::Enabled) {
			// FIX OptionsSliderNameBound: the executable names a position
			// past the slider's own names from the next slider's, then from
			// the words after the table (a fault); this shows nothing.
			int const last = label == 0x673 ? 2 : label == 0x670 ? 5 : 12;
			if (name > last) {
				return;
			}
		}
		void * const text = Platform::Get_Dialog_Item(dialog, label);
		if (text != nullptr) {
			WideChar const * const shown = StringTable::LoadString(OptionsSliderNames[name], nullptr, MainOptFile, 0x229); // 0x734E60
			Platform::Send_Message(text, 0x4B2, 0, Text_Param(shown));
		}
		return;
	}
	// The volume sliders: only once the dialog is filled; the position
	// asked from the slider itself (WM_USER), the sound played.
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	if (slider == Platform::Get_Dialog_Item(dialog, 0x52F)) {
		if (OptionsSlidersReady) {
			options.SetScoreVolume(Position_Volume(Platform::Send_Message(slider, 0x400, 0, 0)), true); // 0x5FA4A0
		}
		return;
	}
	if (slider == Platform::Get_Dialog_Item(dialog, 0x532)) {
		if (OptionsSlidersReady) {
			options.SetSoundVolume(Position_Volume(Platform::Send_Message(slider, 0x400, 0, 0)), true); // 0x5FA510
		}
		return;
	}
	if (slider == Platform::Get_Dialog_Item(dialog, 0x536) && OptionsSlidersReady) {
		options.SetVoiceVolume(Position_Volume(Platform::Send_Message(slider, 0x400, 0, 0)), true); // 0x5FA590
	}
}

} // namespace
