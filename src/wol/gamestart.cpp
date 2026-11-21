// The internet game's start (wol/gamestart.h), wave 21w (WOL pass).

#include "wol/gamestart.h"

#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "pending/seams_wol.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/pending.h"
#include "session/globalpackettype.h"
#include "session/netsharechat.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"

#include <cstdarg>
#include <cstddef>
#include <cstring>
#include <ctime>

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

// strcat (0x7D4C00, inline) of `text` onto a squad list. Deliberate
// bound: the executable writes on past the global.
template<std::size_t N>
void Append(char (&out)[N], char const * text)
{
	std::size_t length = std::strlen(out);
	while (*text != 0 && length + 1 < N) {
		out[length++] = *text++;
	}
	out[length] = 0;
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
	// Deliberate guard: a node past the eighth reads past the check box
	// table and NodeConnected in the executable.
	if (node >= 8) {
		return;
	}
	void * const dialog = UI::FindDialog(0x130); // 0x775940
	if (dialog == nullptr) {
		return;
	}
	void * const box = Platform::Get_Dialog_Item(dialog, NodeCheckIds[node]); // 0x7E14A8; 0x84A1F0
	NodeConnected[node] = 1; // 0xB75F54
	Platform::Send_Message(box, 0xF1, 1, 0); // 0x7E14A4; BM_SETCHECK
	Platform::Post_Message(dialog, 0xF, 0, 0); // 0x7E14AC; WM_PAINT
}

// The verification dialog's procedure: 0x793280 is not in the ledger.
std::intptr_t WOL::Verify_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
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
			// Deliberate guard: a node past the eighth reads past the table.
			if (i >= 8) {
				break;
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
			// Deliberate guard: the executable reads a missing node's address
			// through null.
			if (host != nullptr) {
				unsigned char network[4] = {};
				unsigned char address[6] = {};
				reinterpret_cast<IPXAddressClass const *>(host->Address)->Get(network, address); // +0x28; 0x53EDA0
				session.RouterAddress.Set(network, address, 0); // 0xA8BB1C; 0x53ED20
			}
		}
		int average = 0;
		// Deliberate guard: the executable calls through a null NetUtil.
		if (NetUtil != nullptr) {
			NetUtil->GetAvgPing(user.ipaddr, &average); // slot +0x20; +0x18
		}
		if (average < 0) {
			average = 0;
		}
		// Deliberate guard: a ninth player writes past PingTimes in the
		// executable.
		if (session.MPlayerCount >= 0 && session.MPlayerCount < 8) {
			PingTimes[session.MPlayerCount] = average; // 0xB7790C
		}
		++session.MPlayerCount;
	}
	// Deliberate guard: the executable calls through a null interface.
	WinsockInterfaceClass * const network = WinsockInterfaceClass::Instance; // 0x887628
	if (network != nullptr) {
		network->Slot_12(); // +0x30
	}
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		Debug::Log("Adding broadcast address %s\n",
			reinterpret_cast<IPXAddressClass const *>(node->Address)->AsString(nullptr)); // 0x83D9DC; 0x53F0E0
		if (network != nullptr) {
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
	Seam::NetShare_Download_Preview(); // 0x5E7920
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
		// Deliberate guard: a node past the eighth reads past ConnectResults.
		int const result = i < 8 ? ConnectResults[i] : -1; // 0xB73BB4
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

// pending 0x7947B0 WOL::Verify_Connection_Paths() (?)
bool WOL::Verify_Connection_Paths()
{
	return Pending::Call<bool>(0x7947B0);
}

// pending 0x795CD0 WOL::Negotiate_Scenario_Transfer(bool) (?)
int WOL::Negotiate_Scenario_Transfer(bool verified)
{
	return Pending::Call<int>(0x795CD0, verified);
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
	// Deliberate guard: the executable calls through a null interface.
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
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
			Seam::NetShare_Message_Box(Wonline_Text("TXT_SCENARIOS_DO_NOT_MATCH", 0x4F44), 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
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
		// Deliberate guard: the executable calls through a null Chat.
		if (Chat != nullptr) {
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
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		// Deliberate guard: a node past the eighth reaches past Ports.
		if (i < 8 && session.Ports[i] == 0) { // 0xA8E2B2
			session.Ports[i] = static_cast<unsigned short>(UDPInterfaceClass::GamePort); // 0x841F30
		}
	}
	if (First_Flagged_User() != nullptr) {
		for (int i = 0; i < NodeNameType::Array.Count; ++i) {
			if (Game_stricmp(WideToCharRing(NodeNameType::Array.Items[i]->Name), FlaggedUser.name) == 0) { // 0x7350C0; 0xB777D4
				if (i < 8) {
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
				// Deliberate guard: a seventeenth user reads past GameSeats
				// (taken as side 0 here).
				int const side = i < 16 ? GameSeats[i].Side : 0; // 0xB76E58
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
	if (Chat != nullptr) {
		Chat->RequestChannelLeave();
	}
	NetShare::Pregame_Setup(); // 0x5E7460
	StartRequested = false;
	StartingGame = false;
	Debug::Log("Leaving Start_Game_Now\n"); // 0x84C4BC
}
