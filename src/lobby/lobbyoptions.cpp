// The lobby's game options and map preview (wave 22a, lobby pass): the
// own player's acceptance withdrawn, the options shown on the dialog and
// the preview picture fetched. Named by behavior (lobby/lobby.h).

#include "lobby/lobby.h"

#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "lobby/lobbypackets.h"
#include "mapseed/rmgcells.h"
#include "pending/seams_lobby.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/refcountptr.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/globalpackettype.h"
#include "session/netsharelobby.h"
#include "session/netsharemarks.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "wol/accept.h"
#include "wol/lists.h"
#include "wol/wdt.h"

#include <cstring>

bool NetShare::HaveScenario = false; // 0xAC11C2

namespace {

// The accept button (0x59F) of the lobby dialog repainted (InvalidateRect
// with no rectangle, no erase).
void Repaint_Accept_Button()
{
	// The executable repeats Lobby_Dialog's look-ups in line each time.
	Platform::Invalidate_Rect(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), nullptr, 0); // 0x7E14A8, 0x7E149C
}

// The preview picture deleted and the global cleared (the executable's
// destructor 0x6406F0 and free 0x7C8B3D in line).
void Drop_Preview()
{
	PreviewClass * const preview = ModemLobby::Preview; // 0xAC1154
	if (preview != nullptr) {
		delete preview;
	}
	ModemLobby::Preview = nullptr;
}

} // namespace

// gamemd 0x5E3AB0 NetShare::Withdraw_Accept() (?)
void NetShare::Withdraw_Accept()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int mark = 0;
	if (WOL::Chat != nullptr) { // 0xAC116C
		Wstring const own(nullptr); // 0x7B4630 with 0: the empty name, this player
		mark = WOL::Node_Mark(own); // 0x77EBA0
	} else {
		mark = Node_Mark(nullptr); // 0x5DBEC0
	}
	session.unknown_2878 = false; // +0x2878  0xA8DAB0
	if (WOL::Chat != nullptr) {
		WOL::Clear_Accept_Button(); // 0x7A27D0
	} else {
		Clear_Accept_Button(); // 0x5E23A0
	}
	if (mark == 1) {
		if (WOL::Chat != nullptr) {
			Wstring const own(nullptr);
			Seam::WOL_Set_User_Accepted(&own, 0); // 0x77E900
		} else {
			Set_Accepted(nullptr, 0); // 0x5DBE20
		}
		char options[64];
		std::strcpy(options, "A0"); // sprintf 0x7C8EF4 of "A0" (0x8317F4), no conversions
		Send_Public_Game_Options(options); // 0x5E3720
		Platform::Enable_Window(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), HaveScenario ? 1 : 0); // 0xAC11C2; 0x7E14A0
	} else {
		if (Platform::Is_Window_Enabled(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F)) != 0) { // 0x7E14E8
			return;
		}
		if (!HaveScenario) {
			return;
		}
		Platform::Enable_Window(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), 1);
	}
	Repaint_Accept_Button();
}

unsigned NetShare::LadderOptionsStandIn = 0;

namespace {

// The ladder rules' option switches (+0x3C) through the `requires` guard
// (a template, so the branch without the member is discarded).
template<class T>
unsigned Allowed_Options(T const * rules)
{
	if constexpr (requires { rules->AllowedOptions; }) {
		return rules->AllowedOptions; // +0x3C
	} else {
		(void)rules;
		return NetShare::LadderOptionsStandIn;
	}
}

} // namespace

// gamemd 0x5DF180 NetShare::Options_Dialog_Proc(HWND, unsigned int, unsigned int, long) (?)
std::intptr_t NetShare::Options_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (LobbyLaunched) { // 0xAC0268
		return 0;
	}
	GameOptionsType & config = SessionClass::Instance.Config; // 0xA8B250
	// A check box's state: BM_GETCHECK through SendDlgItemMessageA (0x7E1490).
	auto const checked = [dialog](int id) {
		return Platform::Send_Dialog_Item_Message(dialog, id, 0xF0, 0, 0) == 1;
	};
	switch (message) {
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 0x624:
			config.BridgeDestruction = false; // 0xA8B260
			config.BridgeDestruction = checked(0x624);
			break;
		case 1000:
			config.MCVRedeploy = false; // 0xA8B320
			config.MCVRedeploy = checked(1000);
			break;
		case 0x54D:
			config.Crates = false; // 0xA8B261
			config.Crates = checked(0x54D);
			break;
		case 0x54E:
			config.ShortGame = false; // 0xA8B262
			if (checked(0x54E)) {
				config.ShortGame = true;
				if (!config.Bases) { // 0xA8B258
					config.Bases = true;
					Platform::Send_Dialog_Item_Message(dialog, 0x54B, 0xF1, 1, 0); // BM_SETCHECK
				}
			}
			break;
		case 0x69A:
			config.SWAllowed = false; // 0xA8B263
			config.SWAllowed = checked(0x69A);
			break;
		case 0x69D:
			config.BuildOffAlly = false; // 0xA8B264
			config.BuildOffAlly = checked(0x69D);
			break;
		default:
			break;
		}
		break;
	case 0x114: { // WM_HSCROLL; GetDlgItem 0x7E14A8
		auto const is = [dialog, lParam](int id) {
			return reinterpret_cast<std::intptr_t>(Platform::Get_Dialog_Item(dialog, id)) == lParam;
		};
		if (is(0x529)) {
			config.GameSpeed = 6 - static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x529, 0x400, 0, 0)); // TBM_GETPOS; 0xA8B268
		}
		if (is(0x402)) {
			config.Money = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x402, 0x400, 0, 0)); // 0xA8B25C
		}
		if (is(0x54F)) {
			config.UnitCount = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x54F, 0x400, 0, 0)); // 0xA8B270
		}
		break;
	}
	case 0x497:
		Show_Game_Options(dialog, true); // 0x5E3010
		break;
	default:
		break;
	}
	return 0;
}

// gamemd 0x5E3010 NetShare::Show_Game_Options(HWND, bool) (?)
void NetShare::Show_Game_Options(void * dialog, bool setUp)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const units = session.Config.UnitCount; // 0xA8B270, read first
	int const money = session.Config.Money;     // 0xA8B25C
	int const speed = session.Config.GameSpeed; // 0xA8B268
	if (setUp) {
		RefCountPtr rules; // 0x65D430
		if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B244
			RefCountPtr found;
			Seam::WOL_Ladder_Rules(&found, session.unknown_08); // 0x7B0390, key 0xA8B240
			rules.Assign(found.Pointer); // 0x65D480; `found` released by 0x65D460
		}
		if (rules.Pointer != nullptr) {
			unsigned const allowed =
				Allowed_Options(static_cast<WorldDominationTour::ConflictTarget const *>(rules.Pointer)); // +0x3C
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x544), 0);
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6D4), 0);
			if ((allowed & 0x20000) == 0) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x402), 0); // money
			}
			if ((allowed & 0x8000) == 0) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x54F), 0); // units
			}
			if ((allowed & 0x400) == 0) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x54E), 0); // short game
			}
			if ((allowed & 0x20) == 0) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 1000), 0); // MCV redeploy
			}
			if ((allowed & 0x100) == 0) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x54D), 0); // crates
			}
		}
		RulesClass const & rulesIni = *RulesClass::Instance; // 0x8871E0
		auto const range = [](int low, int high) {
			// TBM_SETRANGE's lParam: the low words of both (the executable
			// stores two 16-bit halves).
			return static_cast<std::intptr_t>(static_cast<std::uint32_t>(static_cast<std::uint16_t>(high)) << 16
				| static_cast<std::uint16_t>(low));
		};
		Platform::Send_Dialog_Item_Message(dialog, 0x529, 0x406, 1, 0x60000); // TBM_SETRANGE, speed 0 .. 6
		Platform::Send_Dialog_Item_Message(dialog, 0x402, 0x406, 1, range(rulesIni.MinMoney, rulesIni.MaxMoney)); // +0x1480, +0x1488
		// (?) 0x4AB, the money slider's step (an owner-drawn slider message).
		Platform::Send_Dialog_Item_Message(dialog, 0x402, 0x4AB, 0, rulesIni.MoneyIncrement); // +0x148C
		Platform::Send_Dialog_Item_Message(dialog, 0x54F, 0x406, 1,
			range(rulesIni.MinUnitCount, rulesIni.MaxUnitCount)); // +0x1490, +0x1498
	}
	Platform::Send_Dialog_Item_Message(dialog, 0x529, 0x405, 1, 6 - speed); // TBM_SETPOS
	Platform::Send_Dialog_Item_Message(dialog, 0x402, 0x405, 1, money);
	Platform::Send_Dialog_Item_Message(dialog, 0x54F, 0x405, 1, units);
	// BM_SETCHECK with {0, 1}[the byte]: the executable indexes a two-word
	// stack table by the byte, reading past it for a byte above 1. The
	// switches are bools here, so the table's answer is the byte itself
	// (deliberate change for any other byte).
	auto const check = [](bool on) { return static_cast<std::uintptr_t>(on ? 1 : 0); };
	Platform::Send_Dialog_Item_Message(dialog, 0x54E, 0xF1, check(session.Config.ShortGame), 0);   // 0xA8B262
	Platform::Send_Dialog_Item_Message(dialog, 0x69A, 0xF1, check(session.Config.SWAllowed), 0);   // 0xA8B263
	Platform::Send_Dialog_Item_Message(dialog, 0x69D, 0xF1, check(session.Config.BuildOffAlly), 0); // 0xA8B264, low byte
	Platform::Send_Dialog_Item_Message(dialog, 1000, 0xF1, check(session.Config.MCVRedeploy), 0);  // 0xA8B320, low byte
	Platform::Send_Dialog_Item_Message(dialog, 0x54D, 0xF1, check(session.Config.Crates), 0);      // 0xA8B261
}

// gamemd 0x5E74E0 NetShare::Fetch_Preview(HWND) (?)
void NetShare::Fetch_Preview(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	Drop_Preview();
	bool fromFile = true; // the switch's default and its breaks
	switch (session.GameMode) {
	case 1:
	case 2: { // the serial line
		if (Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA,
				session.unknown_8D0, false)) { // 0x6951F0; 0xA8B8E0, 0xA8BB04, 0xA8BAE2, 0xA8BB08
			break;
		}
		ModemPacketType ask; // 0xFA bytes, zeroed
		ask.Command = 0x77;  // (?) the preview asked for
		CDTimerClass timer;
		timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		timer.TimeLeft = 0x708;
		NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
		for (;;) {
			if (timer.GetSystemTimeLeft() == 0) { // in line in the executable
				return;
			}
			int const sent = modem.Send_Message(&ask, 0xFA, 1); // 0x5F1BF0
			while (modem.Num_Send() > 0) { // 0x5F1EA0
				if (timer.GetSystemTimeLeft() == 0) {
					break;
				}
				Game::CallBack(); // 0x48D080
			}
			if (sent != 0) {
				return;
			}
		}
	}
	case 3: { // the LAN
		if (UI::GetTopDialogValue() != 0xBD) { // 0x775B20
			break;
		}
		if (Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA,
				session.unknown_8D0, false)) {
			break;
		}
		Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
		GlobalPacketType ask; // 0x1C7 bytes, zeroed
		ask.Command = 0x1B;   // (?) the preview asked for
		IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
		for (;;) {
			int sent = 0;
			if (session.GameMode == 3) {
				sent = manager.Send_Global_Message(&ask, 0x2F, 1, &session.RouterAddress, 0, 0); // 0x5410F0; 0xA8BB1C
			} else {
				// Quirk kept: unreachable from case 3 unless the idle work
				// changes the game mode; with no flagged user it waits on.
				WOL::TUser const * const user = WOL::First_Flagged_User(); // 0x7931A0
				if (user != nullptr) {
					sent = manager.Send_Named_Message(&ask, 0x2F, 1, CharToWideRing(user->name)); // 0x735120 on +0x24; 0x541260
				}
			}
			if (sent != 0) {
				while (manager.Global_Num_Send() != 0) { // 0x5422D0
					Game::CallBack();
				}
				return;
			}
			Game::CallBack();
		}
	}
	case 4: { // the Internet
		if (UI::FindDialog(0xC9) == nullptr) {
			break;
		}
		bool here = false;
		if (Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA,
				session.unknown_8D0, false)) {
			char name[0x1C0]; // the executable's stack buffer (0x1C8 bytes from +0x40)
			std::strncpy(name, session.ScenarioFilename, sizeof(name) - 1); // strcpy in line; bounded (deliberate)
			name[sizeof(name) - 1] = 0;
			for (char * c = name; *c != 0; ++c) { // _strupr 0x7DCFC4
				if (*c >= 'a' && *c <= 'z') {
					*c = static_cast<char>(*c - 'a' + 'A');
				}
			}
			// "Checking for file %s in local directory\n" (0x831A90) goes
			// to 0x4068E0, which prints nothing.
			if (session.unknown_8D0 || std::strstr(name, ".MPR") == nullptr || std::strstr(name, ".YRM") == nullptr) { // 0x7CA4B0; 0x831A88, 0x831A80
				RawFileClass file(session.ScenarioFilename); // 0x65CA80
				here = file.Exists(false); // 0x65CBF0
			} // ~RawFileClass 0x65CA00
			if (!here) {
				break; // the picture from the file after all
			}
		}
		// Found here as a loose file, or not found at all: no picture.
		// Quirk kept: the picture was deleted on entry, so the second
		// delete of the executable never runs.
		if (!session.IsRandomMap() && ModemLobby::Preview != nullptr) { // 0x69AE70
			Drop_Preview();
		}
		Platform::Invalidate_Rect(dialog, nullptr, 0);
		return;
	}
	default:
		fromFile = false;
		break;
	}
	if (fromFile) {
		Drop_Preview(); // a no-op here: deleted on entry (kept as the executable has it)
	}
	bool missing = false;
	{
		CCFileClass file(session.ScenarioFilename); // 0x4739F0
		missing = !file.Exists(false); // slot 5
	} // the CCFileClass destructors 0x43AE50, 0x431B80
	if (!missing) {
		// operator new(4) and PreviewClass() 0x6406E0; the executable
		// clears the global and returns when new answers null (new throws
		// here).
		ModemLobby::Preview = new PreviewClass();
	}
	if (ModemLobby::Preview == nullptr) {
		return;
	}
	if (session.IsRandomMap()) {
		RMG::StartsToScenario(); // 0x58BB30
	} else {
		ModemLobby::Preview->ReadPreview(session.ScenarioFilename); // 0x641EE0
	}
	Platform::Invalidate_Rect(dialog, nullptr, 0);
}
