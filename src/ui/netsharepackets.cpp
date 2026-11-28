// The LAN lobby's packets and set-up (ui/netshare.h), wave 21b (middle
// range). Named by behavior.

#include "ui/netshare.h"

#include "game/game.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "pending/seams_middle.h"
#include "wol/accept.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/netsharemarks.h"
#include "session/netsharequery.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstring>

namespace {

char const NetDlg2File[] = "D:\\ra2mdpost\\netdlg2.cpp"; // 0x831288

// A global packet of 0x1C7 bytes, zeroed, with `command` and the
// session's Handle (strcpy) at +0x04.
struct LobbyPacket
{
	unsigned char Bytes[0x1C7] = {};

	explicit LobbyPacket(int command, char const * name)
	{
		std::memcpy(Bytes, &command, sizeof command);
		std::strcpy(reinterpret_cast<char *>(Bytes + 0x04), name);
	}

	// Sent without acknowledgement to everyone, then to DestNet when the
	// session has a destination network.
	void Broadcast()
	{
		IPXManagerClass::Instance.Send_Global_Message(Bytes, 0x1C7, 0, nullptr, 0, 0); // 0xA8E9C0; 0x5410F0
		if (SessionClass::Instance.HasDestNet != 0) { // 0xA8D5FC
			IPXManagerClass::Instance.Send_Global_Message(Bytes, 0x1C7, 0, &SessionClass::Instance.DestNet, 0, 0); // 0xA8D600
		}
	}
};

// A countdown restarted on the system clock: StartTime now, the Clock word
// taken from a fresh SystemTimer on the stack (it holds none here),
// TimeLeft `ticks`.
void Restart(CDTimerClass & timer, int ticks)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.Clock = 0;
	timer.TimeLeft = ticks;
}

// swprintf (0x7CA564) into `out` (`capacity` characters with the NUL; the
// original is unbounded).
void Format_Wide(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x5DAF30 NetShare::Send_Slot_List() (?)
void NetShare::Send_Slot_List()
{
	unsigned char packet[0x1C7] = {}; // rep stosd 0x71 words, stosw, stosb
	int const command = 0x16;
	std::memcpy(packet, &command, sizeof command);
	std::strcpy(reinterpret_cast<char *>(packet + 0x04), SessionClass::Instance.Handle); // 0xA8B380
	// BuildRowsText writes the text in place at +0x2F; the rows' text (at
	// most 8 names of 20 characters with their commas) fits the 0x198 bytes.
	WideChar rows[0xCC] = {};
	BuildRowsText(rows); // 0x5E8DC0
	std::memcpy(packet + 0x2F, rows, sizeof rows);
	int const count = NodeNameType::Array.Count; // 0xA8DA84, read once
	for (int i = 1; i < count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		IPXManagerClass::Instance.Send_Global_Message(packet, 0x1C7, 1,
			reinterpret_cast<IPXAddressClass const *>(node->Address), 0, 0); // 0xA8E9C0; 0x5410F0; +0x28
		Game::CallBack(); // 0x48D080
	}
}

// gamemd 0x5DB600 NetShare::Send_Kick(NodeNameType *) (?)
void NetShare::Send_Kick(NodeNameType * node)
{
	GlobalPacketType & packet = SessionClass::Instance.GlobalReceivePacket; // +0x2400, 0xA8D638
	packet = GlobalPacketType{}; // the executable memsets all 0x1C7 bytes
	packet.Command = 8;
	packet.ChatMask = 4; // 0xA8D667, the byte at +0x2F
	IPXManagerClass::Instance.Send_Global_Message(&packet, 0x1C7, 1,
		reinterpret_cast<IPXAddressClass const *>(node->Address), 0, 0); // +0x28; 0x5410F0
}

// gamemd 0x5DB650 NetShare::LobbyRowsInUse(int, bool, bool) (?)
bool NetShare::LobbyRowsInUse(int start, bool ignoreComputers, bool ignoreObservers)
{
	return RowsInUse(UI::FindDialog(0xBC), start, ignoreComputers, ignoreObservers); // 0x775940; 0x5EC880
}

// gamemd 0x5DB680 NetShare::Init_Lobby_Network() (?)
bool NetShare::Init_Lobby_Network()
{
	if (IPXManagerClass::Instance.Init() == 0) { // 0xA8E9C0; 0x540A80
		return false;
	}
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4 && session.HasDestNet != 0) { // +0x00; +0x23C4
		unsigned char network[4] = {};
		unsigned char node[8] = {};
		session.DestNet.Get(network, node); // +0x23C8; 0x53EDA0
		// The executable pushes the address of `network`; the callee does
		// not read its argument (as in Game::Network::Init).
		int number = 0;
		std::memcpy(&number, network, sizeof number);
		IPXManagerClass::Instance.Clear_Global_Translation(number); // 0x542FC0
	}
	MakePlaceholders(); // 0x5E87A0
	ClearOptionTexts(); // 0x5E8B40
	ResetRowsAndAI();   // 0x5E8B60
	return true;
}

// gamemd 0x5DF9E0 NetShare::Broadcast_Lobby_Packets(bool, bool, bool, bool) (?)
void NetShare::Broadcast_Lobby_Packets(bool announce, bool join, bool present, bool restart)
{
	// The three countdowns are function statics (guard bits 1, 2 and 4 of
	// 0xAC01BC; their atexit destructors do nothing): started now with
	// nothing left, so each has run out.
	static CDTimerClass announceTimer = [] { // 0xAC0220
		CDTimerClass timer;
		timer.StartTime = static_cast<int>(SystemTimer::GetTime());
		timer.TimeLeft = 0;
		return timer;
	}();
	static CDTimerClass joinTimer = [] { // 0xAC0200
		CDTimerClass timer;
		timer.StartTime = static_cast<int>(SystemTimer::GetTime());
		timer.TimeLeft = 0;
		return timer;
	}();
	static CDTimerClass presentTimer = [] { // 0xABFF70
		CDTimerClass timer;
		timer.StartTime = static_cast<int>(SystemTimer::GetTime());
		timer.TimeLeft = 0;
		return timer;
	}();
	if (restart) {
		Restart(announceTimer, 0x78);
		Restart(joinTimer, 0x23);
		Restart(presentTimer, 0x53);
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (announceTimer.GetSystemTimeLeft() == 0 || announce) {
		Restart(announceTimer, 0x78);
		if (UI::GetTopDialogValue() != 0xBC || announce) { // 0x775B20
			LobbyPacket(0, session.Handle).Broadcast(); // 0xA8B380
		}
	}
	// The timer is asked only for a selection past the list's first entry
	// (the lobby); `join` sends whatever the selection.
	bool const listed = PlayerListMode >= 1 && PlayerListMode < session.unknown_vector_2824.Count; // 0xAC0260; 0xA8DA6C
	if (join || (listed && joinTimer.GetSystemTimeLeft() == 0)) {
		Restart(joinTimer, 0x23);
		bool send = true;
		if constexpr (Fixes::Enabled) {
			// FIX NetShareJoinSelectionBound: the executable reads the
			// game at Items[PlayerListMode] for any selection (past the
			// list, or -1 with an empty list: a word outside the vector's
			// storage, then its name); this sends nothing for one outside.
			send = PlayerListMode >= 0 && PlayerListMode < session.unknown_vector_2824.Count;
		}
		if (send) {
			NodeNameType const * const game = session.unknown_vector_2824.Items[PlayerListMode]; // 0xA8DA60
			LobbyPacket(2, WideToCharRing(game->Name)).Broadcast(); // 0x7350C0
		}
	}
	if ((presentTimer.GetSystemTimeLeft() == 0 && LobbyState < 2) || present) { // 0xAC0264
		Restart(presentTimer, 0x53);
		LobbyPacket packet(4, session.Handle);
		std::memcpy(packet.Bytes + 0x2F, &session.UniqueID, sizeof(int));    // +0x144, 0xA8B37C
		std::memcpy(packet.Bytes + 0x33, &session.PlayerColor, sizeof(int)); // +0x15C, 0xA8B394
		packet.Broadcast();
	}
}

// gamemd 0x5DB9B0 NetShare::Refresh_Game_List() (?)
void NetShare::Refresh_Game_List()
{
	if (UI::GetTopDialogValue() != 0xBB) { // 0x775B20
		return;
	}
	void * const dialog = UI::GetTopDialog(); // 0x775B10
	void * const list = Platform::Get_Dialog_Item(dialog, 0x549);
	DynamicVectorClass<NodeNameType *> & games = SessionClass::Instance.unknown_vector_2824; // +0x2824, 0xA8DA5C
	if (PlayerListMode >= games.Count) { // 0xAC0260; 0xA8DA6C
		PlayerListMode = games.Count - 1;
		Broadcast_Lobby_Packets(false, true, false, false); // 0x5DF9E0
	}
	if (PlayerListMode < 0) {
		PlayerListMode = 0;
	}
	std::intptr_t const top = Platform::Send_Dialog_Item_Message(dialog, 0x549, 0x18E, 0, 0); // LB_GETTOPINDEX
	Platform::Send_Dialog_Item_Message(dialog, 0x549, 0x49D, 0, 1);
	Platform::Send_Message(list, 0x184, 0, 0); // LB_RESETCONTENT
	Platform::Send_Message(list, 0x4CD, 0,
		reinterpret_cast<std::intptr_t>(StringTable::LoadString("TXT_LOBBY", nullptr, NetDlg2File, 0x1FC))); // 0x8312F0; 0x734E60
	WideChar line[0x50]; // 160 bytes
	for (int i = 1; i < games.Count; ++i) {
		NodeNameType const * const game = games.Items[i]; // 0xA8DA60
		// (?) The game's flag, a byte the game list's receiver keeps at
		// +0x34 (inside the node's address bytes).
		bool const flagged = reinterpret_cast<unsigned char const *>(game)[0x34] != 0;
		WideChar const * const format = flagged
			? StringTable::LoadString("TXT_THATGUYS_GAME", nullptr, NetDlg2File, 0x202)          // 0x8312DC
			: StringTable::LoadString("TXT_THATGUYS_GAME_BRACKET", nullptr, NetDlg2File, 0x204); // 0x8312C0
		Format_Wide(line, 0x50, format, game->Name); // swprintf 0x7CA564: the node, its name at +0x00
		Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(line));
	}
	Platform::Send_Dialog_Item_Message(dialog, 0x549, 0x186, static_cast<std::uintptr_t>(PlayerListMode), 0); // LB_SETCURSEL
	Platform::Send_Dialog_Item_Message(dialog, 0x549, 0x197, static_cast<std::uintptr_t>(top), 0); // LB_SETTOPINDEX
	Platform::Send_Dialog_Item_Message(dialog, 0x549, 0x49D, 0, 0);
	void * const again = Platform::Get_Dialog_Item(dialog, 0x549);
	Platform::Invalidate_Rect(again, nullptr, 0);
	Platform::Update_Window(again);
}

// gamemd 0x5E36E0 NetShare::Request_Accept() (?)
void NetShare::Request_Accept()
{
	SessionClass::Instance.unknown_2878 = true; // +0x2878, 0xA8DAB0
	if (WOL::Chat != nullptr) { // 0xAC116C
		WOL::Ask_Guest_To_Accept(); // 0x7A2750
		return;
	}
	Ask_Guest_To_Accept(); // 0x5E2340
}
