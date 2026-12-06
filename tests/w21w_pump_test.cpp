// The online pump and what it calls (wave 21w, WOL pass): the start-up
// initializers of the four lists (all zero before anything runs), the
// list's Remove (clamped index, the elements moved down, the block halved
// when a third full, at least 10, false when empty), the channel's extra
// information (sprintf of the build, the checks' exclusive or, the AI
// rows, the observer row's state and the scenario), the silent world
// domination state request (the registry's SKU, its low byte, the chat
// object's product number, the utility object's request) and the pump:
// at most 100 window messages, the quick match's time-outs (states 2 to 4,
// 5 and the rest), the team and locale queries (due rules, ten from the
// back, the cut at 9 characters, over 200 dropped), the world domination
// state every 30 seconds, the objects' pumps, the channel's extra
// information every 10 seconds, the users' pings and the start (with no
// users the network brought up again: NetShare::Init_Network, 0x52F3F0,
// converted in wave 21b, runs for real and is seen by its effects; it
// writes RA2MD.INI in this test's own directory w21w_pump.d). The online
// objects are the recorders of w21w_fakes.h, the chat output the stand-in
// list boxes of w20w_chatlist.h, the strings a table of w20w_strings.h.
// Expected values by hand from the disassembly.
// VERIFIES 0x77B9C0
// VERIFIES 0x77C8E0
// VERIFIES 0x77C350
// VERIFIES 0x77C580
// VERIFIES 0x7ACD60
// VERIFIES 0x77E7A0
// VERIFIES 0x786270
// VERIFIES 0x77F900
#include "w24m_g1_standins.h"
#include "game/buildinfo.h"
#include "game/initialvalues.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/com.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/lists.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

int Now()
{
	return static_cast<int>(std::time(nullptr));
}

// A stamp taken by the code under test: between `before` and now.
bool Stamped(int stamp, int before)
{
	return stamp >= before && stamp <= Now();
}

std::vector<std::string> Strings(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer());
	}
	return names;
}

void Fill(WOL::List<Wstring> & list, std::vector<char const *> const & names)
{
	list.Clear();
	for (char const * name : names) {
		list.Insert(Wstring(name), list.Count);
	}
}

char Dialog = 0;
W20wChat::Box Output;

void * Item(void * dialog, int id)
{
	return dialog == &Dialog && id == 0x53F ? &Output : nullptr;
}

std::vector<void *> Events;

bool Event(void * event)
{
	Events.push_back(event);
	return true;
}

int Peeks = 0;
int Waiting = 0;

int Peek(Platform::Message * message, void *, unsigned, unsigned, unsigned remove)
{
	++Peeks;
	if (Waiting == 0) {
		return 0;
	}
	if (remove == 1) {
		--Waiting;
	}
	message->Id = 0x400 + static_cast<unsigned>(Peeks);
	return 1;
}

void TestInitializers()
{
	Check("initializers: Users zero", WOL::Users.Count == 0 && WOL::Users.Capacity == 0 && WOL::Users.Items == nullptr);
	Check("initializers: Buddies zero",
		WOL::Buddies.Count == 0 && WOL::Buddies.Capacity == 0 && WOL::Buddies.Items == nullptr);
	Check("initializers: TeamQueries zero",
		WOL::TeamQueries.Count == 0 && WOL::TeamQueries.Capacity == 0 && WOL::TeamQueries.Items == nullptr);
	Check("initializers: LocaleQueries zero",
		WOL::LocaleQueries.Count == 0 && WOL::LocaleQueries.Capacity == 0 && WOL::LocaleQueries.Items == nullptr);
}

void TestRemove()
{
	WOL::List<Wstring> list;
	Check("remove: empty", !list.Remove(0) && list.Count == 0);
	Fill(list, {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l"});
	Check("remove: grown to 20", list.Count == 12 && list.Capacity == 20);
	Check("remove: negative is the first", list.Remove(-5) && list.Count == 11 && Strings(list).front() == "b");
	Check("remove: past the end is the last", list.Remove(100) && list.Count == 10 && Strings(list).back() == "k");
	Check("remove: middle", list.Remove(2)
		&& Strings(list) == std::vector<std::string>{"b", "c", "e", "f", "g", "h", "i", "j", "k"});
	list.Remove(0);
	list.Remove(0);
	Check("remove: 7 left, 21 > 20: the block stays", list.Count == 7 && list.Capacity == 20);
	list.Remove(0);
	Check("remove: 6 left, 18 <= 20: halved", list.Count == 6 && list.Capacity == 10
		&& Strings(list) == std::vector<std::string>{"f", "g", "h", "i", "j", "k"});
	list.Remove(5);
	list.Remove(4);
	list.Remove(3);
	Check("remove: 3 left, 9 <= 10 but at least 10: the block stays", list.Count == 3 && list.Capacity == 10
		&& Strings(list) == std::vector<std::string>{"f", "g", "h"});
	list.Remove(0);
	list.Remove(0);
	Check("remove: the last one", list.Remove(0) && list.Count == 0 && !list.Remove(0));
}

void TestExInfo()
{
	WOL::RulesCRC = 0x11;
	WOL::ArtCRC = 0x22;
	WOL::AICRC = 0x44;
	std::strcpy(SessionClass::Instance.ScenarioFilename, "map.mpr");
	char buffer[0x50];
	std::memset(buffer, 'x', sizeof(buffer));
	WOL::Build_ExInfo(buffer);
	// The row counters are converted (NetShare): their answers for this
	// session go into the expected text.
	char expected[0x50];
	std::snprintf(expected, sizeof(expected), "%d,119,%d,%d,%d,map.mpr", BuildInfo::Number_Value(),
		NetShare::CountAIRows(), NetShare::ObserverRowTaken() ? 1 : 0, NetShare::NoOpenObserverRow() ? 0 : 1);
	Check("exinfo: the text", std::strcmp(buffer, expected) == 0);
}

void TestWDTState()
{
	Platform::Registry_Clear();
	WOL::SKUByte = 0x55;
	Check("wdt: no objects", !WOL::Get_WDT_State_Silent() && WOL::SKUByte == 0);
	unsigned const sku = 0x2301ABCDu;
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\Yuri's Revenge", "SKU",
		Platform::RegistryDword, &sku, 4);
	std::strcpy(WOL::WDTHost, "wdt.example");
	WOL::WDTPort = 4005;
	{
		W21w::Chat chat;
		Check("wdt: chat only", !WOL::Get_WDT_State_Silent() && WOL::SKUByte == 0xCD
			&& chat.SKUs == std::vector<unsigned long>{0x2301ABCDul});
		W21w::NetUtil net;
		Check("wdt: asked", WOL::Get_WDT_State_Silent() && net.States.size() == 1 && net.States[0].Host == "wdt.example"
			&& net.States[0].Port == 4005 && net.States[0].Request == 3 && chat.SKUs.size() == 2);
	}
	Platform::Registry_Clear();
	{
		W21w::NetUtil net;
		Check("wdt: no key, product 0", WOL::Get_WDT_State_Silent() && WOL::SKUByte == 0 && net.States.size() == 1);
	}
}

// The pump with the game's own pumping (Game::CallBack) held.
void Pump()
{
	WOL::Pump();
}

void TestMessages()
{
	Platform::PeekWindowMessageHandler = &Peek;
	Platform_DispatchedMessages().clear();
	int const pumps = MessagePumpCount;
	Peeks = 0;
	Waiting = 2;
	Check("messages: answer false", !WOL::Pump());
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("messages: two dispatched, a third peek", Peeks == 3 && Platform_DispatchedMessages().size() == 2
		&& MessagePumpCount == pumps + 1);
#endif
	Platform_DispatchedMessages().clear();
	Peeks = 0;
	Waiting = 1000;
	Pump();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("messages: at most 100", Peeks == 100 && Platform_DispatchedMessages().size() == 100 && Waiting == 900);
#endif
	Platform_DispatchedMessages().clear();
	Platform::PeekWindowMessageHandler = nullptr;
	Waiting = 0;
}

void TestMatch()
{
	SessionClass & session = SessionClass::Instance;
	session.unknown_0C = 1;
	WOL::Events[WOL::EventError] = &Dialog;
	Platform::SetEventHandler = &Event;

	WOL::MatchState = 3;
	WOL::MatchTimeout = 5;
	WOL::MatchStateTime = Now() - 100;
	WOL::MatchResult = 7;
	int before = Now();
	Pump();
	Check("match: state 3 timed out", WOL::MatchResult == 2 && WOL::MatchState == 0 && WOL::MatchTimeout == -1
		&& Stamped(WOL::MatchStateTime, before) && Events == std::vector<void *>{&Dialog});

	Events.clear();
	WOL::MatchState = 5;
	WOL::MatchTimeout = 5;
	WOL::MatchStateTime = Now() - 100;
	WOL::MatchResult = 7;
	before = Now();
	Pump();
	Check("match: state 5 waits again", WOL::MatchResult == 0 && WOL::MatchState == 5 && WOL::MatchTimeout == 0xB4
		&& Stamped(WOL::MatchStateTime, before) && Events.empty());

	Output.Items.clear();
	WOL::MatchState = 9;
	WOL::MatchTimeout = 5;
	WOL::MatchStateTime = Now() - 100;
	WOL::MatchResult = 7;
	before = Now();
	Pump();
	Check("match: state 9 told", WOL::MatchResult == 0 && WOL::MatchState == 2 && WOL::MatchTimeout == 0x1E
		&& Stamped(WOL::MatchStateTime, before) && Events.size() == 1 && Output.Items.size() == 1
		&& Output.Items[0].Text == u"match timed out" && Output.Items[0].Color == 0x20C0FF);

	Events.clear();
	Output.Items.clear();
	for (int state : {0, 1, 0xB}) {
		WOL::MatchState = state;
		WOL::MatchTimeout = 5;
		WOL::MatchStateTime = Now() - 100;
		WOL::MatchResult = 7;
		Pump();
		Check("match: idle states stay", WOL::MatchState == state && WOL::MatchResult == 7 && Events.empty());
	}
	WOL::MatchState = 3;
	WOL::MatchTimeout = -1;
	Pump();
	Check("match: no time-out", WOL::MatchState == 3 && WOL::MatchResult == 7);
	WOL::MatchTimeout = 1000;
	Pump();
	Check("match: not yet", WOL::MatchState == 3 && WOL::MatchResult == 7);
	WOL::MatchTimeout = 5;
	WOL::MatchStateTime = Now() + 1000;
	Pump();
	Check("match: a stamp ahead is long ago (unsigned)", WOL::MatchState == 0 && WOL::MatchResult == 2);
	WOL::MatchState = 3;
	WOL::MatchStateTime = Now() - 100;
	session.unknown_0C = 0;
	Pump();
	Check("match: not a quick match", WOL::MatchState == 3);
	Events.clear();
	Platform::SetEventHandler = nullptr;
	WOL::Events[WOL::EventError] = nullptr;
	WOL::MatchState = 0;
	WOL::MatchTimeout = 0;
}

void TestQueries()
{
	W21w::Chat chat;
	Fill(WOL::TeamQueries, {"n00", "n01", "n02", "n03", "n04", "n05", "n06", "n07", "n08", "n09", "n10",
		"longername12"});
	WOL::LastTeamQueryTime = 0;
	int before = Now();
	Pump();
	Check("teams: ten from the back, cut at 9", chat.TeamAsks.size() == 1
		&& chat.TeamAsks[0] == std::vector<std::string>{"longernam", "n10", "n09", "n08", "n07", "n06", "n05",
			"n04", "n03", "n02"});
	Check("teams: two left, stamped", Strings(WOL::TeamQueries) == std::vector<std::string>{"n00", "n01"}
		&& Stamped(WOL::LastTeamQueryTime, before));
	Pump();
	Check("teams: not due again", chat.TeamAsks.size() == 1 && WOL::TeamQueries.Count == 2);

	Fill(WOL::TeamQueries, {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j"});
	WOL::LastTeamQueryTime = Now() - 5;
	Pump();
	Check("teams: ten, 5 seconds: not due", chat.TeamAsks.size() == 1 && WOL::TeamQueries.Count == 10);
	WOL::TeamQueries.Insert(Wstring("k"), 10);
	Pump();
	Check("teams: eleven, 5 seconds: due", chat.TeamAsks.size() == 2 && chat.TeamAsks[1].size() == 10
		&& chat.TeamAsks[1].front() == "k" && Strings(WOL::TeamQueries) == std::vector<std::string>{"a"});

	std::vector<std::string> many;
	for (int i = 0; i < 201; ++i) {
		many.push_back("u" + std::to_string(i));
	}
	WOL::TeamQueries.Clear();
	for (std::string const & name : many) {
		WOL::TeamQueries.Insert(Wstring(name.c_str()), WOL::TeamQueries.Count);
	}
	WOL::LastTeamQueryTime = Now();
	Pump();
	Check("teams: over 200 dropped", WOL::TeamQueries.Count == 0 && chat.TeamAsks.size() == 2);
	WOL::TeamQueries.Insert(Wstring("x"), 0);
	WOL::LastTeamQueryTime = Now() - 100;
	before = Now();
	Pump();
	Check("teams: one, long ago", chat.TeamAsks.size() == 3 && chat.TeamAsks[2] == std::vector<std::string>{"x"}
		&& WOL::TeamQueries.Count == 0 && Stamped(WOL::LastTeamQueryTime, before));

	Fill(WOL::LocaleQueries, {"a", "b", "c"});
	WOL::LastLocaleQueryTime = 0;
	before = Now();
	Pump();
	Check("locales: all three", chat.LocaleAsks.size() == 1
		&& chat.LocaleAsks[0] == std::vector<std::string>{"c", "b", "a"} && WOL::LocaleQueries.Count == 0
		&& Stamped(WOL::LastLocaleQueryTime, before));
	Pump();
	Check("locales: nothing waiting", chat.LocaleAsks.size() == 1);
}

void TestQueriesWithoutChat()
{
	Fill(WOL::LocaleQueries, {"a", "b"});
	WOL::LastLocaleQueryTime = 0;
	int const before = Now();
	Pump();
	Check("locales: no chat, taken anyway", WOL::LocaleQueries.Count == 0 && Stamped(WOL::LastLocaleQueryTime, before));
}

void TestWDT()
{
	SessionClass & session = SessionClass::Instance;
	W21w::NetUtil net;
	session.GameMode = 4;
	session.unknown_0C = 3;
	WOL::MatchTimeout = -1;
	WOL::NextWDTStateTime = 0;
	int const before = Now();
	Pump();
	Check("wdt: asked", net.States.size() == 1 && WOL::NextWDTStateTime >= before + 30
		&& WOL::NextWDTStateTime <= Now() + 30);
	Pump();
	Check("wdt: not again within 30 seconds", net.States.size() == 1);
	session.unknown_0C = 0;
	WOL::NextWDTStateTime = 0;
	Pump();
	Check("wdt: not a world domination match", net.States.size() == 1);
	session.GameMode = 0;
}

void TestObjectPumps()
{
	W21w::Chat chat;
	W21w::NetUtil net;
	W21w::Download download;
	Pump();
	Check("pumps: all three", chat.Pumps == 1 && net.Pumps == 1 && download.Pumps == 1);
	WOL::ChatHeld = 1;
	Pump();
	Check("pumps: chat held", chat.Pumps == 1 && net.Pumps == 2 && download.Pumps == 2);
	WOL::ChatHeld = 0;
}

void TestExInfoSent()
{
	W21w::Chat chat;
	WOL::Channel.type = 0x29;
	WOL::Channel.name[0] = 0; // the options are not sent (Send_Game_Options)
	WOL::HostingGame = 1;
	WOL::LastExInfoTime = 0;
	WOL::RulesCRC = 1;
	WOL::ArtCRC = 2;
	WOL::AICRC = 4;
	std::strcpy(SessionClass::Instance.ScenarioFilename, "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGH.map");
	int const before = Now();
	WOL::LastPingTime = Now(); // no pings
	Pump();
	char full[0x50];
	WOL::Build_ExInfo(full);
	full[0x28] = 0;
	Check("exinfo: sent, cut at 40", chat.ExInfos.size() == 1 && chat.ExInfos[0] == full
		&& chat.ExInfos[0].size() == 40 && Stamped(WOL::LastExInfoTime, before));
	Pump();
	Check("exinfo: not again within 10 seconds", chat.ExInfos.size() == 1);
	WOL::LastExInfoTime = 0;
	WOL::HostingGame = 0;
	Pump();
	Check("exinfo: not the host", chat.ExInfos.size() == 1);
	WOL::Channel = WOL::TChannel{};
	SessionClass::Instance.ScenarioFilename[0] = 0;
}

void TestPings()
{
	W21w::Chat chat;
	W21w::NetUtil net;
	InitialValues::g_b73e40 = "Me";
	WOL::Users.Clear();
	WOL::Users.Insert(W21w::User("me", 0, 0, 0x0100007Fu), 0);
	WOL::Users.Insert(W21w::User("Other", 0, 0, 0x0201A8C0u), 1);
	WOL::Users.Insert(W21w::User("NoIp"), 2);
	WOL::Channel.type = 0x29;
	WOL::LastPingTime = 0;
	int const before = Now();
	Pump();
	Check("pings: the others with an address", net.Pings == std::vector<std::string>{"192.168.1.2/1000"}
		&& Stamped(WOL::LastPingTime, before));
	Pump();
	Check("pings: not again within 10 seconds", net.Pings.size() == 1);
	WOL::LastPingTime = 0;
	SessionClass::Instance.unknown_0C = 2;
	WOL::MatchTimeout = -1;
	Pump();
	Check("pings: none in a quick match, stamped", net.Pings.size() == 1 && WOL::LastPingTime != 0);
	SessionClass::Instance.unknown_0C = 0;
	WOL::LastPingTime = 0;
	WOL::GamePhase = 1;
	WOL::StartingGame = true;
	Pump();
	Check("pings: phase 1", net.Pings.size() == 2);
	WOL::LastPingTime = 0;
	WOL::GamePhase = 2;
	Pump();
	Check("pings: none while starting", net.Pings.size() == 2 && WOL::LastPingTime == 0);
	WOL::GamePhase = 0;
	WOL::StartingGame = false;
	WOL::Users.Clear();
	WOL::Channel = WOL::TChannel{};
	InitialValues::g_b73e40 = Wstring();
}

// The network brought up again (NetShare::Init_Network, wave 21b): the
// session in the lobby, a UDP interface made, the IPX manager's timing
// (every 30 ticks, a 600-tick time-out). The interface is deleted and the
// marks cleared after the look.
bool Networked()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	bool const ok = session.InLobby && dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance) != nullptr
		&& ipx.RetryDelta == 0x1E && ipx.Timeout == 600;
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	session.InLobby = false;
	ipx.RetryDelta = 0;
	ipx.Timeout = 0;
	return ok;
}

void TestStart()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	session.InLobby = false;
	ipx.RetryDelta = 0;
	ipx.Timeout = 0;
	WOL::Users.Clear();
	WOL::GamePhase = 2;
	WOL::StartRequested = true;
	WOL::StartingGame = true;
	Pump();
	Check("start: already starting", !session.InLobby && WinsockInterfaceClass::Instance == nullptr
		&& WOL::StartRequested);
	WOL::StartingGame = false;
	WOL::GameStartSent = true;
	Pump();
	Check("start: no users: back to phase 0", WOL::GamePhase == 0 && !WOL::StartRequested
		&& !WOL::StartingGame && !WOL::GameStartSent);
	Check("start: no users: the network brought up again", Networked());
	WOL::StartRequested = true;
	Pump();
	Check("start: phase 0: not asked", !session.InLobby && WinsockInterfaceClass::Instance == nullptr);
	WOL::StartRequested = false;
}

} // namespace

int main()
{
	TestInitializers();
	// Init_Network writes RA2MD.INI where the test runs: a directory of its own.
	mkdir("w21w_pump.d", 0755);
	if (chdir("w21w_pump.d") != 0) {
		std::printf("FAIL cannot enter w21w_pump.d\n");
		return 1;
	}
	W20wStrings::Scope strings({{"WOL:MatchTimeout", u"match timed out"}});
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	WOL::PumpHeld = true; // Game::CallBack does not pump the objects
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		UI::TopDialog = &Dialog;
		TestRemove();
		TestExInfo();
		TestWDTState();
		TestMessages();
		TestMatch();
		TestQueries();
		TestQueriesWithoutChat();
		TestWDT();
		TestObjectPumps();
		TestExInfoSent();
		TestPings();
		TestStart();
	}
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w21w_pump.d\n");
		return 1;
	}
	WOL::PumpHeld = false;
	Platform::DialogItemHandler = savedItems;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
