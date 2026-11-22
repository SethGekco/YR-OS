// The wait for the channel list (wave 22w, WOL pass): WOL::Get_Channel_List.
// Expected values by hand from the disassembly: TXT_REQ_CHANLIST to the
// waiting dialog (0xC4, up already: bit 1 added, the text to its control
// 0x5B2); the eighteen events waited on 100 ms at a time (the wait a
// stand-in answering from a script), the pump after each time-out; the
// channel list's event (3) true, the abort (0) and the error (5) false,
// an abandoned one (0x80 + i) as its event, any other waited past (each
// event that came reset); a failed wait false; past the events (0x12)
// false with nothing else; 301 time-outs over the whole wait (more than
// 30 seconds) TXT_CANT_CONNECT in ErrorText and the abort event set. Each
// answer but the last two drops bit 1 (the dialog closed when it was the
// last) and gives the input field (0x540) of the dialog then on top the
// focus.
// VERIFIES 0x77F120
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/wol.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "wol/channellist.h"
#include "wol/eventsinks.h"

#include <cstdint>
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

char Lobby = 0;    // the lobby (0x113)
char Wait = 0;     // the waiting dialog (0xC4)
char Input = 0;    // the lobby's input field (0x540)
char Message = 0;  // the waiting dialog's text (0x5B2)
char EventMarks[18] = {};

std::vector<unsigned> Script; // the waits' answers, in order (then failed)
std::size_t Waits = 0;
bool WaitArgs = true;          // every wait on the eighteen events, 100 ms
std::vector<int> Resets;       // the events reset, by index
std::vector<int> Sets;         // the events set, by index
std::vector<void *> Focused;
std::vector<void *> Destroyed;
std::u16string Shown;          // the text sent to 0x5B2

int Index_Of(void * event)
{
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			return i;
		}
	}
	return -1;
}

unsigned On_Wait(void * const * events, unsigned count, unsigned milliseconds)
{
	WaitArgs = WaitArgs && events == WOL::Events && count == 18 && milliseconds == 100;
	unsigned const answer = Waits < Script.size() ? Script[Waits] : 0xFFFFFFFFu;
	++Waits;
	return answer;
}

void * On_Item(void * dialog, int id)
{
	if (dialog == &Lobby && id == 0x540) {
		return &Input;
	}
	if (dialog == &Wait && id == 0x5B2) {
		return &Message;
	}
	return nullptr;
}

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == &Message && message == 0x4B2) {
		Shown.clear();
		for (auto const * c = reinterpret_cast<WideChar const *>(lParam); *c != 0; ++c) {
			Shown.push_back(static_cast<char16_t>(*c));
		}
	}
	return 0;
}

// The lobby with the waiting dialog over it; the records cleared.
void Start(std::vector<unsigned> const & script, unsigned awaited = 0)
{
	UI::DialogCount = 0;
	UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&Lobby, 0x113};
	UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&Wait, 0xC4};
	UI::TopDialog = &Wait;
	UI::TopDialogValue = 0xC4;
	WOL::AwaitedAnswers = awaited;
	Script = script;
	Waits = 0;
	WaitArgs = true;
	Resets.clear();
	Sets.clear();
	Focused.clear();
	Destroyed.clear();
	Shown.clear();
	WOL::ErrorText[0] = 0;
}

bool Closed()
{
	return Destroyed == std::vector<void *>{&Wait} && UI::DialogCount == 1 && UI::TopDialog == &Lobby;
}

std::u16string Error()
{
	std::u16string text;
	for (WideChar const * c = WOL::ErrorText; *c != 0; ++c) {
		text.push_back(static_cast<char16_t>(*c));
	}
	return text;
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
	Platform::DialogItemHandler = &On_Item;
	Platform::SendMessageHandler = &On_Send;
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Platform::DestroyWindowHandler = [](void * window) {
		Destroyed.push_back(window);
		return 1;
	};

	// Two time-outs (a pump each), then the list.
	Start({0x102, 0x102, 3});
	int pumps = MessagePumpCount;
	bool answer = WOL::Get_Channel_List();
	Check("list: true", answer);
	Check("list: the text shown, bit 1 awaited then dropped", Shown == u"Asking" && WOL::AwaitedAnswers == 0);
	Check("list: three waits, two pumps", Waits == 3 && WaitArgs && MessagePumpCount - pumps == 2);
	Check("list: its event reset", Resets == std::vector<int>{3});
	Check("list: the dialog closed, the lobby's input focused", Closed() && !Focused.empty()
		&& Focused.back() == &Input);

	// Another answer awaited: the dialog stays.
	Start({3}, 2);
	Check("list, another bit: true", WOL::Get_Channel_List());
	Check("list, another bit: kept", WOL::AwaitedAnswers == 2 && Destroyed.empty() && UI::DialogCount == 2);

	// Other events waited past; an abandoned error ends it.
	Start({7, 0x102, 0x85});
	pumps = MessagePumpCount;
	Check("abandoned error: false", !WOL::Get_Channel_List());
	Check("abandoned error: 7 and 5 reset, one pump", Resets == std::vector<int>{7, 5} && MessagePumpCount - pumps == 1
		&& Closed());

	// The abort.
	Start({0});
	Check("abort: false, reset, closed", !WOL::Get_Channel_List() && Resets == std::vector<int>{0} && Closed());

	// The wait failed (the script's end).
	Start({});
	Check("failed: false, closed, focused", !WOL::Get_Channel_List() && Resets.empty() && Closed()
		&& Focused.back() == &Input);

	// Past the events: false, nothing else.
	Start({0x12});
	Check("past the events: false only", !WOL::Get_Channel_List() && Resets.empty() && Destroyed.empty()
		&& WOL::AwaitedAnswers == 1 && Focused.empty());

	// 301 time-outs over the whole wait (another event between): the
	// message, the abort set, the dialog left.
	std::vector<unsigned> script(200, 0x102);
	script.push_back(9);
	script.insert(script.end(), 101, 0x102);
	script.push_back(3); // never reached
	Start(script);
	pumps = MessagePumpCount;
	Check("time-out: false", !WOL::Get_Channel_List());
	Check("time-out: 302 waits, 300 pumps", Waits == 302 && MessagePumpCount - pumps == 300);
	Check("time-out: the message, the abort set", Error() == u"No server" && Sets == std::vector<int>{0}
		&& Resets == std::vector<int>{9});
	Check("time-out: the dialog left", Destroyed.empty() && WOL::AwaitedAnswers == 1 && Focused.empty());

	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22w_channellist: all passed\n");
	return 0;
}
