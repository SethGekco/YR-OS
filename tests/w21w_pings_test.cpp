// The users queued for pings (wave 21w, WOL pass): the queue empty at
// start (the initializer); every user appended in order but a channel
// operator (flags bit 1) and the player (the nick, without case); the
// queue kept before them and no check for names already queued (a second
// call queues them again). Expected values by hand from the disassembly.
// VERIFIES 0x7A0430
// VERIFIES 0x77CE50
#include "game/initialvalues.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "w21w_fakes.h"
#include "wol/lists.h"
#include "wol/pings.h"

#include <cstdio>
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

std::vector<std::string> Queued()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::PingQueue.Count; ++i) {
		names.emplace_back(WOL::PingQueue.Items[i].PeekBuffer());
	}
	return names;
}

void TestQueue()
{
	Check("initializer: empty", WOL::PingQueue.Count == 0 && WOL::PingQueue.Items == nullptr);
	InitialValues::g_b73e40 = "Me";
	for (WOL::TUser const & user : {W21w::User("Op", 1), W21w::User("me"), W21w::User("Bob"), W21w::User("Cat", 2)}) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
	WOL::PingQueue.Insert(Wstring("old"), 0);
	WOL::Queue_User_Pings();
	Check("queued: not the operator, not the player", Queued() == std::vector<std::string>{"old", "Bob", "Cat"});
	WOL::Queue_User_Pings();
	Check("queued again", Queued() == std::vector<std::string>{"old", "Bob", "Cat", "Bob", "Cat"});
	Check("the users kept", WOL::Users.Count == 4);
	WOL::Users.Clear();
	WOL::PingQueue.Clear();
	WOL::Queue_User_Pings();
	Check("no users: nothing", WOL::PingQueue.Count == 0);
}

} // namespace

int main()
{
	TestQueue();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
