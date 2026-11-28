// The ladder queries about the buddies (wave 21w, WOL pass): the queue
// empty at start (the initializer); none queued nothing sent; up to ten
// names from the front joined with ':' and sent as a ladder list (the
// SKU masked with 0xFFFF00, team -1, condition 0, sort 0) and a high
// score request to the ladder server, the rest kept for the next time;
// empty names joined as they are; the buddies queued in order after the
// queue is emptied, then sent; no buddies nothing sent; no utility object
// the names still taken. The utility object a fake. Expected values by
// hand from the disassembly.
// VERIFIES 0x79D110
// VERIFIES 0x79D2F0
// VERIFIES 0x77C9A0
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "w21w_fakes.h"
#include "wol/ladders.h"
#include "wol/lists.h"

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

void Queue(std::vector<std::string> const & names)
{
	for (std::string const & name : names) {
		WOL::LadderQueries.Insert(Wstring(name.c_str()), WOL::LadderQueries.Count);
	}
}

std::vector<std::string> Queued()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::LadderQueries.Count; ++i) {
		names.emplace_back(WOL::LadderQueries.Items[i].PeekBuffer());
	}
	return names;
}

void TestSend()
{
	Check("initializer: empty", WOL::LadderQueries.Count == 0 && WOL::LadderQueries.Items == nullptr);
	W21w::NetUtil util;
	std::strcpy(WOL::LadderHost, "ladder.host");
	WOL::LadderPort = 4005;
	WOL::ProductSKU = 0x2912; // the language byte 0x12 masked off: 0x2900 = 10496

	WOL::Send_Ladder_Queries();
	Check("none queued: nothing", util.LadderLists.empty() && util.Highscores.empty());

	Queue({"a1", "a2", "a3", "a4", "a5", "a6", "a7", "a8", "a9", "a10", "a11", "a12"});
	WOL::Send_Ladder_Queries();
	Check("ten: the list", util.LadderLists == std::vector<std::string>{
		"ladder.host:4005 a1:a2:a3:a4:a5:a6:a7:a8:a9:a10 10496 -1 0 0"});
	Check("ten: the high scores", util.Highscores == std::vector<std::string>{
		"ladder.host:4005 a1:a2:a3:a4:a5:a6:a7:a8:a9:a10 10496"});
	Check("ten: two kept", Queued() == std::vector<std::string>{"a11", "a12"});

	WOL::Send_Ladder_Queries();
	Check("the rest", util.LadderLists.size() == 2 && util.LadderLists[1] == "ladder.host:4005 a11:a12 10496 -1 0 0"
		&& util.Highscores.size() == 2 && WOL::LadderQueries.Count == 0);

	// An empty name joined as it is (no separator before the first).
	Queue({"", "b"});
	WOL::Send_Ladder_Queries();
	Check("an empty first name", util.LadderLists.size() == 3 && util.LadderLists[2] == "ladder.host:4005 b 10496 -1 0 0");
	Queue({"c", "", "d"});
	WOL::Send_Ladder_Queries();
	Check("an empty name between", util.LadderLists.size() == 4 && util.LadderLists[3] == "ladder.host:4005 c::d 10496 -1 0 0");
}

void TestBuddies()
{
	W21w::NetUtil util;
	Queue({"stale"});
	WOL::Buddies.Insert(Wstring("Bob"), 0);
	WOL::Buddies.Insert(Wstring("Cat"), 1);
	WOL::Queue_Buddy_Ladders();
	Check("buddies: the stale name gone, theirs sent in order", util.LadderLists.size() == 1
		&& util.LadderLists[0] == "ladder.host:4005 Bob:Cat 10496 -1 0 0" && WOL::LadderQueries.Count == 0);
	Check("buddies kept", WOL::Buddies.Count == 2);

	// No buddies: the queue emptied, nothing sent.
	WOL::Buddies.Clear();
	Queue({"stale"});
	WOL::Queue_Buddy_Ladders();
	Check("no buddies: nothing", util.LadderLists.size() == 1 && WOL::LadderQueries.Count == 0);

	// No utility object: the names still taken (the executable asks
	// through the null object: FIX WOLLadderQueriesNullNetUtil).
	if constexpr (Fixes::Enabled) {
		WOL::Buddies.Insert(Wstring("Dan"), 0);
		WOL::INetUtil * const kept = WOL::NetUtil;
		WOL::NetUtil = nullptr;
		WOL::Queue_Buddy_Ladders();
		WOL::NetUtil = kept;
		Check("no utility: taken, not sent", WOL::LadderQueries.Count == 0 && util.LadderLists.size() == 1);
	}
	WOL::Buddies.Clear();
}

} // namespace

int main()
{
	TestSend();
	TestBuddies();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
