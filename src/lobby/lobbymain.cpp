// The LAN lobby itself (wave 23a, dialog pass): the serial read when it
// opens, the lists aged, the join request, a guest's scenario and the loop
// (0x5DC170, 0x5DB720, 0x5DF410, 0x5DD8A0, 0x5DC350; netdlg2.cpp).

#include "lobby/lobbymain.h"

#include "audio/vocclass.h"
#include "game/buildinfo.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "lobby/lobbypackets.h"
#include "lobby/registrykeys.h"
#include "mapseed/rmgcells.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/com.h"
#include "platform/dialogcontrol.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/inicrc.h"
#include "rules/rulesclass.h"
#include "runtime/crtrand.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "wol/options.h"
#include "wol/sinkoptions.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string_view>
#include <vector>

unsigned NetShare::LobbyAICRC = 0;      // 0xAC0274
bool NetShare::HostAsObserver = false;  // 0xAC0269

namespace {

char const NetDlg2File[] = "D:\\ra2mdpost\\netdlg2.cpp"; // 0x831288

// The lobby's chat colour (the word at 0x7EEF28); the start checks push
// the same -1 as a constant.
int const ChatColor = -1;

// A global packet of 0x1C7 bytes, zero but for its command and the fields
// put in (the executable's rep stos of 0x71 words, a word and a byte).
struct Packet_Out
{
	unsigned char Bytes[0x1C7] = {};

	explicit Packet_Out(int command) { Int(0x00, command); }

	void Int(int offset, int value) { std::memcpy(Bytes + offset, &value, sizeof value); }

	// A text at `offset`: strcpy in the executable; here at most `room`
	// bytes and only when it fits the packet.
	void Text(int offset, char const * text, std::size_t room)
	{
		std::size_t length = 0;
		while (length < room && text[length] != 0) {
			++length;
		}
		std::memcpy(Bytes + offset, text, length);
	}

	// The session's Handle (+0x148, 0xA8B380) at +0x04.
	void Handle() { Text(0x04, SessionClass::Instance.Handle, sizeof SessionClass::Instance.Handle); }

	int Send(IPXAddressClass const * address, int ack)
	{
		return IPXManagerClass::Instance.Send_Global_Message(Bytes, 0x1C7, ack, address, 0, 0); // 0xA8E9C0; 0x5410F0
	}
};

IPXAddressClass const * Address_Of(NodeNameType const * node)
{
	return reinterpret_cast<IPXAddressClass const *>(node->Address); // +0x28
}

// A game or player list entry's words, kept at unaligned offsets in the
// node (in its address bytes and after them).
int Get_Int(NodeNameType const * node, int offset)
{
	int value = 0;
	std::memcpy(&value, reinterpret_cast<unsigned char const *>(node) + offset, sizeof value);
	return value;
}

void Put_Int(NodeNameType * node, int offset, int value)
{
	std::memcpy(reinterpret_cast<unsigned char *>(node) + offset, &value, sizeof value);
}

unsigned char & Byte_Of(NodeNameType * node, int offset)
{
	return reinterpret_cast<unsigned char *>(node)[offset];
}

// The tick stopwatch read in line (0x887338).
int Stopwatch_Now()
{
	return TickStopwatch::Instance.Value();
}

// A node of 0x85 bytes: operator new (0x7C8E17) and the address's default
// constructor (0x53ECB0) on +0x28. Modelling: the other bytes are zero
// here (whatever the allocator left in the executable; every caller sets
// the ones it reads); a failed new throws here where the executable goes
// on with null and faults on its first write.
NodeNameType * New_Node()
{
	NodeNameType * const node = new NodeNameType();
	new (node->Address) IPXAddressClass();
	return node;
}

// wcscpy (0x7CA489) of `text` widened through the ring (0x735120) into a
// name of 20 characters. Modelling: the copy stops at `room`, which the
// Handle (at most 19 characters and its NUL) never reaches.
void Copy_Wide(WideChar * to, std::size_t room, char const * text)
{
	WideChar const * const wide = CharToWideRing(text);
	std::size_t n = 0;
	while (wide != nullptr && n + 1 < room && wide[n] != 0) {
		to[n] = wide[n];
		++n;
	}
	to[n] = 0;
}

void Play(int sound)
{
	VocClass::PlayGlobal(sound, 0x2000, 1.0f, nullptr); // 0x750920; the sound in ECX, 0x2000 in EDX
}

// The text of `label` at `line` in the chat output (the lobby's colour),
// then the SystemError sound (RulesClass +0x6B0).
void Refusal(char const * label, int line)
{
	NetShare::Print_To_Chat_Output(ChatColor, StringTable::LoadString(label, nullptr, NetDlg2File, line)); // 0x734E60; 0x5E2700
	Play(RulesClass::Instance->SystemError); // 0x8871E0
}

// A system clock countdown in line (CDTimerClass's arithmetic on
// SystemTimer, 0x6C8C40): the ticks left of `length` since `start`, 0 once
// used up; `length` for a start of -1.
int Ticks_Left(int start, int length)
{
	if (start == -1) {
		return length;
	}
	int const elapsed = static_cast<int>(SystemTimer::GetTime()) - start;
	return elapsed >= length ? 0 : length - elapsed;
}

// The global channel's sends waited for: while some are queued and the
// channel serves (IPXManagerClass::Service), for at most `length` ticks,
// the idle work each round.
void Wait_For_Sends(int length)
{
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	int const start = static_cast<int>(SystemTimer::GetTime());
	while (ipx.Global_Num_Send() > 0 && ipx.Service() != 0) { // 0x5422D0, 0x541820
		if (Ticks_Left(start, length) == 0) {
			return;
		}
		Game::CallBack(); // 0x48D080
	}
}

// The sign-off (command 0x0A with the Handle) to each player of the player
// list (from entry 1, acknowledged, the idle work after each), then
// broadcast and to the destination network when there is one.
void Send_Gone()
{
	SessionClass & session = SessionClass::Instance;
	Packet_Out gone(0x0A);
	gone.Handle();
	for (int i = 1; i < session.unknown_vector_280C.Count; ++i) { // 0xA8DA54, read each round
		gone.Send(Address_Of(session.unknown_vector_280C.Items[i]), 1); // 0xA8DA48
		Game::CallBack();
	}
	gone.Send(nullptr, 0);
	if (session.HasDestNet != 0) { // 0xA8D5FC
		gone.Send(&session.DestNet, 0); // 0xA8D600
	}
}

// MaxAhead from the global response time and the frame send rate (5): on
// protocol 2 rounded up to the send rate (compared unsigned), at least 10;
// else an eighth of it (signed, towards 0), at least 2.
int Max_Ahead_From_Response()
{
	SessionClass const & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	unsigned const rate = static_cast<unsigned>(Game::Network::FrameSendRate); // 0xA8B554
	if (session.CommProtocol == 2) { // 0xA8B24C
		unsigned const least = rate * 2;
		unsigned ahead = ((ipx.Global_Response_Time() >> 3) - 1 + rate) / rate * rate; // 0x5424C0
		if (ahead <= least) {
			return static_cast<int>(least);
		}
		ahead = ((ipx.Global_Response_Time() >> 3) - 1 + rate) / rate * rate; // asked again
		return static_cast<int>(ahead);
	}
	int const ahead = static_cast<int>(ipx.Global_Response_Time()) / 8;
	if (ahead <= 2) {
		return 2;
	}
	return static_cast<int>(ipx.Global_Response_Time()) / 8;
}

// The frame settings both starts make: Pregame_Setup, then FrameSendRate
// 5, LatencyFudge 0, the precalculated MaxAhead and frame rate 0.
void Frame_Settings()
{
	SessionClass & session = SessionClass::Instance;
	NetShare::Pregame_Setup(); // 0x5E7460
	Game::Network::FrameSendRate = 5; // 0xA8B554
	Game::Network::LatencyFudge = 0;  // 0xA8DB9C
	session.PrecalcMaxAhead = 0;         // 0xA8B56C
	session.PrecalcDesiredFrameRate = 0; // 0xA8B570
}

// Both starts end here (0x5DD877): MaxAhead stored, out of the lobby, the
// settings written: true.
bool Started(int maxAhead)
{
	Game::Network::MaxAhead = maxAhead; // 0xA8B550
	SessionClass::Instance.InLobby = false; // 0xA8D60E
	SessionClass::Instance.Write_Settings(); // 0x6990A0
	return true;
}

// The LAN dialog (0xBB) opened on the game's window, registered and shown.
void Open_LAN_Dialog()
{
	void * const dialog = UI::OpenDialog(Game::hInstance, 0xBB, Game::hWnd, &NetShare::LAN_Dialog_Proc, false); // 0xB732F0, 0xB73550; 0x775700
	UI::RegisterWindow(dialog, 0xBB); // 0x622820
	Platform::Show_Window(dialog, 1); // SW_SHOWNORMAL; 0x7E1498
}

// The top dialog enabled again with its button 0x541 (join).
void Enable_Top_And_Join()
{
	void * const top = UI::GetTopDialog(); // 0x775B10
	if (top == nullptr) {
		return;
	}
	Platform::Enable_Window(top, 1); // 0x7E14A0
	if (void * const button = Platform::Get_Dialog_Item(top, 0x541)) { // 0x7E14A8
		Platform::Enable_Window(button, 1);
	}
}

// The start button (0x588) of the top dialog enabled again.
void Enable_Start()
{
	Platform::Enable_Window(Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x588), 1);
}

// The loop's idle round (0x5DC427): the channel served, a yield, the idle
// work, the channel again, the dialog frame refreshed, the messages
// pumped, the idle work.
void Idle_Round()
{
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.Service();           // 0x541820
	Platform::Sleep_For(0);  // 0x7E11F0
	Game::CallBack();        // 0x48D080
	ipx.Service();
	Refresh_Dialog_Frame(false); // 0x532100
	++MessagePumpCount;          // 0xAA0430
	Platform::Message message{};
	while (Peek_Message(&message, nullptr, 0, 0, 1) != 0) { // 0x53E770; PM_REMOVE
		Platform_TranslateMessage(&message); // 0x7E14BC
		Platform_DispatchMessage(&message);  // 0x7E14C0
	}
	Game::CallBack();
}

// The lobby's round while a dialog is up (0x5DC4AE): the lobby's packets
// sent and read, the host's options sent, the lists aged; a join request
// whose time ran out (JoinTimer) dropped while joining (LobbyState 1).
void Lobby_Round()
{
	NetShare::Broadcast_Lobby_Packets(false, false, false, false); // 0x5DF9E0
	NetShare::Process_Lobby_Packets(); // 0x5E00B0
	if (UI::GetTopDialogValue() == 0xBC) { // 0x775B20
		NetShare::Send_Game_Options(false, false); // 0x5E32D0
	}
	NetShare::Age_Lobby_Lists(); // 0x5DB720
	CDTimerClass const & timer = NetShare::JoinTimer; // 0xAC0230, in line
	if (Ticks_Left(timer.StartTime, timer.TimeLeft) != 0) {
		return;
	}
	if (NetShare::LobbyState != 1) { // 0xAC0264
		return;
	}
	Debug::Log("Timing out LAN join request!\n"); // 0x8314C0; 0x4068E0
	NetShare::Leave_Game(NetShare::PlayerListMode); // 0xAC0260; 0x5DF8C0
	NetShare::LobbyState = 0;
	NetShare::Broadcast_Lobby_Packets(false, false, true, false);
	Refusal("TXT_REQUEST_DENIED", 0x57E); // 0x8314AC
	Enable_Top_And_Join();
}

// The LAN lobby left (0x5DD23E): the game left while in one, the dialogs
// closed, the option texts, rows and the three lists cleared, out of the
// lobby.
void Leave_Lobby()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	if (NetShare::LobbyState > 0) {
		NetShare::Leave_Game(NetShare::PlayerListMode);
		ipx.Service();
	}
	UI::CloseDialog(nullptr, 0); // 0x7757E0
	NetShare::ClearOptionTexts(); // 0x5E8B40
	NetShare::ResetRows();        // 0x5E8AE0
	NetShare::DeleteNodes(NodeNameType::Array);        // 0xA8DA74; 0x5C6120
	NetShare::DeleteNodes(session.unknown_vector_2824); // 0xA8DA5C, the games
	NetShare::DeleteNodes(session.unknown_vector_280C); // 0xA8DA44, the players
	session.InLobby = false; // 0xA8D60E
	ipx.Service();
}

// A game's lobby left back to the LAN dialog (0x5C0 or 2 with another
// dialog than 0xBB on top). The host's (0xBC): the game left, the dialog
// closed, the art unloaded, the rows reset, the LAN dialog opened again and
// a presence sent. Another (a guest's 0xBD, or a box over it): the game
// left while in it (LobbyState 2), else the sign-off sent (Send_Gone);
// the sends waited for (600 ticks); the network text emptied, LobbyState
// and LobbyResult 0 (0xBD also closed and its art unloaded); the
// PlayerListMode 0, the nodes deleted, the option texts cleared, the rows
// reset and the LAN dialog opened again.
void Leave_Game_Lobby()
{
	int const top = UI::GetTopDialogValue();
	if (top == 0xBC) {
		NetShare::Leave_Game(NetShare::PlayerListMode);
		NetShare::LobbyState = 0;
		UI::CloseDialog(UI::GetTopDialog(), 0);
		OwnerDraw::UnloadCoopGameSetupArt(); // 0x72CF90
		NetShare::ResetRowsAndAI();          // 0x5E8B60
		Open_LAN_Dialog();
		NetShare::Broadcast_Lobby_Packets(false, false, true, false);
		return;
	}
	bool const guestLobby = UI::GetTopDialogValue() == 0xBD; // asked again
	if (NetShare::LobbyState == 2) {
		NetShare::Leave_Game(NetShare::PlayerListMode);
		NetShare::LobbyState = 0;
	} else {
		Send_Gone();
	}
	Wait_For_Sends(600);
	Game::NetworkText[0] = 0; // 0xA8D610
	NetShare::LobbyState = 0;
	if (guestLobby) {
		UI::CloseDialog(nullptr, 0);
		NetShare::LobbyResult = 0; // 0xAC025C
		OwnerDraw::UnloadCoopGameSetupArt();
	} else {
		NetShare::LobbyResult = 0;
	}
	NetShare::PlayerListMode = 0; // 0xAC0260
	NetShare::DeleteNodes(NodeNameType::Array);
	NetShare::ClearOptionTexts();
	NetShare::ResetRowsAndAI();
	Open_LAN_Dialog();
}

// A join request for the chosen game (0x6CD, 0x6CE): the session's +0x23D4
// cleared, the settings written, the request sent (LobbyState 1) or the
// dialog enabled again; the game mode's slot 9 run.
void Join(bool observer)
{
	SessionClass & session = SessionClass::Instance;
	session.unknown_23D4 = false; // 0xA8D60C
	session.Write_Settings();
	if (NetShare::Send_Join_Request(NetShare::PlayerListMode, observer)) { // 0x5DF410, ECX 0xAC0260
		NetShare::LobbyState = 1;
	} else {
		Enable_Top_And_Join();
	}
	if (MPGameModeClass * const mode = session.MPGameMode) { // 0xA8B23C
		mode->vt_entry_24(); // slot 9 (+0x24)
	}
}

// Host a game (0x6CC): refused in a box (Message_Box with the packet loop
// as its service) without a Handle (TXT_NAME_BLANK) or with a game of that
// name (from entry 0, _stricmp: TXT_GAMENAME_MUSTBE_UNIQUE), the dialog
// enabled again. Else the game is set up: the network text the Handle,
// in the lobby, the first map (Choose_Scenario(0)) of this version, the
// dialog closed, the nodes deleted; the host's node (zeroed; name,
// serial at +0x34, the chosen side and colour, random start and team,
// accepted at +0x77, an observer when HostAsObserver: the observer row 0,
// else row 7 and a side of -3 made random) added; the mode's slot 9; the
// texts cleared, the rows reset, the own row 0 (an observer host's row
// node made an observer); LobbyState 2; the game's entry (the name, the
// last packet's sender address, open, now) added to the game list and
// chosen; the host's lobby (0xBC) opened, registered, sent 0x4A9 (0, 1)
// and shown.
void Host()
{
	SessionClass & session = SessionClass::Instance;
	bool named = true;
	if (session.Handle[0] == 0) {
		NetShare::Message_Box(StringTable::LoadString("TXT_NAME_BLANK", nullptr, NetDlg2File, 0x683), 0,
			&NetShare::Lobby_Packets_Service, false); // 0x83149C; 0x5E2CD0, 0x5DAF20
		named = false;
	}
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824; // 0xA8DA5C
	for (int i = 0; i < games.Count && named; ++i) { // the count read each round
		NodeNameType const * const game = games.Items[i];
		if constexpr (Fixes::Enabled) {
			// FIX lan-host-null-game: the executable narrows a null entry's
			// name and _stricmp reads address 0 (a fault); this passes the
			// entry over.
			if (game == nullptr) {
				continue;
			}
		}
		if (Game_stricmp(WideToCharRing(game->Name), session.Handle) == 0) { // 0x7350C0; 0x7C8D20
			NetShare::Message_Box(StringTable::LoadString("TXT_GAMENAME_MUSTBE_UNIQUE", nullptr, NetDlg2File, 0x68D), 0,
				&NetShare::Lobby_Packets_Service, false); // 0x831480
			Enable_Top_And_Join();
			return;
		}
	}
	if (!named) {
		Enable_Top_And_Join();
		return;
	}
	Copy_Wide(Game::NetworkText, 20, session.Handle); // 0xA8D610
	session.InLobby = true;        // 0xA8D60E
	session.unknown_23D4 = false;  // 0xA8D60C
	session.Config.ScenarioIndex = 0; // 0xA8B254
	session.GameVersion = static_cast<int>(VersionClass::Instance.Version_Number()); // 0xA8ECE0; 0x74F760 into 0xA8B8C4
	NetShare::Choose_Scenario(session.Config.ScenarioIndex); // 0x5E7BF0, its answer dropped
	UI::CloseDialog(nullptr, 0);
	NetShare::LobbyResult = 0;
	NetShare::DeleteNodes(NodeNameType::Array);

	NodeNameType * const self = New_Node();
	std::memset(static_cast<void *>(self), 0, sizeof *self); // all 0x85 bytes, the address's too
	Copy_Wide(self->Name, 20, session.Handle);
	// The serial at +0x34 (strcpy; bounded here to its 23 bytes, before
	// Country at +0x4B).
	std::memcpy(reinterpret_cast<char *>(self) + 0x34, NetShare::Serial, sizeof NetShare::Serial); // 0xABFF7C
	self->SetCountry(session.GetChosenSide());  // 0x69B700; 0x696F90
	self->SetColor(session.GetChosenColor());   // 0x69B720; 0x696FC0
	self->SetStartPoint(-2);                    // 0x696FF0
	self->SetTeam(-2);                          // 0x697020
	self->unknown_int_77 = 1; // +0x77, accepted
	self->SpectatorFlag = 0;  // +0x6B
	NetShare::ObserverRow = 7; // 0x8316A4
	if (NetShare::HostAsObserver) { // 0xAC0269
		NetShare::ObserverRow = 0;
		self->SpectatorFlag = 0xFFFFFFFFu;
	} else if (self->GetCountry() == -3) { // 0x696F10
		self->SetCountry(-2);
	}
	NodeNameType::Array.AddItem(self); // AddItem in line (a node it cannot take is lost)
	if (MPGameModeClass * const mode = session.MPGameMode) {
		mode->vt_entry_24(); // slot 9
	}
	NetShare::ClearOptionTexts(); // 0x5E8B40
	NetShare::ResetRowsAndAI();   // 0x5E8B60
	NetShare::SetOwnRow(0);       // 0x5E8DA0, ECX 0
	if (NetShare::ObserverRow == 0) {
		NodeNameType * const row = session.PlayerRowNodes[0]; // 0xA8DA90
		bool write = true;
		if constexpr (Fixes::Enabled) {
			// FIX lan-host-row0-null: the executable writes through row 0's
			// node when there is none (a fault); this leaves the row alone.
			write = row != nullptr;
		}
		if (write) {
			row->SetCountry(-3);
			row->SpectatorFlag = 0xFFFFFFFFu;
		}
	}
	NetShare::LobbyState = 2; // 0xAC0264

	NodeNameType * const game = New_Node();
	Copy_Wide(game->Name, 20, session.Handle);
	std::memcpy(game->Address, &session.GlobalReceiveAddress, 12); // 0xA8D804, twelve bytes
	Byte_Of(game, 0x34) = 1;               // open
	Put_Int(game, 0x35, Stopwatch_Now());  // heard of now
	games.AddItem(game); // AddItem in line (a node it cannot take is lost)
	NetShare::PlayerListMode = games.Count - 1; // 0xAC0260

	OwnerDraw::LoadCoopGameSetupArt(); // 0x72CF40
	void * const dialog = UI::OpenDialog(Game::hInstance, 0xBC, Game::hWnd, &NetShare::Host_Lobby_Proc, false);
	UI::RegisterWindow(dialog, 0xBC);
	Platform::Send_Message(dialog, 0x4A9, 0, 1); // 0x7E14A4
	Platform::Show_Window(dialog, 1);
}

// The guest's game starting (LobbyResult 1 with 0xBD on top): every dialog
// closed, the art unloaded; LobbyState 3 fetches the scenario (had: started
// as launched; not had: LobbyResult 2, not launched, false: the loop goes
// on), LobbyState 4 fetches it too (its answer dropped) and starts; any
// other starts. The start: LobbyResult 0, the frame settings, MaxAhead.
// True when the game starts.
bool Guest_Start()
{
	while (UI::CloseDialog(nullptr, 0)) { // 0x7757E0 until it answers 0
	}
	OwnerDraw::UnloadCoopGameSetupArt();
	if (NetShare::LobbyState == 3) { // 0xAC0264
		if (!NetShare::Fetch_Scenario()) { // 0x5DD8A0, ECX 0
			NetShare::LobbyLaunched = false; // 0xAC0268
			NetShare::LobbyResult = 2;
			return false;
		}
		NetShare::LobbyLaunched = true;
	} else if (NetShare::LobbyState == 4) {
		NetShare::Fetch_Scenario(); // ECX 1; its answer dropped
	}
	NetShare::LobbyResult = 0;
	Frame_Settings();
	return Started(Max_Ahead_From_Response());
}

// The host's game started (0x5DD384), every check passed: launched; the
// observers' colours random; the mode's slot 26; the random assignments
// made; the options sent; the rows' text (0x16, the Handle at +0x04, the
// text at +0x2F) to every other node (acknowledged, the idle work after
// each); the mode's slot 25; the preview deleted; the frame settings,
// MaxAhead and the timing (the response time + 2, at least 30; -1; 600;
// global); the start (0x0B with MaxAhead at +0x2F) to every other node
// (acknowledged); the sends' wait (quirk kept: the executable's test is
// turned round, so it ends at once unless its 1,200 ticks are up, and
// then runs the idle work while sends are queued); then the answers waited
// for (600 ticks, or until every other node answered): REQ_SCENARIO (0x10)
// or READY_TO_GO (0x13) of product 0xAA04 from a node not heard yet. The
// dialogs closed, the art unloaded, the frame drawn; the scenario (and a
// random map's picture, RandMap.img) sent to those that asked
// (unknown_8D8 lists their places); the timing (the response time + 2, at
// least 30; -1; eight times it, at least 120; global): started.
bool Host_Start(MPGameModeClass * mode)
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array; // 0xA8DA74
	NetShare::LobbyLaunched = true;
	for (int i = 0; i < nodes.Count; ++i) {
		if (nodes.Items[i]->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
			nodes.Items[i]->SetColor(-2);
		}
	}
	bool call = true;
	if constexpr (Fixes::Enabled) {
		// FIX lan-start-null-mode: the executable calls slot 26 through a
		// null mode (a fault; the checks before it already did); this
		// skips the call.
		call = mode != nullptr;
	}
	if (call) {
		mode->vt_entry_68(); // slot 26 (+0x68), its answer dropped
	}
	session.Process_Random_Assignments(); // 0x69B8C0
	NetShare::Send_Game_Options(true, true); // 0x5E32D0

	Packet_Out rows(0x16);
	rows.Handle();
	WideChar text[(0x1C7 - 0x2F) / 2] = {};
	NetShare::BuildRowsText(text); // 0x5E8DC0, into the packet at +0x2F in the executable
	std::memcpy(rows.Bytes + 0x2F, text, sizeof text);
	for (int i = 1; i < nodes.Count; ++i) {
		rows.Send(Address_Of(nodes.Items[i]), 1);
		Game::CallBack();
	}
	if (mode != nullptr) {
		mode->vt_entry_64(); // slot 25 (+0x64), its answer dropped
	}
	if (PreviewClass * const preview = ModemLobby::Preview) { // 0xAC1154
		delete preview; // 0x6406F0, 0x7C8B3D
		ModemLobby::Preview = nullptr;
	}
	Frame_Settings();
	Game::Network::MaxAhead = Max_Ahead_From_Response();
	unsigned const response = ipx.Global_Response_Time();
	int const retry = response + 2 < 30 ? 30 : static_cast<int>(ipx.Global_Response_Time() + 2);
	ipx.SetTiming(retry, -1, 600, true); // 0x540C60

	Packet_Out go(0x0B);
	go.Int(0x2F, Game::Network::MaxAhead);
	for (int i = 1; i < nodes.Count; ++i) {
		go.Send(Address_Of(nodes.Items[i]), 1);
	}
	{
		int const start = static_cast<int>(SystemTimer::GetTime());
		while (ipx.Global_Num_Send() > 0) {
			if (Ticks_Left(start, 0x4B0) != 0) {
				break; // quirk kept: time left ends the wait
			}
			Game::CallBack();
		}
	}

	// The answers by node index: the executable's eight stack words
	// (esp+0x30). Modelling: a node past the eight has a word of its own
	// here (zero until it answers); the executable's lands on the locals
	// after the eight (see FIX lan-go-answers).
	std::vector<int> answers(8, 0);
	auto answer = [&answers](int i) -> int & {
		if (static_cast<std::size_t>(i) >= answers.size()) {
			answers.resize(static_cast<std::size_t>(i) + 1, 0);
		}
		return answers[static_cast<std::size_t>(i)];
	};
	int heard = 0;
	bool asked = false;
	Debug::Log("About to wait for 'GO' response.\n"); // 0x831414
	(void)SystemTimer::GetTime(); // read once and dropped
	int const start = static_cast<int>(SystemTimer::GetTime());
	for (;;) {
		Game::CallBack();
		if (ipx.Get_Global_Message(&session.GlobalReceivePacket, &session.GlobalReceiveLength,
				&session.GlobalReceiveAddress, &session.GlobalReceiveProductID) != 0 // 0x541370
			&& session.GlobalReceiveProductID == 0xAA04) {
			int const command = session.GlobalReceivePacket.Command; // 0xA8D638
			for (int i = 1; i < nodes.Count; ++i) {
				if constexpr (Fixes::Enabled) {
					// FIX lan-go-answers: the executable keeps the answer of
					// a node past the eight in the stack words after its
					// eight (over other locals) and reads them back when
					// it sends the scenario; this leaves such a node
					// unmarked.
					if (i >= 8) {
						continue;
					}
				}
				if (!(*Address_Of(nodes.Items[i]) == session.GlobalReceiveAddress) || answer(i) != 0) { // 0x53EE70
					continue;
				}
				if (command == 0x10) {
					Debug::Log("Received REQ_SCENARIO packet.\n"); // 0x8313F4
					answer(i) = command;
					asked = true;
					++heard;
				}
				if (command == 0x13) {
					Debug::Log("Received READY_TO_GO packet.\n"); // 0x8313D4
					answer(i) = command;
					++heard;
				}
			}
		}
		if (heard >= nodes.Count - 1) {
			break;
		}
		if (Ticks_Left(start, 600) == 0) {
			break;
		}
	}
	UI::CloseDialog(nullptr, 0);
	OwnerDraw::UnloadCoopGameSetupArt();
	Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	if (asked) {
		std::memset(session.unknown_8D8, 0, sizeof session.unknown_8D8); // 0xA8BB10, two words
		session.unknown_8E0 = 0; // 0xA8BB18
		for (int i = 1; i < nodes.Count; ++i) {
			if constexpr (Fixes::Enabled) {
				// FIX lan-go-answers (as above): the executable reads the
				// words past its eight answers and, with more than eight
				// asking, writes the places past unknown_8D8 (over
				// unknown_8E0); this stops at the eighth node.
				if (i >= 8) {
					break;
				}
			}
			if (answer(i) == 0x10) {
				session.unknown_8D8[session.unknown_8E0] = static_cast<signed char>(i);
				++session.unknown_8E0;
			}
		}
		Send_Remote_File(ScenarioClass::Instance->FileName, 3, false, true); // 0xA8B230 +0x125C; 0x694760
		if (session.IsRandomMap()) { // 0x69AE70
			Send_Remote_File("RandMap.img", 3, false, true); // 0x829ABC
		}
	}
	unsigned const eightfold = ipx.Global_Response_Time() << 3;
	int const timeout = eightfold < 0x78 ? 0x78 : static_cast<int>(ipx.Global_Response_Time() << 3);
	int const delta = ipx.Global_Response_Time() + 2 <= 30 ? 30 : static_cast<int>(ipx.Global_Response_Time() + 2);
	ipx.SetTiming(delta, -1, timeout, true);
	return Started(Game::Network::MaxAhead);
}

// The host's start (0x588) checked; true when the game started. Each
// refusal: a chat line (-1), the start button enabled again, LobbyResult
// 0. In order: only one player apart from observers (TXT_ONLY_ONE); a
// player without the map (+0x7F clear: GUI:HostNoMap with its name and
// the map's description, each such player); too few places on the map for
// the players and computers (TXT_SCENARIO_TOO_SMALL with the map's count);
// the mode's own check (slot 5, its message). Then the team combos are
// updated (also when an earlier check refused). Then the teams: the first
// row's player's team (a player that is not an observer) against the
// other rows' players' and the computers' (AISlots.Allies); one team for
// all with a non-negative team and a mode that is not co-operative (slot
// 1) is refused (TXT_CANNOT_ALLY). Then a player that has not accepted
// (+0x77 clear) is asked (Ask_For_Accept; GUI:HostGameStartHost).
bool Start_Checks()
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array;
	int const count = nodes.Count; // 0xA8DA84
	int observers = 0;
	for (int i = 0; i < count; ++i) {
		if (nodes.Items[i]->SpectatorFlag == 0xFFFFFFFFu) {
			++observers;
		}
	}
	if (NetShare::LobbyResult == 0x588) {
		if (count - observers <= 1) {
			NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("TXT_ONLY_ONE", nullptr, NetDlg2File, 0x748)); // 0x831470
			NetShare::LobbyResult = 0;
			Enable_Start();
		} else {
			bool missing = false;
			for (int i = 1; i < count; ++i) {
				NodeNameType * const node = nodes.Items[i];
				if (Get_Int(node, 0x7F) == 0) {
					NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("GUI:HostNoMap", nullptr, NetDlg2File, 0x754),
						node->Name, session.Config.MapDescription); // 0x831460; 0xA8B322
					missing = true;
				}
			}
			if (missing) {
				NetShare::LobbyResult = 0;
				Enable_Start();
			}
		}
	}
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
	if (NetShare::LobbyResult == 0x588) {
		int const places = NetShare::MapPlayerCount(session.Config.ScenarioIndex); // 0x5E6520
		if (places < session.Config.AIPlayers - observers + count) { // 0xA8B274
			NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("TXT_SCENARIO_TOO_SMALL", nullptr, NetDlg2File, 0x767),
				places); // 0x82C9FC
			Enable_Start();
			NetShare::LobbyResult = 0;
		}
		WideWstring message; // 0x7B66C0
		bool ask = true;
		if constexpr (Fixes::Enabled) {
			// FIX lan-start-null-mode (as in the start): the executable
			// asks a null mode's slot 5 (a fault); this skips the check.
			ask = mode != nullptr;
		}
		if (ask && !mode->vt_entry_14(&message)) { // slot 5 (+0x14)
			NetShare::Print_To_Chat_Output(-1, message.PeekBuffer()); // 0x7B7100
			Enable_Start();
			NetShare::LobbyResult = 0;
		}
	} // ~WideWstring 0x7B6760
	NetShare::TeamCombosChanged(UI::GetTopDialog()); // 0x5E9E00
	if (NetShare::LobbyResult != 0x588) {
		return false;
	}
	int team = -1;
	bool apart = false;
	for (int row = 0; row < 8 && !apart; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (!NetShare::IsTakenNode(node)) { // 0x5E9470
			continue;
		}
		if (NetShare::IsPlayerNode(node) && node->SpectatorFlag != 0xFFFFFFFFu) { // 0x5E93F0
			if (row == 0) {
				team = node->Team; // +0x63
			} else {
				apart = node->Team != team;
			}
		} else if (NetShare::IsAINode(node) && node->SpectatorFlag != 0xFFFFFFFFu) { // 0x5E9440
			apart = session.Config.AISlots.Allies[row] != team; // 0xA8B2FC
		}
	}
	if (!apart && team >= 0 && !(mode != nullptr && mode->vt_entry_04())) { // slot 1 (+0x04)
		NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("TXT_CANNOT_ALLY", nullptr, NetDlg2File, 0x79A)); // 0x831450
		Platform::Enable_Window(Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x588), 1);
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (nodes.Items[i]->unknown_int_77 == 0) { // +0x77
			NetShare::Ask_For_Accept(); // 0x5E3630
			NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("GUI:HostGameStartHost", nullptr, NetDlg2File, 0x7AC)); // 0x831438
			NetShare::LobbyResult = 0;
			Enable_Start();
			return false;
		}
	}
	return Host_Start(mode);
}

// woldata.key read as the runtime's text mode does (fopen "r"): CR LF is
// one LF, a lone CR stays, Ctrl-Z (0x1A) ends the file.
int Text_Getc(std::FILE * file)
{
	int const c = std::fgetc(file); // 0x7CB80B
	if (c == 0x1A) {
		return EOF;
	}
	if (c == '\r') {
		int const next = std::fgetc(file);
		if (next == '\n') {
			return '\n';
		}
		if (next != EOF) {
			std::ungetc(next, file);
		}
	}
	return c;
}

} // namespace

// gamemd 0x5DC170 NetShare::Read_Serial(char *) (?)
bool NetShare::Read_Serial(char * serial)
{
	char buffer[0x80] = {}; // the stack buffer, zeroed (0x20 words)
	std::strcpy(serial, "0000000000000000000000"); // 22 zeros
	void * key = nullptr;
	// The key's path copied into a 256-byte buffer first (when it is not
	// empty; it never is).
	if (RegistryKeys::Open_Key(RegistryKeys::Root(RegistryKeys::LocalMachine), "SOFTWARE\\Westwood\\Yuri's Revenge",
			0x20019, &key) == 0) { // 0x8313B0; RegOpenKeyExA 0x7E100C, KEY_READ
		unsigned type = 0;
		unsigned size = sizeof buffer;
		RegistryKeys::Query_Value(key, "Serial", &type, buffer, &size); // 0x8313A8; 0x7E1008, its answer dropped
		RegistryKeys::Close_Key(key); // 0x7E1004
	}
	buffer[0x16] = 0; // cut to 22 characters (a value of 0x80 bytes without its NUL stays cut here too)
	std::strcpy(serial, buffer);
	std::FILE * const file = std::fopen("woldata.key", "rb"); // 0x831398, "r" (0x8313A4); 0x7CA845
	if (file == nullptr) {
		return false;
	}
	std::size_t at = 0;
	for (int c = Text_Getc(file); c != EOF; c = Text_Getc(file)) {
		int const digit = (static_cast<signed char>(buffer[at]) - '0') % 10;
		buffer[at] = static_cast<char>((digit - c + 1000) % 10 + '0');
		++at;
		if (at == std::strlen(buffer)) {
			at = 0;
		}
	}
	std::fclose(file); // 0x7CA75B
	std::strcpy(serial, buffer);
	return true;
}

// gamemd 0x5DB720 NetShare::Age_Lobby_Lists() (?)
void NetShare::Age_Lobby_Lists()
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824; // 0xA8DA5C
	for (int i = 1; i < games.Count; ++i) { // the count read each round
		NodeNameType * const game = games.Items[i]; // 0xA8DA60
		if (std::u16string_view(game->Name) == std::u16string_view(Game::NetworkText)) { // wcscmp 0x7CA5D3 (0xA8D610)
			continue;
		}
		if (static_cast<unsigned>(Stopwatch_Now() - Get_Int(game, 0x35)) <= 300) {
			continue;
		}
		Debug::Log("Game '%ls' has timed out\n", game->Name); // 0x8312A4
		// The executable deletes first and looks the pointer up after (slot
		// 4, FindItemIndex); the same place here.
		int const at = games.FindItemIndex(game);
		delete game; // 0x7C8B3D
		if (at != -1) {
			games.RemoveItem(at); // 0x5E23D0
		}
		Refresh_Game_List(); // 0x5DB9B0
		if (i <= PlayerListMode) { // 0xAC0260
			Refresh_Player_List(false); // 0x5DAFE0, CL 0
			Broadcast_Lobby_Packets(false, true, false, false); // 0x5DF9E0, EDX 1 (EBP)
		}
	}
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C; // 0xA8DA44
	for (int i = 1; i < players.Count; ++i) {
		NodeNameType * const player = players.Items[i]; // 0xA8DA48
		if (Get_Int(player, 0x34) == 0) {
			Put_Int(player, 0x34, Stopwatch_Now());
		}
		if (static_cast<unsigned>(Stopwatch_Now() - Get_Int(player, 0x34)) < 0x169) {
			if (static_cast<unsigned>(Stopwatch_Now() - Get_Int(player, 0x34)) > 300 && Byte_Of(player, 0x38) == 0) {
				Packet_Out asking(5);
				asking.Handle();
				asking.Send(Address_Of(player), 0);
				Game::CallBack(); // 0x48D080
				Byte_Of(player, 0x38) = 1;
			}
			continue;
		}
		int const at = players.FindItemIndex(player);
		delete player;
		// RemoveItem in line: taken out when found and inside the count.
		if (at != -1 && at < players.Count) {
			players.RemoveItem(at);
		}
		Refresh_Player_List(false);
	}
}

// gamemd 0x5DF410 NetShare::Send_Join_Request(int, bool) (?)
bool NetShare::Send_Join_Request(int game, bool observer)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824; // 0xA8DA5C
	if (game < 1) {
		Refusal("TXT_MUST_SELECT_GAME", 0xE80); // 0x8315C0
		return false;
	}
	bool past = game > games.Count; // 0xA8DA6C: one past the last passes
	if constexpr (Fixes::Enabled) {
		// FIX lan-join-past-last: the executable lets `game` equal to the
		// count through and reads the word past the last entry as a game
		// (a stale pointer or garbage); this refuses it too.
		past = games.Count <= game;
	}
	if (games.Count < 2 || past) {
		Refusal("TXT_NOTHING_TO_JOIN", 0xE87); // 0x83156C
		return false;
	}
	if (session.Handle[0] == 0) { // 0xA8B380
		Refusal("TXT_NAME_ERROR", 0xE8F); // 0x8315B0
		return false;
	}
	for (WideChar const * const name : PlaceholderNames) { // 0xAC117C .. 0xAC1194
		if constexpr (Fixes::Enabled) {
			// FIX lan-join-null-placeholder: the executable narrows a name
			// not looked up yet (null) and strcmp reads address 0 (a
			// fault); this passes it over.
			if (name == nullptr) {
				continue;
			}
		}
		if (std::strcmp(session.Handle, WideToCharRing(name)) == 0) { // 0x7350C0
			Refusal("ERROR:NameIsReservedWord", 0xE9E); // 0x831580
			return false;
		}
	}
	Wstring const handle(session.Handle); // 0x7B4630
	if (IsPlaceholderCode(handle)) { // 0x5EE100; ~Wstring 0x7B46F0
		Refusal("ERROR:NameIsReservedWord", 0xE9E);
		return false;
	}
	NodeNameType * const entry = games.Items[game]; // 0xA8DA60
	if (Byte_Of(entry, 0x34) == 0) {
		Refusal("TXT_GAME_IS_CLOSED", 0xEA6); // 0x83159C
		return false;
	}
	Packet_Out request(6);
	request.Handle();
	request.Text(0x18, Serial, sizeof Serial); // 0xABFF7C
	request.Int(0x2F, session.GetChosenSide());  // 0x69B700
	request.Int(0x33, session.GetChosenColor()); // 0x69B720
	request.Int(0x3B, static_cast<int>(VersionClass::Min_Version())); // 0x74FDA0
	request.Int(0x3F, static_cast<int>(VersionClass::Max_Version())); // 0x74FDB0
	request.Int(0x43, static_cast<int>(LobbyRulesCRC)); // 0xAC026C
	request.Int(0x47, static_cast<int>(LobbyAICRC));    // 0xAC0274
	request.Int(0x4B, static_cast<int>(LobbyArtCRC));   // 0xAC0270
	request.Int(0x4F, BuildInfo::Number_Value());       // 0x777B50
	request.Int(0x57, observer ? 1 : 0);
	request.Send(Address_Of(entry), 1);
	// JoinTimer started: 600 ticks from now (its clock word, which carries
	// no data, gets a stack word in the executable; left here).
	JoinTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0xAC0230; 0x6C8C40
	JoinTimer.TimeLeft = 600; // 0xAC0238
	return true;
}

// gamemd 0x5DD8A0 NetShare::Fetch_Scenario() (?)
bool NetShare::Fetch_Scenario()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	int const retry = ipx.Global_Response_Time() + 2 <= 30 ? 30 : static_cast<int>(ipx.Global_Response_Time() + 2); // 0x5424C0
	ipx.SetTiming(retry, -1, 1000, true); // 0x540C60
	bool had = false;
	if (Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA, session.unknown_8D0, true)) { // 0x6951F0
		Debug::Log("Found local scenario, file name is %d\n", session.ScenarioFilename); // 0x831544 (sic: %d)
		Packet_Out ready(0x13);
		ready.Send(&session.RouterAddress, 1); // 0xA8BB1C
		while (ipx.Global_Num_Send() > 0 && ipx.Service() != 0) {
			Game::CallBack();
		}
		had = true;
	} else {
		Debug::Log("Failed to find local scenario, file name is %d\n", session.ScenarioFilename); // 0x8314E0
		if (!session.unknown_8D0 || session.IsRandomMap()) { // 0xA8BB08; 0x69AE70
			RMG::ClearStarts(); // 0x58BC20
			if (Get_Scenario_From_Host(session.ScenarioFilename, 3, true)) { // 0x693B70
				// The picture's name lands in a small stack buffer in the
				// executable; a buffer as large as the scenario's name here.
				char picture[sizeof session.ScenarioFilename] = {};
				had = !session.IsRandomMap() || Get_Scenario_From_Host(picture, 3, true);
			}
		}
	}
	if (!had) {
		session.Config.ScenarioIndex = -1; // 0xA8B254
		WWMessageBox box(u" "); // 0x82083C
		WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, NetDlg2File, 0x2C6);                    // 0x825FB0
		WideChar const * const text = StringTable::LoadString("TXT_UNABLE_PLAY_WAAUGH", nullptr, NetDlg2File, 0x2C6); // 0x82C6AC
		box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
		Send_Gone();
		while (ipx.Global_Num_Send() > 0 && ipx.Service() != 0) {
			Game::CallBack();
		}
		return false;
	}
	std::strcpy(ScenarioClass::Instance->FileName, session.ScenarioFilename); // 0xA8B230 +0x125C from 0xA8B8E0
	int response = static_cast<int>(ipx.Global_Response_Time());
	if (response < 20) {
		Debug::Log("IPX.Global_Response_Time() == %d. Adjusting to 20\n", response); // 0x831510
		response = 20;
	}
	int const timeout = response * 8 < 0x78 ? 0x78 : response * 8;
	ipx.SetTiming(response, -1, timeout, true);
	ipx.SetGlobalTiming(60, -1, 600); // 0x540D10
	return true;
}

// gamemd 0x5DC350 NetShare::LAN_Lobby() (?)
bool NetShare::LAN_Lobby()
{
	SessionClass & session = SessionClass::Instance;
	LobbyRulesCRC = Rules_INI_CRC(); // 0x679D90 into 0xAC026C
	Read_Art_INI();                  // 0x679EE0
	LobbyArtCRC = Art_INI_CRC();     // 0x679EC0 into 0xAC0270
	LobbyAICRC = AI_INI_CRC();       // 0x679ED0 into 0xAC0274
	Read_Serial(Serial);             // 0x5DC170, ECX 0xABFF7C; its answer dropped
	IPXManagerClass::Instance.SetTiming(0x1E, -1, 600, true); // 0x540C60
	session.unknown_23D4 = false; // 0xA8D60C
	Game::NetworkText[0] = 0;     // 0xA8D610
	session.InLobby = true;       // 0xA8D60E
	LobbyLaunched = false;        // 0xAC0268
	UI::RegisterComboDropAndNewEditClasses(); // 0x60D450
	Open_LAN_Dialog();
	Refresh_Player_List(false); // 0x5DAFE0, CL 0
	PlayerListMode = 0;  // 0xAC0260
	LobbyResult = 0;     // 0xAC025C
	LobbyState = 0;      // 0xAC0264
	OutsideGameLobby = true; // 0x831274
	for (;;) {
		if (LobbyResult == 0) {
			Idle_Round();
			if (LobbyResult == 0 && UI::GetTopDialog() != nullptr) {
				Lobby_Round();
			}
			if (LobbyResult == 0) {
				continue;
			}
		}
		if (LobbyResult == 0x5C0 || LobbyResult == 2) {
			session.Write_Settings(); // 0x6990A0
			if (UI::GetTopDialogValue() == 0xBB) {
				Leave_Lobby();
				return false;
			}
			Leave_Game_Lobby();
		}
		if (LobbyResult == 0x6CD) {
			Join(Game::ObserverMode != 0); // 0xAC10C8
		}
		if (LobbyResult == 0x6CE) {
			Join(true);
		}
		if (LobbyResult == 0x6CC) {
			Host();
		}
		if (LobbyResult == 1 && UI::GetTopDialogValue() == 0xBD) {
			if (Guest_Start()) {
				return true;
			}
			continue; // LobbyResult 2: left on the next round
		}
		if (LobbyResult == 0x588) {
			LobbyLaunched = false;
			session.Write_Settings();
		}
		if (Start_Checks()) {
			return true;
		}
		LobbyResult = 0;
	}
}

// ---- Wave 24d: the LAN dialog's and the host lobby's procedures (not in
// the ledger: no markers; read from the disassembly, as Guest_Lobby_Proc
// was in wave 22b).

namespace {

// wcscpy (0x7CA489) as the executable does it, unbounded.
void Wide_Copy(WideChar * to, WideChar const * from)
{
	std::size_t n = 0;
	do {
		to[n] = from[n];
	} while (from[n++] != 0);
}

// The tooltip of the control under the point (WM_MOUSEMOVE in the LAN
// dialog, WM_NCHITTEST in the host's lobby) put in the tooltip control
// 0x695 (0x4B2): the coordinates unsigned (LOWORD, HIWORD) less the
// window's corner, the child there (ChildWindowFromPointEx,
// CWP_SKIPINVISIBLE) and its label's text at `line` of netdlg2.cpp, else
// L"" (0x887734). Nothing without the tooltip control.
void Show_Tooltip(void * dialog, std::intptr_t lParam, int line)
{
	void * const tooltip = Platform::Get_Dialog_Item(dialog, 0x695); // 0x7E14A8
	if (tooltip == nullptr) {
		return;
	}
	auto const packed = static_cast<std::uint32_t>(lParam);
	// Modelling: the rectangle is zero when GetWindowRect fails (the
	// executable reads the stack it did not write).
	LTRBStruct rect{};
	Platform::Get_Window_Rect(dialog, &rect); // 0x7E13BC
	Point2D const point{static_cast<int>(packed & 0xFFFF) - rect.Left, static_cast<int>(packed >> 16) - rect.Top};
	WideChar const * text = u""; // 0x887734
	if (void * const control = Platform::Child_Window_From_Point(dialog, point, 1)) { // 0x7E13B8
		if (char const * const label = OwnerDraw::GetTooltipStringLabel(dialog, control)) { // 0x6040B0
			text = StringTable::LoadString(label, nullptr, NetDlg2File, line); // 0x734E60
		}
	}
	Platform::Send_Message(tooltip, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
}

// The chat box's notification (control 0x540): its text fitted to the box
// (the answer destroyed), an entered line (0x501) sent in the lobby's
// colours (0x7EEF44, 0x7EEF2C).
void Chat_Box(void * dialog, std::uintptr_t wParam, std::intptr_t lParam)
{
	NetShare::Fit_Chat_Text(reinterpret_cast<void *>(lParam)); // 0x5EDD00; ~WideWstring 0x7B6760
	if ((static_cast<std::uint32_t>(wParam) >> 16) == 0x501) { // the 32-bit wParam
		NetShare::Send_Chat_Line(dialog, 0x40FFFF, 0xF0F0); // 0x5DE360
	}
}

// The dialog and its name edit (0x541, when there is one) disabled.
void Disable_Dialog(void * dialog)
{
	Platform::Enable_Window(dialog, 0); // 0x7E14A0
	if (void * const edit = Platform::Get_Dialog_Item(dialog, 0x541)) {
		Platform::Enable_Window(edit, 0);
	}
}

// How many start points the start combos offer for the session's map: the
// map's players (MapPlayerCount), at most the scenario's
// NumCoopHumanStartSpots (+0x11E4, read through ScenarioClass::Instance)
// when the game mode's slot 1 (+0x04) says so.
int Start_Count()
{
	SessionClass const & session = SessionClass::Instance;
	int const players = NetShare::MapPlayerCount(session.Config.ScenarioIndex); // 0xA8B254; 0x5E6520
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
	if (mode != nullptr && mode->vt_entry_04()) {
		int const spots = ScenarioClass::Instance->NumCoopHumanStartSpots; // 0xA8B230
		if (spots <= players) {
			return spots;
		}
	}
	return players;
}

// Whether the game mode offers computer players (slot 16, +0x40) and
// observers (slot 47, +0xBC); both true without a mode.
bool Mode_Takes_AI()
{
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode;
	return mode == nullptr || mode->vt_entry_40();
}

bool Mode_Takes_Observers()
{
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode;
	return mode == nullptr || mode->vt_entry_BC();
}

// The DynamicVectorClass AddItem inline in the LAN dialog's start (a node
// it cannot take is lost).
void Add_Node(DynamicVectorClass<NodeNameType *> & list, NodeNameType * node)
{
	list.AddItem(node);
}

// The host lobby's choice of map (control 0x5AA) once the game is not
// under way.
std::intptr_t Choose_Map(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	int const previous = session.Config.ScenarioIndex; // 0xA8B254
	bool const aiBefore = Mode_Takes_AI();
	bool const observersBefore = Mode_Takes_Observers();
	OwnerDraw::FadeDialog(dialog);    // 0x608070
	Platform::Show_Window(dialog, 0); // SW_HIDE; 0x7E1498
	WOL::PreviewReady = false;        // 0x8316D4
	if (NetShare::Map_Dialog(Game::hWnd) == 2) { // 0xB73550; 0x5E68A0: cancelled
		session.Config.ScenarioIndex = previous;
		NetShare::Choose_Scenario(previous); // 0x5E7BF0, the answer dropped
		NetShare::Fetch_Preview(dialog);     // 0x5E74E0
		WOL::PreviewReady = true;
		Platform::Show_Window(dialog, 5); // SW_SHOW
		NetShare::Show_Map_Preview(dialog);       // 0x5ED370
		NetShare::Send_Game_Options(true, false); // 0x5E32D0
		Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
		return 0;
	}
	if (!NetShare::Choose_Scenario(session.Config.ScenarioIndex)) {
		session.Config.ScenarioIndex = previous;
	} else {
		NetShare::Fit_Rows_To_Map(dialog, previous, session.Config.ScenarioIndex); // 0x5EC3A0
	}
	WOL::PreviewReady = true;
	Platform::Show_Window(dialog, 5);
	NetShare::Show_Map_Description(dialog); // 0x5E2F60
	NetShare::Show_Map_Preview(dialog);
	GDlgSupp::ResetStartChoices(Start_Count()); // 0x4E4FC0
	GDlgSupp::FillStartCombos(dialog);  // 0x4E5310
	GDlgSupp::FillTeamCombos(dialog);   // 0x4E5D60
	NetShare::TakeSelectedStarts(dialog); // 0x5EE6A0
	NetShare::EnableTeamCombos();         // 0x5EE3A0
	NetShare::ResetRowTeams(-1);          // 0x5EE510
	bool const aiNow = Mode_Takes_AI();
	bool const observersNow = Mode_Takes_Observers();
	if (observersBefore && !observersNow) {
		NetShare::Settle_Observer_Rows(dialog); // 0x5EC030
	}
	if (aiBefore && !aiNow && NetShare::Remove_AI_Rows(dialog)) { // 0x5EB660
		// No computer players: command 0x16 with the Handle (strcpy) and
		// the rows' text (BuildRowsText at +0x2F) to every player but the
		// first, acknowledged, the idle work after each (the count read
		// once).
		session.Config.AIPlayers = 0; // 0xA8B274
		unsigned char packet[0x1C7] = {}; // rep stos of 0x71 words, a word and a byte
		int const command = 0x16;
		std::memcpy(packet, &command, sizeof command);
		std::strcpy(reinterpret_cast<char *>(packet + 0x04), session.Handle); // 0xA8B380
		NetShare::BuildRowsText(reinterpret_cast<WideChar *>(packet + 0x2F)); // 0x5E8DC0
		int const count = NodeNameType::Array.Count; // 0xA8DA84
		for (int i = 1; i < count; ++i) {
			IPXManagerClass::Instance.Send_Global_Message(packet, 0x1C7, 1, Address_Of(NodeNameType::Array.Items[i]), 0, 0); // 0xA8E9C0; 0x5410F0
			Game::CallBack(); // 0x48D080
		}
		NetShare::Refresh_Player_List(false); // 0x5DAFE0
		NetShare::Send_Game_Options(true, false);
		return 0;
	}
	NetShare::Refresh_Player_List(true);
	return 0;
}

// The host lobby's start (message 0x497).
void Host_Lobby_Start(void * dialog, std::uintptr_t wParam, std::intptr_t lParam)
{
	SessionClass & session = SessionClass::Instance;
	VersionClass::Instance.Init_Clipping(); // 0xA8ECE0; 0x74FD50
	CRT_srand(static_cast<unsigned>(Randomizer::Global.RandomRanged(1, 0x7FFF))); // 0x886B88, 0x65C7E0; 0x7CB49D
	Unsorted::Seed = CRT_rand(); // 0xA8ED94; 0x7CB4AA
	UI::CenterWindow(dialog);           // 0x777060
	GDlgSupp::FillSideCombos(dialog);   // 0x4E3B90
	GDlgSupp::InitColorChoices();       // 0x4E43C0
	GDlgSupp::FillColorCombos(dialog);  // 0x4E4820
	GDlgSupp::SelectPlayerSide(dialog, session.OwnRow);  // 0xA8DA8C; 0x4E3CE0
	GDlgSupp::SelectPlayerColor(dialog, session.OwnRow); // 0x4E48E0
	GDlgSupp::InitStartChoices();       // 0x4E4F50
	for (int & start : session.Config.AISlots.Starts) { // 0xA8B2DC, eight -2
		start = -2;
	}
	GDlgSupp::InitTeamChoices();        // 0x4E5AC0
	for (int & allies : session.Config.AISlots.Allies) { // 0xA8B2FC, eight -2
		allies = -2;
	}
	NetShare::Apply_Session_Options(dialog, &session.LAN); // 0xA8B440; 0x5ED5A0
	GDlgSupp::FillTeamCombos(dialog);   // 0x4E5D60
	NetShare::ResetRowTeams(-1);        // 0x5EE510
	NetShare::Refresh_Player_List(false);
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
	if (mode != nullptr && !mode->vt_entry_BC()) {
		// A mode without observers: none, and the host's row (its node,
		// read unchecked) a player of the mode's side with no colour,
		// start or team chosen.
		NetShare::ObserverRow = -1; // 0x8316A4
		Game::ObserverMode = 0;     // 0xAC10C8
		NetShare::ShowObserverChoices(nullptr); // 0x5EE350, ECX 0
		NodeNameType * const row = session.PlayerRowNodes[0]; // 0xA8DA90
		row->SpectatorFlag = 0;                  // +0x6B
		row->SetCountry(mode->vt_entry_28());    // slot 10 (+0x28); 0x696F90
		row->SetColor(-2);                       // 0x696FC0
		row->SetStartPoint(-2);                  // 0x696FF0
		row->SetTeam(-2);                        // 0x697020
		GDlgSupp::FillColorCombos(dialog);
	}
	NetShare::EnableRow(dialog, 0, true); // 0x5E9E70
	NetShare::Fit_Rows_To_Map(dialog, -1, session.Config.ScenarioIndex);
	if (NetShare::ObserverRow == 0 && session.MPGameMode != nullptr && session.MPGameMode->vt_entry_BC()) {
		session.PlayerRowNodes[0]->SetCountry(-3); // read unchecked
		session.PlayerRowNodes[0]->SpectatorFlag = 0xFFFFFFFFu;
	}
	NetShare::ShowAcceptMarks(dialog);                    // 0x5EA2A0
	NetShare::Show_Mode_Name(dialog, session.MPGameMode); // 0x5E2EF0
	NetShare::Show_Map_Description(dialog);
	NetShare::Show_Map_Preview(dialog);
	GDlgSupp::ResetStartChoices(Start_Count());
	GDlgSupp::FillStartCombos(dialog);
	NetShare::Options_Dialog_Proc(dialog, 0x497, wParam, lParam); // 0x5DF180, the answer dropped
	NetShare::Refresh_Game_List(); // 0x5DB9B0
}

} // namespace

// The LAN lobby dialog's procedure (1,762 bytes). Its two jump tables
// (WM_COMMAND ids 0x6CC to 0x760: four targets at 0x5DE2B4, 0x95 index
// bytes at 0x5DE2C4) are data in .text after it, to 0x5DE358.
// gamemd 0x5DDBD0 NetShare::LAN_Dialog_Proc(HWND, unsigned int, unsigned int, long) (?)
std::intptr_t NetShare::LAN_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<std::uint32_t>(wParam) >> 16; // HIWORD of the 32-bit wParam
		switch (id) {
		case 0x540: // the chat box
			Chat_Box(dialog, wParam, lParam);
			return 0;

		case 0x541: { // the player's name
			if (Platform::Is_Window_Enabled(dialog) == 0 || LobbyResult != 0) { // 0x7E14E8; 0xAC025C
				return 0;
			}
			// At most 20 characters of the edit's text (0x4B3); a text of
			// nothing but spaces is emptied, in the edit too (0x4B2).
			WideChar name[20];
			name[0] = 0;
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x541), 0x4B3, 20, reinterpret_cast<std::intptr_t>(name));
			WideChar const first = name[0];
			WideChar const * at = name;
			if (first != 0) {
				while (*at == u' ') {
					++at;
				}
			}
			if (*at == 0 && first != 0) {
				name[0] = 0;
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x541), 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
			}
			// A new name (narrowed through the ring, 0x7350C0; strcmp in
			// line) becomes the Handle and is told to the others.
			if (std::strcmp(WideToCharRing(name), session.Handle) == 0) { // 0xA8B380
				return 0;
			}
			char const * const narrow = WideToCharRing(name);
			if constexpr (Fixes::Enabled) {
				// FIX lan-handle-bound: the executable copies the narrowed
				// name into the Handle unbounded (strcpy in line); this
				// copies at most 19 bytes and the terminator.
				std::size_t n = 0;
				while (n + 1 < sizeof session.Handle && narrow[n] != '\0') {
					session.Handle[n] = narrow[n];
					++n;
				}
				session.Handle[n] = '\0';
			} else {
				std::strcpy(session.Handle, narrow);
			}
			Broadcast_Lobby_Packets(false, false, true, false); // 0x5DF9E0
			Refresh_Player_List(false); // 0x5DAFE0
			return 0;
		}

		case 0x549: { // the list of games
			if (LobbyState > 0) { // 0xAC0264
				return 0;
			}
			int const before = PlayerListMode; // 0xAC0260
			std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, 0x549, 0x188, 0, 0); // LB_GETCURSEL; 0x7E1490
			int const index = static_cast<int>(selected); // the 32-bit answer
			if (index >= 0 && OutsideGameLobby) { // 0x831274
				PlayerListMode = index;
				// The game's name (the games' list, 0xA8DA60, read unchecked).
				DynamicVectorClass<NodeNameType *> const & games = session.unknown_vector_2824;
				if constexpr (Fixes::Enabled) {
					// FIX lan-game-index: the executable reads the list at the
					// selected index unchecked; this copies only for an
					// index the list has.
					if (index < games.Count) {
						Wide_Copy(Game::NetworkText, games.Items[index]->Name); // 0xA8D610; 0x7CA489
					}
				} else {
					Wide_Copy(Game::NetworkText, games.Items[index]->Name);
				}
			}
			if (code == 1) { // LBN_SELCHANGE: the game's players asked for again
				DeleteNodes(NodeNameType::Array); // 0xA8DA74; 0x5C6120
				if (PlayerListMode != before) {
					Broadcast_Lobby_Packets(true, true, true, false);
				}
				Refresh_Player_List(false);
				return 0;
			}
			if (code == 2) { // LBN_DBLCLK: joined, as Game::ObserverMode says
				Disable_Dialog(dialog);
				LobbyResult = Game::ObserverMode == 1 ? 0x6CE : 0x6CD; // 0xAC10C8
			}
			return 0;
		}

		case 0x5C0: // leave the lobby
			LobbyResult = 0x5C0;
			SaveObserverMode(); // 0x5EE1B0
			return 0;

		case 0x6CC: // host a game
			LobbyResult = 0x6CC;
			HostAsObserver = Game::ObserverMode == 1; // 0xAC0269
			return 0;

		case 0x6CD: // join the game chosen
		case 0x6CE:
			Disable_Dialog(dialog);
			LobbyResult = id;
			return 0;

		case 0x75F: // the observer choices: 0x760's check, the other's turned
		case 0x760: {
			int state = 0;
			if (void * const box = Platform::Get_Dialog_Item(dialog, 0x760)) {
				state = static_cast<int>(Platform::Send_Message(box, 0xF0, 0, 0)); // BM_GETCHECK
			}
			if (id == 0x75F) {
				state = state == 0 ? 1 : 0;
			}
			Game::ObserverMode = state;
			ShowObserverChoices(nullptr); // 0x5EE350, ECX 0
			return 0;
		}

		default:
			return 0;
		}
	}

	case 0x200: // WM_MOUSEMOVE: the tooltip
		Show_Tooltip(dialog, lParam, 0x987);
		return 0;

	case 0x497: { // the dialog's start
		PlayerListMode = 0;
		OutsideGameLobby = true;
		ShowObserverChoices(dialog);
		Platform::Send_Dialog_Item_Message(dialog, 0x541, 0xC5, 0x10, 0); // EM_LIMITTEXT 16
		Platform::Send_Dialog_Item_Message(dialog, 0x541, 0x4EB, 0, reinterpret_cast<std::intptr_t>(u",")); // 0x8304FC
		Platform::Send_Dialog_Item_Message(dialog, 0x541, 0x4D1, 1, 0);
		WideChar const * const handle = CharToWideRing(session.Handle); // 0x735120
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x541), 0x4B2, 0, reinterpret_cast<std::intptr_t>(handle));
		session.Config.MapDescription[0] = 0; // 0xA8B322
		session.PlayerColor = session.Color;   // 0xA8B394 from 0xA8B3B4
		session.unknown_160 = session.Color2;  // 0xA8B398 from 0xA8B3B8
		DeleteNodes(session.unknown_vector_2824); // 0xA8DA5C, the games
		DeleteNodes(NodeNameType::Array);
		DeleteNodes(session.unknown_vector_280C); // 0xA8DA44, the players
		// This computer's entry in the players' list: its name, +0x34 and
		// +0x38 clear and at +0x39 the word at +0x33 of the session's
		// receive packet (0xA8D66B, whatever the last packet left there:
		// quirk kept).
		NodeNameType * const player = New_Node();
		Wide_Copy(player->Name, CharToWideRing(session.Handle));
		Put_Int(player, 0x34, 0);
		Byte_Of(player, 0x38) = 0;
		int stale = 0;
		std::memcpy(&stale, reinterpret_cast<unsigned char const *>(&session.GlobalReceivePacket) + 0x33, sizeof stale);
		Put_Int(player, 0x39, stale);
		Add_Node(session.unknown_vector_280C, player);
		// An empty entry first in the games' list: no name, +0x34 and
		// +0x35 clear.
		NodeNameType * const game = New_Node();
		Wide_Copy(game->Name, u""); // 0x887734
		Byte_Of(game, 0x34) = 0;
		Put_Int(game, 0x35, 0);
		Add_Node(session.unknown_vector_2824, game);
		Broadcast_Lobby_Packets(true, false, true, true);
		Refresh_Game_List(); // 0x5DB9B0
		Refresh_Player_List(false);
		OwnerDraw::Paint(dialog);
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540)); // 0x7E13CC
		return 0;
	}

	case 0x4DB: // the focus moved along the tab order
		OwnerDraw::Focus_Next_Tab_Item(reinterpret_cast<void *>(lParam), wParam != 0); // 0x600C70
		return 0;

	case 0x4EC:
		OwnerDraw::SendTransitionComplete(dialog); // 0x60AAA0
		return 0;

	default:
		return 0;
	}
}

// The host's game lobby's procedure (2,734 bytes). Its three jump tables
// are data in .text after it, 0x5DEFD0 to 0x5DF176: messages 2 to 0x84
// (0x5DEFD0, index bytes 0x5DEFE8), ids 0x51E to 0x540 (0x5DF06C, 0x5DF07C)
// and ids 0x6AA to 0x774 (0x5DF0A0, 0x5DF0AC). Every message but the start
// (0x497) goes to the options' procedure first (Options_Dialog_Proc,
// 0x5DF180), its answer dropped.
// gamemd 0x5DE520 NetShare::Host_Lobby_Proc(HWND, unsigned int, unsigned int, long) (?)
std::intptr_t NetShare::Host_Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
	if (message != 0x497) {
		Options_Dialog_Proc(dialog, message, wParam, lParam);
	}
	switch (message) {
	case 0x2: // WM_DESTROY: the progress window gone
		if (progress.HasWindow()) { // 0x643E60
			progress.ClearWindow();  // 0x643E70
		}
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		if (progress.HasWindow()) {
			progress.Draw(-1, -1); // 0x643AE0
		}
		OwnerDraw::RunPendingFadeOut(dialog);
		Platform::Validate_Rect(dialog, nullptr);
		return 0;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam));
		return 1;

	case 0x84: // WM_NCHITTEST: the tooltip
		Show_Tooltip(dialog, lParam, 0xB29);
		return 0;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<std::uint32_t>(wParam) >> 16; // HIWORD of the 32-bit wParam
		// The rows' combos: side, colour, start and team.
		bool const side = id == 0x510 || id == 0x513 || id == 0x514 || (id >= 0x51E && id <= 0x521) || id == 0x6A1;
		bool const color = (id >= 0x522 && id <= 0x528) || id == 0x6A2;
		bool const start = (id >= 0x6A3 && id <= 0x6A8) || id == 0x6AA || id == 0x6AB;
		bool const team = id >= 0x76D && id <= 0x774;
		if (side || color || start || team) {
			if (code != 1 || LobbyLaunched) { // CBN_SELCHANGE; 0xAC0268
				return 0;
			}
			if (side) {
				SideComboChanged(dialog, id); // 0x5E9B60
			} else if (color) {
				ColorComboChanged(dialog, id); // 0x5E9C00
			} else if (start) {
				StartComboChanged(dialog, id); // 0x5E9CE0
			} else {
				TeamComboChanged(dialog, id); // 0x5E9DB0
			}
			Send_Game_Options(true, false); // 0x5E32D0
			Refresh_Player_List(false);
			return 0;
		}
		if (id >= 0x411 && id <= 0x418) { // a row's name combo
			if (code == 1 && !LobbyLaunched && IsHandleNetworkName()) { // 0x5E8760
				auto * const node = reinterpret_cast<NodeNameType *>(ComboItemData(dialog, id, -1)); // 0x5E9B20
				Row_Node_Changed(dialog, id, node, 2); // 0x5EC9F0
			}
			return 0;
		}
		switch (id) {
		case 2: // IDCANCEL: the preview gone, the options kept, the lobby left
			if (LobbyLaunched) {
				return 0;
			}
			if (ModemLobby::Preview != nullptr) {
				delete ModemLobby::Preview; // ~PreviewClass 0x6406F0, 0x7C8B3D
				ModemLobby::Preview = nullptr;
			}
			Collect_Session_Options(dialog, &session.LAN); // 0xA8B440; 0x5ED400
			LobbyResult = 2;
			return 0;

		case 0x540:
			Chat_Box(dialog, wParam, lParam);
			return 0;

		case 0x588: // start the game
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x588), 0);
			LobbyLaunched = true;
			Collect_Session_Options(dialog, &session.LAN);
			LobbyResult = 0x588;
			return 0;

		case 0x5AA: // choose the map
			if (LobbyLaunched) {
				return 0;
			}
			return Choose_Map(dialog);

		default:
			return 0;
		}
	}

	case 0x114: // WM_HSCROLL, WM_VSCROLL: the sliders
	case 0x115:
		if (reinterpret_cast<void *>(lParam) == Platform::Get_Dialog_Item(dialog, 0x732)) {
			if (LobbyLaunched) {
				return 0;
			}
			GameOptionsClass::Instance.CampDifficulty = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x732, 0x400, 0, 0)); // TBM_GETPOS; 0xA8EB68
		}
		if (LobbyLaunched) {
			return 0;
		}
		session.Config.GameSpeed = 6 - static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x529, 0x400, 0, 0)); // 0xA8B268
		session.Config.Money = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x402, 0x400, 0, 0));    // 0xA8B25C
		session.Config.UnitCount = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x54F, 0x400, 0, 0)); // 0xA8B270
		return 0;

	case 0x497:
		Host_Lobby_Start(dialog, wParam, lParam);
		return 0;

	case 0x49B: // a control's text asked for (0x4B3, at most 0x7F characters)
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, static_cast<int>(wParam)), 0x4B3, 0x7F, lParam);
		return 0;

	case 0x4E9: { // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		request->Text = static_cast<WideChar const *>(nullptr); // 0x7B6880: emptied
		if (request->Control == nullptr || request->Value == -1) {
			return 1;
		}
		int const id = Platform::Get_Dialog_Control_Id(request->Control); // 0x7E13B4
		if (ControlRow(id) != -1) { // 0x5E9950: a name combo, the item's text
			std::intptr_t const data = ComboItemData(dialog, id, request->Value);
			request->Text = RowText(reinterpret_cast<NodeNameType const *>(data)); // 0x5E99C0
			return 1;
		}
		if (GDlgSupp::RowOfControlA(id) != -1) { // 0x4E3830: a side combo
			int const chosen = GDlgSupp::SelectedSide(dialog, id, request->Value); // 0x4E4170
			if (chosen != -1) {
				request->Text = GDlgSupp::SideName(chosen); // 0x4E38A0
			}
			return 1;
		}
		if (GDlgSupp::RowOfControlB(id) != -1) { // 0x4E4230: a colour combo
			request->Text = GDlgSupp::ColorName(GDlgSupp::SelectedColor(dialog, id, request->Value)); // 0x4E4E20, 0x4E42A0
		}
		return 1;
	}

	case 0x4EC:
		OwnerDraw::SendTransitionComplete(dialog);
		return 0;

	default:
		return 0;
	}
}
