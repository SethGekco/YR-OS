// The internet game's start (wol/gamestart.h), wave 21w (WOL pass).

#include "platform/systemcall.h"
#include "wol/gamestart.h"

#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "mapseed/rmgcells.h"
#include "platform/postmessage.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "session/globalpackettype.h"
#include "session/netsharechat.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/eventsinks.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/options.h"
#include "wol/wolplatformshims.h"

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <vector>

unsigned char WOL::NodeConnected[8] = {}; // 0xB75F54
int const WOL::NodeCheckIds[8] = {0x769, 0x761, 0x764, 0x762, 0x765, 0x768, 0x766, 0x767}; // 0x84A1F0

namespace {

// The chat colour the online code passes (the word at 0x7EEF28).
int const ChatColor = -1;

// The C runtime's time (0x7CA67F), 32 bits as in the executable.
int Now()
{
	return static_cast<int>(std::time(nullptr));
}

// Whether the session is a quick match (unknown_0C 1, 2 or 3).
bool QuickMatch()
{
	int const mode = SessionClass::Instance.unknown_0C; // 0xA8B244
	return mode == 3 || mode == 1 || mode == 2;
}

// The quick match put back to idle (inline at each use): result 0, state
// 11, no time-out, the time stamped.
void ResetMatch()
{
	WOL::MatchResult = 0;     // 0xB77E14
	WOL::MatchState = 0xB;    // 0xB73A20
	WOL::MatchTimeout = -1;   // 0xB77D70
	WOL::MatchStateTime = Now(); // 0xB77A88
}

// The host (First_Flagged_User, inline: each user copied into FlaggedUser
// by List::Get) found and this player (_stricmp 0x7C8D20 against the
// nickname's buffer, 0x7B5440).
bool HostIsMe()
{
	WOL::TUser const * const host = WOL::First_Flagged_User();
	return host != nullptr && Game_stricmp(WOL::FlaggedUser.name, InitialValues::g_b73e40.PeekBuffer()) == 0; // +0x24
}

// strcat (0x7D4C00, inline) of `text` onto a squad list, unbounded
// (quirk kept: a long list runs on past the global).
template<std::size_t N>
void Append(char (&out)[N], char const * text)
{
	if constexpr (Fixes::Enabled) {
		// FIX WOLSquadListBound (see Start_Game_Now 0x794BA0): the list
		// cut at the end.
		std::size_t length = std::strlen(out);
		while (*text != 0 && length + 1 < N) {
			out[length++] = *text++;
		}
		out[length] = 0;
		return;
	}
	std::strcat(out, text);
}

// swprintf (0x7CA564) into `capacity` characters.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

} // namespace

bool WOL::Service_Pump()
{
	return Pump(); // 0x77D710: jmp 0x77F900
}

// gamemd 0x7931F0 WOL::Mark_Node_Connected(int) (?)
void WOL::Mark_Node_Connected(int node)
{
	if (node < 0 || node >= NodeNameType::Array.Count) { // 0xA8DA84
		return;
	}
	void * const dialog = UI::FindDialog(0x130); // 0x775940
	if (dialog == nullptr) {
		return;
	}
	// Quirk kept: a node past the eighth reads past the check box table
	// and writes past NodeConnected.
	if constexpr (Fixes::Enabled) {
		// FIX WOLMarkNodeBound: the executable reads the check box id past
		// NodeCheckIds and writes past NodeConnected's eight bytes for a
		// node past the eighth; this does nothing for it.
		if (node >= 8) {
			return;
		}
	}
	void * const box = Platform::Get_Dialog_Item(dialog, NodeCheckIds[node]); // 0x7E14A8; 0x84A1F0
	NodeConnected[node] = 1; // 0xB75F54
	Platform::Send_Message(box, 0xF1, 1, 0); // 0x7E14A4; BM_SETCHECK
	Platform::Post_Message(dialog, 0xF, 0, 0); // 0x7E14AC; WM_PAINT
}

// The verification dialog's procedure (in the ledger since wave 25b).
// gamemd 0x793280 WOL::Verify_Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Verify_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog); // 0x621E90
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		// The jump tables 0x79342C / 0x793434: ids 0x761 to 0x769 but 0x763.
		if (id < 0x761 || id > 0x769 || id == 0x763) {
			return 0;
		}
		// Quirk kept: the byte read is the one at 0xB757EB + id, which is
		// NodeConnected only for 0x769 (node 0); the other boxes read the
		// eight bytes before it (0xB75F4C to 0xB75F53, other globals the
		// converted code does not keep: 0 here), not their node's.
		int const index = id - 0x769;
		unsigned char const connected = index >= 0 ? NodeConnected[index] : 0;
		std::intptr_t const checked = Platform::Send_Dialog_Item_Message(dialog, id, 0xF0, 0, 0); // 0x7E1490; BM_GETCHECK
		if (connected != 0) {
			if (checked == 0) {
				Platform::Send_Dialog_Item_Message(dialog, id, 0xF1, 1, 0); // BM_SETCHECK
			}
		} else if (checked == 1) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0xF1, 0, 0);
		}
		return 0;
	}
	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		for (int i = 0; i < 8; ++i) {
			void * const box = Platform::Get_Dialog_Item(dialog, NodeCheckIds[i]); // 0x7E14A8
			// Both words of NodeConnected cleared each turn.
			std::memset(NodeConnected, 0, sizeof(NodeConnected)); // 0xB75F54, 0xB75F58
			if (i > NodeNameType::Array.Count - 1) { // 0xA8DA84
				Platform::Destroy_Window(box); // 0x7E13F4
			}
		}
		for (int i = 0; i < NodeNameType::Array.Count; ++i) {
			// Quirk kept: a node past the eighth reads its id past the table.
			if constexpr (Fixes::Enabled) {
				// FIX WOLVerifyDialogNodeBound: the executable reads the check
				// box id past NodeCheckIds for a node past the eighth (data
				// C++ cannot reproduce); this stops at eight.
				if (i >= 8) {
					break;
				}
			}
			void * const box = Platform::Get_Dialog_Item(dialog, NodeCheckIds[i]);
			Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(NodeNameType::Array.Items[i])); // 0x7E14A4; 0xA8DA78
			Platform::Send_Message(box, 0xF1, 0, 0); // BM_SETCHECK
		}
		Platform::Send_Message(dialog, 0x4A9, 0, 1);
		OwnerDraw::MarkDialog(dialog); // 0x608440
		Platform::Show_Window(dialog, 5); // 0x7E1498; SW_SHOW
		return 0;
	}
	default:
		if (message >= 0x132 && message <= 0x138) { // WM_CTLCOLORMSGBOX .. WM_CTLCOLORSTATIC
			return reinterpret_cast<std::intptr_t>(Platform::Get_Stock_Object(4)); // 0x7E1094; BLACK_BRUSH
		}
		return 0;
	}
}

// gamemd 0x792F10 WOL::User_List_To_Session_Players() (?)
void WOL::User_List_To_Session_Players()
{
	SessionClass & session = SessionClass::Instance;
	session.MPlayerCount = 1; // 0xA8B54C
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		TUser user;
		Users.Get(&user, i); // inline: the 0x1B words copied
		NodeNameType * const node = NetShare::FindNode(CharToWideRing(user.name)); // 0x735120; 0x5E8BF0
		if (node != nullptr && NetShare::IsPlayerNode(node)) { // 0x5E93F0
			node->Clan = static_cast<int>(user.squadID); // +0x7B; +0x14
		}
		if (Game_stricmp(user.name, InitialValues::g_b73e40.PeekBuffer()) == 0) { // 0x7C8D20; 0x7B5400
			continue;
		}
		if ((user.flags & 1) != 0) {
			NodeNameType * const host = NetShare::FindNode(CharToWideRing(user.name));
			bool known = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLSessionPlayersNoHostNode: the executable reads a
				// missing host node's address through null (a fault); this
				// leaves the router address as it is.
				known = host != nullptr;
			}
			if (known) {
				unsigned char network[4] = {};
				unsigned char address[6] = {};
				reinterpret_cast<IPXAddressClass const *>(host->Address)->Get(network, address); // +0x28; 0x53EDA0
				session.RouterAddress.Set(network, address, 0); // 0xA8BB1C; 0x53ED20
			}
		}
		int average = 0;
		bool ask = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLSessionPlayersNullNetUtil: the executable asks
			// GetAvgPing through NetUtil unchecked (a fault with none); this
			// takes 0.
			ask = NetUtil != nullptr;
		}
		if (ask) {
			NetUtil->GetAvgPing(user.ipaddr, &average); // slot +0x20; +0x18
		}
		if (average < 0) {
			average = 0;
		}
		// Unchecked (quirk kept: a ninth player writes past PingTimes).
		bool keep = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLSessionPlayersPingBound: the executable writes a ninth
			// and later player's ping past PingTimes' eight words; this drops
			// it.
			keep = session.MPlayerCount >= 0 && session.MPlayerCount < 8;
		}
		if (keep) {
			PingTimes[session.MPlayerCount] = average; // 0xB7790C
		}
		++session.MPlayerCount;
	}
	WinsockInterfaceClass * const network = WinsockInterfaceClass::Instance; // 0x887628
	bool const haveNetwork = [network] {
		if constexpr (Fixes::Enabled) {
			// FIX WOLSessionPlayersNullInterface: the executable calls the
			// interface's slots 12 and 11 through 0x887628 unchecked (a fault
			// with none); this skips them.
			return network != nullptr;
		}
		return true;
	}();
	if (haveNetwork) {
		network->Slot_12(); // +0x30
	}
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		Debug::Log("Adding broadcast address %s\n",
			reinterpret_cast<IPXAddressClass const *>(node->Address)->AsString(nullptr)); // 0x83D9DC; 0x53F0E0
		if (haveNetwork) {
			network->Slot_11(reinterpret_cast<char const *>(node->Address), 0); // +0x2C
		}
	}
	Debug::Log("User_List_To_Session_Players: Session.HostAddress = %s\n",
		session.RouterAddress.AsString(nullptr)); // 0x84BC04
}

// gamemd 0x796710 WOL::Check_Preview_Mode() (?)
bool WOL::Check_Preview_Mode()
{
	IPXAddressClass address; // 0x53ECB0
	if (Channel.type == 0 || Users.Count < 2) { // 0xB76B10; 0xB77900
		return false;
	}
	if (HostIsMe()) {
		return false;
	}
	if (GamePhase != 0) { // 0xB77E28
		return false;
	}
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	if (ipx.Global_Num_Receive() == 0) { // 0x5422F0
		return false;
	}
	Game::CallBack(); // 0x48D080
	GlobalPacketType packet;
	int length = 0x1C7;
	unsigned short product = 0;
	if (ipx.Get_Global_Message(0, &packet, &length, &address, &product, nullptr) == 0) { // 0x5413B0
		return false;
	}
	if (packet.Command != 0x19) {
		return false;
	}
	void * const lobby = UI::FindDialog(0xC9); // 0x775940
	if (lobby != nullptr) {
		Platform::Show_Window(Platform::Get_Dialog_Item(lobby, 0x468), 1); // 0x7E14A8; 0x7E1498
	}
	// A copy of the first user (next cleared) goes into ECX, unread.
	User_List_To_Session_Players(); // 0x792F10
	if (ipx.Get_Global_Message(&packet, &length, &address, &product) == 0) { // 0x541370
		return false;
	}
	if (packet.Command != 0x19 || !address.IsSameNode(SessionClass::Instance.RouterAddress) || product != 0xAA04) { // 0x53EF30; 0xA8BB1C
		return false;
	}
	if (First_Flagged_User() == nullptr) {
		return false;
	}
	if (Game_stricmp(packet.Name, FlaggedUser.name) != 0) { // +0x04; 0x7C8D20
		return false;
	}
	Debug::Log("Received NET_PREVIEW_MODE packet from host\n"); // 0x84CBA0
	ipx.SetTiming(0x32, -1, 5000, true); // 0x540C60
	PreviewDownloading = true; // 0xB77E2C
	NetShare::Download_Preview(); // 0x5E7920
	PreviewDownloading = false;
	ipx.SetTiming(0x1E, -1, 600, true);
	return true;
}

// gamemd 0x793490 WOL::Report_Connection_Failures() (?)
void WOL::Report_Connection_Failures()
{
	if (First_Flagged_User() == nullptr) {
		return;
	}
	int host = -1;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		if (Game_stricmp(WideToCharRing(NodeNameType::Array.Items[i]->Name), FlaggedUser.name) == 0) { // 0x7350C0; 0x7C8D20; 0xB777D4
			host = i;
			break;
		}
	}
	bool reported = false;
	WideChar text[256];
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		// Unchecked (quirk kept: a node past the eighth reads past
		// ConnectResults).
		int result = ConnectResults[i]; // 0xB73BB4
		if constexpr (Fixes::Enabled) {
			// FIX WOLConnectResultsBound: the executable reads a node past
			// the eighth's result past ConnectResults' eight words (data C++
			// cannot reproduce); this reports nothing for it.
			result = i < 8 ? ConnectResults[i] : -1;
		}
		NodeNameType const * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		switch (result) {
		case 0:
			reported = true;
			Debug::Log("Player %s was unable to establish a connection\n", WideToCharRing(node->Name)); // 0x84BD98
			Format(text, 256, Wonline_Text("TXT_TALK_REPORTED_PROBLEM", 0x4998), node->Name); // 0x7CA564
			NetShare::Print_To_Chat_Output(ChatColor, text); // 0x5E2700
			break;
		case 1:
			reported = true;
			Debug::Log("Unable to connect to player %s\n", WideToCharRing(node->Name)); // 0x84BD5C
			Format(text, 256, Wonline_Text("TXT_TALK_LOCAL_PROBLEM", 0x49A2), node->Name);
			NetShare::Print_To_Chat_Output(ChatColor, text);
			break;
		case 2:
			reported = true;
			if (i == host) {
				Debug::Log("Unable to talk to the pserver port\n"); // 0x84BD20
				NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_TALK_FORWARDER_PROBLEM_GUES", 0x49AD));
			} else {
				Debug::Log("Player %s was unable to connect to the pserver port\n", WideToCharRing(node->Name)); // 0x84BCC8
				Format(text, 256, Wonline_Text("TXT_TALK_FORWARDER_PROBLEM_HOST", 0x49B0), node->Name);
				NetShare::Print_To_Chat_Output(ChatColor, text);
			}
			break;
		case 3:
			reported = true;
			Debug::Log("The game host reported a connection problem between players\n"); // 0x84BC68
			NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_TALK_HOST_ABORTED", 0x49BB));
			break;
		default:
			break;
		}
	}
	if (!reported) {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_FAILED_TO_TALK", 0x49C8));
	}
}

namespace {

// The narrow name of the player in lobby row `row` (0xA8DA90; 0x7350C0).
char const * Row_Name(int row)
{
	return WideToCharRing(SessionClass::Instance.PlayerRowNodes[row]->Name);
}

} // namespace

int * WOL::Session_Pair_Words()
{
	return SessionClass::Instance.unknown_2F4C; // +0x2F4C, 0xA8E184
}

int * WOL::Keepalive_Rows()
{
	return SessionClass::Instance.unknown_2F6C; // +0x2F6C, 0xA8E1A4
}

int & WOL::Keepalive_Count()
{
	return SessionClass::Instance.unknown_2FEC; // +0x2FEC, 0xA8E224
}

unsigned short WOL::Row_Send_Port(int row)
{
	return SessionClass::Instance.SendPorts[row]; // +0x2E18, 0xA8E050
}

void WOL::Set_Row_Send_Port(int row, unsigned short port)
{
	SessionClass::Instance.SendPorts[row] = port; // +0x2E18, 0xA8E050
}

// gamemd 0x793BB0 WOL::Send_Keepalives() (?)
void WOL::Send_Keepalives()
{
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < Keepalive_Count(); ++i) { // 0xA8E224, read each round
		CDTimerClass & timer = session.unknown_2F8C[i]; // +0x2F8C, 0xA8E1C4
		if (timer.GetSystemTimeLeft() != 0) {
			continue;
		}
		// NET_PING (0x0D) with this player's nickname, 0x2F bytes without
		// an acknowledgement, to the row's player by name; the countdown
		// started again (1,200 ticks; its Clock word gets an unset stack
		// word in the executable).
		GlobalPacketType packet{};
		packet.Command = 0x0D;
		std::strcpy(packet.Name, InitialValues::g_b73e40.PeekBuffer()); // 0xB73E40; 0x7B5400
		int const row = Keepalive_Rows()[i]; // 0xA8E1A4
		Debug::Log("Sending keepalive NET_PING packet to %s\n", Row_Name(row)); // 0x84BED8
		IPXManagerClass::Instance.Send_Named_Message(&packet, 0x2F, 0, session.PlayerRowNodes[row]->Name); // 0x541260
		timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		timer.TimeLeft = 0x4B0;
	}
}

namespace {

// A node's address (+0x28) as the IPX code reads it.
IPXAddressClass & Node_Address(NodeNameType * node)
{
	return *reinterpret_cast<IPXAddressClass *>(node->Address); // +0x28
}

// A countdown on the system clock started now with `ticks` (the
// executable copies a stack temporary's StartTime and Clock words).
void Restart(CDTimerClass & timer, int ticks)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = ticks;
}

// The public game options the chat object is sent (slot +0x3C), logged
// first. The chat object is called unchecked (it is there whenever the
// internet game starts).
void Send_Public_Options(char * text)
{
	Debug::Log("Sending public options string %s\n", text); // 0x831B60
	if constexpr (Fixes::Enabled) {
		// FIX WOLTalkNullChat: the executable sends Start_Talking_To's
		// options through the chat object unchecked (a fault with none);
		// this sends nothing.
		if (WOL::Chat == nullptr) {
			return;
		}
	}
	WOL::Chat->RequestPublicGameOptions(text); // 0xAC116C
}

// "Z1", the result character ('0' + result) and `name` (narrow; nothing
// for a null name), into `text` of 0x100 bytes, the name strcpy'd
// unbounded (quirk kept).
void Result_Text(char * text, char result, char const * name)
{
	text[0] = 'Z';
	text[1] = '1';
	text[2] = result;
	text[3] = 0;
	if (name != nullptr) {
		if constexpr (Fixes::Enabled) {
			// FIX WOLTalkResultTextBound: the executable's strcpy writes a
			// name longer than 252 characters past the 0x100 stack bytes;
			// this cuts it.
			std::strncpy(text + 3, name, 0x100 - 4);
			text[0xFF] = 0;
		} else {
			std::strcpy(text + 3, name);
		}
	}
}

} // namespace

// gamemd 0x793D20 WOL::Start_Talking_To(int, int, int) (?)
bool WOL::Start_Talking_To(int other, int slot, int retries)
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	FirewallHelperClass & firewall = FirewallHelperClass::Instance; // 0xABFEC8
	int * const results = session.unknown_2C14; // +0x2C14, 0xA8DE4C: the connection results
	// The try's countdown and the probe's, read off the clock with nothing
	// left.
	CDTimerClass tryTimer;
	Restart(tryTimer, 0);
	CDTimerClass probeTimer;
	Restart(probeTimer, 0);
	bool mangling = true;
	int length = 0;
	IPXAddressClass from; // 0x53ECB0
	int index = 0;        // the global message looked at
	Debug::Log("Start_Talking_To player %d, retries = %d\n", other, retries); // 0x84C2E4
	bool gotIt = false;
	char text[0x100];

	// The node of the other player's row: the last of its name (without
	// case; the count read each round).
	int found = -1;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		char const * const node = WideToCharRing(NodeNameType::Array.Items[i]->Name); // 0x7350C0
		if (Game_stricmp(node, Row_Name(other)) == 0) { // 0x7C8D20
			found = i;
		}
	}
	if (found == -1) {
		Result_Text(text, '0', nullptr); // "Z10"
		Send_Public_Options(text);
		Debug::Log("session_players_index == %d, returning false from Start_Talking_To.\n", found); // 0x84C29C
		return false;
	}

	// No port mangling behind the same NAT (Allocate_Ports' names), nor
	// when both firewalls are of no kind or of the plain kind (bit 0).
	for (int i = 0; i < 8 && session.SameNatNames[i][0] != 0; ++i) { // +0x2E28, 0xA8E060, 0x24 apart
		if (Game_stricmp(session.SameNatNames[i], Row_Name(other)) == 0) {
			Debug::Log("Behind the same NAT, mangling == false\n"); // 0x84C274
			mangling = false;
			break;
		}
	}
	unsigned const theirs = session.PlayerFirewall[other]; // +0x29F4, 0xA8DC2C
	unsigned const mine = firewall.Behavior & 0xFFFF;    // its low word
	if (mangling && (theirs == 0 || (theirs & 1) != 0) && (mine == 0 || (mine & 1) != 0)) {
		Debug::Log("Both have crap firewalls, or modems, or somesuch. mangling = false\n"); // 0x84C230
		mangling = false;
	}

	int trying = 0;
	unsigned short seen = 0;     // the other side's port as last seen
	unsigned short told = 0;     // the port told to the other side
	for (;;) {
		Debug::Log("Sending keep alive packets\n"); // 0x84C214
		Send_Keepalives(); // 0x793BB0
		if (!mangling) {
			unsigned short const port = session.Ports[found]; // +0x307A, 0xA8E2B2
			Debug::Log("Easy mangling, Session.OtherPlayersMangledPorts[%d] = %d\n", other, port); // 0x84C1D8
			session.SendPorts[other] = port; // +0x2E18, 0xA8E050
		} else {
			unsigned const behavior = firewall.Behavior & 0xFFFF;
			unsigned short port = 0;
			Debug::Log("Raw firewall behavior is %d\n", behavior); // 0x84C1B8
			bool workOut = true;
			if ((behavior & 0x40) == 0) {
				// No destination port delta: the port of an earlier
				// connection to the same address (the last keepalive row
				// there), if any.
				Debug::Log("No destination port delta - looking for earlier connections at the same address\n"); // 0x84C164
				for (int k = 0; k < Keepalive_Count(); ++k) { // 0xA8E224, read each round
					int const row = Keepalive_Rows()[k]; // 0xA8E1A4
					IPXAddressClass const copy = Node_Address(session.PlayerRowNodes[row]); // a 12-byte copy
					if (copy.IsSameNode(Node_Address(session.PlayerRowNodes[other]))) { // 0x53EF30
						port = static_cast<unsigned short>(Session_Pair_Words()[row]); // 0xA8E184, the low word
						Debug::Log("Found old connection port number to use - port number %d\n", port); // 0x84C128
					}
				}
				workOut = port == 0;
			}
			if (workOut) {
				// This player's next mangled port from its own node's.
				Debug::Log("Work out what my port will be.\n"); // 0x84C108
				for (int i = 0; i < NodeNameType::Array.Count; ++i) {
					char const * const node = WideToCharRing(NodeNameType::Array.Items[i]->Name);
					if (Game_stricmp(node, InitialValues::g_b73e40.PeekBuffer()) == 0) { // 0xB73E40; 0x7B5400
						unsigned short const own = session.Ports[i];
						Debug::Log("My default port = %d\n", own); // 0x84C0F0
						port = firewall.Next_Mangled_Port(own); // 0x5DA0B0
						Debug::Log("My mangled port = %d\n", port); // 0x84C0D8
						break;
					}
				}
			}
			// "Z4" and the port, privately to each listed user of the other
			// player's name.
			char const * const name = Row_Name(other);
			for (int u = 0; u < Users.Count; ++u) { // 0xB77900, read each round
				TUser & user = Users.Items[u]; // 0x6C bytes each
				if (Game_stricmp(name, user.name) == 0) { // +0x24
					char portText[0x100];
					portText[0] = 'Z';
					portText[1] = '4';
					std::sprintf(portText + 2, "%d", port); // 0x7C8EF4; 0x817F6C
					Debug::Log("Sending string %s to user %s\n", portText, name); // 0x84BEB8
					if (Chat != nullptr) { // see Send_Public_Options
						Chat->RequestPrivateGameOptions(&user, portText); // slot +0x38
					}
				}
			}
			told = port;
		}

		// The other side's port awaited (360 ticks, 240 from the second try
		// on): with mangling a word other than the one seen last; without,
		// any word but 0.
		Restart(tryTimer, trying > 0 ? 0xF0 : 0x168);
		while (tryTimer.GetSystemTimeLeft() != 0) {
			bool const arrived = mangling ? session.SendPorts[other] != seen : session.SendPorts[other] != 0;
			if (arrived) {
				break;
			}
			Pump(); // 0x77F900
		}
		seen = session.SendPorts[other];
		if (seen != 0) {
			Debug::Log("Session.OtherPlayersMangledPorts[%d] != 0\n", other); // 0x84C0AC
			session.Ports[found] = session.SendPorts[other];
			Node_Address(NodeNameType::Array.Items[found]).SetPort(session.SendPorts[other]); // 0x53F200
			Node_Address(session.PlayerRowNodes[other]).SetPort(session.SendPorts[other]);
			// NET_PORT_PROBE (0x29) with this player's nickname, 0x2F bytes.
			GlobalPacketType probe{};
			probe.Command = 0x29;
			if constexpr (Fixes::Enabled) {
				// FIX WOLPortProbeNameBound: the executable's strcpy (in line)
				// writes a nick longer than 42 characters past the packet's
				// name; this cuts it.
				std::strncpy(probe.Name, InitialValues::g_b73e40.PeekBuffer(), sizeof(probe.Name) - 1);
			} else {
				std::strcpy(probe.Name, InitialValues::g_b73e40.PeekBuffer()); // in line
			}
			if ((firewall.Behavior & 8) != 0 && (session.PlayerFirewall[other] & 8) == 0) {
				Debug::Log("Doing the netgear sleep thing\n"); // 0x84C08C
				CDTimerClass sleep;
				Restart(sleep, 0xF0);
				while (sleep.GetSystemTimeLeft() != 0) {
					Pump();
				}
			}
			Debug::Log("Sending NET_PORT_PROBE packet to %s at port %d\n", Row_Name(other), session.Ports[found]); // 0x84C05C
			Restart(tryTimer, 0x168);
			Restart(probeTimer, 0);
			for (;;) {
				// The probe every 30 ticks.
				if (probeTimer.GetSystemTimeLeft() == 0) {
					Debug::Log("Sending NET_PORT_PROBE packet to player %S\n", session.PlayerRowNodes[other]->Name); // 0x84C030
					ipx.Send_Named_Message(&probe, 0x2F, 0, session.PlayerRowNodes[other]->Name); // 0x541260
					Restart(probeTimer, 0x1E);
				}
				Pump();
				bool look = gotIt;
				if (!gotIt) {
					if (index >= ipx.Global_Num_Receive()) { // 0x5422F0
						index = 0;
					}
					// The executable's buffer is 0x1C8 bytes.
					struct
					{
						GlobalPacketType Packet;
						unsigned char Slack;
					} in{};
					unsigned short product = 0;
					if (ipx.Get_Global_Message(index, &in, &length, &from, &product, nullptr) != 0 // 0x5413B0
						&& product == 0xAA04) {
						bool mark = true;
						if (in.Packet.Command == 0x29) {
							Debug::Log("Got NET_PORT_PROBE packet\n"); // 0x84C014
							if (Node_Address(NodeNameType::Array.Items[found]).IsSameNode(from)
								&& Game_stricmp(Row_Name(other), in.Packet.Name) == 0) {
								// The other side's probe got through: told
								// (result 0x0B, ';'), its box ticked, a
								// keepalive to it set up.
								Debug::Log("Got NET_PORT_PROBE packet from %s\n", in.Packet.Name); // 0x84BFF0
								char got[0x100];
								if constexpr (Fixes::Enabled) {
									// FIX WOLPortProbeNameEnd: the executable copies
									// a received name with no end on past the
									// packet's 43 bytes (data C++ cannot
									// reproduce); this ends it there.
									in.Packet.Name[sizeof(in.Packet.Name) - 1] = 0;
								}
								Result_Text(got, ';', in.Packet.Name);
								Send_Public_Options(got);
								// Unchecked past the eight boxes (quirk kept: the
								// id read past NodeCheckIds, NodeConnected written
								// past its eight bytes).
								bool box = found >= 0 && found < NodeNameType::Array.Count;
								if constexpr (Fixes::Enabled) {
									// FIX WOLPortProbeBoxBound: the executable reads
									// the box id past NodeCheckIds and writes past
									// NodeConnected for a node past the eighth; this
									// marks nothing for it.
									box = box && found < 8;
								}
								if (box) {
									if (void * const dialog = UI::FindDialog(0x130)) { // 0x775940
										void * const box = Platform::Get_Dialog_Item(dialog, NodeCheckIds[found]); // 0x84A1F0; 0x7E14A8
										NodeConnected[found] = 1; // 0xB75F54
										Platform::Send_Message(box, 0xF1, 1, 0); // BM_SETCHECK; 0x7E14A4
										Platform::Post_Message(dialog, 0x0F, 0, 0); // WM_PAINT; 0x7E14AC
									}
								}
								// Unchecked (quirk kept: a ninth keepalive is written
								// past the eight rows and timers).
								bool keep = true;
								if constexpr (Fixes::Enabled) {
									// FIX WOLKeepaliveBound: the executable writes a
									// ninth keepalive's row and timer past the eight
									// (into the session's fields after them); this
									// keeps none past eight.
									keep = Keepalive_Count() < 8;
								}
								if (keep) {
									Keepalive_Rows()[Keepalive_Count()] = other;
									Restart(session.unknown_2F8C[Keepalive_Count()], 0x4B0); // +0x2F8C, 0xA8E1C4
									++Keepalive_Count();
								}
								gotIt = true;
								Session_Pair_Words()[other] = told; // 0xA8E184
							}
						} else if (in.Packet.Command != 0x0D) {
							mark = false; // left for its reader, not marked read
						}
						if (mark) {
							ipx.Mark_Global_Read(index); // 0x5413F0
							look = gotIt;
						}
					}
				}
				if (look && results[slot] == 0x0B) {
					Debug::Log("Got connection result - my packet must have got through\n"); // 0x84BFB4
					break;
				}
				// A later try reported by the other side (results 1 to 10
				// are tries): this side goes on from the try before it.
				int const result = results[slot];
				if (result >= 1 && result < 0x0B && result - 1 > trying) {
					Debug::Log("Other player is trying again - their_try = %d\n", result - 1); // 0x84BF84
					trying = result - 2;
					break;
				}
				++index;
				if (tryTimer.GetSystemTimeLeft() == 0) {
					break;
				}
			}
		}

		if (gotIt && results[slot] == 0x0B) {
			Debug::Log("gotit && Session.ConnectionResults[completion_index] == CONNRESULT_CONNECTED\n"); // 0x84BF18
			return true;
		}
		if (trying >= retries) {
			Debug::Log("trying >= retries\n"); // 0x84BF04
			return gotIt;
		}
		// The next try announced: "Z1", '1' + the try, the other's name.
		++trying;
		Result_Text(text, static_cast<char>(trying + '1'), Row_Name(other));
		Send_Public_Options(text);
		Debug::Log("Trying again - trying = %d\n", trying); // 0x84BF68
	}
}

// gamemd 0x7947B0 WOL::Verify_Connection_Paths() (?)
bool WOL::Verify_Connection_Paths()
{
	SessionClass & session = SessionClass::Instance;
	// A countdown is read off the clock first; its value is not used.
	SystemTimer::GetTime(); // 0x6C8C40
	Keepalive_Count() = 0; // 0xA8E224
	std::memset(Session_Pair_Words(), 0, 8 * sizeof(int)); // 0xA8E184
	ChatHeld = 0; // 0xB77DCC
	if (session.unknown_2E14 == 0) { // 0xA8E04C, the connection pairs
		return false;
	}
	session.Allocate_Ports(); // 0x69BD60
	if (NodeNameType::Array.Count > 0) { // 0xA8DA84
		// This player's own box ticked on the verification dialog.
		if (void * const dialog = UI::FindDialog(0x130)) { // 0x775940
			void * const box = Platform::Get_Dialog_Item(dialog, NodeCheckIds[0]); // 0x84A1F0; GetDlgItem 0x7E14A8
			NodeConnected[0] = 1; // 0xB75F54
			Platform::Send_Message(box, 0xF1, 1, 0); // BM_SETCHECK; SendMessageA 0x7E14A4
			Platform::Post_Message(dialog, 0x0F, 0, 0); // WM_PAINT; PostMessageA 0x7E14AC
		}
	}
	Debug::Log("Session.NumConnectionPairs = %d\n", session.unknown_2E14); // 0x84C498
	for (int pair = 0; pair < session.unknown_2E14; ++pair) { // read each round
		int const first = session.unknown_2A14[pair * 2]; // +0x2A14, 0xA8DC4C: the pair's two rows
		int const second = session.unknown_2A14[pair * 2 + 1];
		int * const results = &session.unknown_2C14[pair * 2]; // +0x2C14, 0xA8DE4C
		Debug::Log("Connecting pair %d, %s and %s\n", pair, Row_Name(first), Row_Name(second)); // 0x84C478
		// This player in the pair: its own result connected (0x0B), the
		// other row to talk to, and the result slot of the other side.
		int other = -1;
		int slot = 0;
		if (Game_stricmp(Row_Name(first), InitialValues::g_b73e40.PeekBuffer()) == 0) { // 0x7C8D20
			results[0] = 0x0B;
			other = second;
			slot = pair * 2 + 1;
		}
		if (Game_stricmp(Row_Name(second), InitialValues::g_b73e40.PeekBuffer()) == 0) {
			results[1] = 0x0B;
			other = first;
			slot = pair * 2;
		}
		if (other != -1) {
			// The retries of the player whose firewall wants more (the
			// second's on a tie), asked a third time for that player.
			FirewallHelperClass const & firewall = FirewallHelperClass::Instance; // 0xABFEC8
			int const firstRetries = firewall.Contact_Retries(static_cast<unsigned char>(session.PlayerFirewall[first])); // 0x5DA080; 0xA8DC2C
			int const secondRetries = firewall.Contact_Retries(static_cast<unsigned char>(session.PlayerFirewall[second]));
			unsigned const chosen = firstRetries > secondRetries ? session.PlayerFirewall[first] : session.PlayerFirewall[second];
			int const retries = firewall.Contact_Retries(static_cast<unsigned char>(chosen));
			Debug::Log("About to enter Start_Talking_To, retries = %d", retries); // 0x84C448
			if (!Start_Talking_To(other, slot, retries)) { // 0x793D20
				Debug::Log("Something went horribly wrong\n"); // 0x84C350
				return false;
			}
		} else {
			// Another pair: its results waited for (each 0x0B or 0),
			// 960 ticks, 840 again whenever a side reports a later try
			// (results 1 to 10 are tries), the keepalives sent meanwhile.
			Debug::Log("Waiting for other guys to connect\n"); // 0x84C424
			CDTimerClass timer;
			timer.StartTime = static_cast<int>(SystemTimer::GetTime());
			timer.TimeLeft = 0x3C0;
			int tried = 0;
			do {
				Platform::Sleep_For(5); // Sleep 0x7E11F0
				Pump(); // 0x77F900
				Send_Keepalives(); // 0x793BB0
				int const one = results[0];
				int const two = results[1];
				if ((one == 0x0B || one == 0) && (two == 0x0B || two == 0)) {
					Debug::Log("Got both results - woohoo!\n"); // 0x84C3A0
					break;
				}
				if (one > 0 && one < 0x0B && one - 1 > tried) {
					Debug::Log("Connecting player 1 is trying again - try_now = %d\n", one - 1); // 0x84C3F0
					timer.StartTime = static_cast<int>(SystemTimer::GetTime());
					timer.TimeLeft = 0x348;
					tried = one - 1;
				}
				if (two > 0 && two < 0x0B && two - 1 > tried) {
					Debug::Log("Connecting player 2 is trying again - try_now = %d\n", two - 1); // 0x84C3BC
					timer.StartTime = static_cast<int>(SystemTimer::GetTime());
					timer.TimeLeft = 0x348;
					tried = two - 1;
				}
			} while (timer.GetSystemTimeLeft() != 0);
		}
		if (results[0] != 0x0B) {
			Debug::Log("res1 != CONNRESULT_CONNECTED\n"); // 0x84C330
			return false;
		}
		if (results[1] != 0x0B) {
			Debug::Log("res2 != CONNRESULT_CONNECTED\n"); // 0x84C310
			return false;
		}
		Debug::Log("Connection good, next pair\n"); // 0x84C384
	}
	Debug::Log("Everyones happy\n"); // 0x84C370
	return true;
}

// gamemd 0x7930A0 WOL::Is_Channel_Host() (?)
bool WOL::Is_Channel_Host()
{
	// First_Flagged_User inline (each user copied into FlaggedUser).
	return First_Flagged_User() != nullptr // 0xB77900, 0xB77908; 0xB777B0
		&& Game_stricmp(FlaggedUser.name, InitialValues::g_b73e40.PeekBuffer()) == 0; // 0xB777D4; 0x7B5440; 0x7C8D20
}

// gamemd 0x7937B0 WOL::Build_Connection_Pairs(int *) (?)
int WOL::Build_Connection_Pairs(int * pairs)
{
	SessionClass const & session = SessionClass::Instance;
	FirewallHelperClass const & firewall = FirewallHelperClass::Instance; // 0xABFEC8
	// The rows of the players (NetShare::IsPlayerNode), in row order; the
	// eight words zeroed first.
	int order[8] = {};
	int found = 0;
	for (int row = 0; row < 8; ++row) {
		if (NetShare::IsPlayerNode(session.PlayerRowNodes[row])) { // 0x5E93F0; 0xA8DA90
			order[found++] = row;
		}
	}
	// Bubble sort by the reach cost of each row's firewall, the larger
	// first (a pair swapped when the first's cost is below the second's).
	// The passes and the compared length go by the node count (0xA8DA84,
	// read again after each step), not by the players found: zeroed words
	// past them take part as row 0.
	for (int pass = 0; pass < NodeNameType::Array.Count; ++pass) {
		for (int j = 0; j < NodeNameType::Array.Count - 1; ++j) {
			int const first = order[j];
			int const second = order[j + 1];
			int const secondCost = firewall.Reach_Cost(static_cast<unsigned char>(session.PlayerFirewall[second])); // 0x5DA040; 0xA8DC2C
			int const firstCost = firewall.Reach_Cost(static_cast<unsigned char>(session.PlayerFirewall[first]));
			if (firstCost < secondCost) {
				order[j] = second;
				order[j + 1] = first;
			}
		}
	}
	Debug::Log("Connection order = %d, %d, %d, %d, %d, %d\n", order[0], order[1], order[2], order[3], order[4],
		order[5]); // 0x84BE4C
	Debug::Log("Connection pairs....\n"); // 0x84BE34
	// Every two of the first node-count entries, in order: the pairs'
	// row words into `pairs`, two each.
	int count = 0;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		for (int j = i + 1; j < NodeNameType::Array.Count; ++j) {
			pairs[count * 2] = order[i];
			pairs[count * 2 + 1] = order[j];
			Debug::Log("\t%d & %d\n", order[i], order[j]); // 0x84BE28
			++count;
		}
	}
	return count;
}

// gamemd 0x793930 WOL::Register_Connection_State(char const *, char const *, int) (?)
void WOL::Register_Connection_State(char const * from, char const * to, int state)
{
	SessionClass & session = SessionClass::Instance;
	Debug::Log("Registering connection state from %s to %s. conn_state = %d\n", from, to, state); // 0x84BE78
	// The last row of each name, without case (every row holds a node:
	// NetShare::OpenSlot while open).
	int fromRow = -1;
	int toRow = -1;
	for (int row = 0; row < 8; ++row) {
		if (Game_stricmp(Row_Name(row), from) == 0) { // 0x7350C0; 0x7C8D20
			fromRow = row;
		}
		if (Game_stricmp(Row_Name(row), to) == 0) {
			toRow = row;
		}
	}
	// The first pair of the two rows: the result of the side `from` talks
	// from (+0x2C14: the first word when `from` is the pair's first row,
	// else the second).
	for (int pair = 0; pair < session.unknown_2E14; ++pair) { // 0xA8E04C
		int const first = session.unknown_2A14[pair * 2]; // 0xA8DC4C
		int const second = session.unknown_2A14[pair * 2 + 1];
		if (first == fromRow && second == toRow) {
			session.unknown_2C14[pair * 2] = state; // 0xA8DE4C
			return;
		}
		if (first == toRow && second == fromRow) {
			session.unknown_2C14[pair * 2 + 1] = state; // 0xA8DE50
			return;
		}
	}
}

// gamemd 0x793A10 WOL::Set_Player_Send_Port(char const *, unsigned short) (?)
void WOL::Set_Player_Send_Port(char const * name, unsigned short port)
{
	Debug::Log("Player %s is telling us we should send to port %d\n", name, static_cast<int>(port)); // 0x84AF4C
	for (int row = 0; row < 8; ++row) {
		if (Game_stricmp(Row_Name(row), name) == 0) { // 0x7350C0; 0x7C8D20
			Set_Row_Send_Port(row, port);
			return;
		}
	}
}

namespace {

// A countdown on the system clock started now (the executable inlines the
// CDTimerClass arithmetic over two stack words).
CDTimerClass System_Countdown(int ticks)
{
	CDTimerClass timer;
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = ticks;
	return timer;
}

// A scenario negotiation packet: 0x1C7 bytes zeroed, the command, and
// with `named` the first node's name narrowed into it.
GlobalPacketType Negotiation_Packet(int command, bool named)
{
	GlobalPacketType packet{};
	packet.Command = command;
	if (named) {
		WideToCharString(packet.Name, NodeNameType::Array.Items[0]->Name, -1); // 0x735090; 0xA8DA78
	}
	return packet;
}

// The packet (0x2F bytes) to the first user with bit 0 of its flags (the
// host), each user copied into FlaggedUser on the way as
// WOL::First_Flagged_User does (inlined here); nothing without one.
void Send_To_Host(GlobalPacketType const & packet)
{
	for (int i = 0; i < WOL::Users.Count; ++i) { // 0xB77900
		WOL::Users.Get(&WOL::FlaggedUser, i); // 0xB777B0, the 0x1B words copied
		if ((WOL::FlaggedUser.flags & 1) != 0) {
			IPXManagerClass::Instance.Send_Named_Message(&packet, 0x2F, 1, CharToWideRing(WOL::FlaggedUser.name)); // 0x735120; 0x541260
			return;
		}
	}
}

// The global channel's queued sends waited for, `ticks` at most.
void Wait_For_Sends(int ticks)
{
	CDTimerClass const timer = System_Countdown(ticks);
	while (IPXManagerClass::Instance.Global_Num_Send() > 0 && timer.GetSystemTimeLeft() != 0) { // 0x5422D0
		Game::CallBack(); // 0x48D080
	}
}

// Every dialog closed, the top one each time, until none is left.
void Close_All_Dialogs()
{
	while (UI::CloseDialog(nullptr, 0)) { // 0x7757E0
	}
}

// A received global packet from this product (0xAA04), or none.
bool Receive_YR_Packet()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (IPXManagerClass::Instance.Get_Global_Message(&session.GlobalReceivePacket, &session.GlobalReceiveLength,
			&session.GlobalReceiveAddress, &session.GlobalReceiveProductID) == 0 // 0x541370; 0xA8D638, 0xA8D800, 0xA8D804, 0xA8D810
		|| session.GlobalReceiveProductID != 0xAA04) {
		return false;
	}
	Debug::Log("Packet is YR packet\n"); // 0x84CB88
	return true;
}

// (?) The four words a ConnectResults entry is compared with before an
// answer overwrites it (0x84A1E0). The executable reads them by node
// index, so nodes 4 to 7 read the NodeCheckIds that follow (0x84A1F0).
int const ConnectLimits[4] = {1, 2, 0, 1}; // 0x84A1E0

int Connect_Limit(int node)
{
	return node < 4 ? ConnectLimits[node] : WOL::NodeCheckIds[node - 4];
}

// ConnectResults[node] set to `value` when it is below its limit (signed),
// unchecked (quirk kept: a node past the eighth reads and writes past both
// arrays; the callers' nodes are inside NodeNameType::Array).
void Lower_Connect_Result(int node, int value)
{
	if constexpr (Fixes::Enabled) {
		// FIX WOLLowerConnectResultBound: the executable reads the limit past
		// its four words and NodeCheckIds and writes ConnectResults past its
		// eight words for a node past the eighth; this leaves it alone.
		if (node < 0 || node >= 8) {
			return;
		}
	}
	if (WOL::ConnectResults[node] < Connect_Limit(node)) { // 0xB73BB4
		WOL::ConnectResults[node] = value;
	}
}

// A node's address (its sockaddr bytes, +0x28) as an IPXAddressClass; the
// executable calls IsSameNode on the bytes in place.
IPXAddressClass Address_Of_Node(NodeNameType const * node)
{
	IPXAddressClass address;
	std::memcpy(&address, node->Address, sizeof address);
	return address;
}

} // namespace

// gamemd 0x795CD0 WOL::Negotiate_Scenario_Transfer(bool) (?)
int WOL::Negotiate_Scenario_Transfer(bool verified)
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	GlobalPacketType const & received = session.GlobalReceivePacket; // 0xA8D638
	bool failed = !verified;
	bool noScenario = false;
	int result = 0;
	manager.Global_Route_Off(); // 0x543080
	manager.SetTiming(0x32, -1, 5000, true); // 0x540C60
	TUser const * const host = First_Flagged_User(); // 0x7931A0
	if (host != nullptr && Game_stricmp(host->name, InitialValues::g_b73e40.PeekBuffer()) == 0) { // +0x24; 0xB73E40, 0x7B5440
		// The host: each other node's first answer (matched by address and
		// name), until every one answered or 900 ticks (300 when not
		// verified) ran out.
		int const others = NodeNameType::Array.Count - 1; // 0xA8DA84
		// The executable keeps eight answer words; a ninth node's lands in
		// the zeroed packet after them and is read back the same way, so
		// the observable result is one word a node.
		std::vector<int> answers(NodeNameType::Array.Count > 8 ? NodeNameType::Array.Count : 8, 0);
		int answered = 0;
		bool requested = false;
		Debug::Log("About to wait for 'GO' response.\n"); // 0x831414
		CDTimerClass const timer = System_Countdown(failed ? 300 : 900);
		do {
			Game::CallBack(); // 0x48D080
			if (Receive_YR_Packet()) {
				for (int i = 1; i < NodeNameType::Array.Count; ++i) {
					NodeNameType const * const node = NodeNameType::Array.Items[i];
					if (!Address_Of_Node(node).IsSameNode(session.GlobalReceiveAddress) // +0x28; 0x53EF30
						|| Game_stricmp(WideToCharRing(node->Name), received.Name) != 0 // 0x7350C0; 0xA8D63C
						|| answers[i] != 0) {
						continue;
					}
					int const command = received.Command;
					if (command == 0x10) {
						Debug::Log("Packet type is NET_REQ_SCENARIO\n"); // 0x84CB64
						answers[i] = command;
						requested = true;
						++answered;
					}
					if (command == 0x13) {
						Debug::Log("Packet type is NET_READY_TO_GO\n"); // 0x84CB44
						answers[i] = command;
						++answered;
					}
					if (command == 0x2A) {
						Debug::Log("Packet type is NET_DONT_GO\n"); // 0x84CB28
						++answered;
						answers[i] = command;
						failed = true;
						Lower_Connect_Result(i, 0);
					}
					if (command == 0x14) {
						Debug::Log("Packet type is NET_NO_SCENARIO\n"); // 0x84CB08
						answers[i] = command;
						result = 2;
						failed = true;
						noScenario = true;
						++answered;
					}
				}
			}
			if (answered >= others) {
				break;
			}
		} while (timer.GetSystemTimeLeft() != 0);
		if (noScenario) {
			result = 2;
		}
		if (!failed && !noScenario && requested && answered == others) {
			// The nodes that asked for the scenario listed in the session,
			// then the scenario sent (and RandMap.img for a random map); a
			// failed send gives 2 and clears the failure.
			Close_All_Dialogs();
			std::memset(session.unknown_8D8, 0, sizeof session.unknown_8D8); // 0xA8BB10, two words
			session.unknown_8E0 = 0; // 0xA8BB18
			for (int i = 1; i < NodeNameType::Array.Count; ++i) {
				if (answers[i] == 0x10) {
					// Unchecked (quirk kept: past eight requesters the byte is
					// written past unknown_8D8 into unknown_8E0).
					bool keep = true;
					if constexpr (Fixes::Enabled) {
						// FIX WOLNegotiateRequesterBound: the executable writes a
						// ninth requester past unknown_8D8's eight bytes (into the
						// count unknown_8E0); this drops it.
						keep = session.unknown_8E0 >= 0 && session.unknown_8E0 < 8;
					}
					if (keep) {
						session.unknown_8D8[session.unknown_8E0] = static_cast<signed char>(i);
					}
					++session.unknown_8E0;
				}
			}
			if (!Send_Remote_File(ScenarioClass::Instance->FileName, 4, false, true)) { // 0x694760; 0xA8B230 +0x125C
				result = 2;
				failed = false;
			}
			if (session.IsRandomMap() && !Send_Remote_File("RandMap.img", 4, false, true)) { // 0x69AE70; 0x829ABC
				result = 2;
				failed = false;
			}
		}
		// GO (0x0B) to each other node, or DONT_GO (0x2A) when anything went
		// wrong (the result then at least 1); each sent until it is queued
		// or 600 ticks (300 for DONT_GO) ran out.
		int command = 0x0B;
		if (failed || answered != others || noScenario) {
			command = 0x2A;
			failed = true;
			if (result == 0) {
				result = 1;
			}
		} else {
			failed = false;
		}
		GlobalPacketType const packet = Negotiation_Packet(command, true);
		for (int i = 1; i < NodeNameType::Array.Count; ++i) {
			CDTimerClass const send = System_Countdown(failed ? 300 : 600);
			do {
				Game::CallBack();
				if (manager.Send_Named_Message(&packet, 0x2F, 1, NodeNameType::Array.Items[i]->Name) != 0) { // 0x541260
					break;
				}
			} while (send.GetSystemTimeLeft() != 0);
		}
	} else {
		// A player: the scenario looked for by name, size and digest (its
		// CD asked for when it is missing).
		bool ready = true;
		if (!Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA, session.unknown_8D0,
				true)) { // 0x6951F0; 0xA8B8E0, 0xA8BB04, 0xA8BAE2, 0xA8BB08
			ready = false;
			bool const fetchable = session.unknown_0C == 3 || (session.unknown_0C != 1 && session.unknown_0C != 2); // 0xA8B244
			if (fetchable && (!session.unknown_8D0 || session.IsRandomMap())) {
				// Fetched from the host, then (verified, random map) the
				// host's second file. The executable passes an unset stack
				// word as the second file's name buffer: the name the host
				// announces lands in 16 bytes of locals and the answer words
				// after them, none of which the player's path reads again.
				// Here it lands in a buffer of its own.
				Close_All_Dialogs();
				RMG::ClearStarts(); // 0x58BC20
				char second[0x104] = {};
				if (Get_Scenario_From_Host(session.ScenarioFilename, 4, true) // 0x693B70
					&& (failed || !session.IsRandomMap() || Get_Scenario_From_Host(second, 4, true))) {
					ready = true;
				}
			} else {
				// NO_SCENARIO (0x14, no name) to the host; its send waited
				// for, 1,200 ticks at most.
				Send_To_Host(Negotiation_Packet(0x14, false));
				Debug::Log("Sent NET_NO_SCENARIO\n"); // 0x84CAF0
				Wait_For_Sends(0x4B0);
			}
			if (!ready) {
				result = 2;
				failed = true;
			}
		} else {
			// READY_TO_GO (0x13), or DONT_GO (0x2A) when not verified, to the
			// host; its send waited for, 1,200 ticks (300) at most.
			Send_To_Host(Negotiation_Packet(failed ? 0x2A : 0x13, true));
			Wait_For_Sends(failed ? 300 : 0x4B0);
		}
		// The scenario's file name kept, then the host's GO or DONT_GO
		// waited for, 1,200 ticks (300 after a failure) at most. Only a
		// packet named after the first flagged user counts.
		std::strcpy(ScenarioClass::Instance->FileName, session.ScenarioFilename); // 0xA8B230 +0x125C
		Debug::Log("About to wait for 'GO' from host.\n"); // 0x84CACC
		CDTimerClass const timer = System_Countdown(failed ? 300 : 0x4B0);
		bool go = false;
		bool dontGo = false;
		do {
			Game::CallBack();
			if (Receive_YR_Packet()) {
				for (int i = 0; i < Users.Count; ++i) {
					Users.Get(&FlaggedUser, i);
					if ((FlaggedUser.flags & 1) == 0) {
						continue;
					}
					if (Game_stricmp(received.Name, FlaggedUser.name) == 0) { // 0xB777D4
						if (received.Command == 0x0B) {
							Debug::Log("Got NET_GO from host\n"); // 0x84CAB4
							go = true;
						} else if (received.Command == 0x2A) {
							Debug::Log("Got NET_DONT_GO from host\n"); // 0x84CA98
							failed = true;
							dontGo = true;
							// The host's node marked 3 (the host aborted).
							for (int n = 0; n < NodeNameType::Array.Count; ++n) {
								if (Game_stricmp(WideToCharRing(NodeNameType::Array.Items[n]->Name), FlaggedUser.name) == 0) {
									Lower_Connect_Result(n, 3);
									break;
								}
							}
						}
					}
					break;
				}
			}
		} while (!go && !dontGo && timer.GetSystemTimeLeft() != 0);
		if (!go && timer.GetSystemTimeLeft() == 0) {
			// Nothing in time (a DONT_GO already failed).
			failed = true;
		}
	}
	// The channel's timing back from its response time: a timeout of eight
	// response times, at least 120 ticks, compared unsigned.
	int const timeout = manager.Global_Response_Time() * 8 < 0x78 ? 0x78 : static_cast<int>(manager.Global_Response_Time() * 8); // 0x5424C0
	manager.SetTiming(static_cast<int>(manager.Global_Response_Time()) + 2, -1, timeout, true);
	manager.Global_Route_On(); // 0x543090
	if (result != 2 && failed) {
		result = 1;
	}
	return result;
}

// gamemd 0x794BA0 WOL::Start_Game_Now() (?)
void WOL::Start_Game_Now()
{
	Debug::Log("Start_Game_Now\n"); // 0x84C6B0
	SessionClass & session = SessionClass::Instance;
	StartingGame = true; // 0xB77E26
	if (Users.Count == 0) { // 0xB77900
		GamePhase = 0; // 0xB77E28
		if (QuickMatch()) {
			ResetMatch();
		}
		GameStartSent = false; // 0xB77DEC
		NetShare::Init_Network(); // 0x52F3F0, its answer dropped
		StartRequested = false; // 0xB77E27
		StartingGame = false;
		return;
	}
	bool discard = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLStartGameNullInterface: the executable discards the
		// interface's buffers through 0x887628 unchecked (a fault with
		// none); this skips it.
		discard = WinsockInterfaceClass::Instance != nullptr;
	}
	if (discard) { // 0x887628
		WinsockInterfaceClass::Instance->DiscardInBuffers(); // slot 5
		WinsockInterfaceClass::Instance->DiscardOutBuffers(); // slot 6
	}
	for (int & result : ConnectResults) { // 0xB73BB4
		result = -1;
	}
	void * const verify = UI::OpenDialog(Game::hInstance, 0x130, Game::hWnd, &Verify_Dialog_Proc, false); // 0x775700; 0x793280
	if (verify != nullptr) {
		UI::RegisterWindow(verify, 0x130); // 0x622820
	}
	for (int i = 0; i < 100; ++i) {
		Game::CallBack(); // 0x48D080
	}
	IPXManagerClass::Instance.Discard_Old_Global(300); // 0x5430C0
	bool const verified = Verify_Connection_Paths(); // 0x7947B0
	if (!verified) {
		ChatHeld = 0; // 0xB77DCC
		if (!HostIsMe()) {
			Debug::Log("Failed to verify connection paths\n"); // 0x84C68C
		}
	}
	int const negotiated = Negotiate_Scenario_Transfer(verified); // 0x795CD0
	if (negotiated != 0) {
		Debug::Log("Negotiate_Scenario_Transfer failed\n"); // 0x84C668
		if (negotiated == 2) {
			NetShare::Message_Box(Wonline_Text("TXT_SCENARIOS_DO_NOT_MATCH", 0x4F44), 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
		}
		void * const dialog = UI::FindDialog(0x130); // 0x775940
		if (dialog != nullptr) {
			UI::CloseDialog(dialog, 0); // 0x7757E0
		}
		GamePhase = 0;
		if (QuickMatch()) {
			ResetMatch();
		}
		GameStartSent = false;
		Report_Connection_Failures(); // 0x793490
		NetShare::Init_Network();
		StartRequested = false;
		StartingGame = false;
		ChatMuted = true; // 0xB77DC1
		Debug::Log("setting EV_EXIT\n"); // 0x84C654
		Platform::Set_Event(Events[EventExit]); // 0x7E1234; 0xB7369C
		Debug::Log("Request channel leave in game start after scenario mismatch\n"); // 0x84C614
		bool leave = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLStartGameNullChat: the executable asks the chat object to
			// leave unchecked, after a scenario mismatch and at the start (a
			// fault with none); this skips it.
			leave = Chat != nullptr;
		}
		if (leave) {
			Chat->RequestChannelLeave(); // slot +0x24
		}
		if (session.unknown_0C != 1 && session.unknown_0C != 2 && session.unknown_0C != 3) { // 0xA8B244
			IsAway = false; // 0xB77E40 (Set_Away inline)
			static WideChar const empty[] = {0}; // 0x887734
			AwayMessage.Set(empty); // 0xB76230; 0x7B7600
		} else {
			IsAway = true;
			AwayMessage.Set(Wonline_Text("TXT_AWAY_QUICKMATCH", 0x4F69));
		}
		return;
	}
	Debug::Log("Negotiate_Scenario_Transfer succeeded\n"); // 0x84C5D8
	// Unchecked (quirk kept: a node past the eighth reaches past Ports, here
	// and for the host's port below).
	bool const portsBound = [] {
		if constexpr (Fixes::Enabled) {
			// FIX WOLStartGamePortsBound: the executable reads and fills
			// Ports past its eight words for a node past the eighth, and reads
			// the host's port there; this stops at eight.
			return true;
		}
		return false;
	}();
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		if (portsBound && i >= 8) {
			break;
		}
		if (session.Ports[i] == 0) { // 0xA8E2B2
			session.Ports[i] = static_cast<unsigned short>(UDPInterfaceClass::GamePort); // 0x841F30
		}
	}
	if (First_Flagged_User() != nullptr) {
		for (int i = 0; i < NodeNameType::Array.Count; ++i) {
			if (Game_stricmp(WideToCharRing(NodeNameType::Array.Items[i]->Name), FlaggedUser.name) == 0) { // 0x7350C0; 0xB777D4
				if (!portsBound || i < 8) {
					// A word written into the low half (mov word).
					RouteServer::OwnPort = (RouteServer::OwnPort & ~0xFFFF) | session.Ports[i]; // 0xA8DBBC
				}
				break;
			}
		}
	}
	Debug::Log("Closing Verify Connections Dialog\n"); // 0x84C5B4
	void * const dialog = UI::FindDialog(0x130);
	if (dialog != nullptr) {
		UI::CloseDialog(dialog, 0);
	}
	Debug::Log("Closed Verify Connections Dialog\n"); // 0x84C590
	if (!(session.GameMode == 4 && session.unknown_0C == 3)) { // 0xA8B238
		session.idxSide = 0; // 0xA8B3AC
	}
	Game::Network::FrameSendRate = 5; // 0xA8B554
	switch (session.Config.GameSpeed) { // 0xA8B268; the table 0x79561C
	case 0:
		Game::Network::MaxAhead = 40; // 0xA8B550
		session.PrecalcDesiredFrameRate = 60; // 0xA8B570
		Game::Network::FrameSendRate = 10;
		break;
	case 1:
		Game::Network::MaxAhead = 40;
		session.PrecalcDesiredFrameRate = 45;
		Game::Network::FrameSendRate = 10;
		break;
	case 2:
		Game::Network::MaxAhead = 30;
		session.PrecalcDesiredFrameRate = 30;
		break;
	case 3:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 20;
		break;
	case 4:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 15;
		break;
	case 5:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 12;
		break;
	default:
		Game::Network::MaxAhead = 10;
		session.PrecalcDesiredFrameRate = 10;
		break;
	}
	if (session.UseRouter) { // 0xA8E2C8
		Game::Network::MaxAhead += 20;
	}
	session.PrecalcMaxAhead = 0; // 0xA8B56C
	if (!HostIsMe()) {
		session.PrecalcDesiredFrameRate = 0;
	}
	int worst = 0;
	for (int ping : PingTimes) { // 0xB7790C
		if (ping > worst) {
			worst = ping;
		}
	}
	if (session.UseRouter) {
		worst *= 2;
	}
	Game::Network::LatencyFudge = 1; // 0xA8DB9C
	if (worst == 0 || worst == 1000) {
		Debug::Log("Ping times not available - Using defaults\n"); // 0x84C514
		unsigned const ahead = static_cast<unsigned>(Game::Network::MaxAhead) / 10 * 10;
		session.PrecalcMaxAhead = ahead <= 10 ? 10 : static_cast<int>(ahead);
	} else {
		Debug::Log("Max ping is %d ms\n", worst); // 0x82E0D0
		if (worst > 1000) {
			Game::Network::LatencyFudge = 2;
		} else if (worst < 600) {
			Game::Network::LatencyFudge = 1;
		}
		// The worst ping in frames (60 a second), and 120% of it added.
		int retry = static_cast<int>(static_cast<unsigned>(worst) * 60u) / 1000;
		retry += static_cast<int>(static_cast<unsigned>(retry) * 120u) / 100;
		IPXManagerClass::Instance.SetTiming(retry, -1, retry * 8, true); // 0x540C60
		if (HostIsMe()) {
			unsigned ahead = 0;
			switch (Game::Network::LatencyFudge) { // the table 0x795634
			case 0:
			case 1:
				ahead = static_cast<unsigned>(Game::Network::MaxAhead);
				break;
			case 2:
				ahead = static_cast<unsigned>(Game::Network::MaxAhead)
					+ (static_cast<unsigned>(Game::Network::MaxAhead) >> 1);
				break;
			case 3:
				ahead = static_cast<unsigned>(Game::Network::MaxAhead) * 2;
				break;
			default:
				ahead = static_cast<unsigned>(session.PrecalcMaxAhead);
				break;
			}
			session.PrecalcMaxAhead = static_cast<int>(ahead / 10 * 10);
		}
	}
	Debug::Log("PrecalcMaxAhead is %d\n", session.PrecalcMaxAhead); // 0x84C578
	Debug::Log("PrecalcDesiredFrameRate is %d\n", session.PrecalcDesiredFrameRate); // 0x84C558
	Debug::Log("LatencyFudge is %d\n", Game::Network::LatencyFudge); // 0x820C54
	Debug::Log("FrameSendRate is %d\n", Game::Network::FrameSendRate); // 0x84C540
	session.MaxMaxAhead = Game::Network::MaxAhead; // 0xA8B568
	std::memset(static_cast<void *>(session.MPStats), 0, 0xD0 * 4); // 0xA8B574, rep stosd 0xD0 words
	// The four ports of the executable's data written back to their
	// values (1234 to 1237): the first three are constants here
	// (UDPInterfaceClass), only the route server's is a variable.
	RouteServer::Port = 0x4D5; // 0x841F3C
	GameOptionsClass::Instance.GameSpeed = session.Config.GameSpeed; // 0xA8EB60
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	if (session.UseRouter) {
		OwnerTalkClass::Instance.Wait_For_Router(2000, true); // 0xB052D0; 0x664610
	}
	// FIX WOLSquadListBound: the executable's strcat writes a squad list
	// longer than Squad1's 0x84 or Squad2's 0x88 bytes on past the global;
	// this cuts it at the end.
	Squad1[0] = 0; // 0xB77A04
	Squad2[0] = 0; // 0xB76568
	if (session.GameMode == 4) {
		if (((GameFlags >> 8) & 1) != 0) { // 0xB76B30
			unsigned first = 0;
			unsigned second = 0;
			for (int i = 0; i < Users.Count; ++i) {
				TUser const & user = Users.Items[i]; // 0xB77908
				if (first == 0 || user.squadID == first) { // +0x14
					Append(Squad1, user.name); // +0x24
					Append(Squad1, ","); // 0x817F70
					first = user.squadID;
				} else if (second == 0 || second == user.squadID) {
					Append(Squad2, user.name);
					Append(Squad2, ",");
					second = user.squadID;
				}
			}
		}
		if (session.unknown_0C == 3) {
			for (int i = 0; i < Users.Count; ++i) {
				TUser const & user = Users.Items[i];
				// Unchecked (quirk kept: a seventeenth user reads past
				// GameSeats).
				int side = 0;
				if constexpr (Fixes::Enabled) {
					// FIX WOLStartGameSeatBound: the executable reads a
					// seventeenth user's side past GameSeats (data C++ cannot
					// reproduce); this takes side 0.
					side = i < 16 ? GameSeats[i].Side : 0; // 0xB76E58
				} else {
					side = GameSeats[i].Side; // 0xB76E58
				}
				if (side == 0) {
					Append(Squad1, user.name);
					Append(Squad1, ",");
				} else {
					Append(Squad2, user.name);
					Append(Squad2, ",");
				}
			}
		}
	}
	Debug::Log("setting EV_STARTGAME\n"); // 0x84C4FC
	Platform::Set_Event(Events[EventStartGame]); // 0xB736A0
	if (QuickMatch()) {
		ResetMatch();
	}
	ChatMuted = true;
	Debug::Log("Request channel leave in game start\n"); // 0x84C4D4
	bool leave = true;
	if constexpr (Fixes::Enabled) {
		leave = Chat != nullptr; // FIX WOLStartGameNullChat (as above)
	}
	if (leave) {
		Chat->RequestChannelLeave();
	}
	NetShare::Pregame_Setup(); // 0x5E7460
	StartRequested = false;
	StartingGame = false;
	Debug::Log("Leaving Start_Game_Now\n"); // 0x84C4BC
}

// ---- Wave 25b: the game start's out-of-line pieces no caller reaches
// (the converted functions above make the same steps in line).

// gamemd 0x793120 WOL::Is_User_Channel_Host(Wstring const &) (?)
bool WOL::Is_User_Channel_Host(Wstring const & name)
{
	// First_Flagged_User in line (each user copied into FlaggedUser); as
	// Is_Channel_Host with `name` (ECX) for the player's nick.
	return First_Flagged_User() != nullptr // 0xB77900, 0xB77908; 0xB777B0
		&& Game_stricmp(FlaggedUser.name, name.PeekBuffer()) == 0; // 0xB777D4; 0x7B5440; 0x7C8D20
}

// gamemd 0x793250 WOL::Open_Verify_Dialog() (?)
void WOL::Open_Verify_Dialog()
{
	void * const verify = UI::OpenDialog(Game::hInstance, 0x130, Game::hWnd, &Verify_Dialog_Proc, false); // 0xB732F0, 0xB73550; 0x775700; 0x793280
	if (verify != nullptr) {
		UI::RegisterWindow(verify, 0x130); // 0x622820 (a tail jump)
	}
}

// gamemd 0x793460 WOL::Lower_Node_Connect_Result(int, int) (?)
void WOL::Lower_Node_Connect_Result(int node, int value)
{
	if (node < NodeNameType::Array.Count) { // 0xA8DA84 (signed)
		Lower_Connect_Result(node, value); // in line, unchecked below (see FIX WOLLowerConnectResultBound)
	}
}

// gamemd 0x793A70 WOL::Send_Port_To_User(char const *, unsigned short) (?)
void WOL::Send_Port_To_User(char const * name, unsigned short port)
{
	TUser * user = nullptr; // the entry pointer, refreshed while the place is in range
	for (int u = 0; u < Users.Count; ++u) { // 0xB77900, read each round
		if (u >= 0 && u < Users.Count) {
			user = &Users.Items[u]; // 0xB77908, 0x6C bytes each
		}
		if (Game_stricmp(name, user->name) == 0) { // +0x24; 0x7C8D20
			char portText[0x100];
			portText[0] = 'Z';
			portText[1] = '4';
			std::sprintf(portText + 2, "%d", static_cast<unsigned>(port)); // 0x7C8EF4; 0x817F6C
			Debug::Log("Sending string %s to user %s\n", portText, name); // 0x84BEB8
			if constexpr (Fixes::Enabled) {
				// FIX SendPortNullChat: the executable sends through the chat
				// object unchecked (a fault with none); this sends nothing.
				if (Chat == nullptr) {
					continue;
				}
			}
			Chat->RequestPrivateGameOptions(user, portText); // 0xAC116C, slot +0x38
		}
	}
}

// gamemd 0x793B30 WOL::Send_Result_Text(int, char const *) (?)
void WOL::Send_Result_Text(int result, char const * name)
{
	char text[0x100];
	Result_Text(text, static_cast<char>(result + '0'), name); // "Z1", the digit (CL + '0'), the name strcpy'd
	Send_Public_Options(text); // logged, slot +0x3C (see FIX WOLTalkNullChat)
}

// gamemd 0x793CD0 WOL::Add_Keepalive(int) (?)
void WOL::Add_Keepalive(int row)
{
	SessionClass & session = SessionClass::Instance;
	Keepalive_Rows()[Keepalive_Count()] = row; // 0xA8E1A4, 0xA8E224: unchecked
	Restart(session.unknown_2F8C[Keepalive_Count()], 0x4B0); // +0x2F8C, 0xA8E1C4; 0x6C8C40
	++Keepalive_Count();
}

// ---- Wave 25b: two functions of the gap runs no analysis made a function
// of (ledger/gaps.tsv rows 0x79342C and 0x7936F4, after the jump tables of
// Verify_Dialog_Proc and Report_Connection_Failures); no caller reaches
// either.

// gamemd 0x793440 WOL::Close_Verify_Dialog() (?)
void WOL::Close_Verify_Dialog()
{
	void * const dialog = UI::FindDialog(0x130); // 0x775940
	if (dialog != nullptr) {
		UI::CloseDialog(dialog, 0); // 0x7757E0, a tail jump
	}
}

namespace {

// The executable's 32-bit arithmetic (add, imul) wrapping.
int Wrap_Add(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) + static_cast<unsigned>(right));
}

int Wrap_Mul(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) * static_cast<unsigned>(right));
}

} // namespace

// gamemd 0x793710 WOL::Get_Port_Blitz_Port_Number(int, int, int, int) (?)
unsigned short WOL::Get_Port_Blitz_Port_Number(int sendPort, int mangledPort, int unused, int portSpread)
{
	static_cast<void>(unused); // the first stack word, never read
	int port = Wrap_Add(sendPort, mangledPort);
	if (portSpread == 1) {
		// the sum
	} else if (portSpread == 2) {
		port = Wrap_Add(mangledPort, Wrap_Mul(sendPort, 2));
	} else if (portSpread > 1) {
		// cdq/sub/sar: the half toward zero; the and/dec/or/inc: the C
		// remainder (its sign the port's).
		port = Wrap_Add(Wrap_Add(mangledPort, Wrap_Mul(sendPort / 2, portSpread)), sendPort % 2);
	} else if (portSpread < 0) {
		if (portSpread == -100) {
			port = Wrap_Add(mangledPort, Wrap_Mul(sendPort, 100));
		} else {
			port = Wrap_Add(static_cast<int>(static_cast<unsigned>(sendPort % 2) - static_cast<unsigned>(Wrap_Mul(sendPort / 2, portSpread))), mangledPort);
		}
	}
	Debug::Log("Get_Port_Blitz_Port_Number - send port = %d, mangled_port = %d, port_spread = %d, port = %d\n", // 0x84BDC8; 0x4068E0
		sendPort, mangledPort, portSpread, port);
	unsigned short const low = static_cast<unsigned short>(port); // cmp si, 0x400 (unsigned)
	if (low < 0x400) {
		return 0x400;
	}
	return low;
}

// ---- Wave 25b: the three test nodes of the developer game start 0x7970D0
// (not converted: see wol/gamestart.h), each its only caller's.

namespace {

// A node named `name` at network 0 and node address `address` (port 0)
// made and appended to NodeNameType::Array, its Country `country`, Color
// `color`, Clan -1; then the next of PingTimes 100 and one player more.
NodeNameType * Add_Test_Node(char const * name, unsigned char const (&address)[6], int country, int color)
{
	// operator new 0x7C8E17 of 0x85 bytes, the address constructed at +0x28
	// (0x53ECB0). Modelling: the executable goes on with a null node when
	// the allocation fails; operator new throws here.
	auto * const node = static_cast<NodeNameType *>(::operator new(sizeof(NodeNameType)));
	new (node->Address) IPXAddressClass();
	CharToWideString(node->Name, name, -1); // 0x735060
	node->Clan = -1;         // +0x7B
	node->Country = country; // +0x4B
	node->Color = color;     // +0x53
	unsigned char const network[4] = {0, 0, 0, 0};
	reinterpret_cast<IPXAddressClass *>(node->Address)->Set(network, address, 0); // 0x53ED20
	// AddItem in line. Modelling: a node the list cannot take is freed;
	// the executable drops it, a leak no mod can see.
	if (!NodeNameType::Array.AddItem(node)) { // 0xA8DA74
		::operator delete(static_cast<void *>(node));
	}
	SessionClass & session = SessionClass::Instance;
	if constexpr (Fixes::Enabled) {
		// FIX TestNodePingBound: the executable writes PingTimes past its
		// eight words for a ninth player; this writes nothing there.
		if (session.MPlayerCount >= 0 && session.MPlayerCount < 8) {
			WOL::PingTimes[session.MPlayerCount] = 100; // 0xB7790C
		}
	} else {
		WOL::PingTimes[session.MPlayerCount] = 100; // 0xB7790C, unchecked
	}
	++session.MPlayerCount; // 0xA8B54C
	return node;
}

} // namespace

// gamemd 0x796DE0 WOL::Add_Ol_Cruddy_Node() (?)
void WOL::Add_Ol_Cruddy_Node()
{
	unsigned char const address[6] = {10, 2, 0x51, 0x52, 0, 0};
	Add_Test_Node("Ol Cruddy", address, 0, 3); // 0x84CC08
}

// gamemd 0x796ED0 WOL::Add_Potato_Node() (?)
void WOL::Add_Potato_Node()
{
	unsigned char const address[6] = {10, 2, 0x14, 0x61, 0, 0};
	Add_Test_Node("Potato", address, 0, 0); // 0x84CC14
}

// gamemd 0x796FC0 WOL::Add_PotatoToo_Node() (?)
void WOL::Add_PotatoToo_Node()
{
	unsigned char const address[6] = {10, 2, 0x50, 0xFA, 0, 0};
	NodeNameType * const node = Add_Test_Node("PotatoToo", address, 1, 2); // 0x84CC1C
	// Its address (three words at +0x28) becomes the router's.
	std::memcpy(static_cast<void *>(&SessionClass::Instance.RouterAddress), node->Address, 12); // 0xA8BB1C
}

// gamemd 0x7970D0 WOL::Start_Developer_Game() (?)
void WOL::Start_Developer_Game()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType & config = session.Config;
	WOLGameID = 0;                                  // 0xB779D4
	ResultsSKU = static_cast<int>(ProductSKU);      // 0xB77D6C <- 0x84A234
	Tournament = 0;                                 // 0xB779C4
	// strcpy in line, unbounded; a nick has at most 9 characters (the
	// registration form's EM_LIMITTEXT 9), as at the game start sink's copy.
	std::strcpy(PlayerName, InitialValues::g_b73e40.PeekBuffer()); // 0xB77830; 0xB73E40, 0x7B5400
	NetShare::DeleteNodes(NodeNameType::Array); // 0x5C6120; 0xA8DA74
	char computer[0x3F8]; // [esp+0x44]
	unsigned size = 0x3F7;
	if constexpr (Fixes::Enabled) {
		// FIX WOLDeveloperStartNameUnset: when GetComputerNameA fails the
		// executable compares its stack's uninitialized bytes (garbage C++
		// cannot reproduce); this compares an empty name then.
		computer[0] = 0;
	}
	Platform::Get_Computer_Name(computer, &size); // 0x7E1194, its answer dropped
	bool steveT3 = false; // [esp+0x13]
	if (Game_stricmp(computer, "STEVE-T3") == 0) { // 0x7C8D20; 0x84CC34
		Add_PotatoToo_Node(); // 0x796FC0
		Add_Ol_Cruddy_Node(); // 0x796DE0
		Add_Potato_Node();    // 0x796ED0
		steveT3 = true;
	} else {
		if (Game_stricmp(computer, "STEVE-T2") == 0) { // 0x84CC28
			Add_Potato_Node();
			Add_Ol_Cruddy_Node();
		} else {
			Add_Ol_Cruddy_Node();
			Add_Potato_Node();
		}
		Add_PotatoToo_Node();
	}
	// The other nodes as UDP broadcast addresses through the Winsock
	// interface (0x887628), unchecked. Quirk kept: each node's address is
	// read (0x53EDA0) and dropped; the address given is always the text
	// "xxx.xxx.xxx.xxx" (0x82E108 and zeros, 0x20 bytes) and the port 0.
	WinsockInterfaceClass * const winsock = WinsockInterfaceClass::Instance;
	bool haveInterface = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLDeveloperStartNullInterface: the executable calls slots 12
		// and 11 of a null Winsock interface (a fault with none); this adds
		// nothing then.
		haveInterface = winsock != nullptr;
	}
	if (haveInterface) {
		winsock->Slot_12(); // slot 12 (+0x30): the addresses forgotten
	}
	char const address[0x20] = "xxx.xxx.xxx.xxx";
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each pass
		unsigned char network[4]; // [esp+0x38]
		unsigned char node[8];    // [esp+0x3C]
		reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address)->Get(network, node); // +0x28; 0x53EDA0
		if (haveInterface) {
			winsock->Slot_11(address, 0); // slot 11 (+0x2C)
		}
	}
	GamePhase = 2; // 0xB77E28
	Debug::Log("Starting a %d player game.\n", session.MPlayerCount); // 0x84ADDC; 0xA8B54C
	CharToWideString(session.MasterPlayerName, "PotatoToo", -1); // 0x735060; 0xA8E258, 0x84CC1C
	session.MasterPlayerID = -1; // 0xA8E2AC
	session.idxSide = 0;         // 0xA8B3AC
	Unsorted::Seed = 1;          // 0xA8ED94
	Unsorted::TechLevel = 10;    // 0x822CF4
	config.UnitCount = 10;       // 0xA8B270
	config.Money = 10000;        // 0xA8B25C
	config.FogOfWar = false;          // 0xA8B31F
	config.BridgeDestruction = true;  // 0xA8B260
	config.Crates = true;             // 0xA8B261
	config.MCVRedeploy = true;        // 0xA8B320
	config.AlliesAllowed = true;      // 0xA8B31C
	config.HarvesterTruce = false;    // 0xA8B31D
	config.Bases = true;              // 0xA8B258
	config.CaptureTheFlag = false;    // 0xA8B31E
	config.AIPlayers = 0;             // 0xA8B274
	config.AIDifficulty = 0;          // 0xA8B278
	config.ShortGame = true;          // 0xA8B262
	config.SWAllowed = true;          // 0xA8B263
	config.BuildOffAlly = false;      // 0xA8B264
	config.MultiEngineer = true;      // 0xA8B26C
	config.ScenarioIndex = 1;         // 0xA8B254
	config.GameSpeed = 0;             // 0xA8B268
	NetShare::Choose_Scenario(1); // 0x5E7BF0 (the index in ECX), its answer dropped
	config.GameSpeed = 2;
	GameOptionsClass::Instance.GameSpeed = 2; // 0xA8EB60
	ScenarioClass::Instance->TechLevel = config.ScenarioIndex; // +0x1254; 0xA8B230, re-read
	Game::Network::FrameSendRate = 5; // 0xA8B554
	switch (config.GameSpeed) { // re-read (2 here); the table 0x7975AC
	case 0:
		Game::Network::MaxAhead = 40; // 0xA8B550
		session.PrecalcDesiredFrameRate = 60; // 0xA8B570
		Game::Network::FrameSendRate = 10;
		break;
	case 1:
		Game::Network::MaxAhead = 40;
		session.PrecalcDesiredFrameRate = 45;
		Game::Network::FrameSendRate = 10;
		break;
	case 2:
		Game::Network::MaxAhead = 30;
		session.PrecalcDesiredFrameRate = 30;
		break;
	case 3:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 20;
		break;
	case 4:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 15;
		break;
	case 5:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 12;
		break;
	default:
		Game::Network::MaxAhead = 10;
		session.PrecalcDesiredFrameRate = 10;
		break;
	}
	session.PrecalcMaxAhead = 0; // 0xA8B56C
	if (!steveT3) {
		session.PrecalcDesiredFrameRate = 0;
	}
	// The worst ping of the nodes (signed compares from 0); three nodes
	// here, within PingTimes.
	int worst = 0;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if (PingTimes[i] > worst) { // 0xB7790C
			worst = PingTimes[i];
		}
	}
	Game::Network::LatencyFudge = 1; // 0xA8DB9C
	if (worst == 0 || worst == 1000) {
		session.PrecalcDesiredFrameRate = 0;
		Debug::Log("Ping times not available\n"); // 0x82E0B4
	} else {
		Debug::Log("Max ping is %d ms\n", worst); // 0x82E0D0
		if (worst > 1000) {
			Game::Network::LatencyFudge = 2;
		} else if (worst < 600) {
			Game::Network::LatencyFudge = 1;
		}
		// The worst ping in frames (60 a second), and 120% of it added
		// (signed divisions, toward zero).
		int retry = worst * 60 / 1000;
		retry += retry * 120 / 100;
		IPXManagerClass::Instance.SetTiming(retry, -1, retry * 8, true); // 0x540C60; 0xA8E9C0
		if (steveT3) {
			IPXManagerClass::Instance.SetSecondaryTiming(5, -1, 0x78); // 0x540D80
			unsigned ahead = 0;
			switch (Game::Network::LatencyFudge) { // the table 0x7975C4
			case 0:
			case 1:
				ahead = static_cast<unsigned>(Game::Network::MaxAhead);
				break;
			case 2:
				ahead = static_cast<unsigned>(Game::Network::MaxAhead)
					+ (static_cast<unsigned>(Game::Network::MaxAhead) >> 1);
				break;
			case 3:
				ahead = static_cast<unsigned>(Game::Network::MaxAhead) * 2;
				break;
			default:
				ahead = static_cast<unsigned>(session.PrecalcMaxAhead);
				break;
			}
			session.PrecalcMaxAhead = static_cast<int>(ahead / 10 * 10);
		}
	}
	Debug::Log("PrecalcMaxAhead is %d\n", session.PrecalcMaxAhead); // 0x84C578
	Debug::Log("PrecalcDesiredFrameRate is %d\n", session.PrecalcDesiredFrameRate); // 0x84C558
	Debug::Log("LatencyFudge is %d\n", Game::Network::LatencyFudge); // 0x820C54
	Debug::Log("FrameSendRate is %d\n", Game::Network::FrameSendRate); // 0x84C540
	session.MaxMaxAhead = Game::Network::MaxAhead; // 0xA8B568
	std::memset(static_cast<void *>(session.MPStats), 0, 0xD0 * 4); // 0xA8B574, rep stosd 0xD0 words
	// The four ports of the executable's data written back to their
	// values (1234 to 1237, 0x841F30 to 0x841F3C): the first three are
	// constants here (UDPInterfaceClass), only the route server's is a
	// variable (as in Start_Game_Now).
	RouteServer::Port = 0x4D5; // 0x841F3C
	GameOptionsClass::Instance.GameSpeed = config.GameSpeed; // 0xA8EB60
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	Squad1[0] = 0; // 0xB77A04
	Squad2[0] = 0; // 0xB76568
	NetShare::Pregame_Setup(); // 0x5E7460
}
