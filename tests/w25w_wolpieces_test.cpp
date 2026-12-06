// The online code's out-of-line copies no caller reaches (wave 25b): the
// chosen server connected (0x786D90), a stored login taken (0x786DC0), the
// joining channel left (0x788710), the first events waited on (0x7982D0),
// the server list fetched (0x7975E0), the battle lists emptied (0x798140)
// and their name table's exit routine (0x798120), a latency icon's row
// (0x78F6B0), the match machine's state set (0x79FC10) and the community
// page button (0x798360, reached through Selection_Proc 0x7988C0 and
// Selection_Proc_Alt 0x7983E0, nothing done without the registry value).
// On the stage of tests/w23d_stage.h with W21w's chat object; the waiting
// dialog (0xC4) is a stage window. Expected values by hand from the
// disassembly of each.
// VERIFIES 0x786D90
// VERIFIES 0x786DC0
// VERIFIES 0x788710
// VERIFIES 0x7982D0
// VERIFIES 0x7975E0
// VERIFIES 0x798140
// VERIFIES 0x798120
// VERIFIES 0x78F6B0
// VERIFIES 0x79FC10
// VERIFIES 0x798360
#include "w24u_b_standins.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "platform/registry.h"
#include "platform/sleep.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/lists.h"
#include "wol/lobbyproc.h"
#include "wol/lobbyscreen.h"
#include "wol/login.h"
#include "wol/matchrequest.h"
#include "wol/setupprocs.h"
#include "wol/waitdialog.h"
#include "wol/wolscreens.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <new>
#include <string>
#include <utility>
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

// The chat object: connections, server list asks and the stored nicks
// (slot 1 first) kept; a pump may end the channel join.
struct Chat : W21w::Chat
{
	std::vector<WOL::TServer const *> Connections;
	std::vector<std::string> Logins;
	std::vector<unsigned long> ServerAsks;
	unsigned AwaitedAtAsk = 0;
	std::vector<std::pair<std::string, std::string>> Stored;
	bool EndJoinOnPump = false;
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		if (EndJoinOnPump) {
			WOL::ChannelJoinPending = 0;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestConnection(WOL::TServer * server, int, int) override
	{
		Connections.push_back(server);
		Logins.emplace_back(server->login);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long sku, unsigned long, char *, char *, int) override
	{
		ServerAsks.push_back(sku);
		AwaitedAtAsk = WOL::AwaitedAnswers;
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetNick(int slot, char ** nick, char ** password) override
	{
		if (slot < 1 || slot > static_cast<int>(Stored.size())) {
			return NotImplemented;
		}
		*nick = &Stored[slot - 1].first[0];
		*password = &Stored[slot - 1].second[0];
		return 0;
	}
};

// The events the waits answer, in order (WAIT_TIMEOUT 0x102 when none is
// left), the counts they were asked with, and the handles reset.
std::deque<unsigned> Answers;
std::vector<unsigned> Counts;
std::vector<void *> Resets;
char EventMarks[18];

unsigned Wait(void * const *, unsigned count, unsigned)
{
	Counts.push_back(count);
	if (Answers.empty()) {
		return 0x102;
	}
	unsigned const answer = Answers.front();
	Answers.pop_front();
	return answer;
}

bool Reset(void * event)
{
	Resets.push_back(event);
	return true;
}

void Fresh_Waits(std::deque<unsigned> answers)
{
	Answers = std::move(answers);
	Counts.clear();
	Resets.clear();
}

// The waiting dialog up as a stage window.
void * Waiting_Up()
{
	void * const dialog = UI::OpenDialog(Game::hInstance, 0xC4, Game::hWnd, &WOL::Wait_Dialog_Proc, false);
	UI::RegisterWindow(dialog, 0xC4);
	return dialog;
}

void Waiting_Down()
{
	if (void * const dialog = UI::FindDialog(0xC4)) {
		UI::CloseDialog(dialog, 0);
	}
	WOL::AwaitedAnswers = 0;
}

bool Text_Sent(int id)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && call.Window == W23dStage::Item(id) && call.Message == 0x4B2) {
			return true;
		}
	}
	return false;
}

void TestLatencyRow()
{
	Check("latency row: 0x753 none", WOL::Latency_Icon_Row(0x753) == -1);
	Check("latency row: 0x754 is 0", WOL::Latency_Icon_Row(0x754) == 0);
	Check("latency row: 0x757 is 3", WOL::Latency_Icon_Row(0x757) == 3);
	Check("latency row: 0x75B is 7", WOL::Latency_Icon_Row(0x75B) == 7);
	Check("latency row: 0x75C none", WOL::Latency_Icon_Row(0x75C) == -1);
	Check("latency row: 0 none", WOL::Latency_Icon_Row(0) == -1);
}

void TestMatchState()
{
	int const before = Now();
	WOL::Put_Match_State(5, 0xB4, 2);
	Check("match state: the four words", WOL::MatchState == 5 && WOL::MatchTimeout == 0xB4 && WOL::MatchResult == 2
		&& WOL::MatchStateTime >= before && WOL::MatchStateTime <= Now());
	WOL::Put_Match_State(1, -1, 0);
	Check("match state: idle forever", WOL::MatchState == 1 && WOL::MatchTimeout == -1 && WOL::MatchResult == 0);
	WOL::MatchStateTime = 0;
	WOL::MatchState = 0;
	WOL::MatchTimeout = 0;
}

void TestWaitFirstEvents(Chat & chat)
{
	Fresh_Waits({0x102, 0x102, 3});
	int const pumps = chat.Pumps;
	Check("wait first: the third answer, event 3", WOL::Wait_First_Events(5, 7) == 3);
	Check("wait first: three waits on the first 7, two pumps", Counts == std::vector<unsigned>({7, 7, 7})
		&& chat.Pumps == pumps + 2);
	Check("wait first: event 3 reset", Resets == std::vector<void *>{WOL::Events[3]});

	Fresh_Waits({});
	Check("wait first: 1 second, time up", WOL::Wait_First_Events(1, 18) == 0x12);
	Check("wait first: ten waits, nothing reset", Counts.size() == 10 && Resets.empty());
	Fresh_Waits({});
	Check("wait first: no time, one wait", WOL::Wait_First_Events(0, 2) == 0x12 && Counts.size() == 1);
	Fresh_Waits({0});
	Check("wait first: event 0 at once", WOL::Wait_First_Events(0, 2) == 0 && Resets == std::vector<void *>{WOL::Events[0]});

	// WAIT_FAILED: the executable resets the word before Events.
	int const saved = WOL::OptionsDisplayBuddies;
	WOL::OptionsDisplayBuddies = 0x1234;
	Fresh_Waits({0xFFFFFFFFu});
	Check("wait first: WAIT_FAILED answered", WOL::Wait_First_Events(3, 4) == 0xFFFFFFFFu);
	if constexpr (Fixes::Enabled) {
		Check("wait first fix: nothing reset for WAIT_FAILED", Resets.empty());
	} else {
		Check("wait first: the word before Events reset", Resets
			== std::vector<void *>{reinterpret_cast<void *>(static_cast<std::intptr_t>(0x1234))});
	}
	WOL::OptionsDisplayBuddies = saved;
}

void TestLeaveJoining(Chat & chat)
{
	WOL::ChannelJoinPending = 0;
	int const leaves = chat.Leaves;
	Check("leave joining: none pending, true", WOL::Leave_Joining_Channel(0x40, false));
	Check("leave joining: none pending, nothing left", chat.Leaves == leaves);

	// Pending: left, the message shown, the pump ends the join; the wait
	// for 0x40 over, the waiting dialog closed.
	Waiting_Up();
	WOL::AwaitedAnswers = 0;
	WOL::ChannelJoinPending = 1;
	chat.EndJoinOnPump = true;
	W23dStage::Log.clear();
	Check("leave joining: pending, ended by the pump, true", WOL::Leave_Joining_Channel(0x40, false));
	Check("leave joining: the chat object told", chat.Leaves == leaves + 1);
	Check("leave joining: the message shown", Text_Sent(0x5B2));
	Check("leave joining: the wait for 0x40 over, the dialog closed", WOL::AwaitedAnswers == 0
		&& UI::FindDialog(0xC4) == nullptr);

	// Another bit still awaited: the dialog stays.
	Waiting_Up();
	WOL::ChannelJoinPending = 1;
	WOL::Leave_Joining_Channel(0x41, false);
	Check("leave joining: 0x41, the other bit kept, the dialog up", WOL::AwaitedAnswers == 1
		&& UI::FindDialog(0xC4) != nullptr);
	Waiting_Down();

	// Never answered: 150 sleeps of 100 ms, false.
	Waiting_Up();
	chat.EndJoinOnPump = false;
	WOL::ChannelJoinPending = 1;
	static int sleeps = 0;
	sleeps = 0;
	Platform::SleepHandler = [](unsigned milliseconds) {
		if (milliseconds == 100) {
			++sleeps;
		}
	};
	Check("leave joining: never answered, false", !WOL::Leave_Joining_Channel(0x40, false));
	Check("leave joining: 150 sleeps of 100 ms", sleeps == 150);
	Platform::SleepHandler = nullptr;
	WOL::ChannelJoinPending = 0;
	Waiting_Down();
}

void TestFetchServerList(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	bool const awaiting = WOL::AwaitingConnection;
	Waiting_Up();
	session.unknown_0C = 3;
	chat.ServerAsks.clear();
	W23dStage::Log.clear();
	Fresh_Waits({WOL::EventAbort});
	Check("fetch servers: an abort answers 1", WOL::Fetch_Server_List() == 1);
	Check("fetch servers: kind 3 asks 0x2300", chat.ServerAsks == std::vector<unsigned long>{WOL::SKUByte | 0x2300u});
	Check("fetch servers: the message shown", Text_Sent(0x5B2));
	Check("fetch servers: bit 0x10 awaited at the ask", (chat.AwaitedAtAsk & 0x10) != 0);
	Check("fetch servers: the waiting closed after", UI::FindDialog(0xC4) == nullptr && WOL::AwaitedAnswers == 0);
	session.unknown_0C = 0;
	chat.ServerAsks.clear();
	Fresh_Waits({8});
	Check("fetch servers: event 8 answers 2", WOL::Fetch_Server_List() == 2);
	Check("fetch servers: kind 0 asks 0x2900", chat.ServerAsks == std::vector<unsigned long>{WOL::SKUByte | 0x2900u});
	Waiting_Down();
	WOL::AwaitingConnection = awaiting;
	session.unknown_0C = 0;
}

void TestConnectChosen(Chat & chat)
{
	WOL::Servers.Clear();
	for (int i = 0; i < 3; ++i) {
		WOL::TServer server{};
		server.gametype = i;
		WOL::Servers.Insert(server, i);
	}
	InitialValues::g_b73e40 = "me";
	InitialValues::g_b7778c = "pw";
	chat.Connections.clear();
	chat.Logins.clear();
	int const savedIndex = WOL::ServerIndex;
	for (int index : {0, -1, 3}) {
		WOL::ServerIndex = index;
		Check("connect chosen: outside 1 to Count - 1, false", !WOL::Connect_Chosen_Server());
	}
	Check("connect chosen: nothing asked", chat.Connections.empty());
	Waiting_Up();
	WOL::ServerIndex = 2;
	Fresh_Waits({WOL::EventAbort});
	Check("connect chosen: aborted, false", !WOL::Connect_Chosen_Server());
	Check("connect chosen: the third server asked, with the nick", chat.Connections.size() == 1
		&& chat.Connections[0] == &WOL::Servers.Items[2] && chat.Logins[0] == "me");
	Waiting_Down();
	WOL::ServerIndex = savedIndex;
	WOL::Servers.Clear();
	InitialValues::g_b73e40 = "";
	InitialValues::g_b7778c = "";
}

void TestStoredLogin(Chat & chat)
{
	chat.Stored = {{"Al", "pa"}, {std::string(1, '\0'), std::string(1, '\0')}, {"bob", "pw"}};
	int const mangle = WOL::MangleNick;
	WOL::MangleNick = 1;
	InitialValues::g_b73e40 = "old";
	InitialValues::g_b7778c = "oldpw";
	Check("stored login: BOB matches bob", WOL::Take_Stored_Login(Wstring("BOB")));
	Check("stored login: the stored nick and password, not mangled", std::string(InitialValues::g_b73e40.PeekBuffer()) == "bob"
		&& std::string(InitialValues::g_b7778c.PeekBuffer()) == "pw" && WOL::MangleNick == 0);
	WOL::MangleNick = 1;
	Check("stored login: al matches the first", WOL::Take_Stored_Login(Wstring("al"))
		&& std::string(InitialValues::g_b73e40.PeekBuffer()) == "Al" && std::string(InitialValues::g_b7778c.PeekBuffer()) == "pa");
	WOL::MangleNick = 1;
	InitialValues::g_b73e40 = "zed";
	InitialValues::g_b7778c = "zz";
	Check("stored login: none, false", !WOL::Take_Stored_Login(Wstring("zed")));
	Check("stored login: none, both released, mangle kept", InitialValues::g_b73e40.Buffer == nullptr
		&& InitialValues::g_b7778c.Buffer == nullptr && WOL::MangleNick == 1);
	chat.Stored.clear();
	InitialValues::g_b73e40 = "x";
	Check("stored login: nothing stored, false", !WOL::Take_Stored_Login(Wstring("")) && InitialValues::g_b73e40.Buffer == nullptr);
	WOL::MangleNick = mangle;
}

void TestBattleLists()
{
	WOL::Fill_Battle_Lists();
	Check("battle lists: filled", WOL::BattlesFilled && WOL::BattlesB73BD8.Count == 3 && WOL::BattlesB76188.Count == 1);
	WOL::Clear_Battle_Lists();
	bool empty = true;
	for (WOL::List<Wstring> const * list : {&WOL::BattlesB73BD8, &WOL::BattlesB736F8, &WOL::BattlesB76B00, &WOL::BattlesB76510,
			 &WOL::BattlesB73AE8, &WOL::BattlesB77820, &WOL::BattlesB73708, &WOL::BattlesB76188}) {
		empty = empty && list->Count == 0;
	}
	Check("battle lists: the eight emptied, not filled", empty && !WOL::BattlesFilled);
	WOL::Fill_Battle_Lists();
	Check("battle lists: filled again after the clear", WOL::BattlesFilled && WOL::BattlesB73BD8.Count == 3
		&& std::string(WOL::BattlesB73BD8.Items[0].PeekBuffer()) == "01-W028.V01");
	WOL::Clear_Battle_Lists();
	WOL::Clear_Battle_Lists();
	Check("battle lists: a second clear, nothing", WOL::BattlesB73BD8.Count == 0 && !WOL::BattlesFilled);
}

void TestNamesExitRoutine()
{
	// The exit routine of Fill_Battle_Lists' sixteen names (0x798120):
	// ~Wstring (0x7B46F0) on each from the last, each buffer freed.
	alignas(Wstring) unsigned char storage[16 * sizeof(Wstring)];
	Wstring * const names = reinterpret_cast<Wstring *>(storage);
	for (int i = 0; i < 16; ++i) {
		new (&names[i]) Wstring();
		if (i % 3 == 0) {
			names[i].Set("01-W024.V01");
		}
	}
	for (int i = 15; i >= 0; --i) {
		names[i].~Wstring();
	}
	bool freed = true;
	for (int i = 0; i < 16; ++i) {
		freed = freed && names[i].Buffer == nullptr;
	}
	Check("names exit routine: every buffer freed", freed);
}

void TestCommunityButton()
{
	void * const menu = &W23dStage::Windows[4];
	W23dStage::Opened.clear();
	Check("community, no key: 0", WOL::Selection_Proc(menu, 0x111, 0x55F, 0) == 0);
	Check("community alt, no key: 0", WOL::Selection_Proc_Alt(menu, 0x111, 0x55F, 0) == 0);
	char const other[] = "x";
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "Software\\Westwood\\Yuri's Revenge\\URL", "Other", 1,
		other, sizeof other);
	Check("community, no value: 0", WOL::Selection_Proc(menu, 0x111, 0x55F, 0) == 0);
	Check("community, nothing opened", W23dStage::Opened.empty());
}

} // namespace

int main()
{
	W23dStage::Install();
	W20wStrings::Scope strings({{"WOL:LeavingChannel", u"Leaving"}, {"TXT_FETCHING_SERVLIST", u"Fetching"},
		{"TXT_CONNECTING_SERVER", u"Connecting"}});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &Wait;
	WOL::ResetEventHandler = &Reset;
	Platform::SetEventHandler = [](void *) { return true; };
	Chat chat;
	WOL::IChat * const saved = WOL::Chat;
	WOL::Chat = &chat;
	TestLatencyRow();
	TestMatchState();
	TestWaitFirstEvents(chat);
	TestLeaveJoining(chat);
	TestFetchServerList(chat);
	TestConnectChosen(chat);
	TestStoredLogin(chat);
	TestBattleLists();
	TestNamesExitRoutine();
	TestCommunityButton();
	WOL::Chat = saved;
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	W23dStage::Remove();
	if (failures == 0) {
		std::printf("w25w_wolpieces: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
