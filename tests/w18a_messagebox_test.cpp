// The game's message box and its wait (wave 18a, foundation pass):
// WWMessageBox::Process (the template by the buttons given, the texts to
// their controls, the cursor shown for the wait and hidden back, the
// answer the dialog procedure sets, the wait ended by the main loop), the
// box's dialog procedure (the buttons, a notification, WM_MOVING), one
// round of the dialogs' wait (UI::Updated), the debug pages hidden, and a
// full DoList in a network game (EventClass::Queue_Front: the box
// TXT_QUEUE_FULL while the session counts itself suspended, the game
// stopped, an Internet game's end noted and its statistics sent). The
// Win32 dialog calls go to recorders (platform/window.h, windowops.h);
// Game::CallBack (0x48D080, real since wave 19a; seen at its in-game movie
// question, tests/w19l_callbackprobe.h) logs; SendStatisticsPacket
// (0x6C6F50, real since wave 19b) logs its send through the online object
// of tests/w19u_resultsworld.h; StandardWndProc (0x622B50, real since wave 19a)
// answers WM_COMMAND and WM_MOVING with 0, WM_ERASEBKGND with 1 and the
// WM_CTLCOLOR messages with the stock brush
// (the callback presses the box's buttons through the procedure). The
// dialog frame is drawn as in tests/w17s_dialogframe_test.cpp (its hidden
// surface logs the clear). The string table has no labels, so a text
// reads "MISSING:'label'". Expected values by hand from the disassembly.
// VERIFIES 0x5D3490
// VERIFIES 0x5D36A0
// VERIFIES 0x623120
// VERIFIES 0x5BC400
// VERIFIES 0x652230
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"
#include "w19u_resultsworld.h"

#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "game/debugpages.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <functional>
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

using V = std::vector<std::string>;
V Log;

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Hex(unsigned value)
{
	char text[16];
	std::snprintf(text, sizeof(text), "0x%X", value);
	return text;
}

// The hidden surface: logs the dialog frame's clear.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override
	{
		Log.push_back("frame");
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

// The cursor's count as WWMouseClass keeps it: hidden below 0.
struct Mouse : WWMouseClass
{
	int GetRefCount() const override { return Count; }
	void ShowCursor() override
	{
		Log.push_back("show cursor");
		if (Count < 0) {
			++Count;
		}
	}
	void HideCursor() override
	{
		Log.push_back("hide cursor");
		--Count;
	}
	int Count = 0;
};

char dialogTemplate = 0;
char dialog = 0;
char gameWindow = 0;
bool templateMissing = false;
std::intptr_t userValue = 0;
std::function<void()> OnCallback;
int CallbackRounds = 0;
Mouse * mouse = nullptr;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		Log.push_back("template " + Hex(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF)));
		return templateMissing ? nullptr : &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		Check("the box's procedure", proc == &WWMessageBox::DialogProc);
		return &dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &dialog && index == 8) {
			userValue = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &dialog && index == 8 ? userValue : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
		if (message == 0x4B2) {
			Log.push_back(Hex(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back(std::string(window == &dialog ? "show" : "show other") + " " + std::to_string(command));
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		Log.push_back(gone == &dialog ? "destroy" : "destroy?");
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

void Reset()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	Log.clear();
	templateMissing = false;
	userValue = 0;
	OnCallback = nullptr;
	CallbackRounds = 0;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.InLobby = false;
	session.Suspended = 0;
	// The session's constructor (0x6970A0) starts with CommProtocol 2,
	// under which Queue_Front rounds the frame to FrameSendRate; these
	// cases take the frame as it is.
	session.CommProtocol = 0;
	Game::IsActive = true;
	DialogFrameDirty = false;
	if (mouse != nullptr) {
		mouse->Count = 0;
	}
}

// Presses the control `id` (WM_COMMAND, notification `code`).
void Press(int id, unsigned code = 0)
{
	WWMessageBox::DialogProc(&dialog, 0x111, (static_cast<std::uintptr_t>(code) << 16) | static_cast<unsigned>(id), 0);
}

WideChar const Message[] = u"Msg";
WideChar const One[] = u"One";
WideChar const Two[] = u"Two";
WideChar const Three[] = u"Three";
WideChar const Empty[] = u"";

void TestProcess()
{
	WWMessageBox box(u" ");

	// Three buttons in a campaign: the third pressed on the first round.
	Reset();
	mouse->Count = -2;
	OnCallback = []() { Press(0x5AF); };
	int answer = box.Process(Message, One, Two, Three, false);
	Check("three: the third", answer == 2);
	Check("three: the steps", Log == V{"frame", "template 0x121", "0x5B0 Msg", "0x5AE One", "0x2 Two", "0x5AF Three",
		"show 1", "show cursor", "show cursor", "callback", "destroy", "hide cursor", "hide cursor"});
	Check("three: the cursor as it was", mouse->Count == -2 && UI::DialogCount == 0);

	// Two: template 0x120; a notification does not count; IDOK answers 1.
	Reset();
	OnCallback = []() {
		if (CallbackRounds == 1) {
			Press(0x5AE, 1); // a notification: nothing
		} else {
			Press(1);
		}
	};
	answer = box.Process(Message, One, Two, nullptr, false);
	Check("two: IDOK", answer == 1 && CallbackRounds == 2);
	Check("two: the template", Log.size() > 1 && Log[1] == "template 0x120");
	// IDCANCEL (2) answers 1 too; the cursor shown already: nothing to do.
	Reset();
	OnCallback = []() { Press(2); };
	answer = box.Process(Message, One, Two, nullptr, false);
	Check("two: IDCANCEL", answer == 1 && Log.size() == 8 && Log[6] == "callback");

	// One button: template 0xCE, its control answers 0.
	Reset();
	OnCallback = []() { Press(0x5AE); };
	answer = box.Process(nullptr, One, nullptr, nullptr, true);
	Check("one: 0", answer == 0);
	Check("one: no message text", Log == V{"frame", "template 0xCE", "0x5AE One", "show 1", "callback", "destroy"});

	// The last button given counts: only the third (empty texts are not
	// given) makes template 0x121 and a wait.
	Reset();
	OnCallback = []() { Press(0x5AF); };
	answer = box.Process(Empty, Empty, nullptr, Three, false);
	Check("third only", answer == 2 && Log == V{"frame", "template 0x121", "0x5AF Three", "show 1", "callback",
		"destroy"});

	// No button: 0 at once, no wait, the cursor left alone.
	Reset();
	mouse->Count = -1;
	answer = box.Process(Message, nullptr, Empty, nullptr, false);
	Check("no button: 0", answer == 0 && Log == V{"frame", "template 0xCE", "0x5B0 Msg", "show 1", "destroy"}
		&& mouse->Count == -1);

	// No dialog: -1, nothing more (the cursor's restore finds it as it was).
	Reset();
	mouse->Count = -1;
	templateMissing = true;
	answer = box.Process(Message, One, nullptr, nullptr, false);
	Check("no dialog: -1", answer == -1 && Log == V{"frame", "template 0xCE"} && mouse->Count == -1);

	// The game not active: the dialog frame refreshed between rounds when
	// it needs it.
	Reset();
	Game::IsActive = false;
	DialogFrameDirty = true;
	OnCallback = []() {
		if (CallbackRounds == 2) {
			Press(0x5AE);
		}
	};
	answer = box.Process(Message, One, nullptr, nullptr, false);
	Check("inactive: the frame refreshed once", answer == 0 && CallbackRounds == 2
		&& Log == V{"frame", "template 0xCE", "0x5B0 Msg", "0x5AE One", "show 1", "callback", "frame", "callback",
			"destroy"});

	// A LAN game outside the main loop with the game not active: the main
	// loop answers true at once and ends the wait unanswered.
	Reset();
	SessionClass::Instance.GameMode = 3;
	Game::IsActive = false;
	answer = box.Process(Message, One, nullptr, nullptr, false);
	Check("LAN: the main loop ends the wait", answer == -1 && CallbackRounds == 0
		&& Log == V{"frame", "template 0xCE", "0x5B0 Msg", "0x5AE One", "show 1", "destroy"});

	if constexpr (Fixes::Enabled) {
		// No mouse: the cursor left alone (the executable calls through
		// null).
		Reset();
		WWMouseClass::Instance = nullptr;
		OnCallback = []() { Press(0x5AE); };
		answer = box.Process(Message, One, nullptr, nullptr, false);
		Check("no mouse (fix)", answer == 0 && Log.size() == 7);
		WWMouseClass::Instance = mouse;
	}
}

void TestProc()
{
	Reset();
	int answer = -1;
	userValue = reinterpret_cast<std::intptr_t>(&answer);
	// StandardWndProc's answer first: WM_ERASEBKGND's 1, a WM_CTLCOLOR's
	// stock brush (with 0x5AE in wParam: not a press).
	Check("proc: StandardWndProc's answer", WWMessageBox::DialogProc(&dialog, 0x14, 0x5AE, 0) == 1 && answer == -1);
	static char brush = 0;
	Platform::StockObjectHandler = [](int index) -> void * { return index == 4 ? &brush : nullptr; };
	Check("proc: StandardWndProc's brush", WWMessageBox::DialogProc(&dialog, 0x138, 0x5AE, 0)
		== reinterpret_cast<std::intptr_t>(&brush) && answer == -1);
	Platform::StockObjectHandler = nullptr;
	Check("proc: an unknown control", WWMessageBox::DialogProc(&dialog, 0x111, 3, 0) == 0 && answer == -1);
	Check("proc: control 0", WWMessageBox::DialogProc(&dialog, 0x111, 0, 0) == 0 && answer == -1);
	Check("proc: 0x5AE", WWMessageBox::DialogProc(&dialog, 0x111, 0x5AE, 0) == 0 && answer == 0);
	Check("proc: IDCANCEL", WWMessageBox::DialogProc(&dialog, 0x111, 2, 0) == 0 && answer == 1);
	Check("proc: 0x5AF", WWMessageBox::DialogProc(&dialog, 0x111, 0x5AF, 0) == 0 && answer == 2);
	Check("proc: a notification", WWMessageBox::DialogProc(&dialog, 0x111, 0x10001, 0) == 0 && answer == 2);
	Check("proc: another message", WWMessageBox::DialogProc(&dialog, 0x200, 1, 0) == 0 && answer == 2);
	if constexpr (Fixes::Enabled) {
		// No value: nothing set (the executable writes through null).
		userValue = 0;
		Check("proc: no value (fix)", WWMessageBox::DialogProc(&dialog, 0x111, 1, 0) == 0);
	}

	// WM_MOVING: the rectangle kept on the screen.
	LTRBStruct off{-5, 10, 100, 50};
	Check("proc: WM_MOVING moves it", WWMessageBox::DialogProc(&dialog, 0x216, 0, reinterpret_cast<std::intptr_t>(&off))
		== 1 && off.Left == 0 && off.Right == 105);
	LTRBStruct on{5, 10, 100, 50};
	Check("proc: WM_MOVING inside", WWMessageBox::DialogProc(&dialog, 0x216, 0, reinterpret_cast<std::intptr_t>(&on))
		== 0 && on.Left == 5);
}

void TestUpdated()
{
	SessionClass & session = SessionClass::Instance;
	for (int mode : {0, 5}) {
		Reset();
		session.GameMode = mode;
		Check("Updated: the callback", !UI::Updated() && Log == V{"callback"});
	}
	Reset();
	session.GameMode = 3;
	session.InLobby = true;
	Check("Updated: in the lobby", !UI::Updated() && Log == V{"callback"});
	Reset();
	session.GameMode = 4;
	session.Suspended = 2;
	Check("Updated: suspended", !UI::Updated() && Log == V{"callback"});
	Reset();
	session.GameMode = 3;
	Game::EnterMainLoop();
	Check("Updated: in the main loop, nothing", !UI::Updated() && Log.empty());
	Game::LeaveMainLoop();
	Game::IsActive = false;
	Check("Updated: a frame that ends the game", UI::Updated() && Log.empty());
	Reset();
}

void TestHide()
{
	Reset();
	DebugPages::Shown = true;
	DebugPages::Visible = true;
	DebugPages::Window = nullptr;
	DebugPages::Hide();
	Check("Hide: no window", !DebugPages::Shown && DebugPages::Visible && Log.empty());
	DebugPages::Shown = true;
	DebugPages::Window = &gameWindow;
	DebugPages::Hide();
	Check("Hide: the window hidden", !DebugPages::Shown && !DebugPages::Visible && Log == V{"show other 0"});
	DebugPages::Window = nullptr;
	Reset();
}

void TestQueueFull()
{
	SessionClass & session = SessionClass::Instance;
	int labels = 0;
	StringTable::Labels = reinterpret_cast<CSFLabel *>(&labels); // none: every text MISSING
	StringTable::LabelCount = 0;
	// The shell's size is the window's: ToggleDisplayMode(false) changes
	// nothing.
	GameOptionsClass::Instance.ShellWidth = DSurface::WindowBounds.Width;
	GameOptionsClass::Instance.ShellHeight = DSurface::WindowBounds.Height;

	// A LAN game: the box while suspended, OK pressed; the requests
	// cleared, the game stopped, the frame and display mode (nothing to
	// do: loaded, the shell's size).
	Reset();
	session.GameMode = 3;
	session.LoadGame = 1;
	session.SaveGame = 1;
	EventClass::DoList.Count = 0x4000;
	EventClass::DoList.Head = 9;
	Game::Network::DebugView = 0;
	DebugPages::Shown = true;
	OnCallback = []() {
		Log.push_back("suspended " + std::to_string(SessionClass::Instance.Suspended));
		Press(0x5AE);
	};
	Unsorted::CurrentFrame = 30;
	EventClass event(1, EventType::Idle);
	event.Queue_Front();
	Check("full, LAN: the box", Log == V{"frame", "template 0xCE", "0x5B0 MISSING:'TXT_QUEUE_FULL'",
		"0x5AE MISSING:'TXT_OK'", "show 1", "callback", "suspended 1", "destroy"});
	Check("full, LAN: the session", session.Suspended == 0 && session.LoadGame == 0 && session.SaveGame == 0
		&& !session.SawCompletion && !session.OutOfSync && !Game::Network::AbnormalEnd);
	Check("full, LAN: stopped, nothing queued", !Game::IsActive && EventClass::DoList.Count == 0x4000
		&& EventClass::DoList.Head == 9 && event.Frame == 31);
	Check("full, LAN: the debug pages left", DebugPages::Shown);

	// An Internet game with the debug view: the end time noted (twice),
	// the pages hidden, the marks set, the statistics sent.
	Reset();
	session.GameMode = 4;
	Game::Network::DebugView = 1;
	DebugPages::Shown = true;
	Game::GameRunning = true;
	OnCallback = []() { Press(0x5AE); };
	{
		W19uResults::Scope results([] { Log.push_back("statistics"); });
		Game::StatisticsSent = false;
		event.Queue_Front();
		Check("full, Internet: the steps", Log == V{"frame", "template 0xCE", "0x5B0 MISSING:'TXT_QUEUE_FULL'",
			"0x5AE MISSING:'TXT_OK'", "show 1", "callback", "destroy", "statistics"});
		Check("full, Internet: the results sent once and kept", results.Sends() == 1 && Game::StatisticsSent
			&& Game::KeptResultsQueue.Count == 1 && Game::KeptResultsQueue.Items[0].Size == results.LastLength);
	}
	Check("full, Internet: the marks", session.SawCompletion && session.OutOfSync && Game::Network::AbnormalEnd
		&& !Game::GameRunning && !DebugPages::Shown && !Game::IsActive);

	session.SawCompletion = session.OutOfSync = false;
	Game::Network::AbnormalEnd = false;
	Game::Network::DebugView = 0;
	EventClass::DoList.Count = EventClass::DoList.Head = 0;
	StringTable::Labels = nullptr;
	Reset();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &gameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	mouse = new Mouse;
	WWMouseClass::Instance = mouse;
	Install();

	// Game::CallBack (real since wave 19a) also services the global channel
	// in GameMode 3 and 4 (Game::Service_Global_Channel, 0x48D1E0, real
	// since wave 19a; with the IPX manager idle it only pumps).
	CallBackProbe::Probe callback{[]() {
		++CallbackRounds;
		Log.push_back("callback");
		if (OnCallback) {
			OnCallback();
		}
	}};

	TestProcess();
	TestUpdated();
	TestHide();
	TestQueueFull();
	// Last: the procedure's own log of StandardWndProc.
	TestProc();

	Reset();
	Game::IsActive = false;
	WWMouseClass::Instance = nullptr;
	DSurface::Hidden = savedHidden;
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
