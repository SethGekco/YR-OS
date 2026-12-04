// Wave 22a (lobby pass): the LAN lobby's packet loop (NetShare::Process_
// Lobby_Packets, 0x5E00B0). The global channel is a recorder: its
// incoming packets are a queue of 0x1C7-byte packets (sender host, product
// id), its sends are kept (bytes and the host they went to; sends never
// queue). The idle work is the callback probe's stand-in; the session's
// GameMode is 0, so Game::CallBack does not read the channel itself. No
// dialog is open unless a case says so; then TopDialog is a stand-in
// window whose controls are looked up through DialogItemHandler (the ids
// asked are kept: the chat output, control 0x53F, is how a chat line
// shows here). The string table is not loaded.
//
// Cases: nothing while LobbyResult is set; another product passed over; a
// game announced, known and changed (0x01); a game's player (0x03); a
// player present (0x04) and asked for (0x05); join requests refused and
// taken (0x06); taken into the host's game (0x07, its dialog opened with
// Guest_Lobby_Proc); refused or the game left (0x08); a player or game
// gone (0x0A); the game starting (0x0B, 0x0E); a chat line (0x0C); the
// rows' text (0x16); a player's choices (0x18); the box service
// Lobby_Packets_Service (0x5DAF20, in the ledger since wave 25b).
//
// Expected values by hand from the pseudocode and the disassembly (no
// Python model).
// VERIFIES 0x5E00B0
// VERIFIES 0x5DAF20 (NetShare::Lobby_Packets_Service)
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "game/game.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobbypackets.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/inicrc.h"
#include "rules/rulesclass.h"
#include "game/buildinfo.h"
#include "session/framecrc.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL: %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

IPXAddressClass Host_Address(int host)
{
	IPXAddressClass address;
	std::memset(&address, 0, sizeof address);
	address.NodeAddress[0] = 10;
	address.NodeAddress[3] = static_cast<unsigned char>(host);
	return address;
}

int Host_Of(void const * address)
{
	return static_cast<IPXAddressClass const *>(address)->NodeAddress[3];
}

struct Incoming
{
	std::vector<unsigned char> Bytes;
	int Host;
	unsigned short Product;
};

struct Sent
{
	std::vector<unsigned char> Bytes;
	int Host; // -1 without an address
};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int, unsigned short, int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1});
		return 1;
	}

	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		++Asked;
		if (Queue.empty()) {
			return 0;
		}
		Incoming const next = Queue.front();
		Queue.pop_front();
		std::memcpy(buf, next.Bytes.data(), next.Bytes.size());
		*buflen = static_cast<int>(next.Bytes.size());
		*address = Host_Address(next.Host);
		*productid = next.Product;
		return 1;
	}

	std::deque<Incoming> Queue;
	std::vector<Sent> Sends;
	int Asked = 0;
};

Channel * channel = nullptr;

// The sends of one command, in order.
std::vector<Sent> Sends_Of(int command)
{
	std::vector<Sent> found;
	for (Sent const & sent : channel->Sends) {
		int value = 0;
		std::memcpy(&value, sent.Bytes.data(), 4);
		if (value == command) {
			found.push_back(sent);
		}
	}
	return found;
}

// A packet: 0x1C7 bytes, zero but for the command, the name at +0x04 and
// what the case puts in.
struct Out
{
	std::vector<unsigned char> Bytes = std::vector<unsigned char>(0x1C7, 0);

	Out(int command, char const * name)
	{
		Int(0, command);
		std::memcpy(Bytes.data() + 4, name, std::strlen(name));
	}

	Out & Int(int offset, int value)
	{
		std::memcpy(Bytes.data() + offset, &value, 4);
		return *this;
	}

	Out & Text(int offset, char const * text)
	{
		std::memcpy(Bytes.data() + offset, text, std::strlen(text));
		return *this;
	}

	Out & Wide(int offset, char16_t const * text)
	{
		for (int i = 0; text[i] != 0; ++i) {
			std::memcpy(Bytes.data() + offset + 2 * i, &text[i], 2);
		}
		return *this;
	}
};

void Receive(Out const & packet, int host, unsigned short product = 0xAA04)
{
	channel->Queue.push_back(Incoming{packet.Bytes, host, product});
}

// The expected bytes of a packet this computer sends.
std::vector<unsigned char> Expected(Out const & packet)
{
	return packet.Bytes;
}

// --- nodes -----------------------------------------------------------------------

NodeNameType * Node(char16_t const * name, int host)
{
	NodeNameType * const node = new NodeNameType();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	for (int i = 0; name[i] != 0; ++i) {
		node->Name[i] = name[i];
	}
	IPXAddressClass const address = Host_Address(host);
	std::memcpy(node->Address, &address, sizeof address);
	return node;
}

bool Named(NodeNameType const * node, char16_t const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		if (node->Name[i] != name[i]) {
			return false;
		}
	}
	return node->Name[i] == 0;
}

int Host_Of(NodeNameType const * node)
{
	return Host_Of(static_cast<void const *>(node->Address));
}

int Int_At(NodeNameType const * node, int offset)
{
	int value = 0;
	std::memcpy(&value, reinterpret_cast<unsigned char const *>(node) + offset, 4);
	return value;
}

unsigned char Byte_At(NodeNameType const * node, int offset)
{
	return reinterpret_cast<unsigned char const *>(node)[offset];
}

void Free(DynamicVectorClass<NodeNameType *> & list)
{
	for (int i = 0; i < list.Count; ++i) {
		delete list.Items[i];
	}
	list.Clear();
}

// --- the game mode and the rows' placeholders ------------------------------------

struct Mode : MPGameModeClass
{
	int Slot36 = 0;
	int Most = 6;

	bool vt_entry_1C(unsigned side) override { return side < 5; }
	int vt_entry_28() override { return 9; }
	int vt_entry_2C() override { return 1; }
	int vt_entry_98() override { return Most; }
	void vt_entry_90() override { ++Slot36; }
};

Mode TheMode;

NodeNameType openSlot{};
NodeNameType closedSlot{};
NodeNameType easySlot{};
NodeNameType normalSlot{};
NodeNameType hardSlot{};
NodeNameType waitingSlot{};
NodeNameType observerSlot{};

// --- the stand-in dialog -----------------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
std::vector<int> ItemsAsked;
std::vector<std::pair<int, int>> Enables; // (id: -1 the dialog, enable)

void * Window_Of(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int Chat_Lines()
{
	int lines = 0;
	for (int id : ItemsAsked) {
		lines += id == 0x53F ? 1 : 0;
	}
	return lines;
}

void Top(void * dialog, int value)
{
	UI::TopDialog = dialog;
	UI::TopDialogValue = value;
}

// --- the standard state ------------------------------------------------------------

void Reset()
{
	SessionClass & session = SessionClass::Instance;
	Free(NodeNameType::Array);
	Free(session.unknown_vector_280C);
	Free(session.unknown_vector_2824);
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = &openSlot;
	}
	for (int i = 0; i < 8; ++i) {
		session.Config.AISlots.Colors[i] = 9;
		session.Config.AISlots.Starts[i] = 9;
	}
	std::strcpy(session.Handle, "me");
	session.UniqueID = 77;
	session.PlayerColor = 3;
	session.GameMode = 0;
	session.MPGameMode = &TheMode;
	session.HasDestNet = 0;
	session.MPlayerCount = 0;
	session.ScenarioMaxPlayers = 0;
	session.RouterAddress = Host_Address(0);
	Game::NetworkText[0] = 0;
	Game::ObserverMode = 0;
	NetShare::LobbyState = 0;
	NetShare::LobbyResult = 0;
	NetShare::LobbyLaunched = false;
	NetShare::PlayerListMode = 0;
	NetShare::ObserverRow = -1;
	NetShare::OutsideGameLobby = true;
	TheMode.Slot36 = 0;
	TheMode.Most = 6;
	UI::DialogCount = 0;
	Top(nullptr, 0);
	ItemsAsked.clear();
	Enables.clear();
	channel->Queue.clear();
	channel->Sends.clear();
	channel->Asked = 0;
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 1234;
}

void Wide_Name(WideChar * to, char16_t const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		to[i] = name[i];
	}
	to[i] = 0;
}

// --- the cases ------------------------------------------------------------------

void Test_Loop()
{
	Reset();
	NetShare::LobbyResult = 1;
	Receive(Out(4, "ann").Int(0x2F, 12), 5);
	NetShare::Process_Lobby_Packets();
	Check("set result: nothing read", channel->Asked == 0 && channel->Queue.size() == 1);
	NetShare::LobbyResult = 0;

	Reset();
	Receive(Out(4, "ann").Int(0x2F, 12), 5, 0x1234);
	Receive(Out(4, "bob").Int(0x2F, 13), 6);
	NetShare::Process_Lobby_Packets();
	CheckIs("product: both read and the end asked", channel->Asked, 3);
	DynamicVectorClass<NodeNameType *> & players = SessionClass::Instance.unknown_vector_280C;
	CheckIs("product: only bob's presence kept", players.Count, 1);
	Check("product: bob", players.Count == 1 && Named(players.Items[0], u"bob"));
}

void Test_Present()
{
	Reset();
	DynamicVectorClass<NodeNameType *> & players = SessionClass::Instance.unknown_vector_280C;
	Receive(Out(4, "ann").Int(0x2F, 12).Int(0x33, 6), 5);
	NetShare::Process_Lobby_Packets();
	CheckIs("present: one player", players.Count, 1);
	if (players.Count == 1) {
		NodeNameType const * const ann = players.Items[0];
		Check("present: ann from host 5", Named(ann, u"ann") && Host_Of(ann) == 5);
		CheckIs("present: the time at +0x34", Int_At(ann, 0x34), 1234);
		CheckIs("present: 0 at +0x38", Byte_At(ann, 0x38), 0);
		CheckIs("present: the colour at +0x39", Int_At(ann, 0x39), 6);
	}
	// The same address again: renamed, the colour kept anew; no second entry.
	TickStopwatch::Instance.Accumulated = 2000;
	Receive(Out(4, "anna").Int(0x2F, 12).Int(0x33, 2), 5);
	// This computer's own presence (its UniqueID) is passed over.
	Receive(Out(4, "self").Int(0x2F, 77).Int(0x33, 1), 6);
	NetShare::Process_Lobby_Packets();
	CheckIs("present again: still one player", players.Count, 1);
	if (players.Count == 1) {
		Check("present again: renamed", Named(players.Items[0], u"anna"));
		CheckIs("present again: colour 2", Int_At(players.Items[0], 0x39), 2);
		CheckIs("present again: the new time", Int_At(players.Items[0], 0x34), 2000);
	}

	// 0x05: asked who is there, answered with 0x04 to the asker.
	Reset();
	Receive(Out(5, "ann"), 5);
	NetShare::Process_Lobby_Packets();
	CheckIs("asked: one send", static_cast<long long>(channel->Sends.size()), 1);
	if (channel->Sends.size() == 1) {
		Check("asked: 4, me, UniqueID 77, colour 3",
			channel->Sends[0].Bytes == Expected(Out(4, "me").Int(0x2F, 77).Int(0x33, 3)));
		CheckIs("asked: to host 5", channel->Sends[0].Host, 5);
	}
	Reset();
	NetShare::LobbyState = 1;
	Receive(Out(5, "ann"), 5);
	NetShare::Process_Lobby_Packets();
	Check("asked in a join: no answer", channel->Sends.empty());
	Reset();
	NetShare::LobbyState = 2;
	Receive(Out(5, "ann"), 5);
	NetShare::Process_Lobby_Packets();
	Check("asked in a game's lobby: no answer", channel->Sends.empty());
}

void Test_Game_Announced()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C;
	games.AddItem(Node(u"LAN", 0));
	players.AddItem(Node(u"dan", 7)); // entry 0 is never dropped
	players.AddItem(Node(u"dan", 7));
	Top(Dialog, 0x77);
	Receive(Out(1, "dan").Int(0x2F, 0x101), 7); // bit 0: open
	NetShare::Process_Lobby_Packets();
	CheckIs("new game: two entries", games.Count, 2);
	if (games.Count == 2) {
		NodeNameType const * const game = games.Items[1];
		Check("new game: dan from host 7", Named(game, u"dan") && Host_Of(game) == 7);
		CheckIs("new game: open", Byte_At(game, 0x34), 1);
		CheckIs("new game: the time at +0x35", Int_At(game, 0x35), 1234);
	}
	CheckIs("new game: its player entry from 1 dropped", players.Count, 1);
	CheckIs("new game: told in the chat", Chat_Lines(), 1);

	// Known, closed now, from another host: the address stays.
	ItemsAsked.clear();
	TickStopwatch::Instance.Accumulated = 1500;
	Receive(Out(1, "DAN").Int(0x2F, 0), 8);
	NetShare::Process_Lobby_Packets();
	CheckIs("closed: still two", games.Count, 2);
	CheckIs("closed: flag 0", Byte_At(games.Items[1], 0x34), 0);
	CheckIs("closed: host 7 kept", Host_Of(games.Items[1]), 7);
	CheckIs("closed: new time", Int_At(games.Items[1], 0x35), 1500);
	CheckIs("closed: told in the chat", Chat_Lines(), 1);

	// Open again from host 9: the address taken.
	ItemsAsked.clear();
	Receive(Out(1, "dan").Int(0x2F, 1), 9);
	NetShare::Process_Lobby_Packets();
	CheckIs("open again: host 9", Host_Of(games.Items[1]), 9);
	CheckIs("open again: flag 1", Byte_At(games.Items[1], 0x34), 1);

	// No change: the time only, nothing told.
	ItemsAsked.clear();
	TickStopwatch::Instance.Accumulated = 1600;
	Receive(Out(1, "dan").Int(0x2F, 1), 9);
	NetShare::Process_Lobby_Packets();
	CheckIs("same: new time", Int_At(games.Items[1], 0x35), 1600);
	CheckIs("same: nothing told", Chat_Lines(), 0);

	// In a game's lobby (LobbyState 2) a change is not told.
	NetShare::LobbyState = 2;
	Receive(Out(1, "dan").Int(0x2F, 0), 9);
	Receive(Out(1, "eve").Int(0x2F, 1), 10);
	NetShare::Process_Lobby_Packets();
	CheckIs("lobby: closed", Byte_At(games.Items[1], 0x34), 0);
	CheckIs("lobby: eve added", games.Count, 3);
	CheckIs("lobby: nothing told", Chat_Lines(), 0);
}

void Test_Game_Player()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array;
	nodes.AddItem(Node(u"dan", 1));
	session.unknown_vector_280C.AddItem(Node(u"x", 4));
	session.unknown_vector_280C.AddItem(Node(u"bob", 4));
	Receive(Out(3, "bob").Text(0x18, "1234567").Int(0x2F, 4).Int(0x33, 2).Int(0x53, 3).Int(0x57, 1), 4);
	NetShare::Process_Lobby_Packets();
	CheckIs("player: added", nodes.Count, 2);
	if (nodes.Count == 2) {
		NodeNameType const * const bob = nodes.Items[1];
		Check("player: bob from host 4", Named(bob, u"bob") && Host_Of(bob) == 4);
		Check("player: its serial at +0x34",
			std::strcmp(reinterpret_cast<char const *>(bob) + 0x34, "1234567") == 0);
		CheckIs("player: side 4", bob->GetCountry(), 4);
		CheckIs("player: colour 2", bob->GetColor(), 2);
		CheckIs("player: start random", bob->GetStartPoint(), -2);
		CheckIs("player: team random", bob->GetTeam(), -2);
		CheckIs("player: an observer", static_cast<long long>(bob->SpectatorFlag), 0xFFFFFFFFll);
		Check("player: in row 3", session.PlayerRowNodes[3] == bob);
	}
	CheckIs("player: the player list's entry 1 dropped", session.unknown_vector_280C.Count, 1);

	// Known by address, this computer's own name, another game's player, or
	// a row out of range (FIX LobbyPacketRowBound; the executable writes
	// outside PlayerRowNodes, so the default build sends row 5).
	Receive(Out(3, "bobby"), 4);
	Receive(Out(3, "ME"), 5);
	NetShare::Process_Lobby_Packets();
	CheckIs("player: known and own passed over", nodes.Count, 2);
	Wide_Name(Game::NetworkText, u"dan");
	session.unknown_vector_2824.AddItem(Node(u"LAN", 0));
	Receive(Out(3, "cat").Int(0x37, static_cast<int>(Game::Name_CRC(Game::NetworkText) + 1)), 6);
	NetShare::Process_Lobby_Packets();
	CheckIs("player: another game's passed over", nodes.Count, 2);
	Receive(Out(3, "cat").Int(0x37, static_cast<int>(Game::Name_CRC(Game::NetworkText))).Int(0x53, Fixes::Enabled ? 9 : 5), 6);
	NetShare::Process_Lobby_Packets();
	CheckIs("player: this game's added", nodes.Count, 3);
	if constexpr (Fixes::Enabled) {
		Check("player: row 9 not set (fix)", session.PlayerRowNodes[3] == nodes.Items[1]);
	} else {
		Check("player: row 5 set", session.PlayerRowNodes[3] == nodes.Items[1] && session.PlayerRowNodes[5] == nodes.Items[2]);
	}
}

// A join request of `name` from host 4: serial, side 2, colour 5, the
// versions this program takes, this lobby's CRCs and build.
Out Join(char const * name, char const * serial)
{
	Out join(6, name);
	join.Text(0x18, serial)
		.Int(0x2F, 2)
		.Int(0x33, 5)
		.Int(0x3B, static_cast<int>(VersionClass::Min_Version()))
		.Int(0x3F, static_cast<int>(VersionClass::Max_Version()))
		.Int(0x43, static_cast<int>(NetShare::LobbyRulesCRC))
		.Int(0x47, static_cast<int>(AI_INI_CRC()))
		.Int(0x4B, static_cast<int>(NetShare::LobbyArtCRC))
		.Int(0x4F, BuildInfo::Number_Value());
	return join;
}

void Host_Lobby()
{
	Reset();
	VersionClass::Instance.Init_Clipping();
	NetShare::LobbyRulesCRC = 0x1111;
	NetShare::LobbyArtCRC = 0x3333;
	NetShare::LobbyState = 2;
	// Eight rows to play in (AreRowsFull reads the lesser of the two).
	SessionClass::Instance.ScenarioMaxPlayers = 8;
	SessionClass::Instance.MPlayerMax = 8;
	Wide_Name(Game::NetworkText, u"me");
	NodeNameType * const me = Node(u"me", 1);
	std::strcpy(reinterpret_cast<char *>(me) + 0x34, "SERIALME");
	me->SetColor(3);
	NodeNameType::Array.AddItem(me);
	SessionClass::Instance.PlayerRowNodes[0] = me;
}

int Refusal(Out const & join, int host = 4)
{
	channel->Sends.clear();
	Receive(join, host);
	NetShare::Process_Lobby_Packets();
	std::vector<Sent> const refusals = Sends_Of(8);
	if (refusals.size() != 1 || channel->Sends.size() != 1 || refusals[0].Host != host) {
		return -100 - static_cast<int>(channel->Sends.size());
	}
	// Nothing but the command and the reason.
	Out bare(8, "");
	int reason = 0;
	std::memcpy(&reason, refusals[0].Bytes.data() + 0x2F, 4);
	bare.Int(0x2F, reason);
	return refusals[0].Bytes == bare.Bytes ? reason : -99;
}

void Test_Join()
{
	Host_Lobby();
	Free(NodeNameType::Array); // nothing hosted
	SessionClass::Instance.PlayerRowNodes[0] = &openSlot;
	CheckIs("join: no game, 5", Refusal(Join("bob", "S1")), 5);

	Host_Lobby();
	CheckIs("join: the host's name, 0", Refusal(Join("ME", "S1")), 0);
	NodeNameType::Array.AddItem(Node(u"ann", 3));
	CheckIs("join: ann's name from another host, 0", Refusal(Join("ann", "S1")), 0);
	CheckIs("join: an observer without the open observer row, 1",
		Refusal(Join("bob", "S1").Int(0x57, 1)), 1);
	CheckIs("join: another rules CRC, 6", Refusal(Join("bob", "S1").Int(0x43, 0x1112)), 6);
	CheckIs("join: another build, 6", Refusal(Join("bob", "S1").Int(0x4F, BuildInfo::Number_Value() + 1)), 6);
	CheckIs("join: the host's serial, 7", Refusal(Join("bob", "SERIALME")), 7);
	CheckIs("join: serial before CRCs, 7", Refusal(Join("bob", "SERIALME").Int(0x4B, 1)), 7);
	unsigned const lowest = VersionClass::Min_Version();
	unsigned const highest = VersionClass::Max_Version();
	CheckIs("join: versions below, 2", Refusal(Join("bob", "S1").Int(0x3B, 0).Int(0x3F, static_cast<int>(lowest - 1))), 2);
	VersionClass::Instance.Init_Clipping();
	CheckIs("join: versions above, 3",
		Refusal(Join("bob", "S1").Int(0x3B, static_cast<int>(highest + 1)).Int(0x3F, static_cast<int>(highest + 5))), 3);
	VersionClass::Instance.Init_Clipping();
	CheckIs("join: refused, no node added", NodeNameType::Array.Count, 2);

	// Taken: side 2 (the mode takes it), colour 5, team 1 (slot 11), row 1.
	channel->Sends.clear();
	SessionClass & session = SessionClass::Instance;
	session.CommProtocol = 99;
	Receive(Join("bob", "S1"), 4);
	NetShare::Process_Lobby_Packets();
	CheckIs("taken: a third node", NodeNameType::Array.Count, 3);
	if (NodeNameType::Array.Count == 3) {
		NodeNameType const * const bob = NodeNameType::Array.Items[2];
		Check("taken: bob from host 4", Named(bob, u"bob") && Host_Of(bob) == 4);
		Check("taken: serial", std::strcmp(reinterpret_cast<char const *>(bob) + 0x34, "S1") == 0);
		CheckIs("taken: side 2", bob->GetCountry(), 2);
		CheckIs("taken: colour 5", bob->GetColor(), 5);
		CheckIs("taken: start random", bob->GetStartPoint(), -2);
		CheckIs("taken: team from slot 11", bob->GetTeam(), 1);
		CheckIs("taken: not an observer", static_cast<long long>(bob->SpectatorFlag), 0);
		Check("taken: row 1", session.PlayerRowNodes[1] == bob);
	}
	CheckIs("taken: the protocol of the version",
		session.CommProtocol, VersionClass::Version_Protocol(highest));
	// The clipped version kept in the session (+0x68C; wave 22b: the
	// field is declared, its guard dropped).
	CheckIs("taken: the session's game version", static_cast<long long>(session.GameVersion),
		static_cast<long long>(highest));
	CheckIs("taken: most players from slot 38", session.ScenarioMaxPlayers, 6);
	std::vector<Sent> const answers = Sends_Of(7);
	CheckIs("taken: one answer", static_cast<long long>(answers.size()), 1);
	if (answers.size() == 1) {
		Check("taken: 7, me, side 2, colour 5, row 1, observer row -1",
			answers[0].Bytes == Out(7, "me").Int(0x2F, 2).Int(0x33, 5).Int(0x53, 1).Int(0x57, -1).Bytes);
		CheckIs("taken: to host 4", answers[0].Host, 4);
	}
	std::vector<Sent> const rows = Sends_Of(0x16);
	CheckIs("taken: the rows to the two other nodes", static_cast<long long>(rows.size()), 2);
	if (rows.size() == 2) {
		Check("taken: to ann, then bob", rows[0].Host == 3 && rows[1].Host == 4);
		WideChar text[0xCC] = {};
		NetShare::BuildRowsText(text);
		Out expected(0x16, "me");
		std::memcpy(expected.Bytes.data() + 0x2F, text, sizeof text);
		Check("taken: the rows' text", rows[0].Bytes == expected.Bytes && rows[1].Bytes == expected.Bytes);
	}

	// Asked again by bob from host 4: in already, not answered.
	channel->Sends.clear();
	Receive(Join("bob", "S1"), 4);
	NetShare::Process_Lobby_Packets();
	Check("again: nothing sent", channel->Sends.empty());
	CheckIs("again: no node added", NodeNameType::Array.Count, 3);

	// A taken colour is random; a side the mode does not take is slot 10's;
	// side -3 asked for: slot 10's too.
	Receive(Join("cat", "S2").Int(0x33, 3).Int(0x2F, 7), 5);
	NetShare::Process_Lobby_Packets();
	if (NodeNameType::Array.Count == 4) {
		NodeNameType const * const cat = NodeNameType::Array.Items[3];
		CheckIs("taken colour: random", cat->GetColor(), -2);
		CheckIs("refused side: slot 10's", cat->GetCountry(), 9);
	} else {
		Check("cat taken", false);
	}
}

void Test_Taken_In()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	NodeNameType::Array.AddItem(Node(u"old", 9));
	static Platform::DialogProc proc = nullptr;
	static char guestWindow = 0;
	static char dialogTemplate = 0;
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return &dialogTemplate; };
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc given,
												std::intptr_t) -> void * {
		proc = given;
		return &guestWindow;
	};
	NetShare::LobbyResult = 0;
	// The game chosen in the list (the join broadcast reads the selected
	// game's name; the executable reads past an empty list).
	session.unknown_vector_2824.AddItem(Node(u"dan", 3));
	NetShare::PlayerListMode = 0;
	Receive(Out(7, "dan").Int(0x2F, 3).Int(0x33, 4).Int(0x53, 2).Int(0x57, 6), 3);
	NetShare::Process_Lobby_Packets();
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	CheckIs("taken in: LobbyState 2", NetShare::LobbyState, 2);
	Check("taken in: the game's name is the host's", Game::NetworkText[0] == u'd' && Game::NetworkText[3] == 0);
	Check("taken in: the router is the host", session.RouterAddress == Host_Address(3));
	CheckIs("taken in: one node", NodeNameType::Array.Count, 1);
	if (NodeNameType::Array.Count == 1) {
		NodeNameType const * const self = NodeNameType::Array.Items[0];
		Check("taken in: this computer's player", Named(self, u"me"));
		CheckIs("taken in: its side the one chosen", self->GetCountry(), session.GetChosenSide());
		CheckIs("taken in: not an observer", static_cast<long long>(self->SpectatorFlag), 0);
	}
	CheckIs("taken in: the observer row", NetShare::ObserverRow, 6);
	Check("taken in: inside the game's lobby", !NetShare::OutsideGameLobby);
	Check("taken in: the guest dialog's procedure", proc == &NetShare::Guest_Lobby_Proc);
	Check("taken in: the guest dialog on top", UI::GetTopDialog() == &guestWindow);

	// Again in the game's lobby: nothing.
	NetShare::LobbyResult = 0;
	proc = nullptr;
	Receive(Out(7, "eve").Int(0x2F, 3), 5);
	NetShare::Process_Lobby_Packets();
	Check("taken in again: nothing", proc == nullptr && session.RouterAddress == Host_Address(3));
	UI::DialogCount = 0;
	Top(nullptr, 0);
	UI::ModelessDialogs.Clear();
}

int BoxId = 0;

void Test_Refused()
{
	static char dialogTemplate = 0;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		BoxId = static_cast<int>(reinterpret_cast<std::uintptr_t>(name));
		return &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };

	// In the game's lobby: the game is left (0x0A to every other node, then
	// to everyone); no box for reason 4; LobbyResult 2 off the LAN lobby.
	Reset();
	SessionClass & session = SessionClass::Instance;
	NetShare::LobbyState = 2;
	Wide_Name(Game::NetworkText, u"dan");
	NodeNameType::Array.AddItem(Node(u"me", 1));
	NodeNameType::Array.AddItem(Node(u"dan", 3));
	NodeNameType::Array.AddItem(Node(u"eve", 4));
	session.unknown_vector_280C.AddItem(Node(u"x", 8));
	NetShare::PlayerListMode = 3;
	BoxId = 0;
	Receive(Out(8, "dan"), 3);
	NetShare::Process_Lobby_Packets();
	std::vector<Sent> const leaves = Sends_Of(0xA);
	CheckIs("left: three sends", static_cast<long long>(leaves.size()), 3);
	if (leaves.size() == 3) {
		Check("left: to dan, eve", leaves[0].Host == 3 && leaves[1].Host == 4);
		Check("left: 0x0A and me", leaves[0].Bytes == Out(0xA, "me").Bytes && leaves[2].Bytes == Out(0xA, "me").Bytes);
	}
	Check("left: no network text", Game::NetworkText[0] == 0);
	CheckIs("left: no nodes", NodeNameType::Array.Count, 0);
	CheckIs("left: no players", session.unknown_vector_280C.Count, 0);
	CheckIs("left: PlayerListMode 0", NetShare::PlayerListMode, 0);
	Check("left: outside a game's lobby", NetShare::OutsideGameLobby);
	CheckIs("left: LobbyState -1", NetShare::LobbyState, -1);
	CheckIs("left: LobbyResult 2", NetShare::LobbyResult, 2);
	CheckIs("left: no box", BoxId, 0);

	// Refused while joining (LobbyState 1): the reason's box (0xD0), the
	// LAN lobby's controls enabled again.
	Reset();
	NetShare::LobbyState = 1;
	Top(Dialog, 0xBB);
	BoxId = 0;
	Receive(Out(8, "dan").Int(0x2F, 6), 3);
	NetShare::Process_Lobby_Packets();
	CheckIs("refused: LobbyState -1", NetShare::LobbyState, -1);
	CheckIs("refused: the box", BoxId, 0xD0);
	CheckIs("refused: LobbyResult stays", NetShare::LobbyResult, 0);
	Check("refused: the dialog and 0x541 enabled",
		Enables.size() == 2 && Enables[0] == std::make_pair(-1, 1) && Enables[1] == std::make_pair(0x541, 1));
	Check("refused: told in the chat", Chat_Lines() >= 1);

	// LobbyState -1: reason 0 (the name), a box; reason 4 none.
	BoxId = 0;
	Receive(Out(8, "dan").Int(0x2F, 4), 3);
	NetShare::Process_Lobby_Packets();
	CheckIs("refused again: reason 0's box", BoxId, 0xD0);
	// LobbyState 0: nothing at all.
	Reset();
	BoxId = 0;
	Receive(Out(8, "dan").Int(0x2F, 6), 3);
	NetShare::Process_Lobby_Packets();
	Check("not joining: nothing", BoxId == 0 && NetShare::LobbyState == 0 && NetShare::LobbyResult == 0);
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Top(nullptr, 0);
}

void Test_Gone()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C;
	games.AddItem(Node(u"LAN", 0));
	games.AddItem(Node(u"dan", 5));
	NodeNameType * const second = Node(u"dan", 5);
	games.AddItem(second);
	NodeNameType::Array.AddItem(Node(u"me", 1));
	NodeNameType * const dan = Node(u"dan", 5);
	NodeNameType::Array.AddItem(dan);
	NodeNameType * const eve = Node(u"eve", 6);
	NodeNameType::Array.AddItem(eve);
	session.PlayerRowNodes[1] = dan;
	NodeNameType * const x = Node(u"x", 5);
	NodeNameType * const z = Node(u"z", 5);
	players.AddItem(x);
	players.AddItem(Node(u"y", 5));
	players.AddItem(z);
	NetShare::PlayerListMode = 2;
	Receive(Out(0xA, "dan"), 5);
	NetShare::Process_Lobby_Packets();
	// The first "dan" game dropped; the one after it, moved into its place,
	// not looked at (quirk).
	CheckIs("gone: one game dropped", games.Count, 2);
	Check("gone: the next one skipped", games.Count == 2 && games.Items[1] == second);
	CheckIs("gone: PlayerListMode one less than the index", NetShare::PlayerListMode, 0);
	CheckIs("gone: dan's node dropped", NodeNameType::Array.Count, 2);
	Check("gone: eve now second", NodeNameType::Array.Count == 2 && NodeNameType::Array.Items[1] == eve);
	Check("gone: dan's row freed", session.PlayerRowNodes[1] == &openSlot);
	CheckIs("gone: one player entry dropped, the next skipped", players.Count, 2);
	Check("gone: x and z kept", players.Count == 2 && players.Items[0] == x && players.Items[1] == z);
	CheckIs("gone: the mode's slot 36", TheMode.Slot36, 1);
	CheckIs("gone: LobbyResult stays", NetShare::LobbyResult, 0);

	// The game selected (PlayerListMode its index) in its lobby (0xBD on
	// top, LobbyState 2): its nodes go, LobbyResult 2, LobbyState -1.
	Reset();
	games.AddItem(Node(u"LAN", 0));
	games.AddItem(Node(u"dan", 5));
	NodeNameType::Array.AddItem(Node(u"me", 1));
	NodeNameType::Array.AddItem(Node(u"amy", 2));
	NetShare::PlayerListMode = 1;
	NetShare::LobbyState = 2;
	Top(nullptr, 0xBD);
	Receive(Out(0xA, "dan"), 5);
	NetShare::Process_Lobby_Packets();
	CheckIs("selected: the game dropped", games.Count, 1);
	CheckIs("selected: the nodes gone", NodeNameType::Array.Count, 0);
	CheckIs("selected: LobbyResult 2", NetShare::LobbyResult, 2);
	CheckIs("selected: LobbyState -1", NetShare::LobbyState, -1);
	CheckIs("selected: PlayerListMode 0", NetShare::PlayerListMode, 0);
	CheckIs("selected: no slot 36 (no node removed)", TheMode.Slot36, 0);
	Top(nullptr, 0);
}

void Test_Starts()
{
	for (int command : {0xB, 0xE}) {
		Reset();
		SessionClass & session = SessionClass::Instance;
		NodeNameType::Array.AddItem(Node(u"me", 1));
		NodeNameType::Array.AddItem(Node(u"dan", 3));
		NodeNameType::Array.AddItem(Node(u"eve", 4));
		NetShare::LobbyState = 2;
		Receive(Out(command, "dan").Int(0x2F, 15), 3);
		Receive(Out(4, "ann").Int(0x2F, 12), 5);
		NetShare::Process_Lobby_Packets();
		CheckIs("start: MaxAhead", Game::Network::MaxAhead, 15);
		Check("start: the router is the host", session.RouterAddress == Host_Address(3));
		CheckIs("start: MPlayerCount", session.MPlayerCount, 3);
		CheckIs("start: LobbyResult 1", NetShare::LobbyResult, 1);
		CheckIs("start: LobbyState", NetShare::LobbyState, command == 0xB ? 3 : 4);
		CheckIs("start: the loop ends", static_cast<long long>(channel->Queue.size()), 1);
	}
	Reset();
	NetShare::LobbyState = 1;
	Game::Network::MaxAhead = 7;
	Receive(Out(0xB, "dan").Int(0x2F, 15), 3);
	NetShare::Process_Lobby_Packets();
	Check("start outside a game's lobby: nothing",
		Game::Network::MaxAhead == 7 && NetShare::LobbyResult == 0 && NetShare::LobbyState == 1);
}

void Test_Chat()
{
	Reset();
	Top(Dialog, 0x77);
	Wide_Name(Game::NetworkText, u"dan");
	unsigned const crc = Game::Name_CRC(Game::NetworkText);
	Receive(Out(0xC, "dan").Wide(0x30, u"hi").Int(0x110, 4).Int(0x114, static_cast<int>(crc + 1)), 3);
	NetShare::Process_Lobby_Packets();
	CheckIs("chat outside a game's lobby: shown", Chat_Lines(), 1);
	ItemsAsked.clear();
	NetShare::LobbyState = 2;
	Receive(Out(0xC, "dan").Wide(0x30, u"hi").Int(0x110, 4).Int(0x114, static_cast<int>(crc + 1)), 3);
	NetShare::Process_Lobby_Packets();
	CheckIs("chat of another game: not shown", Chat_Lines(), 0);
	Receive(Out(0xC, "dan").Wide(0x30, u"hi").Int(0x110, 4).Int(0x114, static_cast<int>(crc)), 3);
	NetShare::Process_Lobby_Packets();
	CheckIs("chat of this game: shown", Chat_Lines(), 1);
	Top(nullptr, 0);
}

void Test_Rows()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const amy = Node(u"amy", 1);
	NodeNameType * const dan = Node(u"dan", 3);
	NodeNameType::Array.AddItem(amy);
	NodeNameType::Array.AddItem(dan);
	Wide_Name(Game::NetworkText, u"me"); // this computer hosts
	Receive(Out(0x16, "dan").Wide(0x2F, u"dan,amy,"), 3);
	NetShare::Process_Lobby_Packets();
	Check("rows of a host: not taken", session.PlayerRowNodes[0] == &openSlot);
	Wide_Name(Game::NetworkText, u"dan");
	Receive(Out(0x16, "dan").Wide(0x2F, u"dan,amy,"), 3);
	NetShare::Process_Lobby_Packets();
	Check("rows: dan, then amy", session.PlayerRowNodes[0] == dan && session.PlayerRowNodes[1] == amy);
}

void Test_Choices()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const me = Node(u"me", 1);
	me->SetColor(3);
	me->SetStartPoint(2);
	NodeNameType * const cat = Node(u"cat", 4);
	cat->SetCountry(1);
	cat->SetColor(1);
	cat->SetStartPoint(0);
	cat->SetTeam(0);
	NodeNameType::Array.AddItem(me);
	NodeNameType::Array.AddItem(cat);
	session.PlayerRowNodes[0] = me;
	session.PlayerRowNodes[2] = cat;
	NetShare::LobbyLaunched = true;
	Receive(Out(0x18, "cat").Text(0x30, "4,5,6,1"), 4);
	NetShare::Process_Lobby_Packets();
	Check("choices launched: unchanged", cat->GetCountry() == 1 && cat->GetColor() == 1);
	NetShare::LobbyLaunched = false;
	Receive(Out(0x18, "CAT").Text(0x30, "4,5,6,1"), 4);
	NetShare::Process_Lobby_Packets();
	CheckIs("choices: country", cat->GetCountry(), 4);
	CheckIs("choices: colour", cat->GetColor(), 5);
	CheckIs("choices: start", cat->GetStartPoint(), 6);
	CheckIs("choices: team", cat->GetTeam(), 1);
	// me's colour 3 and start 2 are taken: random; a missing token is 0.
	Receive(Out(0x18, "cat").Text(0x30, "4,3,2"), 4);
	NetShare::Process_Lobby_Packets();
	CheckIs("taken colour: random", cat->GetColor(), -2);
	CheckIs("taken start: random", cat->GetStartPoint(), -2);
	CheckIs("missing team: 0", cat->GetTeam(), 0);
}

void Test_Service()
{
	Reset();
	Receive(Out(4, "ann").Int(0x2F, 12), 5);
	Check("service: false (the box stays)", !NetShare::Lobby_Packets_Service());
	CheckIs("service: the loop ran", SessionClass::Instance.unknown_vector_280C.Count, 1);
}

} // namespace

int main()
{
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w22k_packets.d";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);

	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	SessionClass::Instance.GameMode = 0;
	CallBackProbe::Probe idle{[]() {}};
	// The stand-in dialog's controls: only 0x541 exists (the chat output,
	// 0x53F, is asked for and not found, so no line is measured).
	Platform::DialogItemHandler = [](void *, int id) -> void * {
		ItemsAsked.push_back(id);
		return id == 0x541 ? Window_Of(id) : nullptr;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enables.emplace_back(window == Dialog ? -1 : static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000,
			enable);
		return 0;
	};

	Test_Loop();
	Test_Present();
	Test_Game_Announced();
	Test_Game_Player();
	Test_Join();
	Test_Taken_In();
	Test_Refused();
	Test_Gone();
	Test_Starts();
	Test_Chat();
	Test_Rows();
	Test_Choices();
	Test_Service();

	Reset();
	Platform::DialogItemHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	SessionClass::Instance.MPGameMode = nullptr;
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	RulesClass::Instance = savedRules;
	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
