// The network wait (wave 19b, upper range): NetQueue::Wait_For_Players
// 0x648710 called directly, and its callees converted with it: the
// packets taken in (Process_Receive_Packet 0x64A0C0, Unpack_Packet
// 0x64BDD0, Update_Player_Frame 0x652110), the null-modem look
// (Process_Serial 0x64A630), the kick votes (Vote_Kick 0x64AD10,
// Kick_Player 0x64B240), Can_Continue 0x64B410, the NET_PORT_UNREACHABLE
// packets (Send_Port_Unreachable 0x6523A0), the session's packet list's
// RemoveItem (0x652560) and the abort box's dialog (UI::OpenDialog
// 0x775700, UI::RegisterWindow 0x622820).
//
// Three houses: 0 and 2 computer houses, 1 the player at this computer
// (human, in its control: the master). The LAN manager is
// IPXManagerClass::Instance with one scripted connection, "bob" (id 2,
// house 2): each read takes the front of its script (an empty entry gives
// nothing; none left, nothing). Its global channel is scripted the same
// way and records what it is handed to send (then queues it). The null
// modem gets a scripted connection where a case needs one. The windows are
// recorders: the dialog made from any template, its items made-up
// pointers, the messages that matter logged. The string table holds the
// wait's texts (short stand-ins with the formats' arguments). The list
// box's text (NetShare::List_Add_Text 0x5E2820, real since wave 20a, WOL
// pass) reaches the box 0x651 through its messages: what it adds (0x4CD,
// between its two redraw switches 0x49D) is logged as "list -1 <text>"
// (no colour given: no 0x498); an empty text adds nothing. The null
// modem's reconnection (NullModemDialogs::Reconnect 0x5F0120) is real since
// wave 20b: the link a cable (SessionClass +0x28F8 is 0), it clears its
// cancel flag and asks for its status dialog (0xF0), which the resource
// shim never gives here: logged as "status dialog" with the Suspended count
// then; without the dialog the link is not back. The statistics (0x6C6F50) are real since wave 19b:
// their send through tests/w19u_resultsworld.h's online object logs. The system clock is real:
// the countdowns the cases do not want to run out are long, those they
// want up are 0, and the seconds shown are chosen so that half a second
// of test time cannot change them. Expected values by hand from the
// pseudocode and the disassembly.
// VERIFIES 0x648710
// VERIFIES 0x64A0C0
// VERIFIES 0x64BDD0
// VERIFIES 0x652110
// VERIFIES 0x64A630
// VERIFIES 0x64AD10
// VERIFIES 0x64B240
// VERIFIES 0x64B410
// VERIFIES 0x6523A0
// VERIFIES 0x652560
// VERIFIES 0x775700
// VERIFIES 0x622820
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w19u_resultsworld.h"

#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "event/netqueue.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "platform/postmessage.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "ui/inputmanagerclass.h"
#include "scenario/scenarioclass.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "w19l_callbackprobe.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <string>
#include <vector>

namespace {

int failures = 0;

using V = std::vector<std::string>;
V Log;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		for (std::string const & line : Log) {
			std::printf("  log: %s\n", line.c_str());
		}
		++failures;
	}
}

using Bytes = std::vector<unsigned char>;

void Put32(unsigned char * at, std::uint32_t value)
{
	std::memcpy(at, &value, 4);
}

void Put16(unsigned char * at, std::uint16_t value)
{
	std::memcpy(at, &value, 2);
}

std::uint32_t Word32(unsigned char const * at)
{
	std::uint32_t value = 0;
	std::memcpy(&value, at, 4);
	return value;
}

std::uint16_t Word16(unsigned char const * at)
{
	std::uint16_t value = 0;
	std::memcpy(&value, at, 2);
	return value;
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

// A FrameSync of house `house` for `frame` (less `behind`, the byte at
// +0x0D) with `key` and `sent` commands announced.
Bytes Sync(int frame, unsigned key, int sent = 0, int behind = 0, int house = 2)
{
	Bytes packet(14, 0);
	packet[0] = static_cast<unsigned char>(EventType::FrameSync);
	packet[2] = static_cast<unsigned char>(house);
	Put32(&packet[3], static_cast<std::uint32_t>(frame));
	Put32(&packet[7], key);
	Put16(&packet[0x0B], static_cast<std::uint16_t>(sent));
	packet[0x0D] = static_cast<unsigned char>(behind);
	return packet;
}

// `count` whole events (CommProtocol 0) of house 2: Idle, IsExecuted set,
// the first's frame `frame`.
Bytes Whole(int count, int frame)
{
	Bytes packet(static_cast<std::size_t>(count) * 0x6F, 0);
	for (int i = 0; i < count; ++i) {
		unsigned char * const event = &packet[static_cast<std::size_t>(i) * 0x6F];
		event[0] = static_cast<unsigned char>(EventType::Idle);
		event[1] = 1;
		event[2] = 2;
		Put32(event + 3, static_cast<std::uint32_t>(frame));
	}
	return packet;
}

// The scripted reads (see the top).
std::deque<Bytes> PeerScript;
int PeerReads = 0;
void * PeerBuffer = nullptr;

int Scripted_Packet(void * buf, int * buflen)
{
	++PeerReads;
	if (PeerScript.empty()) {
		return 0;
	}
	Bytes const packet = PeerScript.front();
	PeerScript.pop_front();
	if (packet.empty()) {
		return 0;
	}
	std::memcpy(buf, packet.data(), packet.size());
	*buflen = static_cast<int>(packet.size());
	PeerBuffer = buf;
	return 1;
}

struct ScriptedPeer : IPXConnClass
{
	using IPXConnClass::IPXConnClass;
	int Get_Packet(void * buf, int * buflen) override { return Scripted_Packet(buf, buflen); }
};

struct ScriptedLink : ConnectionClass
{
	using ConnectionClass::ConnectionClass;
	int Get_Packet(void * buf, int * buflen) override { return Scripted_Packet(buf, buflen); }
};

// The global channel: its packets from GlobalScript (product id 0xAA04);
// what it is handed to send logged, then queued.
std::deque<GlobalPacketType> GlobalScript;

struct ScriptedGlobal : IPXGlobalConnClass
{
	using IPXGlobalConnClass::IPXGlobalConnClass;
	using IPXGlobalConnClass::Get_Packet;
	using IPXGlobalConnClass::Send_Packet;

	int Get_Packet(void * buf, int * buflen, IPXAddressClass *, unsigned short * productid) override
	{
		if (GlobalScript.empty()) {
			return 0;
		}
		std::memcpy(buf, &GlobalScript.front(), sizeof(GlobalPacketType));
		GlobalScript.pop_front();
		*buflen = sizeof(GlobalPacketType);
		*productid = 0xAA04;
		return 1;
	}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short port,
		int id) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		char text[96];
		std::snprintf(text, sizeof text, "global 0x%X %d bytes ack %d port %u from %s", Word32(bytes), buflen, ack_req,
			static_cast<unsigned>(port), reinterpret_cast<char const *>(bytes + 4));
		Log.push_back(text);
		LastSent.assign(bytes, bytes + buflen);
		LastAddress = address;
		return IPXGlobalConnClass::Send_Packet(buf, buflen, address, ack_req, port, id);
	}

	Bytes LastSent;
	IPXAddressClass const * LastAddress = nullptr;
};

// The screen the debug marks are drawn on.
struct FillCall
{
	int X, Y, Width, Height;
	unsigned Color;
	bool operator==(FillCall const &) const = default;
};
std::vector<FillCall> Fills;

struct Screen : BSurface
{
	Screen() : BSurface(8, 8) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(FillCall{rect.X, rect.Y, rect.Width, rect.Height, color});
		return true;
	}
};

struct Mouse : WWMouseClass
{
	bool Captured = true;
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override {}
	void ShowCursor() override { Log.push_back("mouse show"); }
	void ReleaseMouse() override
	{
		Log.push_back("mouse release");
		Captured = false;
	}
	void CaptureMouse() override
	{
		Log.push_back("mouse capture");
		Captured = true;
	}
	bool IsCaptured() const override { return Captured; }
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override {}
};

// The hidden surface the dialog frame is drawn on.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

char dialogTemplate = 0;
char dialog = 0;
bool AbortPressed = false;
std::intptr_t UserPointer = 0;
std::intptr_t ListLines = 0;
bool MakeDialogs = true;
int ReconnectSuspended = -1; // Suspended as the status dialog was asked for
std::vector<std::pair<void *, std::intptr_t>> Enums;
bool InListAdd = false; // between List_Add_Line's two 0x49D messages

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int Item_Id(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

void Install_Dialogs()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		if (name == reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xF0))) {
			// The null modem's status dialog (Reconnect_Cable): never made.
			Log.push_back("status dialog");
			ReconnectSuspended = SessionClass::Instance.Suspended;
			return nullptr;
		}
		return MakeDialogs ? &dialogTemplate : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * { return &dialog; };
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &dialog && index == 8) {
			UserPointer = value;
			if (AbortPressed) {
				*reinterpret_cast<int *>(value) = 2; // Abort, as the box's procedure sets it
			}
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void *, int) -> std::intptr_t { return 0; };
	Platform::DialogItemHandler = [](void * window, int id) -> void * { return window == &dialog ? Item(id) : nullptr; };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = Item_Id(window);
		if (message == 0x49D) { // List_Add_Line's redraw switch: off (1), then back
			InListAdd = lParam == 1;
			return 0;
		}
		if (InListAdd) {
			if (message == 0x4CD) {
				std::string const text = Narrow(reinterpret_cast<WideChar const *>(lParam));
				Log.push_back((id == 0x651 ? "list -1 " : "list? -1 ") + text);
			} else if (message == 0x498) {
				Log.back() += " colour " + std::to_string(lParam);
			}
			// An item taller than the box: no whole row (w24m_g1_standins.h).
			if (message == 0x1A1) {
				return 1000;
			}
			return message == 0x18B && id == 0x651 ? ListLines : 0;
		}
		if (window == &dialog && message == 0x4A9) {
			Log.push_back("message 0x4A9 " + std::to_string(lParam));
		} else if (id == 0x650 && message == 0x4B2) {
			Log.push_back("text " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		} else if (id == 0x651 && message == 0x18B) {
			return ListLines;
		} else if (id == 0x651 && message == 0x182) {
			Log.push_back("delete " + std::to_string(wParam));
		} else if (id == 0x651 && message == 0x197) {
			Log.push_back("top " + std::to_string(static_cast<std::intptr_t>(wParam)));
		}
		return 0;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) {
		Log.push_back(std::string(window == &dialog ? "post " : "post? ") + std::to_string(message));
		return 1;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		if (window == &dialog) {
			Log.push_back("show " + std::to_string(command));
		}
		return 0;
	};
	Platform::EnumChildWindowsHandler = [](void *, Platform::EnumChildProc proc, std::intptr_t param) {
		Enums.emplace_back(reinterpret_cast<void *>(proc), param);
		return 1;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * window) {
		if (window == &dialog) {
			Log.push_back("destroy");
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	// The list box is 400 pixels wide: every stand-in line fits.
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (Item_Id(window) != 0x651) {
			return 0;
		}
		*rect = LTRBStruct{0, 0, 400, 100};
		return 1;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

// The wait's texts, sorted by name without case (as LoadString's search
// wants them).
struct Text
{
	char const * Label;
	WideChar const * Value;
};
Text const Texts[] = {
	{"TXT_TIME_ALLOWED", u"%d seconds"},
	{"TXT_WAITING_FOR_CONNECTIONS", u"Waiting"},
	{"TXT_RECONNECTING_TO", u"Reconnecting to %s"},
	{"TXT_RECONNECT_HELP1", u"H1"},
	{"TXT_RECONNECT_HELP2", u"H2"},
	{"TXT_RECONNECT_HELP2B", u"H2B"},
	{"TXT_RECONNECT_HELP3", u"H3"},
	{"TXT_RECONNECT_HELP3B", u"H3B"},
	{"TXT_RECONNECT_HELP3C", u"H3C"},
	{"TXT_RECONNECT_HELP4", u"H4"},
	{"TXT_RECONNECT_HELP5", u"H5"},
	{"TXT_RECONNECT_KICK_RECEIVED", u"%s votes %s"},
};
constexpr int TextCount = sizeof(Texts) / sizeof(Texts[0]);
CSFLabel Labels[TextCount] = {};
WideChar * Values[TextCount] = {};
char * Extras[TextCount] = {};

std::string Lower(char const * text)
{
	std::string out(text);
	for (char & c : out) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return out;
}

void Load_Texts()
{
	std::vector<Text> sorted(Texts, Texts + TextCount);
	std::sort(sorted.begin(), sorted.end(), [](Text const & a, Text const & b) { return Lower(a.Label) < Lower(b.Label); });
	for (int i = 0; i < TextCount; ++i) {
		std::strcpy(Labels[i].Name, sorted[i].Label);
		Labels[i].NumValues = 1;
		Labels[i].FirstValueIndex = i;
		Values[i] = const_cast<WideChar *>(sorted[i].Value);
	}
	StringTable::Labels = Labels;
	StringTable::LabelCount = TextCount;
	StringTable::Values = Values;
	StringTable::ExtraValues = Extras;
	StringTable::IsLoaded = true;
}

HouseClass * Houses[3] = {};
ScriptedPeer * Peer = nullptr;
ScriptedGlobal * Global = nullptr;
Mouse mouse;
Screen screen;
NodeNameType Nodes[2] = {};
NetQueue::PlayerTiming Records[7] = {};
char Buffer[0x400] = {};

void Clear_Queue(EventQueue<128> & queue)
{
	queue.Count = queue.Head = queue.Tail = 0;
}

void Clear_DoList()
{
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
}

void Free_Kept()
{
	DynamicVectorClass<GlobalPacketType *> & kept = SessionClass::Instance.unknown_vector_8F0;
	while (kept.Count != 0) {
		::operator delete(kept.Items[0]);
		kept.RemoveItem(0);
	}
}

void Fresh()
{
	SessionClass & session = SessionClass::Instance;
	for (HouseClass * house : Houses) {
		house->IsHumanPlayer = false;
		house->IsInPlayerControl = false;
		house->Defeated = false;
	}
	Houses[1]->IsHumanPlayer = true;
	Houses[1]->IsInPlayerControl = true;
	HouseClass::CurrentPlayer = Houses[1];
	session.GameMode = 3;
	session.CommProtocol = 1;
	session.MPlayerCount = 2;
	session.MPlayerMax = 3;
	session.Suspended = 0;
	session.ProcessFrames = 0;
	session.MasterPlayerID = 1;
	session.unknown_3094 = -1;
	session.unknown_308C = 0;
	session.SawCompletion = false;
	session.LANTaunts = false;
	for (SessionClass::MPStatsType & stats : session.MPStats) {
		stats.FrameSyncStalls = 0;
		stats.CommandCoundStalls = 0;
	}
	for (int & votes : session.unknown_908) {
		votes = 0;
	}
	for (int & voter : session.unknown_928) {
		voter = -1;
	}
	Free_Kept();
	Game::SpecialDialog = 1; // no input step (the map is not set up)
	Game::StatisticsSent = false;
	Game::Network::AbnormalEnd = false;
	Game::Network::UseRouteServer = false;
	Game::Network::MaxAhead = 8;
	Game::Network::RequestedFPS = 0;
	Game::Network::FrameSendRate = 0;
	Game::Network::RouteResponse = 0;
	Game::Network::FrameSyncCount = 0;
	for (int & frames : Game::Network::PlayerFrames) {
		frames = 99;
	}
	Unsorted::CurrentFrame = 50;
	Unsorted::TacticalActive = false;
	Unsorted::EnableMPDebug = false;
	Unsorted::DrawMPDebugStats = false;
	Clear_Queue(EventClass::OutList);
	Clear_DoList();
	NetQueue::SyncKey = 0x5555;
	NetQueue::LastKickTime = 0;
	NetQueue::SecondsShown = -99;
	NetQueue::MouseWasCaptured = false;
	NetQueue::AbortDialogResult = 0;
	for (NetQueue::PlayerTiming & record : Records) {
		record = NetQueue::PlayerTiming{};
	}
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.Connection[0] = Peer;
	manager.Connection[1] = nullptr;
	manager.NumConnections = 1;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	manager.GlobalChannel = Global;
	manager.MulticastConnection = nullptr;
	Peer->Queue->Init();
	Peer->NumSendAck = 0;
	Peer->NumSendNoAck = 0;
	Global->Queue->Init();
	Global->unknown_C8 = true;
	PeerScript.clear();
	GlobalScript.clear();
	PeerReads = 0;
	PeerBuffer = nullptr;
	Log.clear();
	Fills.clear();
	Enums.clear();
	AbortPressed = false;
	UserPointer = 0;
	ListLines = 0;
	MakeDialogs = true;
	ReconnectSuspended = -1;
	NullModemDialogs::Cancelled = true; // the reconnection clears it
	SessionClass::Instance.unknown_28F8 = 0; // a cable
	mouse.Captured = true;
	WOL::PingsAsked = 5;
	WOL::PingsAnswered = 6;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&Nodes[0]);
	NodeNameType::Array.AddItem(&Nodes[1]);
}

int Wait(int first, int interval, int timeout, int abort, void * manager = &IPXManagerClass::Instance, int mySent = 0x1234)
{
	return NetQueue::Wait_For_Players(first, manager, interval, timeout, abort, Buffer, mySent, Records);
}

// A kick vote as the global channel brings it (command 0x1C): `voter`
// votes to kick `target`.
GlobalPacketType Vote(int voter, int target)
{
	GlobalPacketType packet;
	packet.Command = 0x1C;
	unsigned char * const bytes = reinterpret_cast<unsigned char *>(&packet);
	Put32(bytes + 0x2F, static_cast<std::uint32_t>(target));
	Put32(bytes + 0x33, static_cast<std::uint32_t>(voter));
	return packet;
}

void TestFirstWait()
{
	// The interval 0: a FrameSync goes out first (MySent the wait's), then
	// the peer's FrameSync shows it ready (its record held -1): 0. The
	// record stamped (LastTime, the round trip); the player's frame
	// outside the Internet 0.
	Fresh();
	Unsorted::CurrentFrame = 0;
	Records[0].unknown_00 = -1;
	PeerScript = {Sync(0, 0x5555, 3), {}};
	unsigned const msBefore = Platform_TimeGetTime();
	int const result = Wait(1, 0, 900, 2400);
	unsigned const msAfter = Platform_TimeGetTime();
	CommBufferClass * const queue = Peer->Queue;
	unsigned char const * const sent = queue->SendQueued != 0
		? reinterpret_cast<unsigned char const *>(queue->Get_Send(queue->SendQueued - 1)->Buffer) + 0x0E
		: nullptr;
	Check("first wait: ready", result == 0 && PeerReads == 2 && PeerBuffer == Buffer);
	Check("first wait: the FrameSync sent", Peer->NumSendNoAck == 1 && Game::Network::FrameSyncCount == 1 && sent != nullptr
		&& sent[0] == 0x19 && Word16(sent + 0x0B) == 0x1234);
	Check("first wait: the record", Records[0].unknown_00 == 0 && Records[0].unknown_04 == 3
		&& Records[0].LastTime - msBefore <= msAfter - msBefore && Records[0].RoundTrip >= 0 && Records[0].RoundTrip < 30
		&& Records[1].LastTime == 0 && Game::Network::PlayerFrames[0] == 0);

	// No connections: as many ready as there are (none) at once, nothing
	// read.
	Fresh();
	IPXManagerClass::Instance.NumConnections = 0;
	Check("first wait, no connections", Wait(1, 600, 900, 2400) == 0 && PeerReads == 0 && Records[0].LastTime == 0);

	// The abort delay 0: the first wait gives up before reading (no box,
	// nothing sent in a LAN game): 7.
	Fresh();
	Check("first wait, the abort countdown up: 7", Wait(1, 600, 900, 0) == 7 && PeerReads == 0 && Log.empty());

	// Between frames one player is enough.
	Fresh();
	SessionClass::Instance.MPlayerCount = 1;
	Records[0].unknown_04 = 9; // short of commands and behind: not looked at
	Check("one player", Wait(0, 600, 900, 2400) == 0 && PeerReads == 1 && SessionClass::Instance.MPStats[0].FrameSyncStalls == 0);

	// The key differs: 2 (the frame kept first); DoList full: 3.
	Fresh();
	PeerScript = {Sync(50, 0x5554)};
	Check("another key: 2", Wait(0, 600, 900, 2400) == 2 && Records[0].unknown_00 == 50 && PeerReads == 1);
	Fresh();
	EventClass::DoList.Count = 0x4000;
	Bytes info = Sync(51, 0);
	info[0] = static_cast<unsigned char>(EventType::FrameInfo);
	PeerScript = {info};
	Check("DoList full: 3", Wait(0, 600, 900, 2400) == 3 && Records[0].unknown_00 == 51);
}

void TestStalls()
{
	SessionClass & session = SessionClass::Instance;
	DSurface::Primary = &screen;
	unsigned const yellow = Drawing::RGB_To_Int(255, 255, 40);
	unsigned const red = Drawing::RGB_To_Int(255, 40, 40);

	// Behind (frame 0 + MaxAhead 8 is not past 50) and short of commands
	// (1 of 3): the first time round both are counted on the player and
	// drawn (the debug panel on); the game's callback runs. Then three
	// whole events (CommProtocol 0) of frame 50: the frame heard, the
	// commands made up: 0, the panel cleared.
	Fresh();
	session.CommProtocol = 0;
	Unsorted::EnableMPDebug = true;
	Unsorted::DrawMPDebugStats = true;
	Records[0].unknown_04 = 3;
	Records[0].unknown_08 = 1;
	PeerScript = {{}, Whole(3, 50), {}};
	int result = Wait(0, 600, 900, 2400);
	Check("stalls: then the events", result == 0 && PeerReads == 3);
	Check("stalls: counted on the player", session.MPStats[0].FrameSyncStalls == 1
		&& session.MPStats[0].CommandCoundStalls == 1 && session.ProcessFrames == 0);
	Check("stalls: the marks and the panel cleared", Fills == std::vector<FillCall>{{100, 400, 35, 3, yellow},
		{140, 400, 40, 3, red}, {100, 400, 0x21C, 4, 0}});
	EventQueue<0x4000> const & done = EventClass::DoList;
	Check("stalls: the events taken", Records[0].unknown_00 == 50 && Records[0].unknown_08 == 4 && done.Count == 3
		&& done.List[0][0] == static_cast<unsigned char>(EventType::Idle) && done.List[0][1] == 0 && done.List[2][2] == 2);

	// Short of commands but not behind (frame 50 heard): the quirk counts
	// the shortage on the word before MPStats (ProcessFrames). No panel:
	// nothing drawn.
	Fresh();
	session.CommProtocol = 0;
	Records[0].unknown_00 = 50;
	Records[0].unknown_04 = 3;
	Records[0].unknown_08 = 1;
	PeerScript = {{}, Whole(2, 51), {}};
	result = Wait(0, 600, 900, 2400);
	Check("stalls: no one behind", result == 0 && session.ProcessFrames == 1 && session.MPStats[0].FrameSyncStalls == 0
		&& session.MPStats[0].CommandCoundStalls == 0 && Records[0].unknown_08 == 3 && Fills.empty());
	DSurface::Primary = nullptr;
}

void TestAbortBox()
{
	SessionClass & session = SessionClass::Instance;
	// The first wait's box: the timeout 0 opens it before the reads. The
	// battlefield stopped, the box's DWL_USER at AbortDialogResult, shown,
	// sent 0x4A9; the captured mouse released and shown. 630 ticks are 10
	// seconds: even, so the box is repainted. The session's kept packets
	// freed, the votes cleared; the list says it waits. The peer's
	// FrameSync makes it ready: the box closed (the mouse captured again),
	// WOL's ping counts reset.
	Fresh();
	Unsorted::CurrentFrame = 0;
	Records[0].unknown_00 = -1;
	PeerScript = {Sync(0, 0x5555), {}};
	GlobalPacketType kept = Vote(1, 2);
	NetQueue::Keep_Packet(&kept);
	session.unknown_908[3] = 5;
	session.unknown_928[0] = 7;
	session.unknown_928[63] = 7;
	int result = Wait(1, 600, 0, 630);
	Check("box: ready", result == 0);
	Check("box: the steps", Log == V{"show 1", "message 0x4A9 1", "mouse release", "mouse show", "text 10 seconds",
		"post 15", "list -1 Waiting", "mouse capture", "destroy"});
	Check("box: its DWL_USER", UserPointer == reinterpret_cast<std::intptr_t>(&NetQueue::AbortDialogResult)
		&& NetQueue::AbortDialogResult == -1 && NetQueue::SecondsShown == 10);
	Check("box: closed", UI::FindDialog(0xEA) == nullptr && !Unsorted::TacticalActive && NetQueue::MouseWasCaptured);
	Check("box: the kept packets and the votes cleared", session.unknown_vector_8F0.Count == 0 && session.unknown_908[3] == 0
		&& session.unknown_928[0] == -1 && session.unknown_928[63] == -1);
	Check("box: the records kept for its paint", NetQueue::WaitTimings[0].unknown_00 == -1 && NetQueue::WaitTicks >= 0
		&& NetQueue::WaitTicks < 30);
	Check("box: the pings reset", WOL::PingsAsked == 0 && WOL::PingsAnswered == 0);

	// Between frames (a LAN game): the list says whom it waits for (the
	// least heard: bob) and the LAN's help. 6330 ticks: 105 seconds, odd:
	// no repaint. Nothing read: the player is behind, counted once; the
	// game's callback serves the global channel, which brings a vote from
	// house 1 to kick house 2: kept. Next time round the vote is shown
	// (the list has 51 lines: the first deleted, scrolled to line 49) and
	// house 2 has as many votes as the nodes less one: kicked (flag 1).
	// The peer's FrameSync then ends the wait.
	Fresh();
	Records[0].unknown_00 = 0;
	PeerScript = {{}, Sync(50, 0x5555), {}};
	GlobalScript = {Vote(1, 2)};
	ListLines = 51;
	time_t const before = std::time(nullptr);
	result = Wait(0, 600, 0, 6330);
	time_t const after = std::time(nullptr);
	Check("box between frames: ended well", result == 0);
	Check("box between frames: the steps", Log == V{"show 1", "message 0x4A9 1", "mouse release", "mouse show",
		"text 105 seconds", "list -1 Reconnecting to bob", "list -1 H2 H4", "list -1 H5", "list -1 H1",
		"list -1 me votes bob", "delete 0", "top 49", "mouse capture", "destroy"});
	Check("box between frames: the stall", session.MPStats[0].FrameSyncStalls == 1 && session.MPStats[0].CommandCoundStalls == 0);
	Check("box between frames: the vote", session.unknown_908[2] == 1 && session.unknown_928[16] == 1
		&& session.unknown_vector_8F0.Count == 0);
	Check("box between frames: the kick", NetQueue::LastKickTime >= static_cast<int>(before)
		&& NetQueue::LastKickTime <= static_cast<int>(after));

	// An Internet game's help lines; Abort pressed: the box closed at once,
	// the route on again; 8.
	Fresh();
	session.GameMode = 4;
	AbortPressed = true;
	Global->unknown_C8 = false;
	result = Wait(0, 600, 0, 6330);
	Check("Abort: 8", result == 8 && Log == V{"show 1", "message 0x4A9 1", "mouse release", "mouse show", "destroy",
		"mouse capture"} && Global->unknown_C8 && UI::FindDialog(0xEA) == nullptr && PeerReads == 0);
	Fresh();
	session.GameMode = 4;
	AbortPressed = true;
	NetQueue::unknown_B04878 = true;
	Check("Abort with unknown_B04878: 9", Wait(0, 600, 0, 6330) == 9);
	NetQueue::unknown_B04878 = false;

	// The Internet's lines (the box stays up; the player answers).
	Fresh();
	session.GameMode = 4;
	PeerScript = {Sync(50, 0x5555)};
	result = Wait(0, 600, 0, 6330);
	Check("Internet box: the lines", result == 0 && Log == V{"show 1", "message 0x4A9 1", "mouse release", "mouse show",
		"text 105 seconds", "list -1 Reconnecting to bob", "list -1 H3 H3B H3C", "list -1 H2 H2B", "list -1 H5",
		"list -1 H1", "mouse capture", "destroy"});
}

void TestModem()
{
	SessionClass & session = SessionClass::Instance;
	auto * const link = new ScriptedLink(4, 4, 700, 0x1234, 2, 3, 60, 0);
	link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.Connection = link;
	modem.Connected = 1;

	// The first wait over the null modem: a link packet (command 100) is
	// looked at and not taken; the other side's 0x66 (gone; house 2, a
	// computer house: nothing to destroy) counts as ready and stops the
	// reading: 0.
	Fresh();
	session.GameMode = 1;
	Bytes link100(0x20, 0);
	Put32(&link100[0], 100);
	Bytes gone(0x20, 0);
	Put32(&gone[0], 0x66);
	gone[0x1D] = 2;
	PeerScript = {link100, gone, Sync(0, 0x5555)};
	Check("modem: ready", Wait(1, 600, 900, 2400, &modem) == 0 && PeerReads == 2 && Records[0].unknown_00 == 0
		&& PeerScript.size() == 1);

	// A packet of this computer's house between frames (6): the link
	// asked to reconnect (Suspended during it), and it cannot: 7.
	Fresh();
	session.GameMode = 1;
	Bytes mine = Sync(50, 0x5555, 0, 0, 1);
	PeerScript = {mine};
	Check("modem: its own house, no reconnection: 7", Wait(0, 600, 900, 2400, &modem) == 7
		&& Log == V{"status dialog"} && !NullModemDialogs::Cancelled && ReconnectSuspended == 1 && session.Suspended == 0);

	// The abort countdown up between frames: the same question.
	Fresh();
	session.GameMode = 1;
	Check("modem: the countdown up, no reconnection: 7", Wait(0, 600, 900, 0, &modem) == 7 && Log == V{"status dialog"}
		&& PeerReads == 0);

	modem.Connected = 0;
	modem.Connection = nullptr;
	delete link;
}

void TestStillHere()
{
	SessionClass & session = SessionClass::Instance;
	// An Internet game over the route server: the FrameSync interval up,
	// the FrameSync goes to the multicast connection, then IM_STILL_HERE
	// to bob's node (not to the first node, nor to a node of the player's
	// house) at its port, and the callback; the route off, then on again.
	auto * const multicast = new ConnectionClass(2, 2, 700, 0x1234, 2, 3, 60, 0);
	multicast->Init();
	Fresh();
	session.GameMode = 4;
	Game::Network::UseRouteServer = true;
	IPXManagerClass::Instance.MulticastConnection = multicast;
	session.Ports[1] = 4321;
	PeerScript = {Sync(50, 0x5555)};
	int const result = Wait(0, 0, 900, 2400);
	Check("still here: the packets", result == 0 && multicast->NumSendNoAck == 1
		&& Log == V{"global 0x27 91 bytes ack 0 port 4321 from me"} && Global->unknown_C8);
	Check("still here: the packet's house", Global->LastSent.size() == 0x5B && Word32(&Global->LastSent[0x2F]) == 1);
	IPXManagerClass::Instance.MulticastConnection = nullptr;
	delete multicast;
}

void TestReceive()
{
	SessionClass & session = SessionClass::Instance;
	CDTimerClass roundTrip;
	roundTrip.StartTime = static_cast<int>(SystemTimer::GetTime()) - 5;
	unsigned char packet[0x200] = {};
	auto Take = [&](Bytes const & bytes, int id = 2) {
		std::memcpy(packet, bytes.data(), bytes.size());
		return NetQueue::Process_Receive_Packet(&IPXManagerClass::Instance, reinterpret_cast<char *>(packet), id,
			static_cast<int>(bytes.size()), Records, &roundTrip);
	};

	// A FrameSync: the frame less its byte +0x0D, ready from -1; the
	// commands announced; the round trip.
	Fresh();
	Records[0].unknown_00 = -1;
	int result = Take(Sync(60, 0x5555, 7, 2));
	Check("receive: ready", result == 1 && Records[0].unknown_00 == 58 && Records[0].unknown_04 == 7
		&& Records[0].RoundTrip >= 5 && Records[0].RoundTrip < 35 && Game::Network::PlayerFrames[0] == 0);
	result = Take(Sync(50, 0x5555, 3));
	Check("receive: an older frame", result == 0 && Records[0].unknown_00 == 58 && Records[0].unknown_04 == 7);
	Check("receive: another key", Take(Sync(70, 1)) == 2 && Records[0].unknown_00 == 70);
	// A sender without a connection: its record a scratch one.
	Check("receive: no connection", Take(Sync(80, 0x5555), 99) == 0 && Records[0].unknown_00 == 70
		&& Game::Network::PlayerFrames[0] == 0);

	// Whole events (protocol 0): IsExecuted cleared, counted.
	Fresh();
	session.CommProtocol = 0;
	Check("receive: whole events", Take(Whole(2, 60)) == 0 && EventClass::DoList.Count == 2 && Records[0].unknown_08 == 2
		&& EventClass::DoList.List[1][1] == 0);
	// Compressed (protocol 1): a FrameInfo packet's own event not counted.
	Fresh();
	Bytes info = Sync(60, 0);
	info[0] = static_cast<unsigned char>(EventType::FrameInfo);
	Check("receive: a FrameInfo packet", Take(info) == 0 && EventClass::DoList.Count == 1 && Records[0].unknown_08 == 0);
	EventClass::DoList.Count = 0x4000;
	Check("receive: DoList full", Take(info) == 3);

	// Over the route server: a MegaFrameInfo packet of two entries, house 2
	// (frame 70 less 2, newer: kept, its commands 9; the round trip) and
	// house 5 (no connection: passed over).
	Fresh();
	Game::Network::UseRouteServer = true;
	Records[0].unknown_00 = 50;
	Bytes mega(7 + 26, 0);
	mega[0] = static_cast<unsigned char>(EventType::MegaFrameInfo);
	mega[2] = 2;
	Put32(&mega[7], 70);
	Put16(&mega[7 + 8], 9);
	mega[7 + 0x0A] = 2;
	mega[7 + 0x0B] = 2;
	mega[20 + 0x0B] = 5;
	Check("route: MegaFrameInfo", Take(mega) == 0 && Records[0].unknown_00 == 68 && Records[0].unknown_04 == 9
		&& Records[0].RoundTrip >= 5);
	// PacketTiming: house 1 (the player's: the route response), house 2
	// (its response; it asks to be the fallback host: this computer is the
	// master, a FallbackHost event); the largest kept.
	Bytes timing(7 + 16, 0);
	timing[0] = static_cast<unsigned char>(EventType::PacketTiming);
	timing[2] = 2;
	timing[7] = 1;
	Put32(&timing[7 + 2], 77);
	timing[15] = 2;
	timing[16] = 1;
	Put32(&timing[15 + 2], 120);
	Check("route: PacketTiming", Take(timing) == 0 && Game::Network::RouteResponse == 77 && Records[0].Response == 120
		&& Game::Network::ConnectionRouteResponse[0] == 120 && session.unknown_308C == 120);
	Check("route: the fallback host", EventClass::OutList.Count == 1
		&& EventClass::OutList.List[0][0] == static_cast<unsigned char>(EventType::FallbackHost)
		&& EventClass::OutList.List[0][2] == 1);
}

void TestUnpack()
{
	// A FrameInfo header (house 2, frame 60), an Ally, a MegaMission run of
	// two (slot 3: run slot 3 + 2 x 8 = 19 saved) and the run replayed
	// (count 0) with another mission: six events, every one of house 2
	// and frame 60.
	Fresh();
	Bytes packet(74, 0);
	packet[0] = static_cast<unsigned char>(EventType::FrameInfo);
	packet[2] = 2;
	Put32(&packet[3], 60);
	Put32(&packet[7], 0x11223344);
	packet[14] = static_cast<unsigned char>(EventType::Ally);
	packet[15] = 9;
	packet[19] = static_cast<unsigned char>(EventType::MegaMission);
	packet[20] = 2;
	Put32(&packet[21], 0x01020304);
	packet[25] = 0x0A;
	packet[26] = 5;
	packet[27] = 3;
	Put32(&packet[44], 0x05060708);
	packet[48] = 0x0B;
	packet[49] = static_cast<unsigned char>(EventType::MegaMission);
	packet[50] = 0;
	packet[56] = 6;
	packet[57] = 3;
	int const added = NetQueue::Unpack_Packet(packet.data(), 74);
	EventQueue<0x4000> const & done = EventClass::DoList;
	Check("unpack: six events", added == 6 && done.Count == 6);
	bool same = true;
	for (int i = 0; i < 6 && i < done.Count; ++i) {
		same = same && done.List[i][2] == 2 && Word32(done.List[i] + 3) == 60;
	}
	Check("unpack: the header's house and frame", same);
	Check("unpack: FrameInfo and Ally", done.List[0][0] == static_cast<unsigned char>(EventType::FrameInfo)
		&& Word32(done.List[0] + 7) == 0x11223344 && done.List[1][0] == static_cast<unsigned char>(EventType::Ally)
		&& done.List[1][7] == 9);
	auto Order = [&](int i, std::uint32_t whom, unsigned char rtti, unsigned char mission) {
		return done.List[i][0] == static_cast<unsigned char>(EventType::MegaMission) && Word32(done.List[i] + 7) == whom
			&& done.List[i][0x0B] == rtti && done.List[i][0x0C] == mission;
	};
	Check("unpack: the run", Order(2, 0x01020304, 0x0A, 5) && Order(3, 0x05060708, 0x0B, 5));
	Check("unpack: the run replayed", Order(4, 0x01020304, 0x0A, 6) && Order(5, 0x05060708, 0x0B, 6));
	Check("unpack: the run saved", EventClass::MegaMissionTargetNum[19] == 2
		&& EventClass::MegaMissionTargets[19][0].ID == 0x01020304 && EventClass::MegaMissionTargets[19][1].RTTI == 0x0B);
	EventClass::MegaMissionTargetNum[19] = 0;

	Fresh();
	Check("unpack: short", NetQueue::Unpack_Packet(packet.data(), 13) == 0 && done.Count == 0);
	EventClass::DoList.Count = 0x4000;
	Check("unpack: DoList full", NetQueue::Unpack_Packet(packet.data(), 74) == -1);
	Clear_DoList();
}

void TestPlayerFrame()
{
	Fresh();
	Unsorted::CurrentFrame = 100;
	Records[0].unknown_00 = 70;
	Records[0].Response = 100;
	FPSCounter::CurrentFrameRate = 30;
	NetQueue::Update_Player_Frame(Records, 0);
	Check("player frame: a LAN game", Game::Network::PlayerFrames[0] == 0);

	// The Internet: half the connection's response (40 / 2) at 30 frames a
	// second is 10 frames: 100 - 10 - 70.
	SessionClass::Instance.GameMode = 4;
	Peer->Queue->AverageResponseTime = 40;
	NetQueue::Update_Player_Frame(Records, 0);
	Check("player frame: the Internet", Game::Network::PlayerFrames[0] == 20);

	// Through the route server: 100 / 2 less half of -60 / (30 / 5) = -10,
	// plus 40 / 2: 75; 75 x 30 / 60 = 37 frames: -7. Without a frame rate
	// the step is 0: 70, 35 frames: -5.
	Game::Network::UseRouteServer = true;
	Game::Network::RequestedFPS = 30;
	Game::Network::FrameSendRate = 5;
	Game::Network::RouteResponse = 40;
	NetQueue::Update_Player_Frame(Records, 0);
	Check("player frame: the route server", Game::Network::PlayerFrames[0] == -7);
	Game::Network::RequestedFPS = 0;
	NetQueue::Update_Player_Frame(Records, 0);
	Check("player frame: no frame rate", Game::Network::PlayerFrames[0] == -5);
	FPSCounter::CurrentFrameRate = 0;
}

void TestSerial()
{
	SessionClass & session = SessionClass::Instance;
	Fresh();
	unsigned char packet[0x40] = {};
	auto Serial = [&](std::uint32_t command, int first, unsigned char house = 0) {
		std::memset(packet, 0, sizeof packet);
		Put32(packet, command);
		packet[2] = house;
		packet[0x1D] = 2;
		return NetQueue::Process_Serial(reinterpret_cast<char *>(packet), first);
	};
	Check("serial: gone", Serial(0x66, 1) == 5 && Serial(0x66, 0) == 5 && Serial(0x69, 0) == 5 && Serial(0x6A, 0) == 5);
	Check("serial: 0x69 in the first wait, a link packet", Serial(0x69, 1) == 4);
	Check("serial: a taunt, off", Serial(0x78, 0) == 4);
	Check("serial: link packets", Serial(100, 0) == 4 && Serial(108, 0) == 4 && Serial(110, 0) == 4 && Serial(116, 0) == 4);
	Check("serial: 109 and 117 by their first byte", Serial(109, 0) == 4 && Serial(117, 0) == 4);
	Check("serial: another house's", Serial(0x19, 0, 2) == 0);
	Check("serial: this computer's", Serial(0x19, 0, 1) == 6);
	Check("serial: an empty first byte", Serial(0x100, 0, 1) == 4);
	session.MPlayerCount = 1;
	Check("serial: one player", Serial(0x19, 0, 1) == 4);
}

void TestVotes()
{
	SessionClass & session = SessionClass::Instance;
	Fresh();
	UI::OpenDialog(nullptr, 0xEA, nullptr, nullptr, false); // the top dialog, for the list
	Log.clear();
	ListLines = 3;
	NetQueue::Vote_Kick(0, 2);
	NetQueue::Vote_Kick(0, 2); // the same voter again: not counted
	NetQueue::Vote_Kick(1, 2);
	Check("votes: counted once a voter", session.unknown_908[2] == 2 && session.unknown_928[16] == 0
		&& session.unknown_928[17] == 1 && session.unknown_928[18] == -1);
	Check("votes: shown", Log == V{"list -1 me votes bob", "top 2", "list -1 me votes bob", "top 2"});
	// Outside the rows: the default build reads and writes past the vote
	// arrays (FIX VoteKickTargetBound), so this runs under the fixes only.
	if constexpr (Fixes::Enabled) {
		NetQueue::Vote_Kick(1, 8);
		Check("votes: a target outside the rows", session.unknown_908[2] == 2 && Log.size() == 4);
	}
	Log.clear();
	session.GameMode = 1;
	NetQueue::Vote_Kick(1, 3);
	Check("votes: not shown outside LAN and Internet", session.unknown_908[3] == 1 && Log.empty());
	UI::CloseDialog(&dialog, 0);

	// Kick_Player: slot 0 of two connections: the records, votes and voters
	// behind move down; recent kicks are under a minute apart.
	auto * const ann = new ScriptedPeer(4, 4, 700, 0x1234, nullptr, 0, u"ann", 0);
	ann->Init();
	Fresh();
	IPXManagerClass::Instance.Connection[1] = ann;
	IPXManagerClass::Instance.NumConnections = 2;
	Records[1].unknown_00 = 33;
	session.unknown_908[1] = 4;
	session.unknown_928[8] = 6;
	time_t const now = std::time(nullptr);
	NetQueue::Kick_Player(&IPXManagerClass::Instance, 0, Records, 1);
	Check("kick: moved down", Records[0].unknown_00 == 33 && Records[1].unknown_00 == 33 && session.unknown_908[0] == 4
		&& session.unknown_928[0] == 6 && NetQueue::LastKickTime >= static_cast<int>(now));
	// A slot with no connection: only the time noted.
	NetQueue::LastKickTime = 0;
	Records[0].unknown_00 = 1;
	NetQueue::Kick_Player(&IPXManagerClass::Instance, 5, Records, 1);
	Check("kick: no connection", NetQueue::LastKickTime >= static_cast<int>(now) && Records[0].unknown_00 == 1);

	// The Internet's last side: the game's end, the statistics; the
	// completion not seen for a kick under a minute after the last.
	Fresh();
	session.GameMode = 4;
	Houses[0]->Defeated = true;
	NetQueue::LastKickTime = static_cast<int>(std::time(nullptr)) - 10;
	NetQueue::Kick_Player(&IPXManagerClass::Instance, 0, Records, 1);
	Check("kick: the last side", Log == V{"statistics"} && Game::Network::AbnormalEnd && !session.SawCompletion);
	Check("kick: the results marked sent", Game::StatisticsSent);
	Fresh();
	session.GameMode = 4;
	Houses[0]->Defeated = true;
	NetQueue::Kick_Player(&IPXManagerClass::Instance, 0, Records, 1);
	Check("kick: the last side, not recent", Log == V{"statistics"} && session.SawCompletion);
	Fresh();
	session.GameMode = 4;
	Houses[0]->Defeated = true;
	Game::StatisticsSent = true;
	NetQueue::Kick_Player(&IPXManagerClass::Instance, 0, Records, 1);
	Check("kick: the statistics already sent", Log.empty() && !Game::Network::AbnormalEnd);

	// Can_Continue: a LAN game kicks the player heard from least (slot 1:
	// its record is not moved, the time noted); the modem's link asked
	// when connected; other modes go on.
	Fresh();
	IPXManagerClass::Instance.Connection[1] = ann;
	IPXManagerClass::Instance.NumConnections = 2;
	Records[0].unknown_00 = 40;
	Records[1].unknown_00 = 30;
	Check("continue: LAN", NetQueue::Can_Continue(&IPXManagerClass::Instance, Records) && NetQueue::LastKickTime != 0
		&& Records[0].unknown_00 == 40);
	IPXManagerClass::Instance.Connection[1] = nullptr;
	delete ann;
	Fresh();
	session.GameMode = 2;
	NullModemClass & modem = NullModemClass::Instance;
	Check("continue: modem, not connected", NetQueue::Can_Continue(&modem, Records) && Log.empty());
	modem.Connected = 1;
	Check("continue: modem, the link not back", !NetQueue::Can_Continue(&modem, Records)
		&& Log == V{"status dialog"} && !NullModemDialogs::Cancelled && ReconnectSuspended == 1 && session.Suspended == 0);
	modem.Connected = 0;
	session.GameMode = 5;
	Check("continue: skirmish", NetQueue::Can_Continue(&modem, Records));
}

void TestPortUnreachable()
{
	SessionClass & session = SessionClass::Instance;
	// Outside the Internet: nothing.
	Fresh();
	Global->unknown_C8 = false;
	NetQueue::Send_Port_Unreachable();
	Check("unreachable: a LAN game", Log.empty() && !Global->unknown_C8);

	// The Internet: to every route server record but this computer's
	// player's (named without regard to case): the packet (0x2F, the name
	// at +4) to its port; the callback until the channel has sent it (the
	// probe empties the queue); the route on again.
	OwnerTalkClass & talk = OwnerTalkClass::Instance;
	auto * const self = new OwnerTalkClass::ConnectionListStruct{};
	self->ID = 1;
	std::strcpy(self->Name, "ME");
	self->Port = 1111;
	auto * const other = new OwnerTalkClass::ConnectionListStruct{};
	other->ID = 2;
	std::strcpy(other->Name, "bob");
	other->Port = 2222;
	talk.Connections.AddItem(self);
	talk.Connections.AddItem(other);
	Fresh();
	session.GameMode = 4;
	int idle = 0;
	{
		CallBackProbe::Probe probe{[&idle]() {
			++idle;
			Global->Queue->Init();
		}};
		NetQueue::Send_Port_Unreachable();
	}
	Check("unreachable: the Internet", Log == V{"global 0x2F 47 bytes ack 1 port 2222 from me"} && idle == 1
		&& Global->unknown_C8 && Global->LastAddress != nullptr);
	talk.Reset();
}

void TestRemoveItem()
{
	GlobalPacketType a, b, c;
	DynamicVectorClass<GlobalPacketType *> list;
	list.AddItem(&a);
	list.AddItem(&b);
	list.AddItem(&c);
	Check("RemoveItem: the middle", list.RemoveItem(1) && list.Count == 2 && list.Items[0] == &a && list.Items[1] == &c);
	Check("RemoveItem: past the end", !list.RemoveItem(2) && list.Count == 2);
	// (A negative index passes the check and writes before the items, in
	// the executable too: not called.)
	Check("RemoveItem: the last", list.RemoveItem(1) && list.Count == 1 && list.Items[0] == &a);
}

void TestDialog()
{
	// OpenDialog: the dialog made from the template, on the stack with its
	// id, the top one; shown when asked. No template: none, the stack as it
	// was.
	Fresh();
	int const dialogs = Unsorted::WSDialogCount;
	void * const made = UI::OpenDialog(nullptr, 0xEA, nullptr, nullptr, true);
	Check("OpenDialog", made == &dialog && UI::FindDialog(0xEA) == &dialog && UI::GetTopDialog() == &dialog
		&& UI::GetTopDialogValue() == 0xEA && Unsorted::WSDialogCount == dialogs + 1 && Log == V{"show 1"});
	// RegisterWindow: the dialog is the one positioned; its controls
	// prepared (each child pass seen in order).
	Enums.clear();
	UI::RegisterWindow(made, 0xEA);
	Check("RegisterWindow: positioned", OwnerDraw::PositionedDialog == made);
	std::vector<std::pair<void *, std::intptr_t>> const expected = {
		{reinterpret_cast<void *>(&OwnerDraw::SetNeedsControlImage), 1},
		{reinterpret_cast<void *>(&OwnerDraw::ReplaceEditWithListboxProc), 1},
		{reinterpret_cast<void *>(&OwnerDraw::RegisterChildControlProc), 0},
		{reinterpret_cast<void *>(&OwnerDraw::SetNeedsControlImage), 0},
		{reinterpret_cast<void *>(&OwnerDraw::InitCompactDialogControlsProc), 0},
		{reinterpret_cast<void *>(&OwnerDraw::ClassifyLayoutBand), 0},
		{reinterpret_cast<void *>(&OwnerDraw::ResetControlDrawModeAndTimerProc), 0},
	};
	std::size_t matched = 0;
	for (auto const & call : Enums) {
		if (matched < expected.size() && call == expected[matched]) {
			++matched;
		}
	}
	Check("RegisterWindow: the child passes in order", matched == expected.size());
	UI::CloseDialog(made, 0);
	Check("CloseDialog", UI::FindDialog(0xEA) == nullptr && Unsorted::WSDialogCount == dialogs);
	MakeDialogs = false;
	Check("OpenDialog: no template", UI::OpenDialog(nullptr, 0xEA, nullptr, nullptr, true) == nullptr
		&& UI::FindDialog(0xEA) == nullptr && Unsorted::WSDialogCount == dialogs);
	MakeDialogs = true;
}

} // namespace

int main()
{
	// The waits call the input manager unchecked (0x87F770: FIX
	// NetQueueNoInputManager, ExitWaitNoInputManager), so the test lends one.
	static InputManagerClass input;
	InputManagerClass::Instance = &input;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = country;
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	std::memcpy(Nodes[0].Name, u"me", 3 * sizeof(WideChar));
	Nodes[0].HouseIndex = 1;
	std::memcpy(Nodes[1].Name, u"bob", 4 * sizeof(WideChar));
	Nodes[1].HouseIndex = 2;

	// The dialog frame on a stand-in hidden surface (as in
	// w19n_netevents_test).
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
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Install_Dialogs();
	Load_Texts();
	WWMouseClass::Instance = &mouse;

	Peer = new ScriptedPeer(4, 4, 700, 0x1234, nullptr, 2, u"bob", 0);
	Peer->Init();
	Global = new ScriptedGlobal(2, 2, 700, 0x1234, 0x4321);
	Global->Init();

	W19uResults::Scope results([] { Log.push_back("statistics"); });

	TestFirstWait();
	TestStalls();
	TestAbortBox();
	// The null modem's waits serve the link only under the fixes: the
	// default build calls the serial port object through null without one
	// (FIX NullModemServiceUnready).
	if constexpr (Fixes::Enabled) {
		TestModem();
	}
	TestStillHere();
	TestReceive();
	TestUnpack();
	TestPlayerFrame();
	TestSerial();
	TestVotes();
	TestPortUnreachable();
	TestRemoveItem();
	TestDialog();

	Fresh();
	Free_Kept();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.Connection[0] = nullptr;
	manager.NumConnections = 0;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	manager.GlobalChannel = nullptr;
	delete Peer;
	delete Global;
	NodeNameType::Array.Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	DSurface::Hidden = savedHidden;
	WWMouseClass::Instance = nullptr;
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	StringTable::IsLoaded = false;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = nullptr;
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 0;
	Game::SpecialDialog = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
