// The online code's waiting dialog (wave 22w): its art loaded once
// (WAITCYLO.SHP found in the test's own directory, no palette there: the
// palette and convert untouched), the modal wait (to the front and 0x4A9
// both ways, shown, the service closing it with 2, every waiting message
// dispatched while the dialog stays, a Sleep(0) a round, the result
// UI::DialogResult), the dialog procedure (not in the ledger: no VERIFIES
// line for it), the text setter, an answer's arrival and
// WOL::Show_Wait_Message (the dialog opened when needed, the text to its
// control 0x5B2, AwaitedAnswers, the focus given back, the modal wait
// until the answers come in its Sleep(0)). The windows are stand-ins
// answered through the Platform handlers; the dialog resource is any
// non-null pointer. The browser dialog (0x773E90, real since wave 23w) is
// seen asking for its template 0x131.
// Expected values by hand from the disassembly.
// VERIFIES 0x72CBA0
// VERIFIES 0x7759E0
// VERIFIES 0x792E90
// VERIFIES 0x792EC0
// VERIFIES 0x792BE0
#include "w24u_b_standins.h"
#include "game/globals.h"
#include "platform/com.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/waitdialog.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

char lobby = 0;
char lobbyInput = 0;
char waiting = 0;    // a waiting dialog already up
char made = 0;       // the waiting dialog CreateDialogIndirect makes
char madeText = 0;   // its control 0x5B2
char waitingText = 0;
char waitingInput = 0;
char madeAnim = 0;   // its control 0x7A9
char dialogTemplate = 0;
char abortEvent = 0;

void * Item(void * dialog, int id)
{
	if (dialog == &lobby && id == 0x540) {
		return &lobbyInput;
	}
	if (dialog == &waiting) {
		return id == 0x5B2 ? &waitingText : id == 0x540 ? &waitingInput : nullptr;
	}
	if (dialog == &made) {
		return id == 0x5B2 ? &madeText : id == 0x7A9 ? &madeAnim : nullptr;
	}
	return nullptr;
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	std::string Text; // for 0x4B2
	bool operator==(Sent const & other) const
	{
		return Window == other.Window && Message == other.Message && WParam == other.WParam
			&& (Message == 0x4B2 ? Text == other.Text : LParam == other.LParam);
	}
};
std::vector<Sent> sent;
std::vector<void *> focused;
std::vector<std::pair<void *, int>> shown;
std::vector<void *> foreground;
std::vector<void *> validated;
std::vector<void *> eventsSet;
int zeroSleeps = 0;
unsigned answerInSleep = 0; // the bits that come in a Sleep(0)
std::deque<Platform::Message> queue;
int creates = 0;

void Stack(std::vector<std::pair<void *, int>> const & dialogs)
{
	UI::DialogCount = 0;
	for (auto const & dialog : dialogs) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{dialog.first, dialog.second};
	}
	UI::TopDialog = dialogs.empty() ? nullptr : dialogs.back().first;
	UI::TopDialogValue = dialogs.empty() ? 0 : dialogs.back().second;
}

void Fresh()
{
	sent.clear();
	focused.clear();
	shown.clear();
	foreground.clear();
	validated.clear();
	eventsSet.clear();
	zeroSleeps = 0;
	answerInSleep = 0;
	queue.clear();
	creates = 0;
	Platform_TranslatedMessages().clear();
	Platform_DispatchedMessages().clear();
	Platform_PostedMessages().clear();
	WOL::AwaitedAnswers = 0;
	WOL::ChatMuted = false;
}

void Install()
{
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									   std::intptr_t lParam) -> std::intptr_t {
		Sent record{window, message, wParam, lParam, {}};
		if (message == 0x4B2) {
			record.Text = Narrow(reinterpret_cast<WideChar const *>(lParam));
		}
		sent.push_back(record);
		return 0;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		focused.push_back(window);
		return nullptr;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		shown.emplace_back(window, command);
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void * window) {
		foreground.push_back(window);
		return 1;
	};
	Platform::ValidateRectHandler = [](void * window, void const *) {
		validated.push_back(window);
		return 1;
	};
	Platform::SetEventHandler = [](void * event) {
		eventsSet.push_back(event);
		return true;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		if (milliseconds == 0) {
			++zeroSleeps;
			if (answerInSleep != 0) {
				WOL::Answer_Arrived(answerInSleep);
			}
		}
	};
	Platform::PeekWindowMessageHandler = [](Platform::Message * message, void *, unsigned, unsigned,
											 unsigned remove) -> int {
		if (queue.empty()) {
			return 0;
		}
		*message = queue.front();
		if (remove != 0) {
			queue.pop_front();
		}
		return 1;
	};
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return &dialogTemplate; };
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		++creates;
		return proc == &WOL::Wait_Dialog_Proc ? &made : nullptr;
	};
}

void Uninstall()
{
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::ValidateRectHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	Platform::SleepHandler = nullptr;
	Platform::PeekWindowMessageHandler = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
}

void TestArt()
{
	::mkdir("w22w_waitdialog.d", 0755);
	Check("art: the directory", ::chdir("w22w_waitdialog.d") == 0);
	if (std::FILE * const file = std::fopen("WAITCYLO.SHP", "wb")) {
		std::fputs("SHAPE", file);
		std::fclose(file);
	}
	OwnerDraw::WaitCycloLoaded = false;
	OwnerDraw::WaitCycloShape = nullptr;
	OwnerDraw::Load_Wait_Cyclo();
	// A shape file is kept by the archive cache (MixFileClass::Retrieve
	// hands out its reference object), so only that one was found.
	Check("art: the shape found", OwnerDraw::WaitCycloShape != nullptr);
	Check("art: no palette file, nothing made", OwnerDraw::WaitCycloPalette == nullptr
		&& OwnerDraw::WaitCycloConvert == nullptr);
	Check("art: loaded", OwnerDraw::WaitCycloLoaded);
	// Loaded once: the file gone, the shape kept.
	SHPStruct * const first = OwnerDraw::WaitCycloShape;
	std::remove("WAITCYLO.SHP");
	OwnerDraw::Load_Wait_Cyclo();
	Check("art: not read again", OwnerDraw::WaitCycloShape == first);
	Check("art: back out", ::chdir("..") == 0);
	::rmdir("w22w_waitdialog.d");
}

int serviceCalls = 0;
int serviceTrueAt = 0;
bool Service()
{
	++serviceCalls;
	return serviceCalls == serviceTrueAt;
}

Platform::Message Queued(unsigned id)
{
	Platform::Message message{};
	message.Id = id;
	return message;
}

void TestModal()
{
	// Two messages waiting; the service closes the dialog in its second
	// call (result 2).
	Fresh();
	Stack({{&lobby, 0x113}, {&waiting, 0xC4}});
	queue = {Queued(0x100), Queued(0x101)};
	serviceCalls = 0;
	serviceTrueAt = 2;
	int const pumps = MessagePumpCount;
	int const result = WOL::Run_Modal_Dialog(&waiting, &Service, 0, true, true);
	Check("modal: the service's close", result == 2 && UI::DialogResult == 2 && UI::DialogCount == 1);
	Check("modal: two rounds", serviceCalls == 2 && zeroSleeps == 2 && MessagePumpCount == pumps + 2);
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("modal: both messages", Platform_DispatchedMessages().size() == 2
		&& Platform_DispatchedMessages()[0].Id == 0x100 && Platform_DispatchedMessages()[1].Id == 0x101
		&& Platform_TranslatedMessages().size() == 2);
#endif
	Check("modal: to the front, shown", !foreground.empty() && foreground.front() == &waiting
		&& !shown.empty() && shown.front() == std::make_pair(static_cast<void *>(&waiting), 1));
	Check("modal: 0x4A9 on and off", !sent.empty() && sent.front() == Sent{&waiting, 0x4A9, 0, 1, {}}
		&& sent.back() == Sent{&waiting, 0x4A9, 0, 0, {}});

	// Not on the stack: nothing but the result.
	Fresh();
	Stack({{&lobby, 0x113}});
	UI::DialogResult = 7;
	serviceCalls = 0;
	Check("modal: not up", WOL::Run_Modal_Dialog(&waiting, &Service, 0, false, false) == 7);
	Check("modal: not up, nothing done", serviceCalls == 0 && sent.empty() && shown.empty() && foreground.empty()
		&& zeroSleeps == 0);

	// A message's dispatch takes the dialog away (closed as the message is
	// handed out): the next message stays queued; no service.
	Fresh();
	Stack({{&lobby, 0x113}, {&waiting, 0xC4}});
	queue = {Queued(0x200), Queued(0x201)};
	Platform::PeekWindowMessageHandler = [](Platform::Message * message, void *, unsigned, unsigned,
											 unsigned) -> int {
		if (queue.empty()) {
			return 0;
		}
		*message = queue.front();
		queue.pop_front();
		UI::CloseDialog(&waiting, 5);
		return 1;
	};
	Check("modal: closed by a message", WOL::Run_Modal_Dialog(&waiting, nullptr, 0, false, false) == 5);
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("modal: one message", Platform_DispatchedMessages().size() == 1 && queue.size() == 1
		&& zeroSleeps == 1 && sent.size() == 1 && sent[0].Message == 0x4B0);
#endif
	Install();
}

void TestProc()
{
	Fresh();
	void * const dialog = &made;
	Platform::Timer_Set(dialog, 0x45, 1);
	int const kills = Platform::Timer_Kills;
	Check("proc: WM_DESTROY", WOL::Wait_Dialog_Proc(dialog, 0x2, 0, 0) == 0 && Platform::Timer_Kills == kills + 1
		&& !Platform::Timer_Running);
	Check("proc: WM_PAINT validated", WOL::Wait_Dialog_Proc(dialog, 0xF, 0, 0) == 0
		&& validated == std::vector<void *>{dialog});
	Check("proc: WM_ERASEBKGND", WOL::Wait_Dialog_Proc(dialog, 0x14, 0, 0) == 1);
	Check("proc: WM_INITDIALOG", WOL::Wait_Dialog_Proc(dialog, 0x110, 0, 0) == 0 && sent.empty());
	// 0x497: 0x4A9 (0, 1), the timer for WaitDialogDelay, two posts to the
	// animation control.
	Check("proc: 0x497", WOL::Wait_Dialog_Proc(dialog, 0x497, 0, 0) == 0);
	Check("proc: 0x497 message", sent == std::vector<Sent>{{dialog, 0x4A9, 0, 1, {}}});
	Check("proc: 0x497 timer", Platform::Timer_Running && Platform::Timer_Window == dialog && Platform::Timer_ID == 0x45
		&& Platform::Timer_Delay == 7000);
	Check("proc: 0x497 posts", Platform_PostedMessages().size() == 2 && Platform_PostedMessages()[0].Window == &madeAnim
		&& Platform_PostedMessages()[0].Id == 0x4D5 && Platform_PostedMessages()[1].Id == 0x4D3);
	// WM_TIMER: another id nothing; 0x45 shown and the timer killed.
	Check("proc: other timer", WOL::Wait_Dialog_Proc(dialog, 0x113, 0x44, 0) == 0 && shown.empty()
		&& Platform::Timer_Running);
	Check("proc: timer 0x45", WOL::Wait_Dialog_Proc(dialog, 0x113, 0x45, 0) == 0
		&& shown == std::vector<std::pair<void *, int>>{{dialog, 5}} && !Platform::Timer_Running);
	// WM_COMMAND: 0x58D sets EV_ABORT and closes with 1; 0x58E opens the
	// browser on NetStatus; others nothing. The high word is not looked
	// at.
	Stack({{&lobby, 0x113}, {&made, 0xC4}});
	void * const earlier = WOL::Events[WOL::EventAbort];
	WOL::Events[WOL::EventAbort] = &abortEvent;
	Check("proc: cancel", WOL::Wait_Dialog_Proc(dialog, 0x111, 0x1058D, 0) == 0);
	Check("proc: cancel's event and close", eventsSet == std::vector<void *>{&abortEvent} && UI::DialogCount == 1
		&& UI::DialogResult == 1);
	WOL::Events[WOL::EventAbort] = earlier;
	// The browser dialog (0x773E90, real since wave 23w): its template
	// 0x131 asked for and the dialog made (the stand-in makes none, so the
	// browser stops there).
	static std::vector<std::uintptr_t> asked;
	asked.clear();
	creates = 0;
	int const stacked = UI::DialogCount;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		asked.push_back(reinterpret_cast<std::uintptr_t>(name));
		return &dialogTemplate;
	};
	Check("proc: status", WOL::Wait_Dialog_Proc(dialog, 0x111, 0x58E, 0) == 0);
	Check("proc: other command", WOL::Wait_Dialog_Proc(dialog, 0x111, 0x58F, 0) == 0);
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return &dialogTemplate; };
	Check("proc: the browser dialog asked for", asked == std::vector<std::uintptr_t>{0x131} && creates == 1
		&& UI::DialogCount == stacked);
	Check("proc: other message", WOL::Wait_Dialog_Proc(dialog, 0x200, 0, 0) == 0);
	Platform::Timer_Kill(dialog, 0x45);
}

void TestTextAndAnswers()
{
	// The text to the waiting dialog's control 0x5B2; none without it.
	Fresh();
	Stack({{&lobby, 0x113}, {&waiting, 0xC4}});
	WOL::Set_Wait_Text(u"hello");
	Check("text: sent", sent == std::vector<Sent>{{&waitingText, 0x4B2, 0, 0, "hello"}});
	Fresh();
	Stack({{&lobby, 0x113}});
	WOL::Set_Wait_Text(u"hello");
	Check("text: no dialog, nothing", sent.empty());

	// Two awaited: one comes, the dialog stays; the focus to the top's
	// input (the waiting dialog's).
	Fresh();
	Stack({{&lobby, 0x113}, {&waiting, 0xC4}});
	WOL::AwaitedAnswers = 0x41;
	WOL::Answer_Arrived(0x40);
	Check("answer: one left", WOL::AwaitedAnswers == 0x01 && UI::DialogCount == 2
		&& focused == std::vector<void *>{&waitingInput});
	// The last: closed with 0, the lobby the focus (the close), then its
	// input.
	focused.clear();
	UI::DialogResult = 9;
	WOL::Answer_Arrived(0x01);
	Check("answer: closed", WOL::AwaitedAnswers == 0 && UI::DialogCount == 1 && UI::DialogResult == 0
		&& focused == std::vector<void *>{&lobby, &lobbyInput});
	// No waiting dialog: the bits kept, only the focus.
	Fresh();
	WOL::AwaitedAnswers = 0x8;
	WOL::Answer_Arrived(0x8);
	Check("answer: no dialog", WOL::AwaitedAnswers == 0x8 && focused == std::vector<void *>{&lobbyInput});
}

void TestShow()
{
	// Already up: the bit added, the text sent; an empty text not.
	Fresh();
	Stack({{&lobby, 0x113}, {&waiting, 0xC4}});
	WOL::AwaitedAnswers = 0x1;
	WOL::Show_Wait_Message(0x4, WideWstring(u"more"), false);
	Check("up: bit added, text", WOL::AwaitedAnswers == 0x5 && sent == std::vector<Sent>{{&waitingText, 0x4B2, 0, 0, "more"}});
	sent.clear();
	WOL::Show_Wait_Message(0x8, WideWstring(), false);
	Check("up: empty text not sent", WOL::AwaitedAnswers == 0xD && sent.empty() && creates == 0);

	// Not up, bit 0: nothing opened, no wait (nothing awaited).
	Fresh();
	Stack({{&lobby, 0x113}});
	WOL::Show_Wait_Message(0, WideWstring(u"x"), true);
	Check("bit 0: nothing", creates == 0 && sent.empty() && zeroSleeps == 0 && WOL::AwaitedAnswers == 0);

	// Not up: opened (the art loaded first), registered, the text sent
	// even when empty, the bits set to `bit`, the lobby's input the focus
	// back; not waiting.
	Fresh();
	Stack({{&lobby, 0x113}});
	OwnerDraw::WaitCycloLoaded = false;
	WOL::AwaitedAnswers = 0x10; // replaced, not added to
	WOL::Show_Wait_Message(0x2, WideWstring(), false);
	Check("open: made and pushed", creates == 1 && UI::DialogCount == 2 && UI::DialogStack[1].Window == &made
		&& UI::DialogStack[1].Value == 0xC4 && OwnerDraw::WaitCycloLoaded);
	Check("open: the bits", WOL::AwaitedAnswers == 0x2);
	bool textSent = false;
	for (Sent const & message : sent) {
		textSent = textSent || (message.Window == &madeText && message.Message == 0x4B2 && message.Text.empty());
	}
	Check("open: the (empty) text sent", textSent);
	Check("open: the lobby's input last", !focused.empty() && focused.back() == &lobbyInput);
	Check("open: not shown, no wait", zeroSleeps == 0);

	// Not up and waiting: opened, then the modal wait (the online pump as
	// its service) until the answer comes in its first Sleep(0).
	Fresh();
	Stack({{&lobby, 0x113}});
	answerInSleep = 0x40;
	WOL::Show_Wait_Message(0x40, WideWstring(u"leaving"), true);
	Check("wait: one round, closed", zeroSleeps == 1 && UI::DialogCount == 1 && WOL::AwaitedAnswers == 0);
	Check("wait: 0x4A9 on and off", !sent.empty() && sent.back() == Sent{&made, 0x4A9, 0, 0, {}});
	bool on = false;
	for (Sent const & message : sent) {
		on = on || message == Sent{&made, 0x4A9, 0, 1, {}};
	}
	Check("wait: 0x4A9 on", on);
}

} // namespace

int main()
{
	Install();
	TestArt();
	TestModal();
	TestProc();
	TestTextAndAnswers();
	TestShow();
	Stack({});
	Uninstall();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
