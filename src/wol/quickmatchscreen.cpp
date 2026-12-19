// The quick match screen (wol/quickmatchscreen.h), wave 24w.

#include "platform/systemcall.h"
#include "wol/quickmatchscreen.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/debuglog.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/netsharechat.h"
#include "session/netsharesetup.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/buddygames.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/matchwait.h"
#include "wol/pings.h"
#include "wol/sinkcommon.h"

#include <cstring>
#include <ctime>

namespace {

// The match machine's state set (the words 0xB77E14, 0xB73A20, 0xB77D70,
// 0xB77A88; inline at each step).
void Set_Match_State(int result, int state, int timeout)
{
	WOL::MatchResult = result;   // 0xB77E14
	WOL::MatchState = state;     // 0xB73A20
	WOL::MatchTimeout = timeout; // 0xB77D70
	WOL::MatchStateTime = static_cast<int>(std::time(nullptr)); // 0x7CA67F
}

// The away state cleared (inline: IsAway 0, AwayMessage set to the empty
// string 0x887734 with WideWstring::Set 0x7B7600).
void Clear_Away()
{
	WOL::IsAway = false;                 // 0xB77E40
	WOL::AwayMessage.Set(u"");           // 0xB76230; 0x887734
}

// The game channel left while a join is pending (inline twice; `wait`
// the wait message's own argument).
void Leave_Pending_Channel(bool wait)
{
	if (WOL::ChannelJoinPending == 0) { // 0xB77DD0
		return;
	}
	Debug::Log("Leave_Channel, channel %s type %d\n", WOL::Channel.name, WOL::Channel.type); // 0x84B658; 0xB76B44, 0xB76B10
	WOL::Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
	{
		WideWstring const leaving(WOL::Wonline_Text("WOL:LeavingChannel", 0x29D0)); // 0x84B644; 0x7B66D0
		WOL::Show_Wait_Message(0x40, leaving, wait); // 0x792BE0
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

// NetShare's box (kind 0, the online pump as its service) with a text of
// wonline.cpp.
void Tell(char const * label, int line)
{
	NetShare::Message_Box(WOL::Wonline_Text(label, line), 0, &WOL::Service_Pump, false); // 0x734E60; 0x5E2CD0; 0x77D710
}

// The wait's answer reset (ResetEvent of the answer's handle).
// Modelling: an answer past the eighteen events (WAIT_FAILED) would read
// the word before or after the table; nothing is reset for it here.
void Reset_Answer(unsigned answer)
{
	if (answer < 18) {
		WOL::Reset_Event(WOL::Events[answer]); // 0x7E1178
	}
}

} // namespace

// gamemd 0x7A2110 WOL::Quick_Match_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Quick_Match_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x2: // WM_DESTROY
		Platform::Timer_Kill(dialog, 0); // 0x7E148C
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 0x5C0:
			if (MatchState == 11) { // 0xB73A20
				UI::CloseDialog(dialog, 0); // 0x7757E0
				return 0;
			}
			Platform::Set_Event(Events[EventAbort]); // 0xB73684; SetEvent 0x7E1234
			return 0;
		case 0x708:
			Chat->RequestPublicMessage(const_cast<char *>(
				"start 4439,0,0,10000,10,1,1,1,3,Match,1,0,MP18S3.MAP,Match:mshag,4,1,xyzkerble,7,4")); // 0x84D5E4; slot +0x2C
			return 0;
		case 0x709:
			Chat->RequestPublicMessage(const_cast<char *>(
				"start 4439,0,0,10000,10,1,1,1,3,Match,1,0,MP18S3.MAP,Match:xyzkerble,7,4,mshag,4,1,")); // 0x84D638
			return 0;
		default:
			return 0;
		}

	case 0x113: // WM_TIMER
		if (wParam == 0) {
			NetShare::Add_Chat_Dot(); // 0x5E2AC0
		}
		return 0;

	case 0x497:
		Platform::Timer_Set(dialog, 0, 2000); // 0x7E1494, no callback
		return 0;

	default:
		return 0;
	}
}

// gamemd 0x79FC40 WOL::Quick_Match_Screen() (?)
int WOL::Quick_Match_Screen()
{
	SessionClass & session = SessionClass::Instance;
	if (Game::ObserverMode != 0) { // 0xAC10C8
		Game::ObserverMode = 0;
		NetShare::ShowObserverChoices(nullptr); // 0x5EE350
	}
	ChatMuted = false; // 0xB77DC1
	Set_Match_State(0, 1, -1);
	IsAway = true; // 0xB77E40
	AwayMessage.Set(Wonline_Text("TXT_AWAY_QUICKMATCH", 0x6D63)); // 0x84C600; 0x7B7600
	GamePhase = 0; // 0xB77E28
	NetShare::Init_Network(); // 0x52F3F0
	Set_Match_State(0, 2, 30);
	LobbyChannels.Count = 0; // 0xB73E10 (the count alone)
	InitialValues::g_b76ac4.ReleaseBuffer(); // 0xB76AC4; 0x7B5340

	bool listed = false;
	if (ChannelListRequests.Count == 0 || Get_Channel_List()) { // 0xB76520; 0x77F120
		Reset_Events(); // 0x798340
		if (!Request_Channel_List(0, false)) { // 0x77EF90
			Platform::Set_Event(Events[EventAbort]); // 0x7E1234
		} else {
			listed = Get_Channel_List();
		}
	}
	if (!listed) {
		Clear_Away();
		return 0;
	}
	if (LobbyChannels.Count == 0) {
		Tell("WOL:NoMatchingAgentFound", 0x6D8D); // 0x84D0AC
		Clear_Away();
		return 0;
	}

	TChannel lobby{}; // 0x43 words zeroed
	char const * const prefix = session.unknown_0C == 2 ? "Lob_39_" : "Lob_40_"; // 0xA8B244; 0x84A22C, 0x84A21C
	int index = 0;
	for (; index < LobbyChannels.Count; ++index) {
		lobby = LobbyChannels.Items[index]; // the 0x43 words copied
		if (std::strncmp(lobby.name, prefix, std::strlen(prefix)) == 0) { // +0x34; 0x7CD680
			break;
		}
	}
	if (index >= LobbyChannels.Count) {
		// The away state stays set on this way out (as the executable).
		Tell("WOL:MatchingServerUnavailable", 0x6DA5); // 0x84D08C
		return 0;
	}

	OwnerDraw::LoadQuickMatchArt(); // 0x72BE80
	void * const dialog = UI::OpenDialog(Game::hInstance, 0x117, Game::hWnd, &Quick_Match_Proc, false); // 0xB732F0, 0xB73550; 0x775700
	UI::RegisterWindow(dialog, 0x117); // 0x622820
	Platform::Send_Message(dialog, 0x4A9, 0, 1); // 0x7E14A4
	Platform::Show_Window(dialog, 1);           // 0x7E1498
	for (void * const event : Events) {
		Reset_Event(event); // 0x7E1178
	}
	int answer = 0;
	for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8
		Destroy_Name(&Buddies.Items[i], 0); // 0x7AD330
	}
	Buddies.Count = 0;
	for (int i = 0; i < BuddyFinds.Count; ++i) { // 0xB76980
		Destroy_Name(&BuddyFinds.Items[i], 0);
	}
	BuddyFinds.Count = 0;
	Clear_Table(BuddyStates);   // 0xB76990; 0x7ACE60
	Clear_Table(BuddyChannels); // 0xB76608; 0x7ACF70
	Chat->RequestBuddyList(); // 0xAC116C, slot +0xDC
	int const kind = session.unknown_0C;
	if (kind != 3 && kind != 1 && kind != 2) {
		Find_Next_Buddy(); // 0x79CE70
	}
	Queue_Buddy_Ladders(); // 0x79D2F0

	for (bool running = true; running;) {
		if (MatchState == 2) {
			Wstring const key("zotclot9"); // 0x84B698
			int const joined = Join_Channel(&lobby, key,
				WideWstring(Wonline_Text("TXT_JOINLOB", 0x6DBF))); // 0x84B5E8; 0x788800
			if (joined != 0) {
				Set_Match_State(1, 0, -1);
				Tell("WOL:ChannelJoinFailure", 0x6DC2); // 0x84D074
				Clear_Away();
				break;
			}
			Set_Match_State(0, 3, 20);
		}
		if (MatchState == 3 && std::strcmp(lobby.name, Channel.name) == 0) { // 0xB76B44 (in line)
			Request_Match(); // 0x7A0690
		}
		unsigned result = Wait_Events(Events, 18, 20); // 0x7E113C
		while (result == 0x102) {
			Pump(); // 0x77F900
			result = Wait_Events(Events, 18, 20);
		}
		Reset_Answer(result);
		switch (result) {
		case 0:
		case 6:
			Clear_Away();
			running = false;
			break;
		case 17:
			Queue_User_Pings();    // 0x7A0430
			Request_Match_Pings(); // 0x7A1060
			break;
		case 5:
			if (MatchState == 0) {
				Leave_Pending_Channel(false);
				if (MatchResult == 1) {
					Tell("WOL:NoMatchingAgentFound", 0x6E0E); // 0x84D0AC
				} else if (MatchResult == 2) {
					Tell("WOL:MatchTimeout", 0x6E14); // 0x84A5E4
				} else {
					Tell("WOL:MatchFailExit", 0x6E19); // 0x84D060
				}
				Clear_Away();
				running = false;
			}
			break;
		case 16:
			if (Start_Match_Game() && session.unknown_0C == 3) { // 0x7A1BB0
				void * const wait = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x11F)),
					&Match_Wait_Proc, 0); // 0x622650; 0x7A2600
				Set_Match_State(0, 10, 180);
				Platform::Send_Message(wait, 0x4A9, 0, 1); // 0x7E14A4
				Platform::Show_Window(wait, 1);           // 0x7E1498
			}
			break;
		case 7:
			NetShare::Print_To_Chat_Output(Sink::ChatColor, Wonline_Text("WOL:MatchGameStarting", 0x6E33)); // 0x7EEF28; 0x84D048; 0x5E2700
			GameStartSent = false; // 0xB77DEC
			answer = 1;
			running = false;
			break;
		default:
			break;
		}
	}

	UI::CloseDialog(dialog, 0); // 0x7757E0
	OwnerDraw::UnloadQuickMatchArt(); // 0x72BED0
	if (void * const wait = UI::FindDialog(0x11F)) { // 0x775940
		UI::CloseDialog(wait, 0);
	}
	if (MatchState != 11) {
		Set_Match_State(0, 1, -1);
	}
	Leave_Pending_Channel(true);
	if (PreviewClass * const preview = ModemLobby::Preview) { // 0xAC1154
		delete preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
		ModemLobby::Preview = nullptr;
	}
	return answer;
}
