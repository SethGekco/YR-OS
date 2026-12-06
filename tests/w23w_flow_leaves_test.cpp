// VERIFIES 0x77C940
// VERIFIES 0x7AD2F0
// VERIFIES 0x7AD310
// VERIFIES 0x7AD330
// VERIFIES 0x7AD350
// VERIFIES 0x77D1F0
// VERIFIES 0x798340
// VERIFIES 0x79CE70
// VERIFIES 0x789500
// VERIFIES 0x77DC90
//
// The small shared pieces of the online flow (wave 23w, fork C1), expected
// values by hand from the disassembly: the BuddyFinds start-up initializer
// (an empty list at the start of main); the name's scalar deleting
// destructor (four copies: the name emptied, freed with bit 0, `this`
// answered); SimpleWonlineDialogControl's plain destructor (a stack
// control made and gone, nothing else); Reset_Events (the eighteen events
// reset in order); Find_Next_Buddy (the error event when the channel list
// asked for does not come; the events reset and list 0x29 asked with
// pings; a failed ask sets abort then error; the buddies copied; a find
// younger than 5 seconds waits; else the first buddy taken and asked for);
// Store_Nick (the slot holding the nick, else the first free one, else the
// session's LastNickSlot moving on, 32 back to 1, -1 as 1 and 0 storing
// nothing; SetNick with the mangle flag, SetNickLocale); Launch_Browser
// (no program: TXT_NOBROWSER; the question answered no: nothing started;
// confirmed: the temporary .html file written and gone, "[open] url" run,
// the pumps and waits until the program ends, the game's window to the
// front).
#include "w24u_b_standins.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/process.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"
#include "w19n_fakechat.h"
#include "w20w_strings.h"
#include "w22w_box.h"
#include "wol/channellist.h"
#include "wol/dialogcontrols.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/lists.h"
#include "wol/shell.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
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

char EventMarks[18];
std::vector<int> Resets;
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

struct Chat : W19nFakeChat
{
	std::vector<std::pair<int, int>> ListAsks;
	long ListAnswer = 0;
	std::vector<std::string> Finds;
	std::map<int, std::string> Nicks; // slot -> nick ("" an empty nick)
	std::vector<int> FailedSlots;     // GetNick answers 1
	std::vector<std::string> NickSets;
	std::vector<std::pair<int, int>> LocaleSets;
	WOL::IChat * Earlier = nullptr;

	Chat() : Earlier(WOL::Chat) { WOL::Chat = this; }
	~Chat() { WOL::Chat = Earlier; }

	long OPENYR_SYSTEM_CALL RequestChannelList(int type, int autoping) override
	{
		ListAsks.emplace_back(type, autoping);
		return ListAnswer;
	}
	long OPENYR_SYSTEM_CALL RequestFind(WOL::TUser * user) override
	{
		Finds.emplace_back(user->name);
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetNick(int slot, char ** nick, char ** pass) override
	{
		for (int failed : FailedSlots) {
			if (failed == slot) {
				return 1;
			}
		}
		auto const found = Nicks.find(slot);
		if (found != Nicks.end()) {
			*nick = const_cast<char *>(found->second.c_str());
			*pass = const_cast<char *>("pw");
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetNick(int slot, char * nick, char * pass, int mangle) override
	{
		NickSets.push_back(std::to_string(slot) + " " + nick + " " + pass + " " + std::to_string(mangle));
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetNickLocale(int slot, int locale) override
	{
		LocaleSets.emplace_back(slot, locale);
		return 0;
	}
};

void TestDestroyName()
{
	Wstring stack("buddy");
	Check("destroy name: this answered, emptied", WOL::Destroy_Name(&stack, 0) == &stack && stack.Length() == 0);
	Wstring * const heap = new Wstring("gone");
	Check("destroy name: deleted with bit 0", WOL::Destroy_Name(heap, 1) == heap); // freed (asan / leak checks)
	WOL::List<Wstring> list;
	list.Insert(Wstring("a"), 0);
	list.Insert(Wstring("b"), 1);
	list.Remove(0);
	Check("destroy name: a list's remove", list.Count == 1 && std::strcmp(list.Items[0].PeekBuffer(), "b") == 0);
	list.Clear();
	Check("destroy name: a list's clear", list.Count == 0);
	::operator delete(static_cast<void *>(list.Items));
}

void TestControl()
{
	{
		SimpleWonlineDialogControl control;
		Check("control: made", control.ResultValue == 0 && !control.Done);
	} // 0x77D1F0
	Check("control: gone, nothing else", true);
}

void TestResetEvents()
{
	Resets.clear();
	WOL::Reset_Events();
	std::vector<int> all;
	for (int i = 0; i < 18; ++i) {
		all.push_back(i);
	}
	Check("reset events: all eighteen in order", Resets == all);
}

void Set_Buddies(std::vector<char const *> const & names)
{
	WOL::Buddies.Clear();
	for (char const * name : names) {
		WOL::Buddies.Insert(Wstring(name), WOL::Buddies.Count);
	}
}

unsigned WaitAnswer = 0;
unsigned On_Wait(void * const *, unsigned, unsigned)
{
	return WaitAnswer;
}

void TestFindNextBuddy()
{
	Chat chat;
	char waitDialog = 0;
	// A channel list asked and not coming (the wait aborted): the error
	// event only, nothing asked.
	WOL::ChannelListRequests.Insert(7, 0);
	UI::DialogStack[0] = UI::DialogStackEntry{&waitDialog, 0xC4};
	UI::DialogCount = 1;
	WOL::WaitEventsHandler = &On_Wait;
	WaitAnswer = 0; // EV_ABORT
	Sets.clear();
	Resets.clear();
	WOL::FindStepTime = 0;
	WOL::Find_Next_Buddy();
	Check("find: the list not there: the error event", Sets == std::vector<int>{5} && chat.ListAsks.empty()
		&& chat.Finds.empty() && WOL::FindStepTime != 0);
	WOL::WaitEventsHandler = nullptr;
	WOL::ChannelListRequests.Clear();
	UI::DialogCount = 0;
	WOL::AwaitedAnswers = 0;

	// The ask fails: abort, then error.
	Sets.clear();
	Resets.clear();
	chat.ListAnswer = 1;
	WOL::Find_Next_Buddy();
	Check("find: the ask fails: abort, error", Sets == std::vector<int>{0, 5} && Resets.size() == 18
		&& chat.ListAsks == std::vector<std::pair<int, int>>{{0x29, 1}});
	chat.ListAnswer = 0;
	WOL::ChannelListRequests.Clear();

	// Two buddies: the first asked for, the second left.
	Set_Buddies({"ann", "bob"});
	WOL::BuddyFinds.Insert(Wstring("old"), 0);
	WOL::BuddyFindName.ReleaseBuffer();
	WOL::LastFindTime = 0;
	Sets.clear();
	WOL::Find_Next_Buddy();
	Check("find: the first buddy asked", chat.Finds == std::vector<std::string>{"ann"} && Sets.empty());
	Check("find: the rest kept, the name kept", WOL::BuddyFinds.Count == 1
		&& std::strcmp(WOL::BuddyFinds.Items[0].PeekBuffer(), "bob") == 0
		&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "ann") == 0 && WOL::LastFindTime != 0);
	WOL::ChannelListRequests.Clear();

	// Again at once: the list filled again, no ask (less than 5 s).
	WOL::Find_Next_Buddy();
	Check("find: too soon: no ask, the list refilled", chat.Finds.size() == 1 && WOL::BuddyFinds.Count == 2
		&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "ann") == 0);
	WOL::ChannelListRequests.Clear();

	// Long ago: the name emptied, the first asked again.
	WOL::LastFindTime -= 10;
	WOL::Find_Next_Buddy();
	Check("find: later: asked again", chat.Finds == std::vector<std::string>{"ann", "ann"});
	WOL::ChannelListRequests.Clear();

	// No buddies: the name emptied, nothing asked.
	Set_Buddies({});
	WOL::LastFindTime -= 10;
	WOL::Find_Next_Buddy();
	Check("find: no buddies: the name emptied", chat.Finds.size() == 2 && WOL::BuddyFindName.Length() == 0
		&& WOL::BuddyFinds.Count == 0);
	WOL::ChannelListRequests.Clear();
	WOL::BuddyFinds.Clear();
}

void TestStoreNick()
{
	Chat chat;
	SessionClass & session = SessionClass::Instance;
	chat.Nicks = {{1, "zed"}, {2, ""}, {3, "me"}};
	Check("nick: the slot holding it", WOL::Store_Nick("me", "secret", true, 4) == 3
		&& chat.NickSets == std::vector<std::string>{"3 me secret 1"}
		&& chat.LocaleSets == std::vector<std::pair<int, int>>{{3, 4}});
	Check("nick: else the first free (empty) slot", WOL::Store_Nick("new", "p", false, 2) == 2
		&& chat.NickSets.back() == "2 new p 0");
	chat.Nicks = {{1, "a"}, {2, "b"}, {3, "c"}, {4, "d"}, {5, "e"}, {6, "f"}};
	chat.FailedSlots = {5};
	Check("nick: a slot whose ask fails is free", WOL::Store_Nick("new", "p", false, 0) == 5);
	chat.FailedSlots.clear();
	for (int slot = 1; slot <= 32; ++slot) {
		chat.Nicks[slot] = "n" + std::to_string(slot);
	}
	session.LastNickSlot = 32;
	Check("nick: all full: the last slot", WOL::Store_Nick("x", "p", false, 0) == 32 && session.LastNickSlot == 1);
	session.LastNickSlot = -1;
	Check("nick: -1 is 1", WOL::Store_Nick("x", "p", false, 0) == 1 && session.LastNickSlot == 2);
	std::size_t const sets = chat.NickSets.size();
	session.LastNickSlot = 0;
	Check("nick: slot 0 stores nothing", WOL::Store_Nick("x", "p", false, 0) == 0 && session.LastNickSlot == 1
		&& chat.NickSets.size() == sets);
	session.LastNickSlot = 0;
}

// The browser stand-ins.
std::string FoundFile;
std::string FoundText;
int FindAnswer = 31;
int On_Find(char const * file, char const *, char * program)
{
	FoundFile = file;
	FoundText.clear();
	if (std::FILE * stream = std::fopen(file, "r")) {
		char buffer[64] = {};
		std::size_t const read = std::fread(buffer, 1, sizeof(buffer) - 1, stream);
		FoundText.assign(buffer, read);
		std::fclose(stream);
	}
	std::strcpy(program, "browser.exe");
	return FindAnswer;
}
std::vector<std::string> Started;
char Process = 0;
// The WOL shell's start: no flags, a zeroed start-up information, the
// thread's handle not asked for ("?" in front otherwise).
void * On_Create(char const * application, char const * commandLine, unsigned flags, bool ownStartupInfo,
	void ** thread)
{
	Started.push_back(std::string(flags == 0 && !ownStartupInfo && thread == nullptr ? "" : "?") + application + "|"
		+ commandLine);
	return &Process;
}
int ExitChecks = 0;
int On_Exit(void *, unsigned * code)
{
	++ExitChecks;
	*code = ExitChecks < 3 ? 0x103 : 0;
	return 1;
}
std::vector<unsigned> Sleeps;
std::vector<void *> Fronts;
std::vector<std::pair<void *, int>> Shows;

void TestLaunchBrowser()
{
	char gameWindow = 0;
	void * const earlierWindow = Game::hWnd;
	Game::hWnd = &gameWindow;
	WOL::ShellFindExecutableHandler = &On_Find;
	Platform::CreateProcessHandler = &On_Create;
	WOL::ShellGetExitCodeHandler = &On_Exit;
	Platform::SleepHandler = [](unsigned milliseconds) { Sleeps.push_back(milliseconds); };
	Platform::ForegroundWindowHandler = [](void * window) {
		Fronts.push_back(window);
		return 1;
	};
	auto const earlierShow = Platform::ShowWindowHandler;
	Platform::ShowWindowHandler = [](void * window, int command) {
		Shows.emplace_back(window, command);
		return 1;
	};
	{
		// No program for .html files.
		W22wBox::Scope box;
		WOL::Launch_Browser("http://x/", true);
		Check("browser: none: TXT_NOBROWSER", box.Texts() == std::vector<std::u16string>{u"no browser"}
			&& box.Boxes[0].Dialog == 0xD0 && Started.empty());
		Check("browser: the file written, then gone", FoundText == "<title>Hi there.</title>"
			&& FoundFile.size() > 5 && FoundFile.compare(FoundFile.size() - 5, 5, ".html") == 0
			&& std::fopen(FoundFile.c_str(), "r") == nullptr);
	}
	FindAnswer = 42;
	{
		// Asked, answered no (button 7).
		W22wBox::Scope box(7);
		WOL::Launch_Browser("http://x/", false);
		Check("browser: asked, no: nothing started", box.Texts() == std::vector<std::u16string>{u"launch?"}
			&& box.Boxes[0].Dialog == 0x126 && Started.empty());
	}
	{
		// Asked, yes: started.
		W22wBox::Scope box(6);
		int const pumps = MessagePumpCount;
		WOL::Launch_Browser("http://x/", false);
		Check("browser: yes: started with [open]", Started == std::vector<std::string>{"browser.exe|[open] http://x/"});
		// Three rounds (still active twice), each with a 500 ms sleep and
		// two pumps; one pump before the idle wait, one after the loop,
		// two around the bring-to-front, ten at the end.
		Check("browser: waited until it ended", ExitChecks == 3
			&& Sleeps == std::vector<unsigned>{500, 500, 500, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100}
			&& MessagePumpCount - pumps == 1 + 6 + 1 + 2 + 10);
		// (The message box's own window shown and fronted before.)
		Check("browser: the game's window to the front, restored", !Fronts.empty() && Fronts.back() == &gameWindow
			&& !Shows.empty() && Shows.back() == std::make_pair(static_cast<void *>(&gameWindow), 9)
			&& std::count(Fronts.begin(), Fronts.end(), static_cast<void *>(&gameWindow)) == 1);
	}
	{
		// Confirmed, and the game's window on top: one round, no front.
		Started.clear();
		Sleeps.clear();
		Fronts.clear();
		Shows.clear();
		ExitChecks = 10;
		WOL::ShellGetTopWindowHandler = [](void *) -> void * { return Game::hWnd; };
		W22wBox::Scope box;
		WOL::Launch_Browser("page", true);
		Check("browser: confirmed: no question, one round", box.Boxes.empty() && Started.size() == 1 && Sleeps.size() == 11
			&& Fronts.empty() && Shows.empty());
		WOL::ShellGetTopWindowHandler = nullptr;
	}
	WOL::ShellFindExecutableHandler = nullptr;
	Platform::CreateProcessHandler = nullptr;
	WOL::ShellGetExitCodeHandler = nullptr;
	Platform::SleepHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::ShowWindowHandler = earlierShow;
	Game::hWnd = earlierWindow;
}

} // namespace

int main()
{
	Check("initializer: BuddyFinds empty", WOL::BuddyFinds.Count == 0 && WOL::BuddyFinds.Capacity == 0
		&& WOL::BuddyFinds.Items == nullptr);

	W20wStrings::Scope strings({{"TXT_NOBROWSER", u"no browser"}, {"TXT_LAUNCHBROWSER", u"launch?"},
		{"TXT_REQ_CHANLIST", u"asking"}});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::ResetEventHandler = [](void * event) {
		Resets.push_back(Index_Of(event));
		return true;
	};
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(Index_Of(event));
		return true;
	};

	TestDestroyName();
	TestControl();
	TestResetEvents();
	TestFindNextBuddy();
	TestStoreNick();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	TestLaunchBrowser();
#endif

	WOL::ResetEventHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::Buddies.Clear();
	if (failures == 0) {
		std::printf("w23w_flow_leaves_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
