// A channel list asked for (wave 24w): with no request outstanding the
// eighteen events are reset, the chat object asked (type and ping), the
// type appended to ChannelListRequests and true answered without a wait;
// the chat object's refusal sets the abort event and answers false with
// the list unchanged; with a request outstanding the earlier list is
// waited for first and its failure (a wait answer past the events) ends
// the call before anything is asked; with `wait` the list's own wait is
// the answer (the channel list's event: true). The waiting dialog (0xC4)
// is up on the w23d stage; the chat object is W21w's recorder. Expected
// values by hand from the disassembly.
// VERIFIES 0x77F320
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

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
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

	// Nothing outstanding, no wait.
	Reset();
	Check("asked: true", WOL::Request_Channel_List(0x29, true, false));
	std::vector<int> all(18);
	for (int i = 0; i < 18; ++i) {
		all[i] = i;
	}
	Check("asked: the eighteen events reset", Resets == all);
	Check("asked: the chat object asked", chat.ListAsks == std::vector<std::pair<int, int>>{{0x29, 1}});
	Check("asked: the type kept", Requests() == std::vector<int>{0x29});
	Check("asked: no wait, no event set", Waits == 0 && Sets.empty());

	// Outstanding: the earlier list waited for; its wait ends past the
	// events (false, nothing else), so nothing is asked.
	void * const wait = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC4)), &Quiet_Proc, 0);
	UI::RegisterWindow(wait, 0xC4);
	Check("the waiting dialog up", UI::FindDialog(0xC4) == wait);
	Reset();
	Script = {0x12};
	Check("outstanding, failed: false", !WOL::Request_Channel_List(0, false, false));
	Check("outstanding, failed: one wait, nothing asked", Waits == 1 && chat.ListAsks.size() == 1 && Resets.empty()
		&& Requests() == std::vector<int>{0x29});

	// The refusal (nothing outstanding).
	WOL::ChannelListRequests.Clear();
	Reset();
	chat.ListResult = static_cast<long>(0x80004005u);
	Check("refused: false", !WOL::Request_Channel_List(0, false, false));
	Check("refused: asked with ping 0", chat.ListAsks.size() == 2 && chat.ListAsks[1] == std::pair<int, int>(0, 0));
	Check("refused: the abort set, nothing kept", Sets == std::vector<int>{WOL::EventAbort} && Requests().empty()
		&& Resets.size() == 18);
	chat.ListResult = 0;

	// With the wait: the list's own wait answers (the channel list's event).
	Reset();
	Script = {3};
	Check("waited: true", WOL::Request_Channel_List(0x29, false, true));
	Check("waited: kept, one wait", Requests() == std::vector<int>{0x29} && Waits == 1);

	WOL::ChannelListRequests.Clear();
	W23dStage::Remove();
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::AwaitedAnswers = 0;
	if (failures == 0) {
		std::printf("w24w_channelrequest: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
