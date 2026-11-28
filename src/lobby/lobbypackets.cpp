// The LAN lobby's packet loop (lobby/lobbypackets.h), wave 22a, lobby
// pass. Named by behavior.

#include "lobby/lobbypackets.h"

#include "audio/vocclass.h"
#include "game/buildinfo.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "lobby/lobbydecode.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/inicrc.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

int NetShare::LobbyResult = 0;          // 0xAC025C
bool NetShare::LobbyLaunched = false;   // 0xAC0268
unsigned NetShare::LobbyRulesCRC = 0;   // 0xAC026C
unsigned NetShare::LobbyArtCRC = 0;     // 0xAC0270
bool NetShare::OutsideGameLobby = true; // 0x831274

namespace {

char const NetDlg2File[] = "D:\\ra2mdpost\\netdlg2.cpp"; // 0x831288

// The colour the lobby's own chat lines are put in (the word at 0x7EEF28).
int const ChatColor = -1;

// What the loop asks for once it ends: the player list refreshed (the
// stack byte at +0x12) and the game list (+0x13).
struct Refreshes
{
	bool Players = false;
	bool Games = false;
};

// The packet being handled (SessionClass::GlobalReceivePacket, 0xA8D638),
// read at the offsets its command gives; its words are unaligned.
unsigned char const * Packet()
{
	return reinterpret_cast<unsigned char const *>(&SessionClass::Instance.GlobalReceivePacket);
}

int Packet_Int(int offset)
{
	int value = 0;
	std::memcpy(&value, Packet() + offset, sizeof value);
	return value;
}

// Where the packet came from (SessionClass::GlobalReceiveAddress, 0xA8D804).
IPXAddressClass & Sender_Address()
{
	return SessionClass::Instance.GlobalReceiveAddress;
}

// A node's address as the IPX code takes it (its twelve bytes at +0x28).
IPXAddressClass & Address_Of(NodeNameType * node)
{
	return *reinterpret_cast<IPXAddressClass *>(node->Address);
}

bool From_Sender(NodeNameType * node)
{
	return Address_Of(node) == Sender_Address(); // 0x53EE70
}

// _stricmp (0x7C8D20) of a node's name narrowed (WideToCharRing 0x7350C0)
// and the sender's name. A null node (an empty player row) is narrowed to
// null and _stricmp reads address 0 (FIX LobbyPacketEmptyRow, see
// Process_Lobby_Packets: it names no one).
bool Same_Name(NodeNameType const * node, char const * name)
{
	if constexpr (Fixes::Enabled) {
		if (node == nullptr) {
			return false;
		}
	}
	return Game_stricmp(WideToCharRing(node->Name), name) == 0;
}

// wcscpy (0x7CA489) of `name` widened through the ring (CharToWideRing,
// 0x735120) into `to`, unbounded: a node's name of 20 characters or more
// runs on into its address, the network text into the received packet
// (FIX LobbyPacketNameBound, see Process_Lobby_Packets: at most `room` - 1
// characters and the terminator).
void Copy_Name(WideChar * to, std::size_t room, char const * name)
{
	WideChar const * from = CharToWideRing(name);
	std::size_t n = 0;
	if (from != nullptr) {
		while ((!Fixes::Enabled || n + 1 < room) && from[n] != 0) {
			to[n] = from[n];
			++n;
		}
	}
	(void)room;
	to[n] = 0;
}

// The lobby keeps a player's serial number (22 digits) at +0x34 of its
// node, right after the twelve bytes of the IPX address (strcpy in the
// executable). MERGE: session/nodenametype.h declares YRpp's Address[16]
// and Serial[19] at +0x38 instead (NEEDS, wave 22a). The executable's
// strcpy and strcmp have no bound (on into Country and the node's other
// fields; FIX LobbySerialBound, see Process_Lobby_Packets: at most 22
// characters and the terminator, +0x34 to +0x4A, before Country).
char * Serial_Of(NodeNameType * node)
{
	return reinterpret_cast<char *>(node) + 0x34;
}

int const SerialRoom = 0x17;

void Copy_Serial(NodeNameType * node, unsigned char const * serial)
{
	char * const to = Serial_Of(node);
	int n = 0;
	while ((!Fixes::Enabled || n + 1 < SerialRoom) && serial[n] != 0) {
		to[n] = static_cast<char>(serial[n]);
		++n;
	}
	to[n] = 0;
}

bool Same_Serial(NodeNameType * node, unsigned char const * serial)
{
	if constexpr (Fixes::Enabled) {
		return std::strncmp(Serial_Of(node), reinterpret_cast<char const *>(serial), SerialRoom) == 0;
	}
	return std::strcmp(Serial_Of(node), reinterpret_cast<char const *>(serial)) == 0;
}

// The game list's and the player list's entries are nodes too, their
// words kept at unaligned offsets inside the node (in its address bytes
// and after them).
void Put_Int(NodeNameType * node, int offset, int value)
{
	std::memcpy(reinterpret_cast<unsigned char *>(node) + offset, &value, sizeof value);
}

unsigned char & Byte_Of(NodeNameType * node, int offset)
{
	return reinterpret_cast<unsigned char *>(node)[offset];
}

// The tick stopwatch read in line (0x887338; TickStopwatch::Value's
// steps): its gathered ticks, plus the system timer's since it started
// while it runs.
int Stopwatch_Now()
{
	return TickStopwatch::Instance.Value();
}

// A node of 0x85 bytes: operator new (0x7C8E17) and the address's default
// constructor (0x53ECB0) on +0x28. The other bytes are the allocator's, as
// here (FIX LobbyNodeHeapBytes, see Process_Lobby_Packets: zero).
// Modelling: a failed new throws here (the executable goes on with null).
NodeNameType * New_Node()
{
	NodeNameType * const node = Fixes::Enabled ? new NodeNameType() : new NodeNameType;
	new (node->Address) IPXAddressClass();
	return node;
}

// The same, then all 0x85 bytes zeroed (rep stos of 0x21 words and a
// byte), the address's too.
NodeNameType * New_Zeroed_Node()
{
	NodeNameType * const node = New_Node();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	return node;
}

// The node at `index` of `list` deleted (operator delete, 0x7C8B3D) and
// taken out: its place looked up again (slot 4, FindItemIndex, of the
// pointer) and the items after it moved down (inline). The executable
// deletes first and looks the pointer up after; the order is turned round
// here (the same result).
void Drop(DynamicVectorClass<NodeNameType *> & list, int index)
{
	NodeNameType * const node = list.Items[index];
	int const at = list.FindItemIndex(node);
	delete node;
	if (at != -1) {
		list.RemoveItem(at);
	}
}

// The first node from entry 1 on whose address is the sender's dropped.
void Drop_First_From_Sender(DynamicVectorClass<NodeNameType *> & list)
{
	for (int i = 1; i < list.Count; ++i) { // the count read each round
		if (From_Sender(list.Items[i])) {
			Drop(list, i);
			return;
		}
	}
}

// A global packet of 0x1C7 bytes, zero but for its command and the fields
// put in (the executable's rep stos of 0x71 words, a word and a byte).
struct Packet_Out
{
	unsigned char Bytes[0x1C7] = {};

	explicit Packet_Out(int command) { Int(0x00, command); }

	void Int(int offset, int value) { std::memcpy(Bytes + offset, &value, sizeof value); }

	// The session's Handle (+0x148, 0xA8B380) at +0x04: strcpy in the
	// executable; here at most the Handle's 20 bytes.
	void Handle()
	{
		char const * const handle = SessionClass::Instance.Handle;
		std::size_t length = 0;
		while (length < sizeof SessionClass::Instance.Handle && handle[length] != 0) {
			++length;
		}
		std::memcpy(Bytes + 0x04, handle, length);
	}

	int Send(IPXAddressClass const * address, int ack)
	{
		return IPXManagerClass::Instance.Send_Global_Message(Bytes, 0x1C7, ack, address, 0, 0); // 0xA8E9C0; 0x5410F0
	}
};

// A refusal (command 8) with its reason at +0x2F sent to the sender, an
// acknowledgement asked for.
void Refuse(int reason)
{
	Packet_Out refusal(8);
	refusal.Int(0x2F, reason);
	refusal.Send(&Sender_Address(), 1);
}

void Play(int sound)
{
	VocClass::PlayGlobal(sound, 0x2000, 1.0f, nullptr); // 0x750920; the sound in ECX, 0x2000 in EDX
}

// swprintf (0x7CA564) into `out`, unbounded (FIX LobbyPacketFormatBound,
// see Process_Lobby_Packets: at most `capacity` characters with the
// terminator).
void Format_Wide(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, Fixes::Enabled ? capacity : static_cast<std::size_t>(-1) / 2, format, args);
	va_end(args);
}

// The chat output given a formatted line as its format, as the executable
// does: formatted a second time, so a '%' in a game's name reads arguments
// that are not there (FIX LobbyNewsFormat, see Process_Lobby_Packets: the
// line goes in through "%s").
void Print_News(WideChar const * text)
{
	if constexpr (Fixes::Enabled) {
		NetShare::Print_To_Chat_Output(ChatColor, u"%s", text); // 0x5E2700
	} else {
		NetShare::Print_To_Chat_Output(ChatColor, text); // 0x5E2700, the line as the format
	}
}

// A line of the game list's news (TXT_S_FORMED_NEW_GAME, TXT_GAME_NOW_IN_
// PROGRESS) formatted with the sender's name into the 160-byte buffer and
// put in the chat output as the format.
void Print_Game_News(char const * label, int line, char const * name)
{
	WideChar text[80];
	WideChar const * const sender = CharToWideRing(name);
	Format_Wide(text, 80, StringTable::LoadString(label, nullptr, NetDlg2File, line), sender); // 0x734E60
	Print_News(text);
}

// The same for a known game whose flag changed: there the executable
// plays the sound after the format and before the print.
void Game_Changed_News(char const * label, int line, int sound, char const * name)
{
	WideChar text[80];
	WideChar const * const sender = CharToWideRing(name);
	Format_Wide(text, 80, StringTable::LoadString(label, nullptr, NetDlg2File, line), sender);
	VocClass::PlayGlobal(sound, 0x2000, 1.0f, nullptr); // 0x750920
	Print_News(text);
}

// IPXManagerClass::Service's answer (1 when every service it ran
// succeeded, 0 when one failed; answering since wave 22b).
bool Serviced(IPXManagerClass & manager)
{
	return manager.Service() != 0; // 0x541820
}

// The game mode's slot 36 (MPGameModeClass::vt_entry_90): with dialog 0x6B
// on top, the mode its list (0x6EB) has selected (LB_GETCURSEL, then
// LB_GETITEMDATA; nothing when none is); else the session's mode. An
// entry without a mode and no session mode are called through (FIX
// LobbyNoModeSlot36, see Process_Lobby_Packets: nothing is run).
void Run_Mode_Slot_36()
{
	if (UI::GetTopDialogValue() == 0x6B) { // 0x775B20
		void * const dialog = UI::GetTopDialog(); // 0x775B10
		std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x188, 0, 0); // 0x7E1490
		if (selected == -1) {
			return;
		}
		auto * const mode = reinterpret_cast<MPGameModeClass *>(
			Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x199, static_cast<std::uintptr_t>(selected), 0));
		if (!Fixes::Enabled || mode != nullptr) {
			mode->vt_entry_90(); // slot 36 (+0x90)
		}
		return;
	}
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
	if (!Fixes::Enabled || mode != nullptr) {
		mode->vt_entry_90();
	}
}

// ---- The commands (all of 0x5E00B0; split here by its branches).

// 0x01: a game announced (the answer to a game query: its network text as
// the name, its lobby flag in bit 0 of +0x2F, open while set). The game
// list from entry 1 (entry 0 is the lobby's own line).
void Game_Announced(Refreshes & refresh, char const * name)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824; // +0x2824, 0xA8DA5C
	unsigned char const open = Packet()[0x2F] & 1; // 0xA8D667
	for (int i = 1; i < games.Count; ++i) { // the count read each round
		NodeNameType * const game = games.Items[i]; // 0xA8DA60
		if (!Same_Name(game, name)) {
			continue;
		}
		Put_Int(game, 0x35, Stopwatch_Now()); // the time it was last heard of
		if (Byte_Of(game, 0x34) == open) {
			return;
		}
		refresh.Games = true;
		Byte_Of(game, 0x34) = open;
		if (Byte_Of(game, 0x34) != 0) {
			Address_Of(game) = Sender_Address(); // 0xA8D804, twelve bytes
		}
		if (NetShare::LobbyState < 2) { // 0xAC0264
			// Here the executable plays the sound before the chat line.
			if (Byte_Of(game, 0x34) != 0) {
				Game_Changed_News("TXT_S_FORMED_NEW_GAME", 0x108A, RulesClass::Instance->GameForming, name); // 0x831660; +0x6B8
			} else {
				Game_Changed_News("TXT_GAME_NOW_IN_PROGRESS", 0x108F, RulesClass::Instance->GameClosed, name); // 0x831644; +0x6A8
			}
		}
		return;
	}
	NodeNameType * const game = New_Node();
	Copy_Name(game->Name, 20, name);
	Address_Of(game) = Sender_Address();
	Byte_Of(game, 0x34) = open;
	Put_Int(game, 0x35, Stopwatch_Now());
	// AddItem inline; a game the full list does not take is lost (leaked;
	// quirk kept).
	games.AddItem(game);
	Drop_First_From_Sender(session.unknown_vector_280C); // 0xA8DA44: no longer a player of the lobby
	if (open != 0 && NetShare::LobbyState < 2) {
		Print_Game_News("TXT_S_FORMED_NEW_GAME", 0x10B8, name);
		Play(RulesClass::Instance->GameForming); // +0x6B8
	}
	refresh.Players = true;
	refresh.Games = true;
}

// 0x03: a player of the game this computer looks at (the answer to a join
// query, NetShare::Answer_Query's: name, serial +0x18, side +0x2F, colour
// +0x33, network text CRC +0x37, row +0x53, observer +0x57).
void Game_Player(Refreshes & refresh, char const * name)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array; // 0xA8DA74
	bool known = false;
	for (int i = 0; i < nodes.Count; ++i) {
		if (From_Sender(nodes.Items[i])) {
			known = true;
			break;
		}
	}
	if (session.unknown_vector_2824.Count != 0
		&& Game::Name_CRC(Game::NetworkText) != static_cast<unsigned>(Packet_Int(0x37))) { // 0xA8D610; 0x5DAC00
		known = true; // another game's player
	}
	if (Game_stricmp(session.Handle, name) == 0 || known) { // 0xA8B380
		return;
	}
	NodeNameType * const node = New_Zeroed_Node();
	Copy_Name(node->Name, 20, name);
	Copy_Serial(node, Packet() + 0x18); // 0xA8D650
	Address_Of(node) = Sender_Address();
	node->SetCountry(Packet_Int(0x2F)); // 0xA8D667
	node->SetColor(Packet_Int(0x33));   // 0xA8D66B
	node->SetStartPoint(NodeNameType::Random);
	node->SetTeam(NodeNameType::Random);
	if (Packet_Int(0x57) != 0) { // 0xA8D68F
		node->SpectatorFlag = 0xFFFFFFFFu; // +0x6B
	}
	nodes.AddItem(node); // AddItem inline; not taken: leaked (quirk kept)
	int const row = Packet_Int(0x53); // 0xA8D68B
	// The row is not looked at: one outside 0 to 7 is written outside
	// PlayerRowNodes (FIX LobbyPacketRowBound: not set).
	if (!Fixes::Enabled || (row >= 0 && row < 8)) {
		NetShare::SetRowNode(row, node); // 0x5E8D90, the row in ECX, the node in EDX
	}
	Drop_First_From_Sender(session.unknown_vector_280C);
	NetShare::ResetOtherMarks();                           // 0x5E9850
	NetShare::EnableOwnRow(UI::FindDialog(0xBD), true);    // 0x775940; 0x5EDDE0
	Debug::Log("New Player");                              // 0x831638; 0x4068E0
	refresh.Players = true;
	if (NetShare::LobbyState >= 2) {
		Play(RulesClass::Instance->PlayerJoined); // +0x6C0
	}
}

// 0x04: a player in the LAN lobby says it is there (Broadcast_Lobby_
// Packets' presence: its UniqueID at +0x2F, colour at +0x33).
void Player_Present(Refreshes & refresh, char const * name)
{
	SessionClass & session = SessionClass::Instance;
	if (Packet_Int(0x2F) == session.UniqueID) { // 0xA8B37C: this computer's own
		return;
	}
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C; // +0x280C, 0xA8DA44
	NodeNameType * player = nullptr;
	for (int i = 0; i < players.Count; ++i) {
		if (From_Sender(players.Items[i])) {
			player = players.Items[i];
			break;
		}
	}
	bool const known = player != nullptr;
	if (!known) {
		player = New_Node();
	}
	Copy_Name(player->Name, 20, name);
	if (!known) {
		Address_Of(player) = Sender_Address();
	}
	Put_Int(player, 0x34, Stopwatch_Now()); // the time it was last heard of
	Byte_Of(player, 0x38) = 0;
	Put_Int(player, 0x39, Packet_Int(0x33)); // its colour
	if (!known) {
		players.AddItem(player); // AddItem inline; not taken: leaked (quirk kept)
	}
	if (NetShare::PlayerListMode == 0) { // 0xAC0260: the lobby's players are shown
		refresh.Players = true;
	}
}

// 0x05: asked who is there: this computer's presence (command 4: the
// Handle, UniqueID at +0x2F, PlayerColor at +0x33) sent back with an
// acknowledgement, outside a game's lobby.
void Presence_Asked()
{
	if (NetShare::LobbyState == 1 || NetShare::LobbyState == 2) {
		return;
	}
	SessionClass const & session = SessionClass::Instance;
	Packet_Out presence(4);
	presence.Handle();
	presence.Int(0x2F, session.UniqueID);    // 0xA8B37C
	presence.Int(0x33, session.PlayerColor); // 0xA8B394
	presence.Send(&Sender_Address(), 1);
	Game::CallBack(); // 0x48D080
}

// 0x06: a join request (this computer hosts): name, serial +0x18, side
// +0x2F, colour +0x33, versions +0x3B and +0x3F, the rules', AI and art
// INIs' CRCs +0x43, +0x47 and +0x4B, the build +0x4F, the observer flag
// +0x57.
void Join_Request(Refreshes & refresh, char const * name)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array; // 0xA8DA74
	if (nodes.Count == 0) {
		Refuse(5); // no game: TXT_GAME_CANCELLED
		return;
	}
	bool taken = false; // the name is another computer's
	bool again = false; // this player is in already (it asked before)
	for (int i = 1; i < nodes.Count; ++i) {
		if (!Same_Name(nodes.Items[i], name)) {
			continue;
		}
		if (Address_Of(nodes.Items[i]) != Sender_Address()) { // 0x53EF60
			taken = true;
		} else {
			again = true;
		}
		break;
	}
	if (Same_Name(nodes.Items[0], name) || taken) {
		Refuse(0); // TXT_NAME_MUSTBE_UNIQUE
		return;
	}
	bool const observer = Packet_Int(0x57) == 1; // 0xA8D68F
	if (!again) {
		if (!observer) {
			if (NetShare::AreRowsFull()) { // 0x5E9510
				Refuse(1);
				return;
			}
		} else if (NetShare::NoOpenObserverRow()) { // 0x5E9560
			Refuse(1);
			return;
		}
	}
	bool fits = true;
	if (!again) {
		if (static_cast<unsigned>(Packet_Int(0x43)) != NetShare::LobbyRulesCRC) { // 0xA8D67B, 0xAC026C
			fits = false;
		}
		if (static_cast<unsigned>(Packet_Int(0x47)) != AI_INI_CRC()) { // 0xA8D67F; 0x679ED0
			fits = false;
		}
		if (static_cast<unsigned>(Packet_Int(0x4B)) != NetShare::LobbyArtCRC) { // 0xA8D683, 0xAC0270
			fits = false;
		}
		if (Packet_Int(0x4F) != BuildInfo::Number_Value()) { // 0xA8D687; 0x777B50
			fits = false;
		}
	}
	int serials = 0;
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		if (Same_Serial(nodes.Items[i], Packet() + 0x18)) { // inline strcmp with 0xA8D650
			++serials;
		}
	}
	if (serials >= 1 && !again) {
		Refuse(7); // TXT_SERIAL_DUP
		return;
	}
	if (!fits) {
		Refuse(6); // TXT_MISMATCH
		return;
	}
	if (again) {
		return;
	}
	unsigned const version = VersionClass::Instance.Clip_Version(
		static_cast<unsigned>(Packet_Int(0x3B)), static_cast<unsigned>(Packet_Int(0x3F))); // 0xA8ECE0; 0x74FD60
	session.GameVersion = static_cast<int>(version); // +0x68C, 0xA8B8C4 (its guard dropped in wave 22b)
	if (version == 0) {
		Refuse(2); // TXT_YOURGAME_OUTDATED
		return;
	}
	if (version == 0xFFFFFFFFu) {
		Refuse(3); // TXT_DESTGAME_OUTDATED
		return;
	}
	session.CommProtocol = VersionClass::Version_Protocol(version); // 0x74FD20; 0xA8B24C
	NodeNameType * const node = New_Zeroed_Node();
	Copy_Name(node->Name, 20, name);
	Address_Of(node) = Sender_Address();
	int const side = Packet_Int(0x2F); // 0xA8D667
	if (session.MPGameMode != nullptr) { // 0xA8B23C
		// Slot 7 (+0x1C) says whether the mode takes the side; else slot
		// 10 (+0x28) gives the mode's.
		node->SetCountry(session.MPGameMode->vt_entry_1C(static_cast<unsigned>(side)) ? side
																					 : session.MPGameMode->vt_entry_28());
	}
	Copy_Serial(node, Packet() + 0x18);
	int color = Packet_Int(0x33); // 0xA8D66B
	if (NetShare::ColorTaken(color)) { // 0x5E96A0, the colour in ECX
		color = -2;
	}
	if (Packet_Int(0x57) == 1) {
		color = -2;
		node->SetCountry(-3);
		node->SpectatorFlag = 0xFFFFFFFFu; // +0x6B
	} else {
		node->SpectatorFlag = 0;
		if (Packet_Int(0x2F) == -3) {
			node->SetCountry(session.MPGameMode != nullptr ? session.MPGameMode->vt_entry_28() : -2);
		}
	}
	node->SetColor(color);
	node->SetStartPoint(NodeNameType::Random);
	node->SetTeam(session.MPGameMode != nullptr ? session.MPGameMode->vt_entry_2C() : -2); // slot 11
	nodes.AddItem(node); // AddItem inline; not taken: leaked (quirk kept)
	int const row = NetShare::PlaceNode(node); // 0x5E9240
	NetShare::ResetOtherMarks();               // 0x5E9850
	Packet_Out answer(7);
	answer.Handle();
	refresh.Players = true;
	answer.Int(0x2F, node->GetCountry()); // 0x696F10
	answer.Int(0x33, node->GetColor());   // 0x696F20
	answer.Int(0x57, NetShare::ObserverRow); // 0x8316A4
	answer.Int(0x53, row);
	answer.Send(&Sender_Address(), 1);
	Play(RulesClass::Instance->PlayerJoined); // +0x6C0
	if (session.MPGameMode != nullptr) {
		int const most = session.MPGameMode->vt_entry_98(); // slot 38
		if (most != -1) {
			session.ScenarioMaxPlayers = most; // 0xA8BB0C
		}
	}
	NetShare::Send_Game_Options(true, false); // 0x5E32D0, `force` in CL, `now` in DL
	Packet_Out rows(0x16);
	rows.Handle();
	// BuildRowsText writes the text in place at +0x2F in the executable;
	// the rows' text fits the 0x198 bytes there.
	WideChar text[0xCC] = {};
	NetShare::BuildRowsText(text); // 0x5E8DC0
	std::memcpy(rows.Bytes + 0x2F, text, sizeof text);
	int const players = nodes.Count; // read once
	for (int i = 1; i < players; ++i) {
		rows.Send(&Address_Of(nodes.Items[i]), 1);
		Game::CallBack(); // 0x48D080
	}
	NetShare::Run_Mode_Slot_37(); // 0x5E2FA0
}

// 0x07: the host took this computer into its game (side +0x2F, colour
// +0x33, row +0x53, the observer row +0x57).
void Taken_In(Refreshes & refresh, char const * name)
{
	if (NetShare::LobbyState == 2) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	Copy_Name(Game::NetworkText, 20, name); // 0xA8D610: the game's name is the host's
	session.SetSide(Packet_Int(0x2F), false);  // 0x69B760
	session.SetColor(Packet_Int(0x33), false); // 0x69B7E0
	session.RouterAddress = Sender_Address();  // 0xA8BB1C
	NetShare::LobbyState = 2;
	NetShare::DeleteNodes(NodeNameType::Array); // 0x5C6120
	NodeNameType * const self = New_Zeroed_Node();
	Copy_Name(self->Name, 20, session.Handle);
	self->SetCountry(session.GetChosenSide());  // 0x69B700
	self->SetColor(session.GetChosenColor());   // 0x69B720
	self->SetStartPoint(NodeNameType::Random);
	self->SetTeam(NodeNameType::Random);
	NetShare::ObserverRow = Packet_Int(0x57); // 0x8316A4
	if (Packet_Int(0x53) == Packet_Int(0x57) && Packet_Int(0x2F) == -3) {
		self->SpectatorFlag = 0xFFFFFFFFu;
	}
	NodeNameType::Array.AddItem(self); // AddItem inline; not taken: leaked (quirk kept)
	NetShare::OutsideGameLobby = false; // 0x831274
	UI::CloseDialog(nullptr, 0);         // 0x7757E0, ECX and EDX 0
	NetShare::LobbyResult = 0;
	NetShare::ClearOptionTexts(); // 0x5E8B40
	NetShare::ResetRowsAndAI();   // 0x5E8B60
	int const row = Packet_Int(0x53);
	// The row is not looked at: one outside 0 to 7 is taken, written
	// outside PlayerRowNodes (FIX LobbyPacketRowBound: not taken).
	if (!Fixes::Enabled || (row >= 0 && row < 8)) {
		NetShare::SetOwnRow(row); // 0x5E8DA0
	}
	OwnerDraw::LoadCoopGameSetupArt(); // 0x72CF40
	void * const dialog = UI::OpenDialog(Game::hInstance, 0xBD, Game::hWnd, &NetShare::Guest_Lobby_Proc, false); // 0xB732F0, 0xB73550; 0x775700
	UI::RegisterWindow(dialog, 0xBD); // 0x622820
	Platform::Show_Window(dialog, 1);  // 0x7E1498
	refresh.Players = true;
	NetShare::Broadcast_Lobby_Packets(true, true, true, false); // 0x5DF9E0
}

// 0x08: refused by the host (the reason at +0x2F) or, in a game's lobby,
// the game gone.
void Refused(Refreshes & refresh)
{
	SessionClass & session = SessionClass::Instance;
	int reason = 0;
	if (NetShare::LobbyState == 2) {
		// The game is left: command 0x0A with the Handle to each other
		// player (an acknowledgement asked for), then to everyone and to
		// DestNet without one; the sends waited for.
		Packet_Out leave(0xA);
		leave.Handle();
		IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
		for (int i = 1; i < NodeNameType::Array.Count; ++i) { // the count read each round
			leave.Send(&Address_Of(NodeNameType::Array.Items[i]), 1);
			Game::CallBack();
		}
		leave.Send(nullptr, 0);
		if (session.HasDestNet != 0) { // 0xA8D5FC
			leave.Send(&session.DestNet, 0); // 0xA8D600
		}
		while (manager.Global_Num_Send() > 0 && Serviced(manager)) { // 0x5422D0; 0x541820
			Game::CallBack();
		}
		Game::NetworkText[0] = 0; // a word store at 0xA8D610
		NetShare::ClearOptionTexts(); // 0x5E8B40
		NetShare::ResetRows();        // 0x5E8AE0
		NetShare::DeleteNodes(NodeNameType::Array);       // 0x5C6120
		NetShare::DeleteNodes(session.unknown_vector_280C);
		NetShare::PlayerListMode = 0;       // 0xAC0260
		NetShare::OutsideGameLobby = true;  // 0x831274
		NetShare::LobbyState = -1;
		reason = 4;
		refresh.Players = true;
	} else if (NetShare::LobbyState == 1) {
		NetShare::LobbyState = -1;
		reason = Packet_Int(0x2F); // 0xA8D667
	} else if (NetShare::LobbyState != -1) {
		return;
	}
	NetShare::Print_To_Chat_Output(ChatColor,
		StringTable::LoadString("TXT_REQUEST_DENIED", nullptr, NetDlg2File, 0x11BC)); // 0x8314AC
	Play(RulesClass::Instance->SystemError); // +0x6B0
	char const * label = nullptr;
	int line = 0;
	switch (reason) {
	case 0:
		label = "TXT_NAME_MUSTBE_UNIQUE"; // 0x831620
		line = 0x11C2;
		break;
	case 1:
		if (Game::ObserverMode == 0) { // 0xAC10C8
			label = "TXT_GAME_FULL"; // 0x831610
			line = 0x11C4;
		} else {
			label = "TXT_OBSERVER_FULL"; // 0x8315FC
			line = 0x11C6;
		}
		break;
	case 2:
		label = "TXT_YOURGAME_OUTDATED"; // 0x82C6E4
		line = 0x11C8;
		break;
	case 3:
		label = "TXT_DESTGAME_OUTDATED"; // 0x82C6FC
		line = 0x11CA;
		break;
	case 6:
		label = "TXT_MISMATCH"; // 0x82C6D4
		line = 0x11CC;
		break;
	case 5:
		label = "TXT_GAME_CANCELLED"; // 0x8315E8
		line = 0x11CE;
		break;
	case 7:
		label = "TXT_SERIAL_DUP"; // 0x8315D8
		line = 0x11D0;
		break;
	default: // 4, the game left, and any other: no box
		break;
	}
	if (label != nullptr) {
		WideChar const * const text = StringTable::LoadString(label, nullptr, NetDlg2File, line);
		if (text != nullptr) {
			// A plain box (kind 0) whose service runs this loop again.
			NetShare::Message_Box(text, 0, &NetShare::Lobby_Packets_Service, false); // 0x5E2CD0; 0x5DAF20
		}
	}
	if (UI::GetTopDialogValue() == 0xBB) { // the LAN lobby itself: its controls back on
		void * const dialog = UI::GetTopDialog();
		if (dialog != nullptr) {
			Platform::Enable_Window(dialog, 1); // 0x7E14A0
			void * const control = Platform::Get_Dialog_Item(dialog, 0x541); // 0x7E14A8
			if (control != nullptr) {
				Platform::Enable_Window(control, 1);
			}
		}
	} else {
		NetShare::LobbyResult = 2;
	}
	NetShare::Broadcast_Lobby_Packets(false, false, true, false);
}

// 0x0A: a player (or a game's host) gone: its game, node and player list
// entry dropped.
void Gone(Refreshes & refresh, char const * name)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824; // 0xA8DA5C
	for (int i = 1; i < games.Count; ++i) { // the count read each round
		NodeNameType * const game = games.Items[i];
		if (!Same_Name(game, name) || !From_Sender(game)) {
			continue;
		}
		if (i == NetShare::PlayerListMode) { // 0xAC0260: the game selected
			NetShare::ClearOptionTexts(); // 0x5E8B40
			NetShare::ResetRows();        // 0x5E8AE0
			NetShare::DeleteNodes(NodeNameType::Array); // 0x5C6120
			// The top dialog asked twice, as in the executable.
			if (UI::GetTopDialogValue() != 0xBB && UI::GetTopDialogValue() == 0xBD) {
				NetShare::LobbyResult = 2;
			}
		}
		if (NetShare::LobbyState > 0 && i == NetShare::PlayerListMode) {
			NetShare::LobbyState = -1;
		}
		Drop(games, i);
		NetShare::PlayerListMode = i - 1;
		refresh.Games = true;
		NetShare::Broadcast_Lobby_Packets(false, true, true, false); // 0x5DF9E0
		// Quirk kept: the loop goes on at i + 1, so the game after a
		// dropped one is not looked at.
	}
	NetShare::FreeRowOfAddress(Sender_Address()); // 0x5E9290
	bool removed = false;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if (!From_Sender(NodeNameType::Array.Items[i])) {
			continue;
		}
		Drop(NodeNameType::Array, i);
		removed = true;
		if (NetShare::LobbyState >= 2) {
			Play(RulesClass::Instance->PlayerLeft); // +0x6BC
		}
		// The same quirk: the node after a dropped one is skipped.
	}
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C; // 0xA8DA44
	for (int i = 1; i < players.Count; ++i) {
		if (From_Sender(players.Items[i])) {
			Drop(players, i); // the same quirk
		}
	}
	if (removed) {
		NetShare::ResetOtherMarks(); // 0x5E9850
		NetShare::EnableOwnRow(UI::FindDialog(0xBD), true); // 0x5EDDE0
		Run_Mode_Slot_36();
	}
	refresh.Players = true;
}

// 0x0B, 0x0E: the host starts the game (MaxAhead at +0x2F); only in a
// game's lobby.
void Game_Starts(int command)
{
	if (NetShare::LobbyState != 2) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	Game::Network::MaxAhead = Packet_Int(0x2F); // 0xA8B550
	session.RouterAddress = Sender_Address();   // 0xA8BB1C
	session.MPlayerCount = NodeNameType::Array.Count; // 0xA8B54C
	NetShare::LobbyResult = 1;
	if (command == 0xB) {
		NetShare::LobbyState = 3;
	} else if (command == 0xE) {
		NetShare::LobbyState = 4;
	}
}

// 0x0C: a chat line (the packet's Message, in its Color), in a game's
// lobby only when its network text CRC (+0x114) is this game's.
void Chat(char const * name)
{
	GlobalPacketType const & packet = SessionClass::Instance.GlobalReceivePacket;
	int const color = packet.Color; // +0x110, 0xA8D748
	if (NetShare::LobbyState == 2 && Game::Name_CRC(Game::NetworkText) != packet.NameCRC) { // 0x5DAC00; 0xA8D74C
		return;
	}
	// The text read in place (0xA8D668): on into the colour when it fills
	// its 112 characters (FIX LobbyPacketInPlace: a copy ended there).
	WideChar message[113] = {};
	WideChar const * text = packet.Message;
	if constexpr (Fixes::Enabled) {
		std::memcpy(message, packet.Message, sizeof packet.Message);
		text = message;
	}
	NetShare::Print_To_Chat_Output(color, u"[%s] %s", CharToWideRing(name), text); // 0x81B460
	Play(RulesClass::Instance->IncomingMessage); // +0x6AC
}

// 0x16: the host's rows (its rows' text at +0x2F), unless this computer's
// player hosts.
void Rows_Text(Refreshes & refresh)
{
	if (NetShare::IsHandleNetworkName()) { // 0x5E8760
		return;
	}
	// Apply_Rows_Text reads the text in place at 0xA8D667 (unaligned), on
	// past the packet's end while no 0 unit comes (FIX LobbyPacketInPlace:
	// an aligned copy ended at the packet's end).
	if constexpr (Fixes::Enabled) {
		WideChar text[0xCD] = {};
		std::memcpy(text, Packet() + 0x2F, 0x198);
		NetShare::Apply_Rows_Text(text); // 0x5E8EA0, ECX
	} else {
		NetShare::Apply_Rows_Text(reinterpret_cast<WideChar const *>(Packet() + 0x2F)); // 0x5E8EA0, in place
	}
	refresh.Players = true;
}

// 0x17: a line of game options from a player of this game (any node).
void Options_Line(char const * name)
{
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array;
	for (int i = 0; i < nodes.Count; ++i) {
		if (!Same_Name(nodes.Items[i], name)) {
			continue;
		}
		// Quirk kept: the index found is compared with -1.
		if (i != -1 && !NetShare::LobbyLaunched) { // 0xAC0268
			// The text read in place (0xA8D667), on past the packet's end
			// while no NUL comes (FIX LobbyPacketInPlace: a copy ended at
			// the packet's end).
			if constexpr (Fixes::Enabled) {
				char text[0x199] = {};
				std::memcpy(text, Packet() + 0x2F, 0x198);
				NetShare::Decode_Game_Options(text, name); // 0x5E3D10, ECX and EDX; the answer unused
			} else {
				NetShare::Decode_Game_Options(reinterpret_cast<char const *>(Packet() + 0x2F), name);
			}
		}
		return;
	}
}

// atol (0x7C9B72) of a token, 0 for none.
int Token_Value(char const * token)
{
	return token != nullptr ? static_cast<int>(std::atol(token)) : 0;
}

// 0x18: a player's own choices ("country,colour,start,team" at +0x30)
// taken into its row.
void Player_Choices(Refreshes & refresh, char const * name)
{
	SessionClass & session = SessionClass::Instance;
	// _strdup (0x7D5408) of the text at 0xA8D668, freed (0x7C93E8) at the
	// end: read on past the packet's end while no NUL comes (FIX
	// LobbyPacketInPlace: the copy ends at the packet's end).
	std::vector<char> copy;
	if constexpr (Fixes::Enabled) {
		copy.assign(Packet() + 0x30, Packet() + 0x1C7);
	} else {
		char const * const text = reinterpret_cast<char const *>(Packet() + 0x30);
		copy.assign(text, text + std::strlen(text));
	}
	copy.push_back(0);
	for (int row = 0; row < 8; ++row) {
		if (!Same_Name(session.PlayerRowNodes[row], name)) { // 0xA8DA90
			continue;
		}
		// Quirk kept: the row found is compared with -1.
		if (row == -1 || NetShare::LobbyLaunched) { // 0xAC0268
			return;
		}
		int const country = Token_Value(std::strtok(copy.data(), ",")); // 0x7C9CC2; 0x817F70
		int color = Token_Value(std::strtok(nullptr, ","));
		int start = Token_Value(std::strtok(nullptr, ","));
		int const team = Token_Value(std::strtok(nullptr, ","));
		// The lobby dialog looked up (0xBC, else 0xBD); the answer is not
		// used.
		if (UI::FindDialog(0xBC) == nullptr) { // 0x775940
			UI::FindDialog(0xBD);
		}
		// The row's node is read again for each step, as in the executable.
		auto node = [&session, row]() { return session.PlayerRowNodes[row]; };
		bool const countryChanged = node()->GetCountry() != country; // 0x696F10
		if (countryChanged) {
			node()->SetCountry(country);
		}
		bool const colorChanged = node()->GetColor() != color;
		if (colorChanged) {
			if (session.Is_Color_Taken(color)) { // 0x69B600
				color = -2;
			}
			node()->SetColor(color);
		}
		bool const startChanged = node()->GetStartPoint() != start;
		if (startChanged) {
			if (NetShare::StartTaken(start)) { // 0x5E9720, ECX
				start = -2;
			}
			node()->SetStartPoint(start);
		}
		bool const teamChanged = node()->GetTeam() != team;
		if (teamChanged) {
			node()->SetTeam(team);
		}
		if (countryChanged || colorChanged || startChanged || teamChanged) {
			refresh.Players = true;
			NetShare::Send_Game_Options(true, false); // 0x5E32D0
		}
		return;
	}
}

} // namespace

// gamemd 0x5E00B0 NetShare::Process_Lobby_Packets() (?)
void NetShare::Process_Lobby_Packets()
{
	// The fixes of this function's branches (the helpers above):
	// FIX LobbyPacketEmptyRow: the executable narrows an empty row's null
	// node and _stricmp reads address 0; this takes it as naming no one.
	// FIX LobbyPacketNameBound: the executable's wcscpy of a widened name
	// has no bound (a node's name of 20 characters or more runs on into
	// its address, the network text into the received packet); this
	// copies at most 19 characters and the terminator.
	// FIX LobbySerialBound: the executable's strcpy and strcmp of a
	// player's serial at +0x34 of its node have no bound (on into Country
	// and the rest); this stops at 22 characters and the terminator.
	// FIX LobbyNodeHeapBytes: the executable leaves a new node's bytes
	// other than the address as the heap gave them (garbage C++ cannot
	// reproduce); this zeroes them.
	// FIX LobbyPacketFormatBound: the executable's swprintf of the news
	// into the 80 units has no bound; this cuts the line there.
	// FIX LobbyNewsFormat: the executable passes the formatted news line
	// to Print_To_Chat_Output as its format (a '%' in a game's name reads
	// arguments that are not there); this passes it through "%s".
	// FIX LobbyNoModeSlot36: the executable calls slot 36 through a list
	// entry without a mode or a null session mode; this runs nothing.
	// FIX LobbyPacketRowBound: the executable sets the row a packet names
	// whatever it is (outside 0 to 7, outside PlayerRowNodes); this leaves
	// such a row alone.
	// FIX LobbyPacketInPlace: the executable reads the packet's texts in
	// place (the name on into the packet, the message into the colour, the
	// options and rows on past the packet's end while no 0 comes); this
	// reads copies ended at their fields' or the packet's end.
	if (LobbyResult != 0) { // 0xAC025C
		return;
	}
	SessionClass & session = SessionClass::Instance;       // 0xA8B238
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	GlobalPacketType & packet = session.GlobalReceivePacket; // 0xA8D638
	Refreshes refresh;
	for (;;) {
		Game::CallBack(); // 0x48D080
		if (manager.Get_Global_Message(&packet, &session.GlobalReceiveLength, &session.GlobalReceiveAddress,
				&session.GlobalReceiveProductID) == 0) { // 0x541370; 0xA8D800, 0xA8D804, 0xA8D810
			break;
		}
		if (session.GlobalReceiveProductID == 0xAA04
			&& !Answer_Query(&packet, &session.GlobalReceiveAddress)) { // 0x5DFE00, ECX and EDX
			// The sender's name (+0x04, 0xA8D63C), read in place: on into
			// the packet when the name fills its 43 bytes (FIX
			// LobbyPacketInPlace: a copy ended there).
			char copied[44] = {};
			char const * name = packet.Name;
			if constexpr (Fixes::Enabled) {
				std::memcpy(copied, packet.Name, sizeof packet.Name);
				name = copied;
			}
			int const command = packet.Command;
			switch (command) {
			case 0x19: // the map preview is ready on the host
				if (UI::GetTopDialogValue() == 0xBD) { // 0x775B20
					Download_Preview(); // 0x5E7920
				}
				break;
			case 0x1B: // a player asks for the preview
				if (UI::GetTopDialogValue() == 0xBC) {
					ResetOtherMarks(); // 0x5E9850
					refresh.Players = true;
					Send_Preview(ModemLobby::Preview); // 0x5E7EB0, ECX 0xAC1154's
				}
				break;
			case 0x01:
				Game_Announced(refresh, name);
				break;
			case 0x03:
				Game_Player(refresh, name);
				break;
			case 0x16:
				Rows_Text(refresh);
				break;
			case 0x28: // the host asks for acceptance
				if (!IsHandleNetworkName()) { // 0x5E8760
					Request_Accept(); // 0x5E36E0
				}
				break;
			case 0x07:
				Taken_In(refresh, name);
				break;
			case 0x08:
				Refused(refresh);
				break;
			case 0x17:
				Options_Line(name);
				break;
			case 0x18:
				Player_Choices(refresh, name);
				break;
			case 0x0A:
				Gone(refresh, name);
				break;
			case 0x0B:
			case 0x0E:
				Game_Starts(command);
				break;
			case 0x04:
				Player_Present(refresh, name);
				break;
			case 0x05:
				Presence_Asked();
				break;
			case 0x0C:
				Chat(name);
				break;
			case 0x06:
				Join_Request(refresh, name);
				break;
			default:
				break;
			}
		}
		// The game's start (0x0B, 0x0E) leaves the loop at once in the
		// executable; it has set LobbyResult, so this test does the same.
		if (LobbyResult != 0) {
			break;
		}
	}
	if (refresh.Players) {
		Refresh_Player_List(true); // 0x5DAFE0, `full` in CL
	}
	if (refresh.Games) {
		Refresh_Game_List(); // 0x5DB9B0
	}
}

// The executable's 0x5DAF20 (not in the ledger, no marker; the message
// boxes' service of the packet loop's refusals).
bool NetShare::Lobby_Packets_Service()
{
	Game::CallBack();          // 0x48D080
	Process_Lobby_Packets();   // 0x5E00B0
	return false;
}

// (NetShare::Guest_Lobby_Proc, 0x5E1CA0, is in lobby/lobbyguest.cpp since
// wave 22b.)
