// The LAN lobby of wave 23a (dialog pass): the serial read (Read_Serial),
// the lobby's lists aged (Age_Lobby_Lists), the join request
// (Send_Join_Request), a guest's scenario (Fetch_Scenario) and the lobby's
// loop (LAN_Lobby), on the stage of tests/w23d_stage.h. The packets go to
// the global channel's real queue; where the code waits for its sends a
// stand-in socket interface takes them (nothing leaves the process) and the
// clock runs on a handler. The registry is lobby/registrykeys' tree; the
// files are made in a directory of the test's own. The LAN dialog's and
// the host lobby's procedures stay pending (no dialog runs them here).
// Expected values by hand from the disassembly; the serial's digits by the
// formula of the header, worked by hand below.
// VERIFIES 0x5DC170
// VERIFIES 0x5DB720
// VERIFIES 0x5DF410
// VERIFIES 0x5DD8A0
// VERIFIES 0x5DC350
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/buildinfo.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "lobby/lobbymain.h"
#include "lobby/lobbypackets.h"
#include "lobby/registrykeys.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/time.h"
#include "rules/inicrc.h"
#include "rules/rulesclass.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "winsock/winsockinterfaceclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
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

// The clock: timeGetTime answers Clock, which each call moves on by
// Advance milliseconds. A run that asks too often has hung.
unsigned Clock = 0x10000;
unsigned Advance = 0;
unsigned long long Reads = 0;

unsigned Fake_Time()
{
	if (++Reads > 50000000ull) {
		std::printf("FAIL the clock was read too often (a wait did not end)\n");
		std::exit(1);
	}
	Clock += Advance;
	return Clock;
}

// The tick stopwatch stopped at `ticks`, or running on the clock.
void Stopwatch_At(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

void Stopwatch_Running()
{
	TickStopwatch::Instance.Started = static_cast<int>(Clock >> 4);
	TickStopwatch::Instance.Accumulated = 0;
}

// The socket interface the waits send through: what is written is kept.
class FakeWinsock : public WinsockInterfaceClass
{
public:
	struct Sent
	{
		std::string Bytes;
		IPXAddressClass To;
		bool Broadcast;
	};

	int Read(void *, int *, void *, int *, unsigned short *) override { return 0; }

	void WriteTo(void const * buffer, int buflen, void const * address, int, bool, bool, unsigned short) override
	{
		Sent sent{std::string(static_cast<char const *>(buffer), static_cast<std::size_t>(buflen)), IPXAddressClass(), false};
		std::memcpy(&sent.To, address, 12);
		Out.push_back(sent);
	}

	void Broadcast(void const * buffer, int buflen, bool) override
	{
		Out.push_back(Sent{std::string(static_cast<char const *>(buffer), static_cast<std::size_t>(buflen)), IPXAddressClass(), true});
	}

	std::vector<Sent> Out;
};

// The lobby packet's bytes (the last 0x1C7 of what was sent).
char const * Payload(std::string const & bytes)
{
	return bytes.size() >= 0x1C7 ? bytes.data() + bytes.size() - 0x1C7 : nullptr;
}

int Read_Int(char const * data)
{
	int value;
	std::memcpy(&value, data, sizeof value);
	return value;
}

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};
unsigned char const NodeC[6] = {30, 31, 32, 33, 34, 35};

// The global channel with a real queue; with `socket` the stand-in
// interface too.
struct Lan
{
	IPXGlobalConnClass Global{16, 4, 0x300, 0x1234, 0x5555};
	FakeWinsock * Winsock = nullptr;

	explicit Lan(bool socket)
	{
		Global.Init();
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = &Global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		if (socket) {
			Winsock = new FakeWinsock;
			WinsockInterfaceClass::Instance = Winsock;
		}
	}
	~Lan()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.SendOverflows = 0;
		WinsockInterfaceClass::Instance = nullptr;
		delete Winsock;
	}

	int Queued() const { return Global.Queue->SendQueued; }

	char const * Queued_Data(int index) const
	{
		CommBufferClass::SendEntry const * const entry = Global.Queue->Get_Send(index);
		return entry != nullptr ? entry->Buffer + entry->BufLen - 0x1C7 : nullptr;
	}
};

// A list entry: `name`, its address on `node`, and the words the lists keep.
NodeNameType * Entry(char16_t const * name, unsigned char const * node)
{
	NodeNameType * const entry = new NodeNameType();
	std::u16string const text(name);
	std::memcpy(entry->Name, text.c_str(), (text.size() + 1) * sizeof(char16_t));
	if (node != nullptr) {
		IPXAddressClass const address(Net, node, 0);
		std::memcpy(entry->Address, &address, 12);
	}
	return entry;
}

void Put_Int(NodeNameType * node, int offset, int value)
{
	std::memcpy(reinterpret_cast<unsigned char *>(node) + offset, &value, sizeof value);
}

int Get_Int(NodeNameType const * node, int offset)
{
	int value;
	std::memcpy(&value, reinterpret_cast<unsigned char const *>(node) + offset, sizeof value);
	return value;
}

unsigned char & Byte_Of(NodeNameType * node, int offset)
{
	return reinterpret_cast<unsigned char *>(node)[offset];
}

// A game of the game list: open or closed (+0x34), last heard at `heard`
// (+0x35).
NodeNameType * Game_Entry(char16_t const * name, unsigned char const * node, bool open, int heard)
{
	NodeNameType * const game = Entry(name, node);
	Byte_Of(game, 0x34) = open ? 1 : 0;
	Put_Int(game, 0x35, heard);
	return game;
}

void Delete_All(DynamicVectorClass<NodeNameType *> & list)
{
	for (int i = 0; i < list.Count; ++i) {
		delete list.Items[i];
	}
	list.Clear();
}

// The chat lines shown (message 0x4CD to the chat output 0x53F).
std::vector<std::u16string> Chat;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	if (value == 0x10000 + 0x53F && message == 0x4CD) {
		Chat.push_back(reinterpret_cast<char16_t const *>(lParam));
	}
	if (message == 0x1A1) { // LB_GETITEMHEIGHT
		// An item taller than the box: no whole row, as FIX
		// ChatLineHeightZero's 0 (the executable divides by the height).
		return 1000;
	}
	return 0;
}

// Every window 400 by 200 (the chat output's lines fit).
int Window_Rect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{0, 0, 400, 200};
	return 1;
}

void Install()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	Platform::WindowRectHandler = &Window_Rect;
	Chat.clear();
}

void Remove()
{
	Platform::WindowRectHandler = nullptr;
	W23dStage::Remove();
}

std::u16string Missing(char const * label)
{
	std::string const text = std::string("MISSING:'") + label + "'";
	return std::u16string(text.begin(), text.end());
}

// The EnableWindow values sent to `window`.
std::vector<int> Enables(void * window)
{
	std::vector<int> values;
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		if (call.Window == window) {
			values.push_back(static_cast<int>(call.WParam));
		}
	}
	return values;
}

void WriteText(char const * name, std::string const & text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text.data(), static_cast<int>(text.size()));
	file.Close();
}

char const SerialKey[] = "SOFTWARE\\Westwood\\Yuri's Revenge";

void TestReadSerial()
{
	char serial[23] = "xxxxxxxxxxxxxxxxxxxxxx";
	RegistryKeys::Clear();
	Check("serial: no key, no file: false", !NetShare::Read_Serial(serial));
	Check("serial: no key, no file: empty", serial[0] == 0);

	RegistryKeys::Set_String(RegistryKeys::LocalMachine, SerialKey, "Serial", "1234567890123456789012345");
	Check("serial: key, no file: false", !NetShare::Read_Serial(serial));
	Check("serial: key, no file: cut to 22", std::strcmp(serial, "1234567890123456789012") == 0);
	Check("serial: the key closed", RegistryKeys::Open_Handles() == 0);

	// The file's bytes 'A' (65), 'B' (66), CR LF (one LF, 10), 'C' (67),
	// then Ctrl-Z ends it ('Z' is not read). Digits 1, 2, 3, 4:
	// (1 - 65 + 1000) % 10 = 6, (2 - 66 + 1000) % 10 = 6,
	// (3 - 10 + 1000) % 10 = 3, (4 - 67 + 1000) % 10 = 7.
	WriteText("woldata.key", std::string("AB\r\nC\x1AZ"));
	Check("serial: key and file: true", NetShare::Read_Serial(serial));
	Check("serial: key and file: four digits turned", std::strcmp(serial, "6637567890123456789012") == 0);

	// A file longer than the serial goes round: 23 'A's turn digit 0 twice
	// ((1 - 65 + 1000) % 10 = 6, then (6 - 65 + 1000) % 10 = 1).
	RegistryKeys::Set_String(RegistryKeys::LocalMachine, SerialKey, "Serial", "1111111111111111111111");
	WriteText("woldata.key", std::string(23, 'A'));
	Check("serial: round again: true", NetShare::Read_Serial(serial));
	Check("serial: round again: digit 0 twice", std::strcmp(serial, "1666666666666666666666") == 0);
	RawFileClass("woldata.key").DeleteFile();
	RegistryKeys::Clear();
}

void TestAgeLists()
{
	SessionClass & session = SessionClass::Instance;
	Lan lan(false);
	Stopwatch_At(1000);
	std::strcpy(session.Handle, "Me");
	std::memcpy(Game::NetworkText, u"Mine", sizeof(u"Mine"));
	NetShare::PlayerListMode = 0;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C;
	NodeNameType * const lobby = Game_Entry(u"LAN", nullptr, true, 0);
	NodeNameType * const stale = Game_Entry(u"Stale", NodeB, true, 500);
	NodeNameType * const fresh = Game_Entry(u"New", NodeB, true, 900);
	NodeNameType * const mine = Game_Entry(u"Mine", NodeA, true, 0);
	games.AddItem(lobby);
	games.AddItem(Game_Entry(u"Old", NodeB, true, 600)); // 400 ticks: out
	games.AddItem(stale);                                 // passed over (quirk)
	games.AddItem(fresh);                                 // 100 ticks: kept
	games.AddItem(mine);                                  // this computer's: kept
	NodeNameType * const self = Entry(u"Me", NodeA);
	NodeNameType * const unheard = Entry(u"Unheard", NodeB);
	NodeNameType * const quiet = Entry(u"Quiet", NodeC);
	NodeNameType * const last = Entry(u"Last", NodeC);
	Put_Int(quiet, 0x34, 670); // 330 ticks: asked
	Put_Int(last, 0x34, 100);  // 900 ticks, but passed over (quirk)
	players.AddItem(self);
	players.AddItem(unheard);
	players.AddItem(quiet);
	players.AddItem(Entry(u"Gone", NodeC)); // 400 ticks: out
	Put_Int(players.Items[3], 0x34, 600);
	players.AddItem(last);

	NetShare::Age_Lobby_Lists();

	Check("age: the games left", games.Count == 4 && games.Items[0] == lobby && games.Items[1] == stale
		&& games.Items[2] == fresh && games.Items[3] == mine);
	Check("age: the players left", players.Count == 4 && players.Items[0] == self && players.Items[1] == unheard
		&& players.Items[2] == quiet && players.Items[3] == last);
	Check("age: a player without a time gets now", Get_Int(unheard, 0x34) == 1000 && Byte_Of(unheard, 0x38) == 0);
	Check("age: the quiet player asked and marked", Byte_Of(quiet, 0x38) == 1);
	Check("age: the passed-over player untouched", Get_Int(last, 0x34) == 100 && Byte_Of(last, 0x38) == 0);
	Check("age: one packet", lan.Queued() == 1);
	if (char const * const data = lan.Queued_Data(0)) {
		Check("age: command 5 with the handle", Read_Int(data) == 5 && std::strcmp(data + 4, "Me") == 0);
	}
	Delete_All(games);
	Delete_All(players);
	Game::NetworkText[0] = 0;
}

// The seven placeholder names, as MakePlaceholders loads them all at once
// (the executable narrows each when a join is asked for; a null one
// faults), restored at the end.
struct Names
{
	WideChar const * Saved[7];
	Names()
	{
		static WideChar const * const names[7] = {u"Open", u"Closed", u"Easy", u"Normal", u"Hard", u"Waiting", u"Observer"};
		for (int i = 0; i < 7; ++i) {
			Saved[i] = NetShare::PlaceholderNames[i];
			NetShare::PlaceholderNames[i] = names[i];
		}
	}
	~Names()
	{
		for (int i = 0; i < 7; ++i) {
			NetShare::PlaceholderNames[i] = Saved[i];
		}
	}
};

void TestJoinRequest()
{
	SessionClass & session = SessionClass::Instance;
	Lan lan(false);
	Install();
	void * const dialog = UI::OpenDialog(nullptr, 0xBB, Game::hWnd, &NetShare::LAN_Dialog_Proc, false);
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	games.AddItem(Game_Entry(u"LAN", nullptr, true, 0));
	std::strcpy(session.Handle, "Joe");
	Names const placeholders;
	std::strcpy(NetShare::Serial, "1234567890123456789012");
	session.idxSide = 3;
	session.idxSide2 = 0;
	session.PlayerColor = 5;
	session.unknown_160 = 0;
	NetShare::LobbyRulesCRC = 0x11111111u;
	NetShare::LobbyAICRC = 0x22222222u;
	NetShare::LobbyArtCRC = 0x33333333u;

	Check("join 0: false", !NetShare::Send_Join_Request(0, false));
	Check("join 0: no game chosen", Chat == std::vector<std::u16string>{Missing("TXT_MUST_SELECT_GAME")});
	Chat.clear();
	Check("join 1 of 1: false", !NetShare::Send_Join_Request(1, false));
	games.AddItem(Game_Entry(u"Game", NodeB, true, 0));
	games.AddItem(Game_Entry(u"Shut", NodeC, false, 0));
	// One past the last is let through (and read past the entries: not
	// exercised); four of three is refused.
	Check("join 4 of 3: false", !NetShare::Send_Join_Request(4, false));
	Check("join: nothing to join twice", Chat == std::vector<std::u16string>{Missing("TXT_NOTHING_TO_JOIN"),
		Missing("TXT_NOTHING_TO_JOIN")});
	Chat.clear();
	session.Handle[0] = 0;
	Check("join: no handle, false", !NetShare::Send_Join_Request(1, false));
	std::strcpy(session.Handle, "Open");
	Check("join: a placeholder's name, false", !NetShare::Send_Join_Request(1, false));
	std::strcpy(session.Handle, "@Open@");
	Check("join: a placeholder's code, false", !NetShare::Send_Join_Request(1, false));
	std::strcpy(session.Handle, "Joe");
	Check("join: a closed game, false", !NetShare::Send_Join_Request(2, false));
	Check("join: the refusals", Chat == std::vector<std::u16string>{Missing("TXT_NAME_ERROR"),
		Missing("ERROR:NameIsReservedWord"), Missing("ERROR:NameIsReservedWord"), Missing("TXT_GAME_IS_CLOSED")});
	Check("join: nothing sent while refused", lan.Queued() == 0);

	Advance = 0;
	Clock = 0x48000;
	Check("join 1: true", NetShare::Send_Join_Request(1, true));
	Check("join 1: one packet", lan.Queued() == 1);
	if (char const * const data = lan.Queued_Data(0)) {
		Check("join: command 6, the handle and the serial", Read_Int(data) == 6 && std::strcmp(data + 4, "Joe") == 0
			&& std::strcmp(data + 0x18, "1234567890123456789012") == 0);
		Check("join: side and colour", Read_Int(data + 0x2F) == 3 && Read_Int(data + 0x33) == 5);
		Check("join: the versions", Read_Int(data + 0x3B) == 0x20000 && Read_Int(data + 0x3F) == 0x20000);
		Check("join: the three CRCs", Read_Int(data + 0x43) == 0x11111111 && Read_Int(data + 0x47) == 0x22222222
			&& Read_Int(data + 0x4B) == 0x33333333);
		Check("join: the build and the observer flag", Read_Int(data + 0x4F) == BuildInfo::Number_Value()
			&& Read_Int(data + 0x57) == 1);
	}
	CommBufferClass::SendEntry const * const entry = lan.Global.Queue->Get_Send(0);
	Check("join: acknowledged", entry != nullptr && reinterpret_cast<CommHeaderType const *>(entry->Buffer)->Code
		== CommHeaderType::PACKET_DATA_ACK);
	Check("join: the timer started with 600", NetShare::JoinTimer.StartTime == static_cast<int>(0x48000u >> 4)
		&& NetShare::JoinTimer.TimeLeft == 600);
	(void)dialog;
	Delete_All(games);
	Remove();
}

void Frame();

// The scenario fetched by a guest: one map here, w23d_lan.map.
void TestFetch()
{
	Frame();
	SessionClass & session = SessionClass::Instance;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	::MultiMission map;
	std::strcpy(map.FileName, "w23d_lan.map");
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&map);
	Advance = 500;
	{
		Lan lan(true);
		Stopwatch_Running();
		std::strcpy(session.ScenarioFilename, "w23d_lan.map");
		session.unknown_8CC = RawFileClass("w23d_lan.map").GetFileSize();
		session.unknown_8AA[0] = 0;
		IPXAddressClass const router(Net, NodeC, 0);
		session.RouterAddress = router;
		scenario.FileName[0] = 0;
		Check("fetch, here: true", NetShare::Fetch_Scenario());
		Check("fetch, here: the scenario's file name", std::strcmp(scenario.FileName, "w23d_lan.map") == 0);
		bool ready = false;
		for (FakeWinsock::Sent const & sent : lan.Winsock->Out) {
			char const * const data = Payload(sent.Bytes);
			ready = ready || (data != nullptr && Read_Int(data) == 0x13 && !sent.Broadcast && sent.To == router);
		}
		Check("fetch, here: READY_TO_GO to the router", ready);
		Check("fetch, here: the timing (20 at least, 160)", manager.RetryDelta == 20 && manager.MaxRetries == -1
			&& manager.Timeout == 160);
		Check("fetch, here: the global timing", lan.Global.RetryDelta == 60 && lan.Global.MaxRetries == 0xFFFFFFFFu
			&& lan.Global.Timeout == 600);
	}
	{
		Lan lan(true);
		Stopwatch_Running();
		Install();
		W23dStage::OnPump = [](int) {
			if (!W23dStage::Opened.empty() && W23dStage::Opened.back().Template == 0xCE) {
				W23dStage::Press(0x5AE);
			}
		};
		std::strcpy(session.ScenarioFilename, "w23d_none.map");
		session.unknown_8D0 = true; // a map that is not random and must be here
		session.HasDestNet = 0;
		session.Config.ScenarioIndex = 0;
		std::strcpy(session.Handle, "Joe");
		DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C;
		players.AddItem(Entry(u"Joe", NodeA));
		players.AddItem(Entry(u"Host", NodeB));
		Check("fetch, missing: false", !NetShare::Fetch_Scenario());
		Check("fetch, missing: no map", session.Config.ScenarioIndex == -1);
		Check("fetch, missing: the box", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xCE);
		bool toHost = false;
		bool broadcast = false;
		for (FakeWinsock::Sent const & sent : lan.Winsock->Out) {
			char const * const data = Payload(sent.Bytes);
			if (data == nullptr || Read_Int(data) != 0x0A || std::strcmp(data + 4, "Joe") != 0) {
				continue;
			}
			toHost = toHost || (!sent.Broadcast && sent.To == IPXAddressClass(Net, NodeB, 0));
			broadcast = broadcast || sent.Broadcast;
		}
		Check("fetch, missing: the sign-off to the player and broadcast", toHost && broadcast);
		Check("fetch, missing: the sends done", lan.Queued() == 0);
		Delete_All(players);
		Remove();
	}
	session.unknown_8D0 = false;
	session.MultiMission.Clear();
	Advance = 0;
	Stopwatch_At(0);
	ScenarioClass::Instance = savedScenario;
}

// What the lobby's loop showed at a pump round, kept by the round's work.
struct Seen
{
	int Top = 0;
	int State = -1;
	int Nodes = -1;
	int Games = -1;
	int ListMode = -1;
	std::u16string Network;
	std::u16string FirstName;
	std::string FirstSerial;
	std::vector<std::u16string> Chat;
	std::vector<int> StartEnables;
	std::vector<int> JoinEnables;
	int Queued = -1;
	int Command = -1;
};

std::vector<Seen> Rounds;

Seen Look(Lan const & lan)
{
	SessionClass & session = SessionClass::Instance;
	Seen seen;
	seen.Top = UI::GetTopDialogValue();
	seen.State = NetShare::LobbyState;
	seen.Nodes = NodeNameType::Array.Count;
	seen.Games = session.unknown_vector_2824.Count;
	seen.ListMode = NetShare::PlayerListMode;
	seen.Network = Game::NetworkText;
	if (NodeNameType::Array.Count != 0) {
		NodeNameType const * const first = NodeNameType::Array.Items[0];
		seen.FirstName = first->Name;
		seen.FirstSerial = reinterpret_cast<char const *>(first) + 0x34;
	}
	seen.Chat = Chat;
	seen.StartEnables = Enables(W23dStage::Item(0x588));
	seen.JoinEnables = Enables(W23dStage::Item(0x541));
	seen.Queued = lan.Queued();
	if (char const * const data = lan.Queued_Data(lan.Queued() - 1)) {
		seen.Command = Read_Int(data);
	}
	return seen;
}

// The frame's pieces for the lobby's idle rounds (as tests/w23d_skirmish_test.cpp).
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

void Frame()
{
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	static Target hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
}

NodeNameType openSlot{}, closedSlot{}, easySlot{}, normalSlot{}, hardSlot{}, waitingSlot{}, observerSlot{};

void Placeholders()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
}

void TestLobby()
{
	SessionClass & session = SessionClass::Instance;
	static CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	CoopCampaignCRCRead = true;
	CoopCampaignCRC = 7;
	MPGameModeClass::ModeList()->Clear();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Frame();
	Placeholders();
	Names const placeholders;
	Stopwatch_At(5000);
	Advance = 0;
	session.GameMode = 3;
	session.MPGameMode = nullptr;
	session.MultiMission.Clear();
	::MultiMission map;
	std::strcpy(map.FileName, "w23d_lan.map");
	std::memcpy(map.Description, u"Lan", sizeof(u"Lan"));
	session.MultiMission.AddItem(&map);
	RegistryKeys::Set_String(RegistryKeys::LocalMachine, SerialKey, "Serial", "9876543210987654321098");
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;

	// Opened and left at once.
	{
		Lan lan(false);
		Install();
		W23dStage::OnPump = [](int) { NetShare::LobbyResult = 0x5C0; };
		games.AddItem(Game_Entry(u"LAN", nullptr, true, 5000));
		std::strcpy(session.Handle, "Host");
		std::memcpy(Game::NetworkText, u"Old", sizeof(u"Old"));
		NetShare::OutsideGameLobby = false;
		Check("lobby, left: false", !NetShare::LAN_Lobby());
		Check("lobby, left: the LAN dialog", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xBB
			&& W23dStage::Opened[0].Proc == &NetShare::LAN_Dialog_Proc);
		Check("lobby, left: closed", UI::DialogCount == 0);
		Check("lobby, left: the CRCs", NetShare::LobbyRulesCRC == rules.GetCRC() + 7
			&& NetShare::LobbyArtCRC == CCINIClass::INI_Art.GetCRC() && NetShare::LobbyAICRC == CCINIClass::INI_AI.GetCRC());
		Check("lobby, left: the serial", std::strcmp(NetShare::Serial, "9876543210987654321098") == 0);
		Check("lobby, left: the timing (30, -1, 600)", IPXManagerClass::Instance.RetryDelta == 30
			&& IPXManagerClass::Instance.MaxRetries == -1 && IPXManagerClass::Instance.Timeout == 600
			&& lan.Global.RetryDelta == 30 && lan.Global.Timeout == 600);
		Check("lobby, left: out of the lobby, lists gone", !session.InLobby && games.Count == 0
			&& NodeNameType::Array.Count == 0 && Game::NetworkText[0] == 0);
		Check("lobby, left: outside a game's lobby, not launched", NetShare::OutsideGameLobby && !NetShare::LobbyLaunched
			&& NetShare::LobbyState == 0 && NetShare::PlayerListMode == 0);
		Remove();
	}

	// Hosted, the start refused (one player), the game's lobby left, the
	// lobby left.
	{
		Lan lan(false);
		Install();
		Rounds.clear();
		games.AddItem(Game_Entry(u"LAN", nullptr, true, 5000));
		std::strcpy(session.Handle, "Host");
		session.idxSide = 2;
		session.idxSide2 = 0;
		session.PlayerColor = 4;
		session.unknown_160 = 0;
		NetShare::HostAsObserver = false;
		// A step each time the loop waits with no request (the idle work
		// pumps messages too, so a round of the loop pumps more than once).
		W23dStage::OnPump = [&lan](int) {
			if (NetShare::LobbyResult != 0) {
				return;
			}
			std::size_t const step = Rounds.size();
			Rounds.push_back(Look(lan));
			int const results[] = {0x6CC, 0x588, 0x5C0, 0x5C0};
			NetShare::LobbyResult = step < 4 ? results[step] : 0x5C0;
		};
		Check("lobby, hosted: false", !NetShare::LAN_Lobby());
		Check("lobby, hosted: four rounds", Rounds.size() == 4);
		if (Rounds.size() == 4) {
			Seen const & hosted = Rounds[1];
			Check("lobby, hosted: the host's lobby on top", hosted.Top == 0xBC && hosted.State == 2);
			Check("lobby, hosted: the host's node", hosted.Nodes == 1 && hosted.FirstName == u"Host"
				&& hosted.FirstSerial == "9876543210987654321098");
			Check("lobby, hosted: the network text", hosted.Network == u"Host");
			Check("lobby, hosted: the game listed and chosen", hosted.Games == 2 && hosted.ListMode == 1);
			Seen const & refused = Rounds[2];
			Check("lobby, start: one player, refused", refused.Chat == std::vector<std::u16string>{Missing("TXT_ONLY_ONE")}
				&& refused.StartEnables == std::vector<int>{1});
			Seen const & back = Rounds[3];
			Check("lobby, left the game: the LAN dialog again", back.Top == 0xBB && back.State == 0 && back.Nodes == 0);
		}
		bool proc = false;
		bool told = false;
		for (std::size_t i = 0; i < W23dStage::Opened.size(); ++i) {
			proc = proc || (W23dStage::Opened[i].Template == 0xBC && W23dStage::Opened[i].Proc == &NetShare::Host_Lobby_Proc);
		}
		for (W23dStage::Call const & call : W23dStage::Calls('S')) {
			told = told || (call.Message == 0x4A9 && call.WParam == 0 && call.LParam == 1);
		}
		Check("lobby, hosted: 0xBC opened with its procedure and told 0x4A9", proc && told);
		Check("lobby, hosted: the map chosen", session.Config.ScenarioIndex == 0
			&& std::strcmp(session.ScenarioFilename, "w23d_lan.map") == 0);
		Remove();
	}

	// Joining: refused (no game chosen), then asked, then timed out.
	{
		Lan lan(false);
		Install();
		Rounds.clear();
		games.AddItem(Game_Entry(u"LAN", nullptr, true, 5000));
		games.AddItem(Game_Entry(u"Game", NodeB, true, 5000));
		std::strcpy(session.Handle, "Joe");
		Advance = 0;
		W23dStage::OnPump = [&lan](int) {
			if (NetShare::LobbyResult != 0) {
				return;
			}
			std::size_t const step = Rounds.size();
			if (step == 3 && NetShare::LobbyState == 1) {
				return; // the time-out not seen yet
			}
			Rounds.push_back(Look(lan));
			switch (step) {
			case 0:
				NetShare::PlayerListMode = 0;
				NetShare::LobbyResult = 0x6CE;
				break;
			case 1:
				NetShare::PlayerListMode = 1;
				NetShare::LobbyResult = 0x6CD;
				break;
			case 2:
				Clock += 16 * 700; // the join request's 600 ticks run out
				break;
			default:
				NetShare::LobbyResult = 0x5C0;
				break;
			}
		};
		Game::ObserverMode = 0;
		Check("lobby, joining: false", !NetShare::LAN_Lobby());
		Check("lobby, joining: four rounds", Rounds.size() == 4);
		if (Rounds.size() == 4) {
			Check("lobby, joining: no game chosen", Rounds[1].Chat == std::vector<std::u16string>{Missing("TXT_MUST_SELECT_GAME")}
				&& Rounds[1].State == 0 && Rounds[1].JoinEnables == std::vector<int>{1});
			Check("lobby, joining: asked", Rounds[2].State == 1 && Rounds[2].Command == 6);
			Check("lobby, joining: timed out", Rounds[3].State == 0
				&& Rounds[3].Chat.size() == 2 && Rounds[3].Chat[1] == Missing("TXT_REQUEST_DENIED")
				&& Rounds[3].JoinEnables == std::vector<int>{1, 1});
		}
		Remove();
	}

	// A guest's game started by its host (LobbyResult 1 under the guest's
	// lobby, 0xBD).
	{
		Lan lan(false);
		Install();
		games.AddItem(Game_Entry(u"LAN", nullptr, true, 5000));
		static bool guest = false;
		guest = false;
		W23dStage::OnPump = [](int) {
			if (!guest) {
				guest = true;
				UI::OpenDialog(nullptr, 0xBD, Game::hWnd, &NetShare::Host_Lobby_Proc, false);
				NetShare::LobbyState = 0;
				NetShare::LobbyResult = 1;
			}
		};
		Game::Network::MaxAhead = 0;
		Check("lobby, started: true", NetShare::LAN_Lobby());
		Check("lobby, started: every dialog closed", UI::DialogCount == 0);
		Check("lobby, started: the frame settings", Game::Network::FrameSendRate == 5 && Game::Network::LatencyFudge == 0
			&& session.PrecalcMaxAhead == 0 && session.PrecalcDesiredFrameRate == 0 && session.CommProtocol == 2);
		Check("lobby, started: MaxAhead at least 10", Game::Network::MaxAhead == 10);
		Check("lobby, started: out of the lobby", !session.InLobby && NetShare::LobbyResult == 0);
		Delete_All(games);
		Delete_All(session.unknown_vector_280C);
		NodeNameType::Array.Clear();
		Remove();
	}

	RawFileClass("RA2MD.INI").DeleteFile();
	RegistryKeys::Clear();
	session.MultiMission.Clear();
	session.GameMode = 0;
	CCINIClass::INI_Rules = savedRules;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	TimeGetTimeHandler = &Fake_Time;
	RulesClass::Instance = new RulesClass;
	mkdir("w23d_lanlobby.d", 0755);
	if (chdir("w23d_lanlobby.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteText("w23d_lan.map", "[Waypoints]\n0=100\n1=200\n2=300\n3=400\n");
	TestReadSerial();
	TestAgeLists();
	TestJoinRequest();
	TestFetch();
	TestLobby();
	RawFileClass("w23d_lan.map").DeleteFile();
	RawFileClass("RA2MD.INI").DeleteFile();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		++failures;
	}
	rmdir("w23d_lanlobby.d");
	delete RulesClass::Instance;
	RulesClass::Instance = nullptr;
	TimeGetTimeHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_lanlobby: all passed\n");
	return 0;
}
