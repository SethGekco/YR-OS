// The executable's two copies of Request_Channel_List with the type fixed
// (wave 26, w26b14): the lobbies' (type 0, no ping) and this program's
// games' (type 0x29, the ping as given). With nothing outstanding: the
// eighteen events reset, the chat object asked with the type and ping,
// the type appended to ChannelListRequests and true without a wait; the
// chat object's refusal sets the abort event and answers false with the
// list unchanged; with the wait the list's own wait answers (the channel
// list's event: true). The waiting dialog's stage is w23d's; the chat
// object is W21w's recorder. Expected values by hand from the
// disassembly (both are 0x77F320's steps with the constants in place).
// VERIFIES 0x77F520
// VERIFIES 0x77F710
#include "w24u_b_standins.h"
#include "platform/window.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/channellist.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"

#include <cstdint>
#include <cstdio>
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

char EventMarks[18];
std::vector<int> Resets;
std::vector<int> Sets;
std::vector<unsigned> Script;
int Waits = 0;

int Index_Of(void * event)
{
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			return i;
		}
	}
	return -1;
}

unsigned On_Wait(void * const *, unsigned, unsigned)
{
	++Waits;
	if (Script.empty()) {
		return 0xFFFFFFFFu;
	}
	unsigned const answer = Script.front();
	Script.erase(Script.begin());
	return answer;
}

std::vector<int> Requests()
{
	std::vector<int> types;
	for (int i = 0; i < WOL::ChannelListRequests.Count; ++i) {
		types.push_back(WOL::ChannelListRequests.Items[i]);
	}
	return types;
}

void Reset()
{
	Resets.clear();
	Sets.clear();
	Script.clear();
	Waits = 0;
	WOL::ChannelListRequests.Clear();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_REQ_CHANLIST", u"Asking"}, {"TXT_CANT_CONNECT", u"No server"}});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = [](void * event) {
		Resets.push_back(Index_Of(event));
		return true;
	};
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(Index_Of(event));
		return true;
	};
	W23dStage::Install();
	W21w::Chat chat;
	std::vector<int> all(18);
	for (int i = 0; i < 18; ++i) {
		all[i] = i;
	}

	// The lobbies, no wait.
	Reset();
	Check("lobbies: true", WOL::Request_Lobby_List(false));
	Check("lobbies: the eighteen events reset", Resets == all);
	Check("lobbies: asked for type 0, ping 0", chat.ListAsks == std::vector<std::pair<int, int>>{{0, 0}});
	Check("lobbies: type 0 kept", Requests() == std::vector<int>{0});
	Check("lobbies: no wait, no event set", Waits == 0 && Sets.empty());

	// The games with the ping, no wait.
	Reset();
	chat.ListAsks.clear();
	Check("games: true", WOL::Request_Game_List(true, false));
	Check("games: asked for type 0x29, ping 1", chat.ListAsks == std::vector<std::pair<int, int>>{{0x29, 1}});
	Check("games: type 0x29 kept", Requests() == std::vector<int>{0x29} && Resets == all);
	Check("games: no wait", Waits == 0 && Sets.empty());

	// The games without the ping.
	Reset();
	chat.ListAsks.clear();
	Check("games, no ping: true", WOL::Request_Game_List(false, false));
	Check("games, no ping: ping 0", chat.ListAsks == std::vector<std::pair<int, int>>{{0x29, 0}});

	// The refusals: the abort set, nothing kept.
	Reset();
	chat.ListAsks.clear();
	chat.ListResult = static_cast<long>(0x80004005u);
	Check("lobbies refused: false", !WOL::Request_Lobby_List(false));
	Check("lobbies refused: the abort set, nothing kept", Sets == std::vector<int>{WOL::EventAbort}
		&& Requests().empty() && Resets.size() == 18);
	Reset();
	Check("games refused: false", !WOL::Request_Game_List(true, true));
	Check("games refused: the abort set, no wait", Sets == std::vector<int>{WOL::EventAbort} && Requests().empty()
		&& Waits == 0);
	chat.ListResult = 0;

	// With the wait: the list's own wait answers (the channel list's event).
	Reset();
	Script = {3};
	Check("lobbies waited: true", WOL::Request_Lobby_List(true));
	Check("lobbies waited: kept, one wait", Requests() == std::vector<int>{0} && Waits == 1);
	Reset();
	Script = {3};
	Check("games waited: true", WOL::Request_Game_List(false, true));
	Check("games waited: kept, one wait", Requests() == std::vector<int>{0x29} && Waits == 1);

	// Outstanding: the earlier list waited for first; its failure (a wait
	// answer past the events) ends the call before anything is asked.
	Reset();
	chat.ListAsks.clear();
	int const earlier = 0x29;
	WOL::ChannelListRequests.Insert(earlier, 0);
	Script = {0x12};
	Check("outstanding, failed: false", !WOL::Request_Lobby_List(false));
	Check("outstanding, failed: one wait, nothing asked", Waits == 1 && chat.ListAsks.empty() && Resets.empty()
		&& Requests() == std::vector<int>{0x29});

	Reset();
	W23dStage::Remove();
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::AwaitedAnswers = 0;
	if (failures == 0) {
		std::printf("w26b14_channellist: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
