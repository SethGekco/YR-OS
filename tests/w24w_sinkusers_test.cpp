// The chat sink's user, squad and buddy answers (wave 24w): OnUserFlags
// sets a user's flags and puts him back in his sorted place; OnSquadInfo
// keeps this player's squad, gives the squad's users its abbreviation and
// name and asks for an unknown squad's ladder; OnUserTeam and OnUserLocale
// replace the Teams and Locales records (the latter with the name
// lowered; another player's locale sets no event); OnBuddyList adds the
// buddies that may be added and looks for the first (a second within five
// seconds waits), sending the ladder queries; OnGameStart restarts
// PagedTimer and gives up when the users do not match Users. PagedTimer's
// start-up initializer leaves no time left. The sink is W20wSinks's, its
// slots called by their qualified names. Expected values by hand from the
// disassembly. Not covered: OnUserLocale for this player (the profile on
// disk) and a game that starts (the session's players and the network).
// VERIFIES 0x7AB440
// VERIFIES 0x7A4EC0
// VERIFIES 0x7ABD40
// VERIFIES 0x7AB8E0
// VERIFIES 0x7AC220
// VERIFIES 0x7A7B60
// VERIFIES 0x77D160
#include "game/initialvalues.h"
#include "runtime/systemtimer.h"
#include "session/wol.h"
#include "w20w_sinks.h"
#include "w21w_fakes.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/flowinit.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/sinkjoin.h"
#include "wol/sinkusers.h"
#include "platform/window.h"

#include <cstdio>
#include <cstring>
#include <ctime>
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

char EventMarks[18];
std::vector<int> Sets;

std::vector<std::string> User_Names()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		names.emplace_back(WOL::Users.Items[i].name);
	}
	return names;
}

std::vector<std::string> Names_Of(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer());
	}
	return names;
}

void Set_Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

// The records handed to a slot, linked through next.
std::vector<WOL::TUser> Linked(std::vector<WOL::TUser> users)
{
	for (std::size_t i = 0; i + 1 < users.size(); ++i) {
		users[i].next = &users[i + 1];
	}
	return users;
}

int * Value_Of(Dictionary<Wstring, int> & table, char const * name)
{
	Wstring key(name);
	return table.Find(key);
}

} // namespace

int main()
{
	// The start-up initializer: started, no time left, the clock word unset.
	Check("init: no time left", WOL::PagedTimer.TimeLeft == 0 && WOL::PagedTimer.Clock == 0);
	Check("init: started", WOL::PagedTimer.StartTime <= static_cast<int>(SystemTimer::GetTime()));

	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};
	InitialValues::g_b73e40 = "me";
	W21w::Chat chat;
	W21w::NetUtil netUtil;
	WOL::Chat = &chat;
	WOL::NetUtil = &netUtil;
	std::strcpy(WOL::LadderHost, "ladder");
	WOL::LadderPort = 4007;
	WOL::UserSortMode = 0;
	auto * const sink = new W20wSinks::ChatSink;

	// OnUserFlags: only for 0; the flags set and the user back in his place.
	Set_Users({W21w::User("alice"), W21w::User("bob", 4), W21w::User("carol")});
	Check("flags: failure 0", sink->WOL::CChatEventSink::OnUserFlags(1, const_cast<char *>("bob"), 1, 0) == 0);
	Check("flags: failure leaves Users", User_Names() == std::vector<std::string>{"alice", "bob", "carol"}
		&& WOL::Users.Items[1].flags == 4);
	Check("flags: 0", sink->WOL::CChatEventSink::OnUserFlags(0, const_cast<char *>("BOB"), 1, 4) == 0);
	Check("flags: the operator first", User_Names() == std::vector<std::string>{"bob", "alice", "carol"});
	Check("flags: (flags & mask) | set", WOL::Users.Items[0].flags == 5 && WOL::Users.Items[0].next == nullptr);

	// OnSquadInfo: this player's squad kept, the squad's users told, the
	// unknown squad's ladder asked for.
	Set_Users({W21w::User("alice", 0, 7), W21w::User("bob", 0, 3)});
	WOL::TSquad squad{};
	std::strcpy(squad.abbreviation, "ABC");
	std::strcpy(squad.name, "Alpha Clan");
	WOL::SquadRequests = 2;
	WOL::ResetWordB77DE0 = 1;
	WOL::PlayerSquadID = 0;
	std::memset(WOL::ResetBytes, 0, sizeof WOL::ResetBytes);
	netUtil.LadderLists.clear();
	Check("squad: 0", sink->WOL::CChatEventSink::OnSquadInfo(0, 7, &squad) == 0);
	Check("squad: one answer less", WOL::SquadRequests == 1);
	Check("squad: own squad kept", WOL::ResetWordB77DE0 == 0 && WOL::PlayerSquadID == 7
		&& std::strcmp(WOL::ResetBytes, "ABC") == 0);
	Check("squad: alice told", User_Names() == std::vector<std::string>{"alice", "bob"}
		&& std::strcmp(WOL::Users.Items[0].squadabbrev, "ABC") == 0
		&& std::strcmp(WOL::Users.Items[0].squadname, "Alpha Clan") == 0);
	Check("squad: bob not", WOL::Users.Items[1].squadabbrev[0] == 0 && WOL::Users.Items[1].squadname[0] == 0);
	Check("squad: ladder asked", netUtil.LadderLists == std::vector<std::string>{"ladder:4007 ABC 8397056 -1 0 0"});
	// A failure: only the count and (while asked) the squad's id.
	WOL::ResetWordB77DE0 = 1;
	std::strcpy(squad.abbreviation, "XYZ");
	Check("squad failure: 0", sink->WOL::CChatEventSink::OnSquadInfo(5, 9, &squad) == 0);
	Check("squad failure: id kept, nothing else", WOL::SquadRequests == 0 && WOL::ResetWordB77DE0 == 0
		&& WOL::PlayerSquadID == 9 && std::strcmp(WOL::ResetBytes, "ABC") == 0 && netUtil.LadderLists.size() == 1);
	Check("squad failure, not asked: 0", sink->WOL::CChatEventSink::OnSquadInfo(5, 9, &squad) == 0);
	Check("squad failure, not asked: count only", WOL::SquadRequests == -1 && WOL::PlayerSquadID == 9);
	WOL::SquadRequests = 0;

	// OnUserTeam: the records replaced, the names as they are.
	Wstring bob("bob");
	WOL::Teams.Insert(bob, 1);
	std::vector<WOL::TUser> teams = Linked({W21w::User("bob"), W21w::User("Carl")});
	teams[0].team = 3;
	teams[1].team = 4;
	Check("team failure: 0", sink->WOL::CChatEventSink::OnUserTeam(-1, teams.data()) == 0);
	Check("team failure: kept", *Value_Of(WOL::Teams, "bob") == 1 && WOL::Teams.Count == 1);
	Check("team: 0", sink->WOL::CChatEventSink::OnUserTeam(0, teams.data()) == 0);
	Check("team: replaced", WOL::Teams.Count == 2 && *Value_Of(WOL::Teams, "bob") == 3);
	Check("team: not lowered", Value_Of(WOL::Teams, "Carl") != nullptr && *Value_Of(WOL::Teams, "Carl") == 4
		&& Value_Of(WOL::Teams, "carl") == nullptr);

	// OnUserLocale: the records replaced under the lowered name; another
	// player's locale sets no event.
	std::vector<WOL::TUser> locales = Linked({W21w::User("Dana"), W21w::User("bob")});
	locales[0].Locale = 5;
	locales[1].Locale = 6;
	Sets.clear();
	Check("locale failure: 0", sink->WOL::CChatEventSink::OnUserLocale(-1, locales.data()) == 0);
	Check("locale failure: nothing", Value_Of(WOL::Locales, "dana") == nullptr);
	Check("locale: 0", sink->WOL::CChatEventSink::OnUserLocale(0, locales.data()) == 0);
	Check("locale: lowered records", *Value_Of(WOL::Locales, "dana") == 5 && *Value_Of(WOL::Locales, "bob") == 6
		&& Value_Of(WOL::Locales, "Dana") == nullptr);
	locales[0].Locale = 8;
	Check("locale again: 0", sink->WOL::CChatEventSink::OnUserLocale(0, locales.data()) == 0);
	Check("locale again: replaced, not added", *Value_Of(WOL::Locales, "dana") == 8 && WOL::Locales.Count == 2);
	Check("locale: no event", Sets.empty());

	// OnBuddyList: the buddies that may be added; the first looked for, the
	// second waits (asked under five seconds ago); the queries sent.
	WOL::Buddies.Clear();
	WOL::BuddyFinds.Clear();
	WOL::LadderQueries.Clear();
	WOL::BuddyFindName.ReleaseBuffer();
	chat.Finds.clear();
	netUtil.LadderLists.clear();
	netUtil.Highscores.clear();
	std::vector<WOL::TUser> buddies = Linked({W21w::User("ann"), W21w::User("ME"), W21w::User("x y"), W21w::User("bob")});
	Check("buddies failure: 0", sink->WOL::CChatEventSink::OnBuddyList(-1, buddies.data()) == 0);
	Check("buddies failure: nothing", WOL::Buddies.Count == 0 && chat.Finds.empty());
	Check("buddies: 0", sink->WOL::CChatEventSink::OnBuddyList(0, buddies.data()) == 0);
	Check("buddies: added", Names_Of(WOL::Buddies) == std::vector<std::string>{"ann", "bob"});
	Check("buddies: ann looked for", chat.Finds == std::vector<std::string>{"ann"}
		&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "ann") == 0);
	Check("buddies: bob waits", Names_Of(WOL::BuddyFinds) == std::vector<std::string>{"bob"});
	Check("buddies: find time now", static_cast<int>(std::time(nullptr)) - WOL::LastFindTime < 5);
	Check("buddies: queries sent", WOL::LadderQueries.Count == 0
		&& netUtil.LadderLists == std::vector<std::string>{"ladder:4007 ann:bob " + std::to_string(WOL::ProductSKU & 0xFFFF00)
			+ " -1 0 0"});
	// A find asked long ago is dropped for the next.
	WOL::LastFindTime -= 60;
	std::vector<WOL::TUser> more = Linked({W21w::User("cid")});
	Check("buddies later: 0", sink->WOL::CChatEventSink::OnBuddyList(0, more.data()) == 0);
	Check("buddies later: bob looked for", chat.Finds == std::vector<std::string>{"ann", "bob"}
		&& Names_Of(WOL::BuddyFinds) == std::vector<std::string>{"cid"});

	// OnGameStart: once asked, only the timer restarted.
	WOL::PagedTimer.TimeLeft = 55;
	WOL::StartRequested = true;
	WOL::ChatHeld = 0;
	Check("start asked: 0", sink->WOL::CChatEventSink::OnGameStart(0, nullptr, nullptr, 3) == 0);
	Check("start asked: timer restarted", WOL::PagedTimer.TimeLeft == 0
		&& WOL::PagedTimer.StartTime <= static_cast<int>(SystemTimer::GetTime()));
	Check("start asked: ChatHeld kept", WOL::ChatHeld == 0);
	// The users do not match Users: the start dropped.
	WOL::StartRequested = false;
	Set_Users({W21w::User("Ann"), W21w::User("bob")});
	std::vector<WOL::TUser> fewer = Linked({W21w::User("ann")});
	WOL::GameStartSent = true;
	WOL::GamePhase = 1;
	WOL::WOLGameID = 0;
	Check("start fewer: 0", sink->WOL::CChatEventSink::OnGameStart(0, nullptr, fewer.data(), 3) == 0);
	Check("start fewer: dropped", !WOL::GameStartSent && WOL::GamePhase == 0 && WOL::ChatHeld == 1
		&& WOL::WOLGameID == 0 && !WOL::StartRequested);
	std::vector<WOL::TUser> other = Linked({W21w::User("ann"), W21w::User("zed")});
	WOL::GameStartSent = true;
	WOL::GamePhase = 1;
	Check("start stranger: 0", sink->WOL::CChatEventSink::OnGameStart(0, nullptr, other.data(), 3) == 0);
	Check("start stranger: dropped", !WOL::GameStartSent && WOL::GamePhase == 0 && WOL::WOLGameID == 0);
	Check("no stub reached", W20wSinks::Unconverted() == 0);

	// Left as found (the sink is left, as the earlier sink tests leave theirs).
	WOL::Users.Clear();
	WOL::Buddies.Clear();
	WOL::BuddyFinds.Clear();
	WOL::BuddyFindName.ReleaseBuffer();
	WOL::Chat = nullptr;
	WOL::NetUtil = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	if (failures == 0) {
		std::printf("w24w_sinkusers: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
