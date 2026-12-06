// The buddy list dialog's procedure WOL::Buddy_List_Proc (0x79E520) and the
// add-a-buddy dialog's WOL::Add_Buddy_Proc (0x79DFE0), dialog procedures
// in the ledger since wave 25b, on the stage of tests/w23d_stage.h
// with W21w's chat and net-util objects. Expected values by hand from the
// disassembly (0x79DFE0 to 0x79E520, 0x79E520 to 0x79F140). Covered: the
// control kept from WM_INITDIALOG; WM_DESTROY (both timers killed, the
// observer choice saved to RA2MD.INI, so the test runs in its own .d);
// WM_PAINT and WM_ERASEBKGND 1; the start message (the columns, the
// refresh button's pictures, the lists and tables emptied, the buddy list
// asked for, the search stepped outside quick match kinds, the ladder
// queries refilled and sent, timer 0); WM_TIMER 0 (too soon, refused, the
// next buddy asked for, too soon after the last ask) and 0x704; WM_COMMAND
// once the control is done; the line box; the page button (the page reply
// dialog run modally, closed from the pump); host, join and back; the
// list's selection and double click by the buddy's state; add (the add
// dialog run and closed); remove; refresh; the observer choices. The add
// dialog: the start message, 0x4DA, the name box, cancel, add (refused,
// taken, the next ask too soon). The cut of a long name runs only under
// Fixes (AddBuddyFindNameBound, BuddyListFindNameBound). Wave 25b: the
// buddy list's out-of-line copies no caller reaches (wol/buddyfinds.cpp):
// the page reply dialog run (0x79BE70), the page and button checks
// (0x79BED0, 0x79BF50), the next find asked for (0x79C3A0), a buddy added
// by name (0x79C650) and through the chat object (0x79C8D0), the search
// restarted (0x79D4E0) and a channel found by name (0x79F0A0).
// VERIFIES 0x79E520
// VERIFIES 0x79ED90
// VERIFIES 0x79DFE0
// VERIFIES 0x79BE70
// VERIFIES 0x79BED0
// VERIFIES 0x79BF50
// VERIFIES 0x79C3A0
// VERIFIES 0x79C650
// VERIFIES 0x79C8D0
// VERIFIES 0x79D4E0
// VERIFIES 0x79F0A0
#include "w24u_b_standins.h" // the input manager and scale base
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/dialogcontrol.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/buddylistscreen.h"
#include "wol/channellist.h"
#include "wol/dialogcontrols.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/sinkpages.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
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

// The hidden surface the dialog frame is drawn on (as in
// tests/w24w_buddylistscreen_test.cpp).
struct Frame : BSurface
{
	Frame()
		: BSurface(64, 48)
	{
	}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

void Frame_Setup()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	DSurface::Hidden = new Frame;
}

// The chat object: the buddy list asked for answers with the buddies
// named in Answering (as the sink would), and the adds are kept.
struct Chat : W21w::Chat
{
	int BuddyLists = 0;
	std::vector<std::string> Answering;
	std::vector<std::string> Adds;
	std::vector<std::string> Deletes;
	long OPENYR_SYSTEM_CALL RequestBuddyList() override
	{
		++BuddyLists;
		for (std::string const & name : Answering) {
			WOL::Buddies.Insert(Wstring(name.c_str()), WOL::Buddies.Count);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestBuddyAdd(WOL::TUser * user) override
	{
		Adds.emplace_back(user->name);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestBuddyDelete(WOL::TUser * user) override
	{
		Deletes.emplace_back(user->name);
		return 0;
	}
};

// The list box's (0x689) rows and selection; the line box's (0x540) text
// (narrow); the observer button's (0x760) check.
std::vector<std::string> Rows;
std::intptr_t Selected = -1;
std::string LineText;
std::intptr_t ObserverCheck = 0;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x689)) {
		switch (message) {
		case 0x188: // LB_GETCURSEL
			return Selected;
		case 0x18B: // LB_GETCOUNT
			return static_cast<std::intptr_t>(Rows.size());
		case 0x18A: // LB_GETTEXTLEN
			return wParam < Rows.size() ? static_cast<std::intptr_t>(Rows[wParam].size()) : -1;
		case 0x4B7: // the narrow text
			if (wParam < Rows.size()) {
				std::strcpy(reinterpret_cast<char *>(lParam), Rows[wParam].c_str());
				return static_cast<std::intptr_t>(Rows[wParam].size());
			}
			return -1;
		default:
			return 0;
		}
	}
	if (window == W23dStage::Item(0x540)) {
		if (message == 0x0E) { // WM_GETTEXTLENGTH
			return static_cast<std::intptr_t>(LineText.size());
		}
		if (message == 0x4B5) { // the narrow text, at most wParam characters
			std::size_t const size = LineText.size() < wParam ? LineText.size() : wParam - 1;
			char * const out = reinterpret_cast<char *>(lParam);
			std::memcpy(out, LineText.data(), size);
			out[size] = 0;
			return static_cast<std::intptr_t>(size);
		}
	}
	if (window == W23dStage::Item(0x760) && message == 0xF0) { // BM_GETCHECK
		return ObserverCheck;
	}
	return 0;
}

// The stage's dialogs are given WM_INITDIALOG as they are made, so that the
// procedures keep their controls; the page reply and add dialogs are closed
// from the pump (their close and cancel buttons), once each.
void * (*StageCreate)(void *, void const *, void *, Platform::DialogProc, std::intptr_t) = nullptr;
void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

std::vector<int> PostedClicks;
int Post(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (message == 0xF5) {
		PostedClicks.push_back(Platform::Get_Dialog_Control_Id(window));
	}
	return 1;
}

std::size_t PressedAt = 0;

void Fresh()
{
	W23dStage::Opened.clear();
	PressedAt = 0;
}

void Install()
{
	W23dStage::Install([](int) {
		if (W23dStage::Opened.empty() || W23dStage::Opened.size() == PressedAt) {
			return;
		}
		unsigned const made = W23dStage::Opened.back().Template;
		if (made == 0x11E || made == 0x115) {
			PressedAt = W23dStage::Opened.size();
			W23dStage::Press(0x686);
		}
	});
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	W23dStage::Answer = &Answer;
	Platform::PostMessageHandler = &Post;
}

// The buddy list dialog: the stage's first window, its control kept from
// WM_INITDIALOG (the init data's +4).
void * const Buddy = &W23dStage::Windows[7];
SimpleWonlineDialogControl * Control = nullptr;

void Init_Dialog(SimpleWonlineDialogControl & control)
{
	Control = &control;
	unsigned char data[16] = {};
	std::intptr_t const word = reinterpret_cast<std::intptr_t>(&control);
	std::memcpy(data + 4, &word, sizeof word);
	WOL::Buddy_List_Proc(Buddy, 0x110, 0, reinterpret_cast<std::intptr_t>(data));
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Buddy_List_Proc(Buddy, message, wParam, lParam);
}

std::intptr_t Command(int id, unsigned code = 0, void * control = nullptr)
{
	return Send(0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		control != nullptr ? reinterpret_cast<std::intptr_t>(control) : reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

// A call of `kind` logged (any lParam; LoggedWith: that lParam too).
bool Logged(char kind, void * window, unsigned message, std::uintptr_t wParam)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == kind && call.Window == window && call.Message == message && call.WParam == wParam) {
			return true;
		}
	}
	return false;
}

bool LoggedWith(char kind, void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == kind && call.Window == window && call.Message == message && call.WParam == wParam
			&& call.LParam == lParam) {
			return true;
		}
	}
	return false;
}

bool Enabled(int id, int state)
{
	return Logged('E', W23dStage::Item(id), 0, static_cast<std::uintptr_t>(state));
}

std::vector<std::string> Names(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer());
	}
	return names;
}

void Clear_Buddies()
{
	WOL::Buddies.Clear();
	WOL::BuddyFinds.Clear();
	WOL::LadderQueries.Clear();
	WOL::Clear_Table(WOL::BuddyStates);
	WOL::Clear_Table(WOL::BuddyChannels);
	WOL::BuddyFindName.ReleaseBuffer();
}

int Now()
{
	return static_cast<int>(std::time(nullptr));
}

char EventMarks[18];
std::vector<int> Sets;

void TestBuddyMessages(Chat & chat, W21w::NetUtil & netUtil)
{
	// WM_PAINT on a window the owner-drawn code does not know (no frame
	// drawn): 1.
	void * const plain = &W23dStage::Windows[5];
	Check("WM_PAINT: 1", WOL::Buddy_List_Proc(plain, 0xF, 0, 0) == 1);
	Check("WM_ERASEBKGND: 1", WOL::Buddy_List_Proc(plain, 0x14, 0, 0) == 1);
	SimpleWonlineDialogControl control;
	Init_Dialog(control);
	Check("init: the control kept", Platform::Get_Window_Long(Buddy, 8) == reinterpret_cast<std::intptr_t>(&control));
	Check("an unknown message: 0", Send(0x1234) == 0);

	// The start message.
	Clear_Buddies();
	WOL::Buddies.Insert(Wstring("old"), 0);
	WOL::BuddyFinds.Insert(Wstring("old"), 0);
	WOL::LadderQueries.Insert(Wstring("stale"), 0);
	WOL::BuddyStates.Insert(Wstring("old"), 3);
	WOL::BuddyChannels.Insert(Wstring("old"), WOL::TChannel{});
	chat.Answering = {"pal", "sam"};
	SessionClass::Instance.unknown_0C = 3; // a quick match kind: no search step
	WOL::FindStepTime = 17;
	W23dStage::Log.clear();
	Platform::Timer_Sets = 0;
	Check("start: 0", Send(0x497) == 0);
	void * const list = W23dStage::Item(0x689);
	Check("start: the six columns", LoggedWith('S', list, 0x4A6, 202, 4) && LoggedWith('S', list, 0x4A6, 0, 0xD2)
		&& LoggedWith('S', list, 0x4A6, 0, 0xE3) && LoggedWith('S', list, 0x4A6, 0, 0xF0)
		&& LoggedWith('S', list, 0x4A6, 155, 0x101) && LoggedWith('S', list, 0x4A6, 0, 0x1A0));
	bool pictures = false;
	bool pressed = false;
	for (W23dStage::Call const & call : W23dStage::Log) {
		pictures = pictures || (call.Window == W23dStage::Item(0x704) && call.Message == 0x49C);
		pressed = pressed || (call.Window == W23dStage::Item(0x704) && call.Message == 0x4AA);
	}
	Check("start: the refresh button's pictures", pictures && pressed);
	Check("start: the buddy list asked for, the old ones gone", chat.BuddyLists == 1
		&& Names(WOL::Buddies) == std::vector<std::string>({"pal", "sam"}) && WOL::BuddyFinds.Count == 0
		&& WOL::BuddyStates.Count == 0 && WOL::BuddyChannels.Count == 0);
	Check("start: no search step at kind 3", WOL::FindStepTime == 17);
	Check("start: the ladders of the buddies asked for", WOL::LadderQueries.Count == 0
		&& netUtil.LadderLists.size() == 1 && netUtil.LadderLists[0].find(" pal:sam ") != std::string::npos);
	Check("start: timer 0 every second", Platform::Timer_Sets == 1 && Platform::Timer_Window == Buddy
		&& Platform::Timer_ID == 0 && Platform::Timer_Delay == 1000);

	// Outside the quick match kinds the search is stepped too.
	chat.Answering.clear();
	SessionClass::Instance.unknown_0C = 0;
	WOL::ChannelListRequests.Count = 0;
	chat.ListAsks.clear();
	int const before = Now();
	Send(0x497);
	Check("start, kind 0: the search stepped", WOL::FindStepTime >= before && !chat.ListAsks.empty()
		&& chat.ListAsks.back().first == 0x29);
	WOL::ChannelListRequests.Count = 0;

	// WM_TIMER 0.
	Clear_Buddies();
	WOL::Buddies.Insert(Wstring("pal"), 0);
	WOL::Buddies.Insert(Wstring("sam"), 1);
	chat.ListAsks.clear();
	chat.Finds.clear();
	WOL::FindStepTime = Now();
	Check("timer, too soon: 0", Send(0x113, 0) == 0);
	Check("timer, too soon: nothing asked", chat.ListAsks.empty() && WOL::BuddyFinds.Count == 0);
	WOL::FindStepTime = Now() - 31;
	chat.ListResult = 1;
	Sets.clear();
	Check("timer, refused: 0", Send(0x113, 0) == 0);
	Check("timer, refused: EventError set, the step time now", chat.ListAsks.size() == 1
		&& chat.ListAsks[0] == std::make_pair(0x29, 1) && !Sets.empty() && Sets.back() == WOL::EventError
		&& WOL::FindStepTime >= Now() - 1 && WOL::BuddyFinds.Count == 0);
	chat.ListResult = 0;
	WOL::ChannelListRequests.Count = 0;
	WOL::FindStepTime = 0;
	Check("timer: 0", Send(0x113, 0) == 0);
	Check("timer: the first buddy asked for, the rest still to find", chat.Finds == std::vector<std::string>{"pal"}
		&& std::string(WOL::BuddyFindName.PeekBuffer()) == "pal" && Names(WOL::BuddyFinds) == std::vector<std::string>{"sam"}
		&& WOL::LastFindTime >= Now() - 1);
	WOL::ChannelListRequests.Count = 0;
	WOL::FindStepTime = 0;
	Check("timer, the last ask too new: 0", Send(0x113, 0) == 0);
	Check("timer, the last ask too new: refilled, nothing asked", chat.Finds.size() == 1
		&& Names(WOL::BuddyFinds) == std::vector<std::string>({"pal", "sam"}) && std::string(WOL::BuddyFindName.PeekBuffer()) == "pal");
	WOL::ChannelListRequests.Count = 0;
	WOL::LastFindTime = Now() - 5;
	WOL::FindStepTime = 0;
	Send(0x113, 0);
	Check("timer, the last ask 5 seconds old: asked again", chat.Finds == std::vector<std::string>({"pal", "pal"}));
	WOL::ChannelListRequests.Count = 0;

	W23dStage::Log.clear();
	Platform::Timer_Kills = 0;
	Platform::Timer_Set(Buddy, 0x704, 3000);
	Check("timer 0x704: 0", Send(0x113, 0x704) == 0);
	Check("timer 0x704: killed, refresh enabled", Platform::Timer_Kills == 1 && !Platform::Timer_Running && Enabled(0x704, 1));
	W23dStage::Log.clear();
	Check("another timer: nothing", Send(0x113, 5) == 0 && W23dStage::Log.empty());

	// WM_DESTROY.
	Platform::Timer_Kills = 0;
	Game::ObserverMode = 1;
	std::remove("RA2MD.INI");
	Check("destroy: 0", Send(0x2) == 0);
	Check("destroy: both timers killed", Platform::Timer_Kills == 2);
	std::FILE * const ini = std::fopen("RA2MD.INI", "r");
	std::string text;
	if (ini != nullptr) {
		char line[128];
		while (std::fgets(line, sizeof line, ini) != nullptr) {
			text += line;
		}
		std::fclose(ini);
	}
	Check("destroy: the observer choice saved", text.find("ObserverMode=1") != std::string::npos);
	Game::ObserverMode = 0;
	Clear_Buddies();
}

void TestBuddyCommands(Chat & chat)
{
	SimpleWonlineDialogControl control;
	Init_Dialog(control);

	// The line box.
	W23dStage::Log.clear();
	LineText = "pal";
	Check("line: 0", Command(0x540, 0x300) == 0);
	Check("line: add enabled", Enabled(0x702, 1));
	W23dStage::Log.clear();
	LineText = "";
	Command(0x540, 0x300);
	Check("no line: add disabled", Enabled(0x702, 0));
	W23dStage::Log.clear();
	Command(0x540, 0x400);
	Check("another notification: nothing", W23dStage::Log.empty());

	// Host, join and back end the control.
	Check("host: 0", Command(0x62B) == 0);
	Check("host: the control ended with 0x62B", control.Done && control.ResultValue == 0x62B);
	W23dStage::Log.clear();
	LineText = "pal";
	Command(0x540, 0x300);
	Check("done: commands do nothing", W23dStage::Log.empty());
	SimpleWonlineDialogControl join;
	Init_Dialog(join);
	Command(0x62D);
	Check("join: ended with 0x62D", join.Done && join.ResultValue == 0x62D);
	SimpleWonlineDialogControl back;
	Init_Dialog(back);
	Command(0x686);
	Check("back: ended with 0x686", back.Done && back.ResultValue == 0x686);

	SimpleWonlineDialogControl rest;
	Init_Dialog(rest);
	W23dStage::Log.clear();
	Check("another id: 0", Command(0x3ED) == 0 && W23dStage::Log.empty());

	// The list's selection.
	Clear_Buddies();
	Rows = {"pal", "sam"};
	Selected = -1;
	InitialValues::g_b76e24 = "x";
	W23dStage::Log.clear();
	Check("no selection: 0", Command(0x689, 1) == 0);
	Check("no selection: released, remove, join and page disabled", InitialValues::g_b76e24.Length() == 0
		&& Enabled(0x703, 0) && Enabled(0x62D, 0) && Enabled(0x5C2, 0));
	Selected = 1;
	W23dStage::Log.clear();
	Command(0x689, 1);
	Check("a buddy without a state: remove only", std::string(InitialValues::g_b76e24.PeekBuffer()) == "sam"
		&& Enabled(0x703, 1) && Enabled(0x62D, 0) && Enabled(0x5C2, 0));
	WOL::BuddyStates.Insert(Wstring("sam"), 2);
	W23dStage::Log.clear();
	Command(0x689, 1);
	Check("an offline buddy (2): no page", Enabled(0x703, 1) && Enabled(0x5C2, 0));
	int * state = WOL::BuddyStates.Find(Wstring("sam"));
	*state = 3;
	W23dStage::Log.clear();
	Command(0x689, 1);
	Check("an online buddy (3): page", Enabled(0x703, 1) && Enabled(0x62D, 0) && Enabled(0x5C2, 1));
	*state = -1;
	W23dStage::Log.clear();
	Command(0x689, 1);
	Check("a state below 0: page", Enabled(0x5C2, 1));
	*state = 4; // in a chat channel: he can be joined
	W23dStage::Log.clear();
	Command(0x689, 1);
	Check("a buddy in a chat channel: join and page", Enabled(0x62D, 1) && Enabled(0x5C2, 1));

	// The double click.
	W23dStage::Log.clear();
	Check("double click, joinable: 0", Command(0x689, 2) == 0);
	Check("double click, joinable: join clicked", Logged('S', W23dStage::Item(0x62D), 0xF5, 0)
		&& !Logged('S', W23dStage::Item(0x5C2), 0xF5, 0));
	*state = 3;
	W23dStage::Log.clear();
	Command(0x689, 2);
	Check("double click, online: page clicked", Logged('S', W23dStage::Item(0x5C2), 0xF5, 0)
		&& !Logged('S', W23dStage::Item(0x62D), 0xF5, 0));
	*state = 1;
	W23dStage::Log.clear();
	Command(0x689, 2);
	Check("double click, find disabled (1): nothing", W23dStage::Calls('S').empty());
	InitialValues::g_b76e24 = "nobody";
	W23dStage::Log.clear();
	Command(0x689, 2);
	Check("double click, no state: nothing", W23dStage::Calls('S').empty());
	InitialValues::g_b76e24.ReleaseBuffer();
	W23dStage::Log.clear();
	Command(0x689, 2);
	Check("double click, no selection: nothing", W23dStage::Calls('S').empty());
	W23dStage::Log.clear();
	Check("the list, another notification: 0", Command(0x689, 3) == 0 && W23dStage::Log.empty());

	// Remove.
	Clear_Buddies();
	WOL::Buddies.Insert(Wstring("pal"), 0);
	WOL::Buddies.Insert(Wstring("sam"), 1);
	Rows = {"pal", "sam"};
	Selected = -1;
	W23dStage::Log.clear();
	Check("remove, nothing chosen: 0", Command(0x703) == 0 && chat.Deletes.empty() && Names(WOL::Buddies).size() == 2);
	Selected = 0;
	InitialValues::g_b76e24 = "pal";
	W23dStage::Log.clear();
	Check("remove: 0", Command(0x703) == 0);
	Check("remove: the buddy gone, the server told", Names(WOL::Buddies) == std::vector<std::string>{"sam"}
		&& chat.Deletes == std::vector<std::string>{"pal"});
	Check("remove: the row deleted, the selection emptied", Logged('S', W23dStage::Item(0x689), 0x182, 0)
		&& InitialValues::g_b76e24.Length() == 0);

	// Refresh.
	WOL::ChannelListRequests.Count = 0;
	chat.ListAsks.clear();
	chat.Finds.clear();
	WOL::BuddyFindName.ReleaseBuffer();
	W23dStage::Log.clear();
	Platform::Timer_Sets = 0;
	char button = 0;
	Check("refresh: 0", Command(0x704, 0, &button) == 0);
	Check("refresh: the button disabled, the list asked for, sam asked for", Logged('E', &button, 0, 0)
		&& chat.ListAsks.size() == 1 && chat.Finds == std::vector<std::string>{"sam"} && WOL::FindStepTime >= Now() - 1);
	Check("refresh: timer 0x704 for three seconds", Platform::Timer_Sets == 1 && Platform::Timer_ID == 0x704
		&& Platform::Timer_Delay == 3000);
	WOL::ChannelListRequests.Count = 0;
	Platform::Timer_Sets = 0;
	Command(0x704, 0, &button);
	Check("refresh, the last ask too new: the timer all the same", Platform::Timer_Sets == 1 && chat.Finds.size() == 1);
	WOL::ChannelListRequests.Count = 0;
	chat.ListResult = 1;
	Sets.clear();
	Platform::Timer_Sets = 0;
	Command(0x704, 0, &button);
	Check("refresh, refused: EventError, the timer all the same", !Sets.empty() && Sets.back() == WOL::EventError
		&& Platform::Timer_Sets == 1);
	chat.ListResult = 0;
	WOL::ChannelListRequests.Count = 0;

	// The observer choices.
	ObserverCheck = 1;
	Game::ObserverMode = 0;
	Check("observer 0x760 checked: 0", Command(0x760) == 0);
	Check("observer 0x760 checked: watching", Game::ObserverMode == 1);
	Command(0x75F);
	Check("player 0x75F with 0x760 checked: playing", Game::ObserverMode == 0);
	ObserverCheck = 0;
	Command(0x75F);
	Check("player 0x75F with 0x760 clear: watching", Game::ObserverMode == 1);
	Game::ObserverMode = 0;
	Clear_Buddies();
}

void TestBuddyDialogs(Chat & chat)
{
	SimpleWonlineDialogControl control;
	Init_Dialog(control);
	WOL::ChatMuted = true; // no frame drawn while the page dialog runs

	// Page: the page reply dialog run modally until its close.
	Fresh();
	UI::DialogResult = 0;
	Check("page: 0", Command(0x5C2) == 0);
	Check("page: dialog 0x11E with the page reply procedure", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x11E && W23dStage::Opened[0].Proc == &WOL::Page_Reply_Proc);
	Check("page: brought up and shown, closed with 0x5C2", UI::DialogResult == 0x5C2
		&& LoggedWith('S', &W23dStage::Windows[0], 0x4A9, 0, 1));
	Check("page: the dialog gone", UI::FindDialog(0x11E) == nullptr);

	// Add: the add dialog run until its cancel; the list refreshed.
	Fresh();
	W23dStage::Log.clear();
	Check("add: 0", Command(0x702) == 0);
	Check("add: dialog 0x115 with the add procedure", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x115 && W23dStage::Opened[0].Proc == &WOL::Add_Buddy_Proc);
	Check("add: the dialog gone, the list refreshed", UI::FindDialog(0x115) == nullptr
		&& LoggedWith('S', W23dStage::Item(0x689), 0x49D, 0, 1));
	WOL::ChatMuted = false;
	static_cast<void>(chat);
}

// The add dialog, called directly on a stage window of its own.
void * const Adder = &W23dStage::Windows[6];

std::intptr_t Add(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Add_Buddy_Proc(Adder, message, wParam, lParam);
}

std::intptr_t Add_Command(int id, unsigned code = 0)
{
	return Add(0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

void TestAddBuddy(Chat & chat, W21w::NetUtil & netUtil)
{
	SimpleWonlineDialogControl control;
	unsigned char data[16] = {};
	std::intptr_t const word = reinterpret_cast<std::intptr_t>(&control);
	std::memcpy(data + 4, &word, sizeof word);
	Add(0x110, 0, reinterpret_cast<std::intptr_t>(data));
	Check("add init: the control kept", Platform::Get_Window_Long(Adder, 8) == word);
	void * const plain = &W23dStage::Windows[5];
	Check("add: WM_PAINT 1, WM_ERASEBKGND 1, others 0", WOL::Add_Buddy_Proc(plain, 0xF, 0, 0) == 1
		&& WOL::Add_Buddy_Proc(plain, 0x14, 0, 0) == 1 && Add(0x1234) == 0);

	W23dStage::Log.clear();
	Check("add start: 0", Add(0x497) == 0);
	void * const box = W23dStage::Item(0x540);
	Check("add start: the box limited to 9, 0x4D1, emptied; add disabled", Logged('S', box, 0xC5, 9)
		&& Logged('S', box, 0x4D1, 1) && Enabled(0x702, 0));
	bool emptied = false;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Window == box && call.Message == 0x4B4) {
			emptied = *reinterpret_cast<char const *>(call.LParam) == 0;
		}
	}
	Check("add start: emptied with the empty text", emptied);
	PostedClicks.clear();
	Check("add 0x4DA: 0", Add(0x4DA) == 0);
	Check("add 0x4DA: add clicked (posted)", PostedClicks == std::vector<int>{0x702});

	// The name box.
	InitialValues::g_b73e40 = "me";
	Clear_Buddies();
	WOL::Buddies.Insert(Wstring("Sam"), 0);
	W23dStage::Log.clear();
	LineText = "pal";
	Check("name box: 0", Add_Command(0x540, 0x300) == 0);
	Check("name box, a new name: add enabled", Enabled(0x702, 1));
	W23dStage::Log.clear();
	LineText = "sam";
	Add_Command(0x540, 0x300);
	Check("name box, a buddy already: add disabled", Enabled(0x702, 0));
	W23dStage::Log.clear();
	LineText = "a b";
	Add_Command(0x540, 0x400);
	Check("name box, a blank in it: add disabled", Enabled(0x702, 0));
	W23dStage::Log.clear();
	Add_Command(0x540, 0);
	Check("name box, notification 0: nothing", W23dStage::Log.empty());

	// Cancel.
	Add_Command(0x686);
	Check("add cancel: ended with 0x686", control.Done && control.ResultValue == 0x686);

	// Add, refused (the player's own nick).
	SimpleWonlineDialogControl refused;
	std::intptr_t const refusedWord = reinterpret_cast<std::intptr_t>(&refused);
	std::memcpy(data + 4, &refusedWord, sizeof refusedWord);
	Add(0x110, 0, reinterpret_cast<std::intptr_t>(data));
	chat.Adds.clear();
	chat.Finds.clear();
	netUtil.LadderLists.clear();
	LineText = "ME";
	W23dStage::Log.clear();
	Check("add, refused: 0", Add_Command(0x702) == 0);
	Check("add, refused: nothing told, the box emptied and repainted, ended with 0x702", chat.Adds.empty()
		&& Names(WOL::Buddies) == std::vector<std::string>{"Sam"} && netUtil.LadderLists.empty()
		&& Logged('S', box, 0x4B4, 0) && Logged('I', box, 0, 0)
		&& refused.Done && refused.ResultValue == 0x702);

	// Add, taken: told, appended to the three lists, the next ask made.
	SimpleWonlineDialogControl taken;
	std::intptr_t const takenWord = reinterpret_cast<std::intptr_t>(&taken);
	std::memcpy(data + 4, &takenWord, sizeof takenWord);
	Add(0x110, 0, reinterpret_cast<std::intptr_t>(data));
	WOL::BuddyFindName.ReleaseBuffer();
	LineText = "pal";
	Check("add: 0", Add_Command(0x702) == 0);
	Check("add: the server told", chat.Adds == std::vector<std::string>{"pal"});
	Check("add: appended to the buddies", Names(WOL::Buddies) == std::vector<std::string>({"Sam", "pal"}));
	Check("add: asked for at once, nothing left to find", chat.Finds == std::vector<std::string>{"pal"}
		&& std::string(WOL::BuddyFindName.PeekBuffer()) == "pal" && WOL::BuddyFinds.Count == 0
		&& WOL::LastFindTime >= Now() - 1);
	Check("add: his ladder asked for", WOL::LadderQueries.Count == 0 && netUtil.LadderLists.size() == 1
		&& netUtil.LadderLists[0].find(" pal ") != std::string::npos);
	Check("add: ended with 0x702", taken.Done && taken.ResultValue == 0x702);

	// Add while the last ask is new: not asked, still to find.
	SimpleWonlineDialogControl again;
	std::intptr_t const againWord = reinterpret_cast<std::intptr_t>(&again);
	std::memcpy(data + 4, &againWord, sizeof againWord);
	Add(0x110, 0, reinterpret_cast<std::intptr_t>(data));
	LineText = "cy";
	Add_Command(0x702);
	Check("add, the last ask new: told, not asked, still to find", chat.Adds.size() == 2 && chat.Finds.size() == 1
		&& Names(WOL::BuddyFinds) == std::vector<std::string>{"cy"} && netUtil.LadderLists.size() == 2);

	if constexpr (Fixes::Enabled) {
		// A name longer than a user's (9 characters) waiting to be found:
		// the executable's strcpy writes past it (FIX AddBuddyFindNameBound).
		SimpleWonlineDialogControl longer;
		std::intptr_t const longerWord = reinterpret_cast<std::intptr_t>(&longer);
		std::memcpy(data + 4, &longerWord, sizeof longerWord);
		Add(0x110, 0, reinterpret_cast<std::intptr_t>(data));
		WOL::BuddyFinds.Clear();
		WOL::BuddyFinds.Insert(Wstring("abcdefghijkl"), 0);
		WOL::BuddyFindName.ReleaseBuffer();
		LineText = "zed";
		Add_Command(0x702);
		Check("fix: the long name cut to 9", chat.Finds.size() == 2 && chat.Finds[1] == "abcdefghi");
	}
	InitialValues::g_b73e40 = "";
	Clear_Buddies();
}

void TestOutOfLine(Chat & chat, W21w::NetUtil & netUtil)
{
	// The page reply dialog run modally until its close (0x686 pressed from
	// the pump: ended with 0x5C2).
	WOL::ChatMuted = true;
	Fresh();
	W23dStage::Log.clear();
	UI::DialogResult = 0;
	WOL::Run_Page_Reply_Dialog();
	Check("run page reply: dialog 0x11E with the page reply procedure", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x11E && W23dStage::Opened[0].Proc == &WOL::Page_Reply_Proc);
	Check("run page reply: 0x4A9 (0, 1), shown, closed with 0x5C2", LoggedWith('S', &W23dStage::Windows[0], 0x4A9, 0, 1)
		&& Logged('W', &W23dStage::Windows[0], 0, 1) && UI::DialogResult == 0x5C2 && UI::FindDialog(0x11E) == nullptr);
	WOL::ChatMuted = false;

	// Can_Page_Selected_Buddy: a known state outside 0 to 2.
	Clear_Buddies();
	InitialValues::g_b76e24 = "";
	Check("can page: no selection", !WOL::Can_Page_Selected_Buddy());
	InitialValues::g_b76e24 = "sam";
	Check("can page: no state", !WOL::Can_Page_Selected_Buddy());
	WOL::BuddyStates.Insert(Wstring("sam"), 2);
	Check("can page: state 2 no", !WOL::Can_Page_Selected_Buddy());
	*WOL::BuddyStates.Find(Wstring("sam")) = 0;
	Check("can page: state 0 no", !WOL::Can_Page_Selected_Buddy());
	*WOL::BuddyStates.Find(Wstring("sam")) = 3;
	Check("can page: state 3 yes", WOL::Can_Page_Selected_Buddy());
	*WOL::BuddyStates.Find(Wstring("sam")) = -1;
	Check("can page: state -1 yes", WOL::Can_Page_Selected_Buddy());

	// Enable_Buddy_Buttons: remove (0x703) for a selection, join (0x62D) as
	// Can_Join_Selected_Buddy, page (0x5C2) as Can_Page_Selected_Buddy.
	auto const enables = [] {
		std::vector<std::pair<int, int>> out;
		for (W23dStage::Call const & call : W23dStage::Calls('E')) {
			out.emplace_back(Platform::Get_Dialog_Control_Id(call.Window), static_cast<int>(call.WParam));
		}
		return out;
	};
	*WOL::BuddyStates.Find(Wstring("sam")) = 3;
	W23dStage::Log.clear();
	WOL::Enable_Buddy_Buttons(Buddy);
	Check("buttons, state 3: remove on, join off, page on", enables()
		== std::vector<std::pair<int, int>>({{0x703, 1}, {0x62D, 0}, {0x5C2, 1}}));
	*WOL::BuddyStates.Find(Wstring("sam")) = 4;
	W23dStage::Log.clear();
	WOL::Enable_Buddy_Buttons(Buddy);
	Check("buttons, state 4 (a chat channel): all on", enables()
		== std::vector<std::pair<int, int>>({{0x703, 1}, {0x62D, 1}, {0x5C2, 1}}));
	*WOL::BuddyStates.Find(Wstring("sam")) = 1;
	W23dStage::Log.clear();
	WOL::Enable_Buddy_Buttons(Buddy);
	Check("buttons, state 1: remove on only", enables()
		== std::vector<std::pair<int, int>>({{0x703, 1}, {0x62D, 0}, {0x5C2, 0}}));
	InitialValues::g_b76e24 = "";
	W23dStage::Log.clear();
	WOL::Enable_Buddy_Buttons(Buddy);
	Check("buttons, no selection: all off", enables()
		== std::vector<std::pair<int, int>>({{0x703, 0}, {0x62D, 0}, {0x5C2, 0}}));

	// Ask_Next_Buddy_Find.
	Clear_Buddies();
	chat.Finds.clear();
	WOL::Ask_Next_Buddy_Find();
	Check("next find: nothing to find, nothing asked", chat.Finds.empty() && WOL::BuddyFindName.Length() == 0);
	WOL::BuddyFindName = "x";
	WOL::LastFindTime = Now();
	WOL::BuddyFinds.Insert(Wstring("pal"), 0);
	WOL::Ask_Next_Buddy_Find();
	Check("next find: the last ask too new, nothing", chat.Finds.empty()
		&& std::string(WOL::BuddyFindName.PeekBuffer()) == "x" && WOL::BuddyFinds.Count == 1);
	WOL::BuddyFinds.Clear();
	WOL::LastFindTime = Now() - 5;
	WOL::Ask_Next_Buddy_Find();
	Check("next find: 5 seconds old, emptied, none left", chat.Finds.empty() && WOL::BuddyFindName.Length() == 0);
	WOL::BuddyFinds.Insert(Wstring("pal"), 0);
	WOL::BuddyFinds.Insert(Wstring("sam"), 1);
	WOL::LastFindTime = 0;
	WOL::Ask_Next_Buddy_Find();
	Check("next find: the first asked for", chat.Finds == std::vector<std::string>{"pal"}
		&& std::string(WOL::BuddyFindName.PeekBuffer()) == "pal" && Names(WOL::BuddyFinds) == std::vector<std::string>{"sam"}
		&& WOL::LastFindTime >= Now() - 1);
	if constexpr (Fixes::Enabled) {
		Clear_Buddies();
		chat.Finds.clear();
		WOL::BuddyFinds.Insert(Wstring("abcdefghijkl"), 0);
		WOL::Ask_Next_Buddy_Find();
		Check("next find fix: the long name cut to 9", chat.Finds == std::vector<std::string>{"abcdefghi"});
	}

	// Add_Buddy_Name: refused, then added (the three lists and the find).
	Clear_Buddies();
	chat.Finds.clear();
	Wstring const nick = InitialValues::g_b73e40;
	InitialValues::g_b73e40 = "me";
	WOL::Add_Buddy_Name(Wstring("me"));
	WOL::Add_Buddy_Name(Wstring("a b"));
	WOL::Add_Buddy_Name(Wstring(""));
	Check("add by name: refused names, nothing", WOL::Buddies.Count == 0 && chat.Finds.empty());
	WOL::LastFindTime = 0;
	WOL::Add_Buddy_Name(Wstring("Pal"));
	Check("add by name: in the buddies and the ladder queries, asked for", Names(WOL::Buddies) == std::vector<std::string>{"Pal"}
		&& Names(WOL::LadderQueries) == std::vector<std::string>{"Pal"} && WOL::BuddyFinds.Count == 0
		&& chat.Finds == std::vector<std::string>{"Pal"} && std::string(WOL::BuddyFindName.PeekBuffer()) == "Pal");
	WOL::Add_Buddy_Name(Wstring("pal"));
	Check("add by name: a buddy already (no case), nothing", WOL::Buddies.Count == 1 && chat.Finds.size() == 1);
	WOL::Add_Buddy_Name(Wstring("sam"));
	Check("add by name: the last ask too new, queued", Names(WOL::Buddies) == std::vector<std::string>({"Pal", "sam"})
		&& Names(WOL::BuddyFinds) == std::vector<std::string>{"sam"} && chat.Finds.size() == 1);

	// Add_Buddy: the chat object told, added, the ladders asked for.
	Clear_Buddies();
	chat.Adds.clear();
	chat.Finds.clear();
	std::size_t const lists = netUtil.LadderLists.size();
	WOL::Add_Buddy(Wstring("a;b"));
	Check("add: a refused name, nothing", chat.Adds.empty() && WOL::Buddies.Count == 0 && netUtil.LadderLists.size() == lists);
	WOL::LastFindTime = 0;
	WOL::Add_Buddy(Wstring("dee"));
	Check("add: told the chat object", chat.Adds == std::vector<std::string>{"dee"});
	Check("add: a buddy, asked for", Names(WOL::Buddies) == std::vector<std::string>{"dee"}
		&& chat.Finds == std::vector<std::string>{"dee"});
	Check("add: the ladder queries sent", WOL::LadderQueries.Count == 0 && netUtil.LadderLists.size() == lists + 1
		&& netUtil.LadderLists.back().find(" dee ") != std::string::npos);
	InitialValues::g_b73e40 = nick;

	// Restart_Buddy_Search.
	Clear_Buddies();
	WOL::Buddies.Insert(Wstring("old"), 0);
	WOL::BuddyFinds.Insert(Wstring("old"), 0);
	WOL::BuddyStates.Insert(Wstring("old"), 3);
	WOL::BuddyChannels.Insert(Wstring("old"), WOL::TChannel{});
	chat.Answering = {"pal", "sam"};
	int const lists0 = chat.BuddyLists;
	SessionClass::Instance.unknown_0C = 2; // a quick match kind: no search
	WOL::FindStepTime = 17;
	chat.ListAsks.clear();
	std::size_t const ladders = netUtil.LadderLists.size();
	WOL::Restart_Buddy_Search();
	Check("restart, kind 2: emptied, the buddy list asked for", chat.BuddyLists == lists0 + 1
		&& Names(WOL::Buddies) == std::vector<std::string>({"pal", "sam"}) && WOL::BuddyFinds.Count == 0
		&& WOL::BuddyStates.Count == 0 && WOL::BuddyChannels.Count == 0);
	Check("restart, kind 2: no search, the ladders queued and sent", WOL::FindStepTime == 17 && chat.ListAsks.empty()
		&& netUtil.LadderLists.size() == ladders + 1 && netUtil.LadderLists.back().find(" pal:sam ") != std::string::npos);
	chat.Answering = {"pal", "sam"};
	Clear_Buddies();
	SessionClass::Instance.unknown_0C = 0;
	WOL::ChannelListRequests.Count = 0;
	chat.Finds.clear();
	WOL::LastFindTime = 0;
	int const before = Now();
	WOL::Restart_Buddy_Search();
	Check("restart, kind 0: the games asked for with pings, the first buddy asked", WOL::FindStepTime >= before
		&& chat.ListAsks == std::vector<std::pair<int, int>>{{0x29, 1}} && chat.Finds == std::vector<std::string>{"pal"}
		&& Names(WOL::BuddyFinds) == std::vector<std::string>{"sam"});
	WOL::ChannelListRequests.Count = 0;
	Clear_Buddies();
	chat.ListAsks.clear();
	chat.Finds.clear();
	chat.ListResult = 1;
	Sets.clear();
	WOL::Restart_Buddy_Search();
	Check("restart, refused: the error set, no find, the ladders sent", !Sets.empty() && Sets.back() == WOL::EventError
		&& chat.Finds.empty() && WOL::BuddyFinds.Count == 0 && WOL::LadderQueries.Count == 0);
	chat.ListResult = 0;
	chat.Answering.clear();
	WOL::ChannelListRequests.Count = 0;
	Clear_Buddies();

	// Find_Channel_Named: no case; zeroed when none is.
	WOL::List<WOL::TChannel> channels;
	WOL::TChannel alpha{};
	std::strcpy(alpha.name, "Alpha");
	alpha.latency = 7;
	WOL::TChannel beta{};
	std::strcpy(beta.name, "beta");
	beta.latency = 9;
	channels.Insert(alpha, 0);
	channels.Insert(beta, 1);
	WOL::TChannel out{};
	out.latency = 55;
	Check("find channel: beta (no case)", WOL::Find_Channel_Named(Wstring("BETA"), channels, &out)
		&& std::string(out.name) == "beta" && out.latency == 9);
	Check("find channel: alpha", WOL::Find_Channel_Named(Wstring("alpha"), channels, &out) && out.latency == 7);
	out.latency = 55;
	Check("find channel: none, zeroed", !WOL::Find_Channel_Named(Wstring("gamma"), channels, &out)
		&& out.name[0] == 0 && out.latency == 0);
	WOL::List<WOL::TChannel> none;
	out.latency = 55;
	Check("find channel: an empty list, zeroed", !WOL::Find_Channel_Named(Wstring("beta"), none, &out) && out.latency == 0);
	channels.Clear();
	SessionClass::Instance.unknown_0C = 0;
}

} // namespace

int main()
{
	mkdir("w25w_buddylistproc.d", 0755);
	if (chdir("w25w_buddylistproc.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};
	W20wStrings::Scope strings({{"GUI:UserProfileLabel", u"%hs"}, {"GUI:UnknownStats", u"?"}});
	Frame_Setup();
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	Install();
	Chat chat;
	W21w::NetUtil netUtil;
	std::strcpy(WOL::LadderHost, "ladder");
	TestBuddyMessages(chat, netUtil);
	TestBuddyCommands(chat);
	TestBuddyDialogs(chat);
	TestAddBuddy(chat, netUtil);
	TestOutOfLine(chat, netUtil);
	W23dStage::Remove();
	Platform::PostMessageHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	InitialValues::g_b76e24 = "";
	SessionClass::Instance.InLobby = false;
	SessionClass::Instance.unknown_0C = 0;
	DSurface::Hidden = nullptr;
	if (chdir("..") != 0) {
		return 1;
	}
	if (failures == 0) {
		std::printf("w25w_buddylistproc: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
