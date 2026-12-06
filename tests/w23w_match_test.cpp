// The quick match request and the match pings (wave 23w, WOL pass, fork
// A): the start-up initializers of the pending ping list and the held
// profile (empty before anything runs), the address of the tour's current
// campaign, the match pings (nothing while GamePhase is not 0; the oldest
// queued name looked for in Users without regard to case, dropped when
// missing or of address 0, else pinged at 1,000 ms and moved to the
// pending list; at most ten pending; a refused request, or a negative
// handle, ends the loop; no net-util object refuses, a deliberate guard)
// and the match request (the string 0xB76AC4 released, the dialog of
// value 0x11F closed, GamePhase 0, the network set up: NetShare::
// Init_Network, 0x52F3F0, converted in wave 21b, runs for real and writes
// RA2MD.INI in this test's own directory w23w_match.d; fewer than two
// users or no flagged one: false with result 1; the request text, its
// country, colour, resolution switch, locale, rating, screen width,
// broadcast address, firewall behaviour and port, the tour's part and its
// country clamps; the profile from wolinfoMD.ini or the held one by bit 1
// of the Westwood Online options; the message to the last flagged user,
// whose copy has no next; the chat output line; state 4 for 180 seconds
// and the pings asked). The machine's rating (Game::Machine_Rating
// 0x5355D0, converted by the wave 23a foundation) answers the rating it
// kept in Game::MachineRating (0x825C8C), set to 7 first. The online objects are the recorders of
// w21w_fakes.h, the chat output a stand-in list box of w20w_chatlist.h,
// the strings a table of w20w_strings.h. Expected values by hand from the
// disassembly.
// VERIFIES 0x77CEB0
// VERIFIES 0x77D120
// VERIFIES 0x7B0370
// VERIFIES 0x7A1060
// VERIFIES 0x7A0690
#include "game/gameoptionsclass.h"
#include "game/init.h"
#include "game/initialvalues.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w24m_g1_standins.h" // a glyphless game font (FIX ChatTextFontNull)
#include "winsock/firewallhelperclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/pings.h"
#include "wol/wdt.h"

#include <cstdio>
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

bool Stamped(int stamp, int before)
{
	return stamp >= before && stamp <= Now();
}

std::vector<std::string> Strings(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		char const * const text = list.Items[i].PeekBuffer();
		names.emplace_back(text != nullptr ? text : "");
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

void Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

// The chat object, recording the private messages too.
struct Chat : W21w::Chat
{
	struct Message
	{
		std::string Name;
		bool NextNull;
		std::string Text;
	};
	std::vector<Message> Messages;
	long OPENYR_SYSTEM_CALL RequestPrivateMessage(WOL::TUser * user, char * text) override
	{
		Messages.push_back(Message{user->name, user->next == nullptr, text});
		return 0;
	}
};

// A utility object refusing each ping (E_FAIL), or accepting it with a
// negative handle.
struct RefusingNetUtil : W21w::NetUtil
{
	bool NegativeHandle = false;
	long OPENYR_SYSTEM_CALL RequestPing(char const * host, int timeout, int * handle) override
	{
		Pings.push_back(std::string(host) + "/" + std::to_string(timeout));
		if (NegativeHandle) {
			*handle = -1;
			return 0;
		}
		return static_cast<long>(0x80004005u);
	}
};

char Lobby = 0;
char MatchWait = 0;
W20wChat::Box Output;

void * Item(void * dialog, int id)
{
	return dialog == &Lobby && id == 0x53F ? &Output : nullptr;
}

// The lobby with the match wait dialog (value 0x11F) above it.
void Push_Dialogs()
{
	UI::DialogStack[0] = UI::DialogStackEntry{&Lobby, 0x55};
	UI::DialogStack[1] = UI::DialogStackEntry{&MatchWait, 0x11F};
	UI::DialogCount = 2;
	UI::TopDialog = &MatchWait;
	UI::TopDialogValue = 0x11F;
	UI::DialogResult = 9;
}

void Set_Options(unsigned value)
{
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &value, 4);
}

PlayerProfile & Held()
{
	return *static_cast<PlayerProfile *>(WOL::HeldProfile.Pointer);
}

void Write_File(char const * name, char const * text)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

void TestInitializers()
{
	Check("initializer 0x77CEB0: the pending list empty", WOL::PendingPings.Count == 0
		&& WOL::PendingPings.Capacity == 0 && WOL::PendingPings.Items == nullptr && WOL::PendingPingsAnswered == 0);
	Check("initializer 0x77D120: no held profile", WOL::HeldProfile.Pointer == nullptr);
}

void TestCurrentCampaign()
{
	Check("Current_Campaign: the address of CurrentCampaign",
		WOL::Current_Campaign() == &WOL::CurrentCampaign);
}

void TestPings()
{
	Users({W21w::User("Alice", 0, 0, 0x0100007F), W21w::User("bob"), W21w::User("Carol", 0, 0, 0x04030201)});

	// Not while GamePhase is not 0.
	{
		W21w::NetUtil net;
		WOL::GamePhase = 1;
		Fill(WOL::PingQueue, {"alice"});
		WOL::PendingPings.Clear();
		WOL::Request_Match_Pings();
		Check("pings: phase 1: nothing", net.Pings.empty() && Strings(WOL::PingQueue) == std::vector<std::string>{"alice"}
			&& WOL::PendingPings.Count == 0);
		WOL::GamePhase = 0;
	}

	// The missing and the address 0 dropped, the others pinged and moved.
	{
		W21w::NetUtil net;
		Fill(WOL::PingQueue, {"ghost", "alice", "BOB", "carol"});
		WOL::PendingPings.Clear();
		WOL::Request_Match_Pings();
		Check("pings: the queue's names pinged by their users' addresses",
			net.Pings == std::vector<std::string>{"127.0.0.1/1000", "1.2.3.4/1000"});
		Check("pings: the queue's spelling pending, the missing and address 0 dropped",
			Strings(WOL::PendingPings) == std::vector<std::string>{"alice", "carol"} && WOL::PingQueue.Count == 0);
	}

	// At most ten pending.
	{
		W21w::NetUtil net;
		Fill(WOL::PendingPings, {"p0", "p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8"});
		Fill(WOL::PingQueue, {"carol", "alice", "carol"});
		WOL::Request_Match_Pings();
		Check("pings: ten pending at most", net.Pings == std::vector<std::string>{"1.2.3.4/1000"}
			&& WOL::PendingPings.Count == 10 && Strings(WOL::PendingPings)[9] == "carol"
			&& Strings(WOL::PingQueue) == std::vector<std::string>{"alice", "carol"});
		Fill(WOL::PendingPings, {"p0", "p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8", "p9"});
		Fill(WOL::PingQueue, {"ghost", "alice"});
		WOL::Request_Match_Pings();
		Check("pings: ten pending: nothing, not even the missing dropped", net.Pings.size() == 1
			&& Strings(WOL::PingQueue) == std::vector<std::string>{"ghost", "alice"});
	}

	// A refused request ends the loop, the name kept.
	{
		RefusingNetUtil net;
		Fill(WOL::PingQueue, {"ghost", "alice", "carol"});
		WOL::PendingPings.Clear();
		WOL::Request_Match_Pings();
		Check("pings: refused: the loop ends, the name kept", net.Pings == std::vector<std::string>{"127.0.0.1/1000"}
			&& Strings(WOL::PingQueue) == std::vector<std::string>{"alice", "carol"} && WOL::PendingPings.Count == 0);
		net.NegativeHandle = true;
		WOL::Request_Match_Pings();
		Check("pings: a negative handle: refused", net.Pings.size() == 2
			&& Strings(WOL::PingQueue) == std::vector<std::string>{"alice", "carol"} && WOL::PendingPings.Count == 0);
	}

	// FIX WOLMatchPingsNullNetUtil: no utility object refuses.
	if constexpr (Fixes::Enabled) {
		WOL::INetUtil * const saved = WOL::NetUtil;
		WOL::NetUtil = nullptr;
		Fill(WOL::PingQueue, {"alice"});
		WOL::Request_Match_Pings();
		Check("pings: no utility object: refused (FIX WOLMatchPingsNullNetUtil)",
			Strings(WOL::PingQueue) == std::vector<std::string>{"alice"} && WOL::PendingPings.Count == 0);
		WOL::NetUtil = saved;
	}
	WOL::PingQueue.Clear();
	WOL::PendingPings.Clear();
}

// The session and options the request reads, and the stale lists it
// empties.
void Prepare()
{
	SessionClass & session = SessionClass::Instance;
	session.unknown_0C = 0;
	session.unknown_08 = 9;
	session.unknown_2FF0 = 1250;
	session.unknown_2FF4 = 1300; // Init_Network makes it the port: PRT=1300
	unsigned char const network[4] = {1, 2, 3, 4};
	unsigned char const node[6] = {10, 0, 0, 7, 0x55, 0x66};
	session.unknown_2988.Set(network, node, 0);
	GameOptionsClass::Instance.ScreenWidth = 1024;
	FirewallHelperClass::Instance.Behavior = 0x12345;
	InitialValues::g_b73e40 = "Me";
	InitialValues::g_b76ac4 = "pending text";
	WOL::GamePhase = 2;
	Fill(WOL::PingQueue, {"stale"});
	Fill(WOL::PendingPings, {"old"});
	WOL::PendingPingsAnswered = 4;
	WOL::MatchResult = 5;
	WOL::MatchState = 5;
	WOL::MatchTimeout = 5;
	WOL::MatchStateTime = 0;
	Output.Items.clear();
	Push_Dialogs();
}

// The common closing: the released string, the closed dialog, phase 0.
bool Closed()
{
	return InitialValues::g_b76ac4.Buffer == nullptr && UI::DialogCount == 1 && UI::TopDialog == &Lobby
		&& UI::DialogResult == 0 && WOL::GamePhase == 0;
}

char const Tail[] = ", RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300";

void TestMatchRefused()
{
	Chat chat;
	W21w::NetUtil net;

	// Fewer than two users.
	Users({W21w::User("Me")});
	Prepare();
	int const before = Now();
	bool result = WOL::Request_Match();
	Check("match: one user: false, result 1, state 0, no timeout", !result && WOL::MatchResult == 1
		&& WOL::MatchState == 0 && WOL::MatchTimeout == -1 && Stamped(WOL::MatchStateTime, before));
	Check("match: one user: the string released, 0x11F closed, phase 0", Closed());
	Check("match: one user: the network set up first (the forced port)", SessionClass::Instance.unknown_2FF0 == 1300);
	Check("match: one user: the lists kept, nothing sent", Strings(WOL::PingQueue) == std::vector<std::string>{"stale"}
		&& Strings(WOL::PendingPings) == std::vector<std::string>{"old"} && WOL::PendingPingsAnswered == 4
		&& chat.Messages.empty() && Output.Items.empty() && net.Pings.empty());

	// No flagged user.
	Users({W21w::User("Me", 0, 0, 0x0200007F), W21w::User("alice", 0, 0, 0x0100007F)});
	Prepare();
	result = WOL::Request_Match();
	Check("match: no flagged user: false, result 1, state 0, no timeout", !result && WOL::MatchResult == 1
		&& WOL::MatchState == 0 && WOL::MatchTimeout == -1 && Stamped(WOL::MatchStateTime, before) && Closed());
	Check("match: no flagged user: the lists emptied, the others queued, none pinged",
		Strings(WOL::PingQueue) == std::vector<std::string>{"alice"} && WOL::PendingPings.Count == 0
			&& WOL::PendingPingsAnswered == 0 && chat.Messages.empty() && Output.Items.empty() && net.Pings.empty());
}

void TestMatchSent()
{
	Chat chat;
	W21w::NetUtil net;
	Set_Options(2); // bit 1: the held profile
	Held().Country = 3;
	Held().Color = 5;
	Held().MatchByRes = true;
	Users({W21w::User("Me", 0, 0, 0x0200007F), W21w::User("OldOp", 1, 0, 0x09090909),
		W21w::User("alice", 0, 0, 0x0100007F), W21w::User("MatchBot", 1, 0, 0x0A0A0A0A)});
	WOL::Users.Items[3].next = &WOL::Users.Items[0];
	Prepare();
	int const before = Now();
	bool const result = WOL::Request_Match();
	Check("match: true, result 0, state 4, 180 seconds", result && WOL::MatchResult == 0 && WOL::MatchState == 4
		&& WOL::MatchTimeout == 180 && Stamped(WOL::MatchStateTime, before) && Closed());
	Check("match: one message to the last flagged user, its copy without next", chat.Messages.size() == 1
		&& chat.Messages[0].Name == "MatchBot" && chat.Messages[0].NextNull
		&& WOL::Users.Items[3].next == &WOL::Users.Items[0]);
	Check("match: the request text",
		chat.Messages.size() == 1 && chat.Messages[0].Text == std::string("Match COU=3, COL=5, MBR=1, LOC=12") + Tail);
	Check("match: the chat output line under the closed dialog", Output.Items.size() == 1
		&& Output.Items[0].Text == u"requesting match" && Output.Items[0].Color == 0xFF8080);
	Check("match: the stale lists emptied, the other user pinged and pending",
		net.Pings == std::vector<std::string>{"127.0.0.1/1000"} && WOL::PingQueue.Count == 0
			&& Strings(WOL::PendingPings) == std::vector<std::string>{"alice"} && WOL::PendingPingsAnswered == 0);

	// No resolution matching, the screen width and the behaviour's low word.
	Held().MatchByRes = false;
	Held().Country = -2;
	Prepare();
	GameOptionsClass::Instance.ScreenWidth = 800;
	FirewallHelperClass::Instance.Behavior = 0xFFFF0003;
	chat.Messages.clear();
	WOL::Request_Match();
	Check("match: MBR=0, a negative country, RES and NAT", chat.Messages.size() == 1
		&& chat.Messages[0].Text
			== "Match COU=-2, COL=5, MBR=0, LOC=12, RAT=7, RES=800, ADR=117440522, NAT=3, PRT=1300");

	// The profile from wolinfoMD.ini (bit 1 clear), no locale entry: no LOC.
	Held().Country = 3;
	Held().MatchByRes = true;
	int removed = 0;
	WOL::Locales.Remove(Wstring("me"), &removed);
	WOL::Locales.Insert(Wstring("Me"), 6); // not the lower-case key
	Write_File("wolinfoMD.ini", "[me]\nCountry=2\nColor=4\nMatchByRes=no\n");
	Set_Options(0);
	Prepare();
	chat.Messages.clear();
	WOL::Request_Match();
	Check("match: the file's profile, no LOC without the lower-case nick's entry", chat.Messages.size() == 1
		&& chat.Messages[0].Text == std::string("Match COU=2, COL=4, MBR=0") + Tail);
	WOL::Locales.Remove(Wstring("Me"), &removed);
	WOL::Locales.Insert(Wstring("me"), 12);
	Set_Options(2);

	// FIX WOLRequestMatchNullChat: no chat object sends nothing, the rest
	// as before.
	if constexpr (Fixes::Enabled) {
		WOL::IChat * const saved = WOL::Chat;
		WOL::Chat = nullptr;
		Prepare();
		Check("match: no chat object: true, state 4 (FIX WOLRequestMatchNullChat)", WOL::Request_Match()
			&& WOL::MatchState == 4 && WOL::MatchTimeout == 180 && Output.Items.size() == 1);
		WOL::Chat = saved;
	}
}

void TestMatchTour()
{
	Chat chat;
	W21w::NetUtil net;
	Set_Options(2);
	Held().Color = 5;
	Held().MatchByRes = true;
	Users({W21w::User("Me"), W21w::User("MatchBot", 1)});

	struct Case
	{
		char const * What;
		bool Campaign;
		int State;
		int Country;
		char const * Text; // null: refused
	};
	Case const cases[] = {
		{"tour: no campaign: WDS=0, the country as it is", false, 0, 7,
			"MatchWDT COU=7, COL=5, MBR=1, LOC=12, RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300, WDS=0, WDT=9"},
		{"tour: state 2: WDS=0, above 4 is -1", true, 2, 7,
			"MatchWDT COU=-1, COL=5, MBR=1, LOC=12, RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300, WDS=0, WDT=9"},
		{"tour: state 2: a negative country as it is", true, 2, -2,
			"MatchWDT COU=-2, COL=5, MBR=1, LOC=12, RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300, WDS=0, WDT=9"},
		{"tour: state 3: WDS=1, negative is -1", true, 3, -2,
			"MatchWDT COU=-1, COL=5, MBR=1, LOC=12, RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300, WDS=1, WDT=9"},
		{"tour: state 3: above 4 is -1", true, 3, 5,
			"MatchWDT COU=-1, COL=5, MBR=1, LOC=12, RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300, WDS=1, WDT=9"},
		{"tour: state 3: 4 as it is", true, 3, 4,
			"MatchWDT COU=4, COL=5, MBR=1, LOC=12, RAT=7, RES=1024, ADR=117440522, NAT=9029, PRT=1300, WDS=1, WDT=9"},
		{"tour: state 1: refused", true, 1, 3, nullptr},
	};
	auto * const campaign = new WorldDominationTour::Campaign;
	for (Case const & test : cases) {
		WOL::CurrentCampaign.Assign(test.Campaign ? campaign : nullptr);
		WOL::Set_Campaign_State(campaign, test.State);
		Held().Country = test.Country;
		Prepare();
		SessionClass::Instance.unknown_0C = 3;
		chat.Messages.clear();
		int const before = Now();
		bool const result = WOL::Request_Match();
		if (test.Text != nullptr) {
			Check(test.What, result && chat.Messages.size() == 1 && chat.Messages[0].Text == test.Text
				&& WOL::MatchState == 4 && Output.Items.size() == 1);
		} else {
			Check(test.What, !result && chat.Messages.empty() && Output.Items.empty() && WOL::MatchResult == 0
				&& WOL::MatchState == 0 && WOL::MatchTimeout == -1 && Stamped(WOL::MatchStateTime, before)
				&& WOL::PingQueue.Count == 0 && WOL::PendingPings.Count == 0);
		}
	}
	WOL::CurrentCampaign.Assign(campaign); // kept for the program's life
	SessionClass::Instance.unknown_0C = 0;
}

} // namespace

int main()
{
	TestInitializers();
	// Init_Network writes RA2MD.INI where the test runs, the profile is
	// read from wolinfoMD.ini there: a directory of its own.
	mkdir("w23w_match.d", 0755);
	if (chdir("w23w_match.d") != 0) {
		std::printf("FAIL cannot enter w23w_match.d\n");
		return 1;
	}
	unlink("wolinfoMD.ini");
	Platform::Registry_Clear();
	W20wStrings::Scope strings({{"WOL:RequestingMatch", u"requesting match"}});
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	int const savedRating = Game::MachineRating; // 0x825C8C: kept, so not worked out again
	Game::MachineRating = 7;
	WOL::HeldProfile.Assign(new PlayerProfile);
	WOL::Locales.Insert(Wstring("me"), 12);
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		TestCurrentCampaign();
		TestPings();
		TestMatchRefused();
		TestMatchSent();
		TestMatchTour();
	}
	Game::MachineRating = savedRating;
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w23w_match.d\n");
		return 1;
	}
	Platform::DialogItemHandler = savedItems;
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
