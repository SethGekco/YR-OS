// The chat sink's network status, slot 19 (wave 24w): while the login
// waits (AwaitingConnection) the status is kept in ConnectError and event
// 9 set; a status other than 0x4012F does nothing; the connection lost
// outside a game sets AwaitingConnection, PumpHeld and EventAbort and
// empties the channel records (no lobby dialog up: no box); in a game it
// is told once (the message list has no font here: AddMessage answers
// null), the channel records emptied and PumpHeld set; a second loss in
// the game does nothing. The sink is W20wSinks's, its slot called by its
// qualified name (the stand-in still stubs it). Expected values by hand
// from the disassembly.
// VERIFIES 0x7AA6D0
#include "rules/rulesclass.h"
#include "session/wol.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "platform/window.h"

#include <cstdio>
#include <cstring>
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

int Index_Of(void * event)
{
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			return i;
		}
	}
	return -1;
}

void Fill_Channels()
{
	std::strcpy(WOL::Channel.name, "game");
	WOL::Channel.type = 0x29;
	std::strcpy(WOL::JoiningChannel.name, "join");
	WOL::JoiningChannel.minUsers = 3;
	WOL::ChannelJoinPending = 2;
}

bool Channels_Empty()
{
	WOL::TChannel const empty{};
	return std::memcmp(&WOL::Channel, &empty, sizeof empty) == 0
		&& std::memcmp(&WOL::JoiningChannel, &empty, sizeof empty) == 0 && WOL::ChannelJoinPending == 0;
}

void Reset()
{
	Sets.clear();
	WOL::AwaitingConnection = false;
	WOL::PumpHeld = false;
	WOL::ChatMuted = false;
	WOL::ConnectError = 0;
	Fill_Channels();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_YOURE_DISCON", u"gone"}, {"TXT_WOL_CONNLOST", u"lost"}});
	RulesClass::Instance = new RulesClass;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(Index_Of(event));
		return true;
	};
	auto * const sink = new W20wSinks::ChatSink;

	// Waiting for the connection: event 9 and the status kept, nothing else.
	Reset();
	WOL::AwaitingConnection = true;
	Check("waiting: 0", sink->WOL::CChatEventSink::OnNetStatus(0x4012F) == 0);
	Check("waiting: event 9 set", Sets == std::vector<int>{9});
	Check("waiting: status kept", WOL::ConnectError == 0x4012F);
	Check("waiting: channels kept", std::strcmp(WOL::Channel.name, "game") == 0 && WOL::ChannelJoinPending == 2);
	Check("waiting: PumpHeld clear", !WOL::PumpHeld);

	// Another status: nothing.
	Reset();
	Check("other: 0", sink->WOL::CChatEventSink::OnNetStatus(0x4012E) == 0);
	Check("other: nothing", Sets.empty() && !WOL::AwaitingConnection && !WOL::PumpHeld
		&& std::strcmp(WOL::Channel.name, "game") == 0 && WOL::ConnectError == 0);

	// Lost outside a game (no lobby dialog: no box).
	Reset();
	Check("lobby: 0", sink->WOL::CChatEventSink::OnNetStatus(0x4012F) == 0);
	Check("lobby: AwaitingConnection and PumpHeld set", WOL::AwaitingConnection && WOL::PumpHeld);
	Check("lobby: EventAbort set", Sets == std::vector<int>{WOL::EventAbort});
	Check("lobby: channels emptied", Channels_Empty());

	// Lost in a game: told once.
	Reset();
	WOL::ChatMuted = true;
	Check("game: 0", sink->WOL::CChatEventSink::OnNetStatus(0x4012F) == 0);
	Check("game: PumpHeld set, not awaiting", WOL::PumpHeld && !WOL::AwaitingConnection);
	Check("game: no event", Sets.empty());
	Check("game: channels emptied", Channels_Empty());
	Fill_Channels();
	Check("game again: 0", sink->WOL::CChatEventSink::OnNetStatus(0x4012F) == 0);
	Check("game again: channels kept", std::strcmp(WOL::Channel.name, "game") == 0 && WOL::ChannelJoinPending == 2);
	Check("no stub reached", W20wSinks::Unconverted() == 0);

	// The sink is left (as the earlier sink tests leave theirs).
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	Reset();
	WOL::ChatMuted = false;
	if (failures == 0) {
		std::printf("w24w_netstatus: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
