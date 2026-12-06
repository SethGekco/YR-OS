// The match pings' answers (wave 24w): the ping list sent to the match
// server (nothing while GamePhase is not 0; the pending names taken newest
// first, each looked for in Users without regard to case, dropped when
// missing, of address 0 or with no average (-1); the others' "name,ping;"
// appended to "Pings " under the pending name; PendingPingsAnswered 0;
// the text to the first flagged user, FlaggedUser the user tested last;
// no ping in the text: no message) and the net-util sink's OnPing, slot 3
// (in a game with pings asked an answer of 0 to 999 ms counts in
// PingsAnswered and nothing else; in a quick match the pending pings'
// answers counted and, once all have answered, the list sent while
// MatchState is 4 or 5 and the next pings asked; in another session with
// no channel nothing). The sink is W20wSinks's, its slot called by its
// qualified name (the stand-in still stubs it); the online objects are
// the recorders of w21w_fakes.h. Expected values by hand from the
// disassembly.
// VERIFIES 0x7A1330
// VERIFIES 0x7A40F0
#include "session/sessionclass.h"
#include "session/wol.h"
#include "w20w_sinks.h"
#include "w21w_fakes.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/pings.h"

#include <cstdio>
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

// The chat object, recording the private messages.
struct Chat : W21w::Chat
{
	struct Message
	{
		std::string Name;
		std::string Text;
	};
	std::vector<Message> Messages;
	long OPENYR_SYSTEM_CALL RequestPrivateMessage(WOL::TUser * user, char * text) override
	{
		Messages.push_back(Message{user->name, text});
		return 0;
	}
};

} // namespace

int main()
{
	Chat chat;
	W21w::NetUtil net;
	net.Averages = {{0x11, 120}, {0x22, 45}, {0x55, 300}};
	WOL::GamePhase = 0;
	WOL::PingQueue.Clear();
	Users({W21w::User("Alice", 0, 0, 0x11), W21w::User("bob", 0, 0, 0x22), W21w::User("carol", 0, 0, 0),
		W21w::User("eve", 0, 0, 0x44), W21w::User("matchbot", 1, 0, 0x55), W21w::User("other", 1, 0, 0x66),
		W21w::User("last", 0, 0, 0x77)});

	// GamePhase not 0: nothing.
	WOL::GamePhase = 2;
	Fill(WOL::PendingPings, {"alice"});
	WOL::PendingPingsAnswered = 3;
	WOL::Send_Ping_List();
	Check("phase: kept", Strings(WOL::PendingPings) == std::vector<std::string>{"alice"}
		&& WOL::PendingPingsAnswered == 3 && chat.Messages.empty() && net.AverageAsks.empty());
	WOL::GamePhase = 0;

	// The list sent: eve has no average, dave is not a user, carol has no
	// address; Bob and alice are measured (newest first, the pending
	// spelling kept).
	Fill(WOL::PendingPings, {"alice", "Bob", "carol", "dave", "eve"});
	WOL::FlaggedUser = WOL::TUser{};
	WOL::Send_Ping_List();
	Check("sent: the pending list emptied", WOL::PendingPings.Count == 0 && WOL::PendingPingsAnswered == 0);
	Check("sent: averages asked for eve, Bob and alice",
		net.AverageAsks == std::vector<unsigned long>{0x44, 0x22, 0x11});
	Check("sent: one message to the first flagged user", chat.Messages.size() == 1
		&& chat.Messages[0].Name == "matchbot" && chat.Messages[0].Text == "Pings Bob,45;alice,120;");
	Check("sent: FlaggedUser the one found", std::strcmp(WOL::FlaggedUser.name, "matchbot") == 0);

	// No ping in the text: no message, the answers still cleared.
	Fill(WOL::PendingPings, {"dave", "carol"});
	WOL::PendingPingsAnswered = 2;
	WOL::Send_Ping_List();
	Check("none: no message", chat.Messages.size() == 1 && WOL::PendingPings.Count == 0
		&& WOL::PendingPingsAnswered == 0);

	auto * const sink = new W20wSinks::NetUtilSink;
	SessionClass & session = SessionClass::Instance;

	// In a game with pings asked: only PingsAnswered, for 0 to 999 ms.
	WOL::ChatMuted = true;
	WOL::PingsAsked = 2;
	WOL::PingsAnswered = 0;
	session.unknown_0C = 1;
	Fill(WOL::PendingPings, {"alice"});
	WOL::PendingPingsAnswered = 0;
	Check("game: 0", sink->WOL::CNetUtilEventSink::OnPing(0, 500, 0, 0) == 0);
	Check("game: counted", WOL::PingsAnswered == 1 && WOL::PendingPingsAnswered == 0
		&& WOL::PendingPings.Count == 1);
	sink->WOL::CNetUtilEventSink::OnPing(0, 0, 0, 0);
	Check("game: 0 ms counts", WOL::PingsAnswered == 2);
	sink->WOL::CNetUtilEventSink::OnPing(0, 1000, 0, 0);
	sink->WOL::CNetUtilEventSink::OnPing(0, -1, 0, 0);
	sink->WOL::CNetUtilEventSink::OnPing(1, 10, 0, 0);
	Check("game: 1000 ms, negative and failed not counted", WOL::PingsAnswered == 2
		&& WOL::PendingPingsAnswered == 0);

	// In a game with no pings asked: the quick match's path.
	WOL::PingsAsked = 0;
	WOL::MatchState = 4;
	Fill(WOL::PendingPings, {"alice", "Bob"});
	WOL::PendingPingsAnswered = 0;
	net.AverageAsks.clear();
	Check("first answer: 0", sink->WOL::CNetUtilEventSink::OnPing(0, 30, 0x11, 1) == 0);
	Check("first answer: counted, nothing sent", WOL::PendingPingsAnswered == 1 && WOL::PendingPings.Count == 2
		&& chat.Messages.size() == 1 && WOL::PingsAnswered == 2);
	WOL::ChatMuted = false;
	sink->WOL::CNetUtilEventSink::OnPing(0, 30, 0x22, 2);
	Check("all answered, state 4: the list sent", chat.Messages.size() == 2
		&& chat.Messages[1].Text == "Pings Bob,45;alice,120;" && WOL::PendingPings.Count == 0
		&& WOL::PendingPingsAnswered == 0);

	// All answered with the match in another state: no list; the next
	// pings asked (Request_Match_Pings pings the queued name).
	WOL::MatchState = 0;
	Fill(WOL::PendingPings, {"alice"});
	Fill(WOL::PingQueue, {"bob"});
	WOL::PendingPingsAnswered = 0;
	net.Pings.clear();
	sink->WOL::CNetUtilEventSink::OnPing(0, 30, 0x11, 1);
	Check("state 0: no list", chat.Messages.size() == 2);
	Check("state 0: the next ping asked", net.Pings.size() == 1 && WOL::PingQueue.Count == 0
		&& Strings(WOL::PendingPings) == std::vector<std::string>{"alice", "bob"} && WOL::PendingPingsAnswered == 1);

	// State 5 sends too.
	WOL::MatchState = 5;
	sink->WOL::CNetUtilEventSink::OnPing(0, 30, 0x22, 2);
	Check("state 5: the list sent", chat.Messages.size() == 3 && chat.Messages[2].Text == "Pings bob,45;alice,120;"
		&& WOL::PendingPings.Count == 0 && WOL::PendingPingsAnswered == 0);

	// Another session with no channel: nothing.
	session.unknown_0C = 0;
	WOL::Channel = WOL::TChannel{};
	Fill(WOL::PendingPings, {"alice"});
	WOL::PendingPingsAnswered = 0;
	Check("other session: 0", sink->WOL::CNetUtilEventSink::OnPing(0, 30, 0x11, 1) == 0);
	Check("other session: nothing", WOL::PendingPingsAnswered == 0 && WOL::PendingPings.Count == 1
		&& chat.Messages.size() == 3);
	Check("no stub reached", W20wSinks::Unconverted() == 0);

	// The sink is left (as the earlier sink tests leave theirs).
	session.unknown_0C = 0;
	WOL::MatchState = 0;
	WOL::PingsAnswered = 0;
	WOL::PendingPings.Clear();
	WOL::PingQueue.Clear();
	WOL::Users.Clear();
	if (failures == 0) {
		std::printf("w24w_pinglist: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
