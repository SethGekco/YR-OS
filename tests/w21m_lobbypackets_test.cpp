// Wave 21b (middle range): the LAN lobby's packets and set-up. The slot
// list sent to the other players (NetShare::Send_Slot_List), a player
// kicked (Send_Kick), the rows in use on the lobby dialog (LobbyRowsInUse),
// the lobby's network started (Init_Lobby_Network), the periodic
// broadcasts (Broadcast_Lobby_Packets), the game list refreshed
// (Refresh_Game_List) and the accept request (Request_Accept).
//
// Expected values by hand from the disassembly. The packets go through
// IPXManagerClass to a channel of this test's that keeps each one (its
// bytes, the address's node byte 3 or -1 for a broadcast, the
// acknowledgement flag). The dialog's controls are stand-ins: GetDlgItem
// answers 0x10000 + the id (none for the chat output 0x53F), and the
// messages are recorded. The broadcasts' countdowns run on the real
// system clock (16 ms ticks): the cases are ordered so that only the
// countdowns started expired on the first call, or one restarted 35 ticks
// before a pause of 0.7 s, have run out; the others are blocked by the
// top dialog 0xBC or by LobbyState 2 where a slow machine could let them
// run out. The rows' text in the slot list is BuildRowsText's (verified
// by w21k_lobbyrows_test), built again here. The accept request's
// internet path runs the real WOL::Ask_Guest_To_Accept (converted in wave
// 22w; checked by its effects here), its lower-casing seam 0x7B7740 handled.
// VERIFIES 0x5DAF30
// VERIFIES 0x5DB600
// VERIFIES 0x5DB650
// VERIFIES 0x5DB680
// VERIFIES 0x5DF9E0
// VERIFIES 0x5DB9B0
// VERIFIES 0x5E36E0
#include "w19n_fakechat.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/globalpackettype.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "winsock/winsockinterfaceclass.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// --- the channel ----------------------------------------------------------------

struct Sent
{
	std::vector<unsigned char> Bytes;
	int Node;
	int Ack;
};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1, ack_req});
		return 1;
	}

	std::vector<Sent> Sends;
};

Channel * channel = nullptr;

int Int_At(std::vector<unsigned char> const & bytes, std::size_t at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, sizeof value);
	return value;
}

char const * Text_At(std::vector<unsigned char> const & bytes, std::size_t at)
{
	return reinterpret_cast<char const *>(bytes.data() + at);
}

// Every byte of `bytes` is zero outside [from, from + length) of `keep`.
bool Zero_Except(std::vector<unsigned char> const & bytes, std::vector<std::pair<std::size_t, std::size_t>> keep)
{
	for (std::size_t i = 0; i < bytes.size(); ++i) {
		bool kept = false;
		for (auto const & range : keep) {
			kept = kept || (i >= range.first && i < range.first + range.second);
		}
		if (!kept && bytes[i] != 0) {
			return false;
		}
	}
	return true;
}

// The join requests (command 2) among the packets sent: the other two
// broadcasts may come due while the game list is refreshed.
std::vector<Sent> Joins()
{
	std::vector<Sent> joins;
	for (Sent const & sent : channel->Sends) {
		if (Int_At(sent.Bytes, 0) == 2) {
			joins.push_back(sent);
		}
	}
	return joins;
}

// --- the string table ------------------------------------------------------------

void Load_Strings()
{
	// Sorted as _stricmp sorts them (the table is searched with bsearch).
	static char const * const labels[4] = {"GUI:HostGameStartJoiner", "TXT_LOBBY", "TXT_THATGUYS_GAME",
		"TXT_THATGUYS_GAME_BRACKET"};
	static char16_t const * const texts[4] = {u"start?", u"Lobby", u"%s's game", u"[%s]"};
	StringTable::Labels = new CSFLabel[4]{};
	StringTable::Values = new WideChar *[4];
	StringTable::ExtraValues = new char *[4];
	for (int i = 0; i < 4; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 4;
	StringTable::ValueCount = 4;
	StringTable::IsLoaded = true;
}

// --- the dialogs' controls ---------------------------------------------------------

char lobbyWindow = 0;
char listWindow = 0;
void * const Lobby = &lobbyWindow;
void * const GameList = &listWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::vector<std::string> Messages;     // "id message wParam lParam" (texts narrowed)
std::vector<void *> ItemDialogs;        // the dialogs GetDlgItem was asked of
std::intptr_t RowData[8] = {};           // CB_GETITEMDATA per row combo (0x411 + the row)
int Redraws = 0;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		ItemDialogs.push_back(dialog);
		return id == 0x53F ? nullptr : WindowOf(id);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (message == 0x147) { // CB_GETCURSEL
			return 0;
		}
		if (message == 0x150) { // CB_GETITEMDATA: the row combos are 0x411 .. 0x418 (RowControlId)
			int const row = id - 0x411;
			return row >= 0 && row < 8 ? RowData[row] : -1;
		}
		std::string line = std::to_string(id) + " " + std::to_string(message) + " " + std::to_string(wParam) + " ";
		if (message == 0x4CD) {
			line += Narrow(reinterpret_cast<WideChar const *>(lParam));
		} else {
			line += std::to_string(lParam);
		}
		Messages.push_back(line);
		return message == 0x18E ? 3 : 0; // LB_GETTOPINDEX: 3
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		Messages.push_back(std::to_string(IdOf(window)) + " invalidate");
		return 1;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		Messages.push_back(std::to_string(IdOf(window)) + " update");
		++Redraws;
		return 1;
	};
}

// One dialog on the stack, pushed with `value`.
void Top(void * window, int value)
{
	UI::DialogStack[0].Window = window;
	UI::DialogStack[0].Value = value;
	UI::DialogCount = 1;
	UI::TopDialog = window;
	UI::TopDialogValue = value;
}

void No_Dialog()
{
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
}

// --- the nodes ------------------------------------------------------------------

NodeNameType me{};
NodeNameType ann{};
NodeNameType bob{};
NodeNameType lobbyEntry{}; // the game list's first entry
NodeNameType gameOne{};
NodeNameType gameTwo{};
NodeNameType openSlot{};
NodeNameType closedSlot{};
NodeNameType easySlot{};
NodeNameType normalSlot{};
NodeNameType hardSlot{};
NodeNameType waitingSlot{};
NodeNameType observerSlot{};

void Name(NodeNameType & node, char16_t const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	node.Name[i] = 0;
}

void Set_Node(NodeNameType & node, char16_t const * name, unsigned char address)
{
	node = NodeNameType{};
	Name(node, name);
	IPXAddressClass ipx;
	std::memset(static_cast<void *>(&ipx), 0, sizeof ipx);
	ipx.NetworkNumber[0] = 0x34;
	ipx.NodeAddress[0] = 10;
	ipx.NodeAddress[3] = address;
	std::memcpy(node.Address, &ipx, sizeof ipx);
}

void Standard()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	Name(openSlot, u"o");
	Name(closedSlot, u"c");
	Name(easySlot, u"e");
	Name(normalSlot, u"n");
	Name(hardSlot, u"h");
	Name(waitingSlot, u"w");
	Name(observerSlot, u"b");
	Set_Node(me, u"Me", 1);
	Set_Node(ann, u"Ann", 2);
	Set_Node(bob, u"Bob", 3);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&ann);
	NodeNameType::Array.AddItem(&bob);
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const rows[8] = {&ann, &me, &openSlot, &bob, &closedSlot, &openSlot, &openSlot, &observerSlot};
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = rows[row];
	}
	session.GameMode = 0;
	session.MPGameMode = nullptr;
	session.HasDestNet = 0;
	std::strcpy(session.Handle, "Me");
	session.UniqueID = 0x12345678;
	session.PlayerColor = 6;
	channel->Sends.clear();
	Messages.clear();
	ItemDialogs.clear();
	Redraws = 0;
}

// --- the cases --------------------------------------------------------------------

void TestSlotList()
{
	Standard();
	NetShare::Send_Slot_List();
	WideChar rows[0xCC] = {};
	NetShare::BuildRowsText(rows);
	Check("slot list: one packet to each node but the first, acknowledged", channel->Sends.size() == 2
		&& channel->Sends[0].Node == 2 && channel->Sends[1].Node == 3 && channel->Sends[0].Ack == 1
		&& channel->Sends[1].Ack == 1);
	for (Sent const & sent : channel->Sends) {
		std::size_t const text = std::char_traits<char16_t>::length(reinterpret_cast<char16_t const *>(rows));
		Check("slot list: 0x1C7 bytes, command 0x16, the handle, the rows' text",
			sent.Bytes.size() == 0x1C7 && Int_At(sent.Bytes, 0) == 0x16 && std::strcmp(Text_At(sent.Bytes, 4), "Me") == 0
			&& std::memcmp(sent.Bytes.data() + 0x2F, rows, (text + 1) * sizeof(WideChar)) == 0
			&& Zero_Except(sent.Bytes, {{0, 1}, {4, 2}, {0x2F, (text + 1) * sizeof(WideChar)}}) && text > 0);
	}
	// Only this computer: nothing sent.
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	channel->Sends.clear();
	NetShare::Send_Slot_List();
	Check("slot list: alone, nothing", channel->Sends.empty());
}

void TestKick()
{
	Standard();
	GlobalPacketType & buffer = SessionClass::Instance.GlobalReceivePacket;
	std::memset(static_cast<void *>(&buffer), 0xAB, sizeof buffer);
	NetShare::Send_Kick(&bob);
	Check("kick: one packet to the node, acknowledged", channel->Sends.size() == 1 && channel->Sends[0].Node == 3
		&& channel->Sends[0].Ack == 1 && channel->Sends[0].Bytes.size() == 0x1C7);
	if (channel->Sends.size() == 1) {
		std::vector<unsigned char> const & bytes = channel->Sends[0].Bytes;
		Check("kick: command 8, the byte 4 at +0x2F, the rest zero", Int_At(bytes, 0) == 8 && bytes[0x2F] == 4
			&& Zero_Except(bytes, {{0, 1}, {0x2F, 1}}));
	}
	Check("kick: the session's packet buffer was the packet", buffer.Command == 8 && buffer.ChatMask == 4
		&& buffer.Name[0] == 0 && buffer.Color == 0);
}

void TestRowsInUse()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	NetShare::ObserverRow = -1;
	char other = 0;
	// The lobby (0xBC) under another dialog: its rows are read.
	UI::DialogStack[0] = UI::DialogStackEntry{Lobby, 0xBC};
	UI::DialogStack[1] = UI::DialogStackEntry{&other, 0xBB};
	UI::DialogCount = 2;
	UI::TopDialog = &other;
	UI::TopDialogValue = 0xBB;
	for (std::intptr_t & data : RowData) {
		data = reinterpret_cast<std::intptr_t>(&openSlot);
	}
	RowData[3] = reinterpret_cast<std::intptr_t>(&bob);
	bob.Country = 2;
	Check("rows in use: a player at row 3", NetShare::LobbyRowsInUse(0, false, false));
	Check("rows in use: the lobby dialog's combos", !ItemDialogs.empty() && ItemDialogs[0] == Lobby);
	Check("rows in use: from row 4 on, none", !NetShare::LobbyRowsInUse(4, false, false));
	// An observer counts with a game mode unless ignored; without one it never does.
	bob.Country = -3;
	Check("rows in use: an observer without a game mode", !NetShare::LobbyRowsInUse(0, false, false));
	for (std::intptr_t & data : RowData) {
		data = -1;
	}
	No_Dialog();
	ItemDialogs.clear();
	Check("rows in use: no lobby, nothing", !NetShare::LobbyRowsInUse(0, false, false));
	Check("rows in use: no lobby, the null dialog asked", !ItemDialogs.empty() && ItemDialogs[0] == nullptr);
	(void)session;
}

void TestBroadcasts()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	session.unknown_vector_2824.Clear();
	Set_Node(lobbyEntry, u"Lobby", 0);
	Set_Node(gameOne, u"First", 0);
	Set_Node(gameTwo, u"Second", 0);
	session.unknown_vector_2824.AddItem(&lobbyEntry);
	session.unknown_vector_2824.AddItem(&gameOne);
	session.unknown_vector_2824.AddItem(&gameTwo);

	// The first call: every countdown has run out. The lobby (0xBC) on top
	// stops the query, LobbyState 2 the presence; game 1 is selected.
	Top(Lobby, 0xBC);
	NetShare::LobbyState = 2;
	NetShare::PlayerListMode = 1;
	NetShare::Broadcast_Lobby_Packets(false, false, false, false);
	Check("broadcasts: first call, only the join request", channel->Sends.size() == 1);
	if (channel->Sends.size() == 1) {
		std::vector<unsigned char> const & bytes = channel->Sends[0].Bytes;
		Check("broadcasts: join request, broadcast, game 1's name", channel->Sends[0].Node == -1
			&& channel->Sends[0].Ack == 0 && bytes.size() == 0x1C7 && Int_At(bytes, 0) == 2
			&& std::strcmp(Text_At(bytes, 4), "First") == 0 && Zero_Except(bytes, {{0, 1}, {4, 5}}));
	}

	// The presence's countdown was not restarted (nothing sent): it goes as
	// soon as LobbyState drops; the query's and the join's were.
	channel->Sends.clear();
	No_Dialog();
	NetShare::LobbyState = 0;
	NetShare::Broadcast_Lobby_Packets(false, false, false, false);
	Check("broadcasts: second call, only the presence", channel->Sends.size() == 1);
	if (channel->Sends.size() == 1) {
		std::vector<unsigned char> const & bytes = channel->Sends[0].Bytes;
		Check("broadcasts: presence, the handle, UniqueID and colour", channel->Sends[0].Node == -1
			&& Int_At(bytes, 0) == 4 && std::strcmp(Text_At(bytes, 4), "Me") == 0 && Int_At(bytes, 0x2F) == 0x12345678
			&& Int_At(bytes, 0x33) == 6 && Zero_Except(bytes, {{0, 1}, {4, 2}, {0x2F, 8}}));
	}
	channel->Sends.clear();
	NetShare::LobbyState = 2;
	Top(Lobby, 0xBC);
	NetShare::Broadcast_Lobby_Packets(false, false, false, false);
	Check("broadcasts: all counting down, nothing", channel->Sends.empty());

	// `announce` sends the query even under the lobby.
	NetShare::Broadcast_Lobby_Packets(true, false, false, false);
	Check("broadcasts: announce", channel->Sends.size() == 1 && Int_At(channel->Sends[0].Bytes, 0) == 0
		&& std::strcmp(Text_At(channel->Sends[0].Bytes, 4), "Me") == 0
		&& Zero_Except(channel->Sends[0].Bytes, {{0, 1}, {4, 2}}));

	// `join` sends whatever the selection (the list's first entry too);
	// a selection outside the list sends nothing (deliberate change).
	channel->Sends.clear();
	NetShare::PlayerListMode = 0;
	NetShare::Broadcast_Lobby_Packets(false, true, false, false);
	Check("broadcasts: join, entry 0", channel->Sends.size() == 1 && Int_At(channel->Sends[0].Bytes, 0) == 2
		&& std::strcmp(Text_At(channel->Sends[0].Bytes, 4), "Lobby") == 0);
	channel->Sends.clear();
	NetShare::PlayerListMode = 5;
	NetShare::Broadcast_Lobby_Packets(false, true, false, false);
	Check("broadcasts: join outside the list, nothing", channel->Sends.empty());

	// `present` with a destination network: broadcast, then to DestNet.
	session.HasDestNet = 1;
	std::memset(static_cast<void *>(&session.DestNet), 0, sizeof session.DestNet);
	session.DestNet.NodeAddress[3] = 9;
	NetShare::Broadcast_Lobby_Packets(false, false, true, false);
	Check("broadcasts: present, twice", channel->Sends.size() == 2 && channel->Sends[0].Node == -1
		&& channel->Sends[1].Node == 9 && channel->Sends[0].Bytes == channel->Sends[1].Bytes
		&& Int_At(channel->Sends[0].Bytes, 0) == 4);
	session.HasDestNet = 0;

	// `restart`: each countdown started again (120, 35 and 83 ticks), nothing
	// sent; after 0.7 s only the join request's (35 ticks) has run out.
	channel->Sends.clear();
	NetShare::PlayerListMode = 2;
	NetShare::Broadcast_Lobby_Packets(false, false, false, true);
	Check("broadcasts: restart, nothing", channel->Sends.empty());
	std::this_thread::sleep_for(std::chrono::milliseconds(700));
	NetShare::Broadcast_Lobby_Packets(false, false, false, false);
	Check("broadcasts: 0.7 s later, the join request", channel->Sends.size() == 1
		&& Int_At(channel->Sends[0].Bytes, 0) == 2 && std::strcmp(Text_At(channel->Sends[0].Bytes, 4), "Second") == 0);
	// The selection on the list's first entry: the countdown is not asked.
	channel->Sends.clear();
	std::this_thread::sleep_for(std::chrono::milliseconds(700));
	NetShare::PlayerListMode = 0;
	NetShare::Broadcast_Lobby_Packets(false, false, false, false);
	Check("broadcasts: entry 0 selected, no join request", channel->Sends.empty());
	No_Dialog();
}

void TestGameList()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	session.unknown_vector_2824.Clear();
	Set_Node(lobbyEntry, u"Lobby", 0);
	Set_Node(gameOne, u"First", 0);
	Set_Node(gameTwo, u"Second", 0);
	gameTwo.Address[0x34 - 0x28] = 1; // the flag at +0x34
	session.unknown_vector_2824.AddItem(&lobbyEntry);
	session.unknown_vector_2824.AddItem(&gameOne);
	session.unknown_vector_2824.AddItem(&gameTwo);

	// Not the game list's dialog (0xBB): nothing.
	Top(Lobby, 0xBC);
	NetShare::PlayerListMode = 1;
	NetShare::Refresh_Game_List();
	Check("game list: another dialog, nothing", Messages.empty() && ItemDialogs.empty());

	Top(GameList, 0xBB);
	NetShare::Refresh_Game_List();
	std::vector<std::string> const expected{
		"1353 398 0 0",        // LB_GETTOPINDEX
		"1353 1181 0 1",       // 0x49D, 1
		"1353 388 0 0",        // LB_RESETCONTENT
		"1353 1229 0 Lobby",   // 0x4CD
		"1353 1229 0 [First]",
		"1353 1229 0 Second's game",
		"1353 390 1 0",        // LB_SETCURSEL
		"1353 407 3 0",        // LB_SETTOPINDEX
		"1353 1181 0 0",
		"1353 invalidate",
		"1353 update",
	};
	Check("game list: refreshed", Messages == expected);
	if (Messages != expected) {
		for (std::string const & line : Messages) {
			std::printf("  [%s]\n", line.c_str());
		}
	}
	Check("game list: the dialog's list", !ItemDialogs.empty() && ItemDialogs[0] == GameList);

	// A selection past the list: the last entry, and the join request
	// sent at once (named after it); one below 0 becomes 0.
	Messages.clear();
	channel->Sends.clear();
	NetShare::PlayerListMode = 7;
	NetShare::Refresh_Game_List();
	Check("game list: past the list, the last", NetShare::PlayerListMode == 2 && Joins().size() == 1
		&& std::strcmp(Text_At(Joins()[0].Bytes, 4), "Second") == 0 && Messages.size() == expected.size()
		&& Messages[6] == "1353 390 2 0");
	Messages.clear();
	channel->Sends.clear();
	NetShare::PlayerListMode = -4;
	NetShare::Refresh_Game_List();
	Check("game list: below 0", NetShare::PlayerListMode == 0 && Joins().empty() && Messages.size() == expected.size()
		&& Messages[6] == "1353 390 0 0");
	// An empty list: the selection becomes -1 (with the join request,
	// which names nothing: deliberate change), then 0; only the lobby line.
	session.unknown_vector_2824.Clear();
	Messages.clear();
	NetShare::PlayerListMode = 0;
	NetShare::Refresh_Game_List();
	Check("game list: empty", NetShare::PlayerListMode == 0 && Joins().empty() && Messages.size() == 9
		&& Messages[3] == "1353 1229 0 Lobby");
	No_Dialog();
}

void TestAccept()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	Top(Lobby, 0xBD);
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");
	me.unknown_int_77 = 0;
	session.unknown_2878 = false;
	NetShare::Request_Accept();
	Check("accept: LAN, the flag set", session.unknown_2878);
	Check("accept: LAN, the accept button sent 0x4DC with 1",
		Messages == std::vector<std::string>{"1439 1244 0 1"});

	// With a WOL chat: the internet game's request (WOL::Ask_Guest_To_Accept,
	// 0x7A2750) instead. The nickname (empty here) is not the game's name
	// and names no node, so its mark is -1: the start button (0x59F) is
	// sent 0x4DC with 1 and the joiner text printed to the chat output,
	// which is looked for on the top dialog (0x53F, none here) and so not
	// printed. The wide lower-casing (0x7B7740) is a seam: ASCII here.
	W19nFakeChat chat;
	WOL::Chat = &chat;
	int lowered = 0;
	Pending::Handler lower(0x7B7740, [&lowered](WideWstring const * text) -> WideWstring {
		++lowered;
		std::u16string copy(WideWstring(*text).PeekBuffer());
		for (char16_t & c : copy) {
			if (c > 0x40 && c < 0x5B) {
				c = static_cast<char16_t>(c + 0x20);
			}
		}
		return WideWstring(copy.c_str());
	});
	Wstring const nickname(InitialValues::g_b73e40);
	InitialValues::g_b73e40 = "";
	Messages.clear();
	ItemDialogs.clear();
	session.unknown_2878 = false;
	NetShare::Request_Accept();
	Check("accept: WOL, a guest: the start button sent 0x4DC with 1", session.unknown_2878 && lowered == 1
		&& Messages == std::vector<std::string>{"1439 1244 0 1"});
	Check("accept: WOL, the button then the chat output looked for on the top dialog",
		ItemDialogs == std::vector<void *>{Lobby, Lobby});
	// The nickname is the game's name (by case): the mark is 1, nothing sent.
	InitialValues::g_b73e40 = "HOST";
	Messages.clear();
	ItemDialogs.clear();
	session.unknown_2878 = false;
	NetShare::Request_Accept();
	Check("accept: WOL, the host: nothing sent", session.unknown_2878 && lowered == 2 && Messages.empty()
		&& ItemDialogs == std::vector<void *>{Lobby});
	InitialValues::g_b73e40 = nickname;
	WOL::Chat = nullptr;
	Game::NetworkText[0] = 0;
	No_Dialog();
}

void TestInit()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	// The IPX manager not up (outside an internet game): false, nothing made.
	manager.IPXStatus = 0;
	NetShare::OpenSlot = nullptr;
	session.OwnRow = 3;
	Check("init: no IPX, false", !NetShare::Init_Lobby_Network() && NetShare::OpenSlot == nullptr && session.OwnRow == 3);

	// An internet game with an interface: true; the placeholders made, the
	// option texts cleared, the rows reset (six open in an internet game).
	session.GameMode = 4;
	WinsockInterfaceClass * const saved = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = new WinsockInterfaceClass;
	NetShare::OpenSlot = nullptr;
	NetShare::ClosedSlot = nullptr;
	NetShare::OptionsText[0] = 'x';
	NetShare::ColorsText[0] = 'x';
	// Init deletes the manager's channels (this test's among them).
	channel = nullptr;
	bool const up = NetShare::Init_Lobby_Network();
	Check("init: true", up);
	Check("init: placeholders made", NetShare::OpenSlot != nullptr && NetShare::ClosedSlot != nullptr
		&& NetShare::OpenSlot != NetShare::ClosedSlot);
	Check("init: option texts cleared", NetShare::OptionsText[0] == 0 && NetShare::ColorsText[0] == 0);
	bool rows = session.OwnRow == -1;
	for (int row = 0; row < 8; ++row) {
		rows = rows && session.PlayerRowNodes[row] == (row < 6 ? NetShare::OpenSlot : NetShare::ClosedSlot);
	}
	Check("init: rows reset", rows);
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = saved;
	session.GameMode = 0;
}

} // namespace

int main()
{
	Load_Strings();
	Install();
	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;

	TestSlotList();
	TestKick();
	TestRowsInUse();
	TestBroadcasts();
	TestGameList();
	TestAccept();
	TestInit();

	manager.IPXStatus = 0;
	manager.Listening = 0;
	NodeNameType::Array.Clear();
	SessionClass::Instance.unknown_vector_2824.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
