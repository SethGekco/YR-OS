// The buddy list screen (wol/buddylistscreen.h), wave 24w.

#include "wol/buddylistscreen.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "pending/seams_wol.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/wstring.h"
#include "session/netsharesetup.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/buddygames.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/gamestart.h"
#include "wol/lists.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

// The answer the dialog's caller loops on: the dialog again.
constexpr int Again = -1;

// The answer 15 of the events (no name of its own): a skirmish chosen
// from the game channel.
constexpr unsigned EventSkirmish = 15;

char const * Dialog(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// The eighteen events reset (ResetEvent of each, inline).
void Reset_All_Events()
{
	for (void * const event : WOL::Events) { // 0xB73684 .. 0xB736CC
		WOL::Reset_Event(event); // 0x7E1178
	}
}

// The wait's answer reset (ResetEvent of the answer's handle).
// Modelling: an answer past the eighteen events (WAIT_TIMEOUT once the
// control is done, or WAIT_FAILED) would read a word past the table;
// nothing is reset for it here.
void Reset_Answer(unsigned answer)
{
	if (answer < 18) {
		WOL::Reset_Event(WOL::Events[answer]); // 0x7E1178
	}
}

// The waiting dialog closed (AwaitedAnswers cleared) and the top dialog's
// field focused (inline at each way out).
void Close_Waiting()
{
	if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers = 0; // 0xB77DC8
		UI::CloseDialog(waiting, 0); // 0x7757E0
	}
	if (void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// The game channel left while a join is pending (inline; the wait
// message waiting).
void Leave_Pending_Channel()
{
	if (WOL::ChannelJoinPending == 0) { // 0xB77DD0
		return;
	}
	Debug::Log("Leave_Channel, channel %s type %d\n", WOL::Channel.name, WOL::Channel.type); // 0x84B658; 0xB76B44, 0xB76B10
	WOL::Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
	{
		WideWstring const leaving(WOL::Wonline_Text("WOL:LeavingChannel", 0x29D0)); // 0x84B644; 0x7B66D0
		WOL::Show_Wait_Message(0x40, leaving, true); // 0x792BE0
	} // 0x7B6760
	for (int i = 0; WOL::ChannelJoinPending != 0 && i < 150; ++i) {
		Platform::Sleep_For(100); // Sleep 0x7E11F0
		WOL::Pump();              // 0x77F900
	}
	if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers &= ~0x40u; // 0xB77DC8
		if (WOL::AwaitedAnswers == 0) {
			UI::CloseDialog(waiting, 0); // 0x7757E0
		}
	}
	if (void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// The low byte of unknown_84A210 cleared (a byte store).
void Clear_Low_Byte_84A210()
{
	WOL::unknown_84A210 &= ~0xFF; // 0x84A210
}

// The 0x62B way: a game hosted for the buddies.
int Host_Game()
{
	Reset_All_Events();
	if (!WOL::Create_Game()) { // 0x789B60
		Debug::Log("Buddy List Host Create Game failed\n"); // 0x84D024
	} else {
		WOL::JoinLobbyNow = 0; // 0xB77DD8
		for (;;) {
			unsigned const result = WOL::Wait_Events(WOL::Events, 18, 20); // 0x7E113C
			if (result == 0x102) { // WAIT_TIMEOUT
				WOL::Pump(); // 0x77F900
				if (WOL::JoinLobbyNow == 0) {
					continue;
				}
			}
			Reset_Answer(result);
			if (result == WOL::EventAbort) {
				Debug::Log("EV_ABORT from Buddy List Host\n"); // 0x84D004
				WOL::JoinLobbyNow = 1;
				break;
			}
			if (result == WOL::EventExit) {
				Debug::Log("EV_EXIT from Buddy List Host\n"); // 0x84CFE4
				WOL::JoinLobbyNow = 1;
				break;
			}
			if (result == EventSkirmish) {
				Debug::Log("Skirmish from Buddy List\n"); // 0x84CE6C
				WOL::GameStartSent = false; // 0xB77DEC
				WOL::ErrorText[0] = 0;      // 0xB77AD0
				WOL::ChatMuted = false;     // 0xB77DC1
				return 2;
			}
			if (result == WOL::EventStartGame) {
				Debug::Log("Start Game from Buddy List Host\n"); // 0x84CE48
				WOL::GameStartSent = false;       // 0xB77DEC
				WOL::Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
				WOL::ErrorText[0] = 0;
				WOL::ChatMuted = true;
				WOL::JoinLobbyNow = 0;
				return 1;
			}
			if (WOL::JoinLobbyNow != 0) {
				break;
			}
		}
		Debug::Log("Stop Buddy Host\n"); // 0x84CFD0
		WOL::JoinLobbyNow = 0;
	}

	Close_Waiting();
	Reset_All_Events();
	if (WOL::ErrorText[0] != 0) { // 0xB77AD0
		NetShare::Message_Box(WOL::ErrorText, 0, &WOL::Service_Pump, false); // 0x5E2CD0; 0x77D710
	}
	while (UI::CloseDialog(nullptr, 0)) { // 0x7757E0: the top dialog
	}
	WOL::ChatMuted = false; // 0xB77DC1
	return Again;
}

// The game channel of `name` looked for in Channels (copied into
// `channel`, which is zeroed when it is not there).
bool Find_Game(Wstring & name, WOL::TChannel & channel)
{
	channel = WOL::TChannel{};
	for (int i = 0; i < WOL::Channels.Count; ++i) { // 0xB76AE0
		channel = WOL::Channels.Items[i]; // 0xB76AE8 (0x10C bytes)
		if (std::strcmp(channel.name, name.PeekBuffer()) == 0) { // +0x34; 0x7B5440; 0x7C8D20
			return true;
		}
	}
	channel = WOL::TChannel{};
	return false;
}

// The buddy's game channel (state 5) joined.
int Join_Buddy_Game(WOL::TChannel const & buddy)
{
	Wstring name(buddy.name); // 0x7B4630
	WOL::TChannel channel;
	bool found = Find_Game(name, channel);
	if (!found) {
		bool listed = false;
		if (WOL::ChannelListRequests.Count == 0 || WOL::Get_Channel_List()) { // 0xB76520; 0x77F120
			Reset_All_Events();
			if (!WOL::Request_Channel_List(0x29, false)) { // 0x77EF90
				Platform::Set_Event(WOL::Events[WOL::EventAbort]); // 0x7E1234
			} else {
				listed = WOL::Get_Channel_List();
			}
		}
		if (!listed) {
			Debug::Log("Buddy List Guest Get Channel List failed\n"); // 0x84CFA4
			Platform::Set_Event(WOL::Events[WOL::EventError]); // 0xB73698
		} else {
			found = Find_Game(name, channel);
		}
		if (!found) {
			Debug::Log("Buddy List Guest Find Channel by name failed\n"); // 0x84CF74
			return Again;
		} // ~Wstring 0x7B46F0
	}

	if (!WOL::Join_Game(&channel, Game::ObserverMode != 0)) { // 0x789960; 0xAC10C8
		Debug::Log("Buddy List Guest Join_Game failed\n"); // 0x84CF50
		return Again;
	}
	WOL::JoinLobbyNow = 0; // 0xB77DD8
	int left = 500;
	for (;;) {
		unsigned result = WOL::Wait_Events(WOL::Events, 18, 20); // 0x7E113C
		while (result == 0x102 && WOL::JoinLobbyNow == 0) { // WAIT_TIMEOUT
			WOL::Pump(); // 0x77F900
			result = WOL::Wait_Events(WOL::Events, 18, 20);
		}
		Reset_Answer(result);
		char const * told = nullptr;
		if (result == WOL::EventAbort) {
			told = "EV_ABORT from Buddy List Guest\n"; // 0x84CF30
		} else if (result == WOL::EventExit) {
			told = "EV_EXIT from Buddy List Guest\n"; // 0x84CF10
		} else if (result == WOL::EventError) {
			told = "EV_ERROR from Buddy List Guest\n"; // 0x84CEF0
		} else if (result == WOL::EventChannelJoinFail) {
			told = "EV_CHAN_JOIN_FAIL from Buddy List Guest\n"; // 0x84CEC4
		} else if (result == WOL::EventStartGame) {
			Debug::Log("EV_STARTGAME from Buddy List Guest\n"); // 0x84CE24
			WOL::GameStartSent = false;       // 0xB77DEC
			WOL::Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
			WOL::ErrorText[0] = 0;            // 0xB77AD0
			WOL::ChatMuted = true;            // 0xB77DC1
			WOL::JoinLobbyNow = 0;
			return 1;
		}
		if (told != nullptr) {
			Debug::Log(told); // 0x4068E0
			WOL::JoinLobbyNow = 1;
		}
		if (left-- < 0) {
			Debug::Log("Timeout from Buddy List Guest\n"); // 0x84CEA4
			break;
		}
		if (WOL::JoinLobbyNow != 0) {
			break;
		}
	}
	WOL::JoinLobbyNow = 0;
	Debug::Log("Exit from BuddyList Guest\n"); // 0x84CE88
	return Again;
}

// The 0x62D way: the selected buddy joined.
int Join_Buddy(SessionClass & session)
{
	WOL::TChannel buddy; // zeroed (0x10C bytes)
	Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
	if (selected.Length() == 0) { // 0x7B54B0
		return Again;
	}
	WOL::TChannel * where = nullptr;
	if (!WOL::BuddyChannels.FindValue(selected, &where)) { // 0xB76608; 0x7AE8E0
		return Again;
	}
	if (where != nullptr) {
		buddy = *where;
	}
	int * state = nullptr;
	if (!WOL::BuddyStates.FindValue(selected, &state)) { // 0xB76990; 0x7AE7C0
		return Again;
	}
	int const now = state != nullptr ? *state : 0;
	if (now == 4) { // in a chat channel: its quick lobby
		session.unknown_10 = 4; // 0xA8B248
		for (int i = 0; i < WOL::LobbyChannels.Count; ++i) { // 0xB73E10
			WOL::TChannel const lobby = WOL::LobbyChannels.Items[i]; // 0xB73E18 (0x10C bytes)
			if (std::strcmp(lobby.name, buddy.name) == 0) { // +0x34; 0x7C8D20
				WOL::LobbyNumber = std::atoi(buddy.name + std::strlen("Lob_41_")); // 0xB77DD4; 0x84A214; 0x7C9B72
				Clear_Low_Byte_84A210();
				return 0;
			}
		}
		return 0;
	}
	if (now != 5) {
		return Again;
	}
	return Join_Buddy_Game(buddy);
}

} // namespace

// gamemd 0x79F140 WOL::Buddy_List_Screen() (?)
int WOL::Buddy_List_Screen()
{
	SessionClass & session = SessionClass::Instance;
	ChatMuted = false; // 0xB77DC1
	GamePhase = 0;     // 0xB77E28
	NetShare::Init_Network(); // 0x52F3F0
	if (ChannelListRequests.Count != 0 && !Get_Channel_List()) { // 0xB76520; 0x77F120
		session.unknown_10 = 0; // 0xA8B248
		return 0;
	}
	Reset_Events(); // 0x798340
	if (!Request_Channel_List(0, false)) { // 0x77EF90
		Platform::Set_Event(Events[EventAbort]); // 0x7E1234
		session.unknown_10 = 0;
		return 0;
	}
	if (!Get_Channel_List()) {
		session.unknown_10 = 0;
		return 0;
	}
	Leave_Pending_Channel();
	Clear_Table(BuddyChannels); // inline here, as 0x7ACF70 (Shrink 0x7AEC00)

	for (;;) {
		OwnerDraw::LoadBuddyListArt(); // 0x72C060
		SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
		Reset_All_Events();
		void * const dialog = UI::BeginDialog(Dialog(0x116), &Seam::Buddy_List_Proc,
			reinterpret_cast<std::intptr_t>(&control)); // 0x622650; 0x79E520
		UI::FocusOnWindow(dialog); // 0x622800
		while (!control.IsDone()) { // 0x6241C0
			unsigned result = Wait_Events(Events, 18, 100); // 0x7E113C
			while (result == 0x102 && !control.IsDone()) { // WAIT_TIMEOUT
				Pump(); // 0x77F900
				result = Wait_Events(Events, 18, 100);
			}
			Reset_Answer(result);
			if (result == EventAbort || result == EventError) {
				Close_Waiting();
				UI::EndDialog(dialog); // 0x622720
				session.unknown_10 = 0; // 0xA8B248
				NetShare::Message_Box(Wonline_Text("TXT_YOURE_DISCON", result == EventAbort ? 0x6C7B : 0x6C84), 0,
					&Service_Pump, false); // 0x84B15C; 0x734E60; 0x5E2CD0; 0x77D710
				OwnerDraw::UnloadBuddyListArt(); // 0x72C0B0
				return 0;
			}
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(dialog);           // 0x622720
		OwnerDraw::UnloadBuddyListArt(); // 0x72C0B0
		int answer = Again;
		switch (control.GetResult()) { // 0x6241D0
		case 0x5C0:
		case 0x686:
			if (session.unknown_10 == 4) {
				Clear_Low_Byte_84A210();
			}
			return 0;
		case 0x62B:
			answer = Host_Game();
			break;
		case 0x62D:
			answer = Join_Buddy(session);
			break;
		default:
			break;
		}
		if (answer != Again) {
			return answer;
		}
	} // ~SimpleWonlineDialogControl 0x624130
}
