// Wave 27 batch 26: the game window's procedure, MainWindow::
// Main_Window_Procedure (0x7775C0), message by message. Its first steps
// are pinned with tests/w24a_wndproc_test.cpp's stand-ins (copied here):
// a recording network interface (slot 14 its socket message, slot 16 its
// share of the procedure), the real input queue (its handler 0x54F790 asks
// ClientToScreen first for every message: counted here to see it reached),
// a recording mouse and screens; DefWindowProcA is the platform's record
// (it answers 0).
//
// Expected values by hand from the disassembly. The switch: messages above
// 0x18 by compares (0x1C, 0x112, 0x205, 0x20A, 0x216); 0x18 answers 0;
// 1 to 0x14 through the byte table at 0x777A98 into the five targets at
// 0x777A80 (read from the executable: 1 create, 2 destroy, 3 move, 0xF
// paint, 0x14 erase; every other index the default); 0x15 to 0x17 the
// default. The default (and each case that goes on) reaches the input
// queue; its answer other than 0 gives 0, else WM_IME_CHAR (0x286) is
// appended to the result string (0 answered) and anything else goes to
// DefWindowProcA. GetMenu is asked of the game window (0xB73550), not the
// message's.
// VERIFIES 0x7775C0
#include "audio/audiocontroller.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "map/mapclass.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "shell/mainwindow.h"
#include "shell/msengine.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/cctooltip.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/webbrowser.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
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

char WindowObject = 0;
void * const Window = &WindowObject;
char ElsewhereObject = 0;
void * const Elsewhere = &ElsewhereObject;

struct Net : WinsockInterfaceClass
{
	unsigned Socket_Message(int socket) override
	{
		Asked.push_back(socket);
		return 0x4321;
	}
	int Slot_16(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) override
	{
		Handled.push_back(Platform::Message{window, message, wParam, lParam});
		return Answer;
	}
	std::vector<int> Asked;
	std::vector<Platform::Message> Handled;
	int Answer = 1;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override {}
	void ShowCursor() override {}
	bool IsCaptured() const override
	{
		++CaptureAsks;
		return Captured;
	}
	void ReleaseMouse() override { ++Releases; }
	void func_44(int *, int *) override { ++Positions; } // slot 17: the input queue's second step
	void func_3C(Surface * surface, bool) override { DrawnOn.push_back(surface); }
	void func_40(Surface *, bool) override {}
	int Positions = 0;
	mutable int CaptureAsks = 0;
	int Releases = 0;
	std::vector<Surface *> DrawnOn;
};

struct Screen : Surface
{
	Screen(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectEx(RectangleStruct const &, RectangleStruct const &, unsigned) override { return true; }
	bool CopyFromPart(RectangleStruct const *, Surface * source, RectangleStruct const *, bool, bool) override
	{
		From.push_back(source);
		return true;
	}
	std::vector<Surface *> From;
};

struct Command : CommandClass
{
	explicit Command(char const * name) : Name(name) {}
	char const * GetName() const override { return Name; }
	void Execute(unsigned key) const override
	{
		++Runs;
		Key = key;
	}
	char const * Name;
	mutable int Runs = 0;
	mutable unsigned Key = 99;
};

InputManagerClass Input;
Mouse TheMouse;
Screen Primary(800, 600);
Screen Hidden(640, 480);
Screen Composite(640, 400);
std::vector<void *> MenuAsked;
std::vector<void const *> Validated;
int QueueReached = 0; // ClientToScreen asks: the input queue's first step

std::vector<Platform::Message> & Defaults()
{
	return Platform_DefaultMessages();
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0, void * window = Window)
{
	Defaults().clear();
	Validated.clear();
	MenuAsked.clear();
	QueueReached = 0;
	return MainWindow::Main_Window_Procedure(window, message, wParam, lParam);
}

bool Handed_On(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0, void * window = Window)
{
	return Defaults().size() == 1 && Defaults()[0].Window == window && Defaults()[0].Id == message
		&& Defaults()[0].WParam == wParam && Defaults()[0].LParam == lParam;
}

void Install()
{
	Platform::MenuHandler = [](void * window) -> void * {
		MenuAsked.push_back(window);
		return nullptr;
	};
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		Validated.push_back(window);
		Validated.push_back(rect);
		return 1;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 640, 480};
		return 1;
	};
	Platform::ClientToScreenHandler = [](void *, Point2D *) {
		++QueueReached;
		return 1;
	};
	// SM_CXFULLSCREEN 1024, SM_CYFULLSCREEN 768 (OnWindowMoving).
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 1024 : index == 0x11 ? 768 : 0; };
	InputManagerClass::Instance = &Input;
	Game::hWnd = Window;
	Unsorted::TacticalActive = false;
	TacticalClass::Instance = nullptr;
	Unsorted::WSDialogCount = 0;
	GameOptionsClass::Instance.SidebarMode = true;
	DisplayClass::KeepBottomStrip = false;
	WWMouseClass::Instance = nullptr;
	DSurface::WindowedMode = false;
	DSurface::IsFocused = false;
}

// --- the network's messages ------------------------------------------------------

void Test_Network()
{
	Net * const net = new Net;
	WinsockInterfaceClass::Instance = net;
	// The socket message, slot 16 answering 1: handed to DefWindowProcA
	// with the four words; neither the menu nor the queue reached.
	Send(0x4321, 7, 8, Elsewhere);
	Check("net: slot 14 asked with -1", net->Asked == std::vector<int>{-1});
	Check("net: slot 16 given the four words", net->Handled.size() == 1 && net->Handled[0].Window == Elsewhere
		&& net->Handled[0].Id == 0x4321 && net->Handled[0].WParam == 7 && net->Handled[0].LParam == 8);
	Check("net: then DefWindowProcA", Handed_On(0x4321, 7, 8, Elsewhere));
	Check("net: no menu, no queue", MenuAsked.empty() && QueueReached == 0);
	// 0x475 whatever the socket message; slot 16 answering 0: 0, nothing
	// handed on.
	net->Answer = 0;
	Check("net 0x475: 0", Send(0x475, 1, 2) == 0);
	Check("net 0x475: slot 16, not handed on", net->Handled.size() == 2 && net->Handled[1].Id == 0x475
		&& Defaults().empty() && QueueReached == 0);
	// Any other message: slot 14 asked again (each message), slot 16 not.
	Send(0x7E, 3, 4);
	Check("net, other: asked, not handled", net->Asked.size() == 3 && net->Handled.size() == 2);
	Check("net, other: the usual way", Handed_On(0x7E, 3, 4) && QueueReached == 1 && MenuAsked.size() == 1);
	WinsockInterfaceClass::Instance = nullptr;
	delete net;
	Send(0x475, 1, 2);
	Check("no net: 0x475 the usual way", Handed_On(0x475, 1, 2) && QueueReached == 1);
}

// --- the menu, the input method ----------------------------------------------------

void Test_Menu_And_IME()
{
	// GetMenu of the game window whatever window the message is for.
	Send(0x7E, 0, 0, Elsewhere);
	Check("menu: of the game window", MenuAsked == std::vector<void *>{Window} && Handed_On(0x7E, 0, 0, Elsewhere));
	Game::hWnd = nullptr;
	Send(0x7E);
	Check("menu: none without a game window", MenuAsked.empty() && Handed_On(0x7E));
	Game::hWnd = Window;

	// A message the input method service takes (WM_IME_STARTCOMPOSITION):
	// IMEResult answered as the service leaves it, nothing past it.
	OwnerDraw::IMEResult = 55;
	OwnerDraw::IMEComposing = 0;
	std::intptr_t const answer = Send(0x10D);
	Check("ime: IMEResult answered", answer == OwnerDraw::IMEResult);
	Check("ime: no queue", QueueReached == 0);
	OwnerDraw::IMEComposing = 0;
}

// --- the table: 1 to 0x18 -------------------------------------------------------------

void Test_Table()
{
	ToolTipManager::GameInstance = nullptr;
	Game::ShutdownState = 0;
	for (unsigned message = 1; message <= 0x18; ++message) {
		char what[64];
		std::intptr_t const answer = Send(message, 0, 0);
		bool const handedOn = Handed_On(message);
		std::snprintf(what, sizeof(what), "table 0x%X", message);
		std::string const name = what;
		switch (message) {
		case 0x2: // WM_DESTROY: 0, not handed on, the game window forgotten
			Check((name + ": destroy").c_str(), answer == 0 && Defaults().empty() && QueueReached == 0
				&& Game::hWnd == nullptr && ToolTipManager::GameInstance == nullptr);
			Game::hWnd = Window;
			break;
		case 0x14: // WM_ERASEBKGND: 1, nothing else
			Check((name + ": erase").c_str(), answer == 1 && Defaults().empty() && QueueReached == 0);
			break;
		case 0x18: // WM_SHOWWINDOW: 0, nothing else
			Check((name + ": show").c_str(), answer == 0 && Defaults().empty() && QueueReached == 0);
			break;
		case 0xF: // WM_PAINT: the window validated whole, then on
			Check((name + ": paint").c_str(), answer == 0 && handedOn && QueueReached == 1 && Validated.size() == 2
				&& Validated[0] == Window && Validated[1] == nullptr);
			break;
		case 0x1: { // WM_CREATE: the tool tips made, then on
			auto * const tips = dynamic_cast<CCToolTip *>(ToolTipManager::GameInstance);
			Check((name + ": create").c_str(), answer == 0 && handedOn && QueueReached == 1 && tips != nullptr
				&& tips->hWnd == Window && tips->Delay == 7);
			break;
		}
		default: // the default (3 here: windowed mode off)
			Check((name + ": on").c_str(), answer == 0 && handedOn && QueueReached == 1 && Validated.empty());
			break;
		}
	}
	// WM_DESTROY with the tool tips (made by WM_CREATE above) and a
	// shutdown under way: deleted, the state 2.
	Send(0x1, 0, 0);
	Game::ShutdownState = 1;
	Check("destroy: 0", Send(0x2) == 0 && Defaults().empty());
	Check("destroy: tips deleted, state 2", ToolTipManager::GameInstance == nullptr && Game::ShutdownState == 2
		&& Game::hWnd == nullptr);
	Game::ShutdownState = 0;
	Game::hWnd = Window;
}

// --- WM_MOVE, WM_PAINT --------------------------------------------------------------------

void Test_Move()
{
	WWMouseClass::Instance = &TheMouse;
	TheMouse.Window = Window;
	TheMouse.ConfiningRect = RectangleStruct{1, 2, 3, 4};
	Send(0x3);
	Check("move, full screen: not confined", TheMouse.ConfiningRect.X == 1 && Handed_On(0x3) && QueueReached == 1);
	DSurface::WindowedMode = true;
	Platform::ClientToScreenHandler = [](void *, Point2D * point) {
		point->X += 10;
		point->Y += 20;
		++QueueReached;
		return 1;
	};
	Send(0x3);
	Check("move, windowed: confined again", TheMouse.ConfiningRect.X == 10 && TheMouse.ConfiningRect.Y == 20
		&& TheMouse.ConfiningRect.Width == 640 && TheMouse.ConfiningRect.Height == 480 && Handed_On(0x3));
	WWMouseClass::Instance = nullptr;
	TheMouse.ConfiningRect = RectangleStruct{1, 2, 3, 4};
	Send(0x3);
	Check("move, windowed, no mouse: on", Handed_On(0x3));
	DSurface::WindowedMode = false;
}

void Paint_Ready()
{
	WWMouseClass::Instance = &TheMouse;
	TheMouse.Captured = true;
	TheMouse.DrawnOn.clear();
	Primary.From.clear();
	DSurface::Primary = &Primary;
	DSurface::Hidden = &Hidden;
	DSurface::Composite = &Composite;
	DSurface::IsFocused = true;
	DSurface::WindowedMode = false;
	Game::SpecialDialog = 0;
	Game::ScenarioStarted = false;
	Game::CurrentVQA = nullptr;
	Game::CurrentMovie = nullptr;
	SidebarClass::ActiveStripChanged = false;
	WebBrowser::Instance = nullptr;
}

bool Validated_Whole(void * window = Window)
{
	return Validated.size() == 2 && Validated[0] == window && Validated[1] == nullptr;
}

void Test_Paint()
{
	// Menus: the hidden surface shown (the mouse's capture asked first),
	// the window of the message validated, on.
	// (The screen's copy asks ClientToScreen too: the queue is seen by the
	// mouse's slot 17 here.)
	Paint_Ready();
	int asks = TheMouse.CaptureAsks;
	int const positions = TheMouse.Positions;
	Send(0xF, 0, 0, Elsewhere);
	Check("paint: hidden", Primary.From == std::vector<Surface *>{&Hidden} && TheMouse.CaptureAsks == asks + 1);
	Check("paint: the message's window validated, on", Validated_Whole(Elsewhere) && Handed_On(0xF, 0, 0, Elsewhere)
		&& TheMouse.Positions == positions + 1);
	// The scenario started: the composite surface and the sidebar.
	Paint_Ready();
	Game::ScenarioStarted = true;
	SidebarClass::ActiveStripChanged = true;
	TheMouse.Captured = false;
	Send(0xF);
	Check("paint, scenario: composite, sidebar", Primary.From == std::vector<Surface *>{&Composite}
		&& !SidebarClass::ActiveStripChanged && Validated_Whole() && Handed_On(0xF));
	// The scenario wins over a web browser and a movie.
	Paint_Ready();
	Game::ScenarioStarted = true;
	static char movie = 0;
	Game::CurrentVQA = &movie;
	Send(0xF);
	Check("paint, scenario and movie: composite", Primary.From == std::vector<Surface *>{&Composite});
	// A movie: no surface (BlitMovie), the capture not asked.
	Paint_Ready();
	Game::CurrentVQA = &movie;
	asks = TheMouse.CaptureAsks;
	Send(0xF);
	Check("paint, movie: nothing shown", Primary.From.empty() && TheMouse.CaptureAsks == asks && Validated_Whole());
	// The web browser shown: nothing, validated.
	Paint_Ready();
	WebBrowser browser;
	int component = 0;
	browser.Browser = &component;
	browser.IsShown = true;
	WebBrowser::Instance = &browser;
	asks = TheMouse.CaptureAsks;
	Send(0xF);
	Check("paint, browser: nothing shown", Primary.From.empty() && TheMouse.CaptureAsks == asks && Validated_Whole());
	WebBrowser::Instance = nullptr;
	browser.Browser = nullptr;
	// Each condition alone stops it: a special dialog, no focus (full
	// screen), no mouse, no primary, no hidden, no composite surface.
	struct Stop
	{
		char const * What;
		void (*Spoil)();
	};
	Stop const stops[] = {
		{"paint, special dialog", [] { Game::SpecialDialog = 1; }},
		{"paint, no focus", [] { DSurface::IsFocused = false; }},
		{"paint, no mouse", [] { WWMouseClass::Instance = nullptr; }},
		{"paint, no primary", [] { DSurface::Primary = nullptr; }},
		{"paint, no hidden", [] { DSurface::Hidden = nullptr; }},
		{"paint, no composite", [] { DSurface::Composite = nullptr; }},
	};
	for (Stop const & stop : stops) {
		Paint_Ready();
		Game::ScenarioStarted = true;
		SidebarClass::ActiveStripChanged = true;
		stop.Spoil();
		Send(0xF);
		Check(stop.What, Primary.From.empty() && SidebarClass::ActiveStripChanged && Validated_Whole()
			&& Handed_On(0xF));
	}
	// No focus but windowed: shown.
	Paint_Ready();
	DSurface::IsFocused = false;
	DSurface::WindowedMode = true;
	Send(0xF);
	Check("paint, windowed without focus: shown", Primary.From.size() == 1);
	DSurface::Primary = nullptr;
	DSurface::Hidden = nullptr;
	DSurface::Composite = nullptr;
	DSurface::WindowedMode = false;
	DSurface::IsFocused = false;
	Game::ScenarioStarted = false;
	Game::CurrentVQA = nullptr;
	WWMouseClass::Instance = nullptr;
}

// --- WM_ACTIVATEAPP ------------------------------------------------------------------------

void Test_Activate()
{
	WWMouseClass::Instance = &TheMouse;
	TheMouse.Captured = true;
	TheMouse.Releases = 0;
	Audio::PrimaryHolds = 1;
	MainWindow::MouseCaptured = false;
	DSurface::IsFocused = true;
	MSEngine::RedrawPending = false;
	// Not the game window: 0, nothing.
	Check("activate, other window: 0", Send(0x1C, 0, 0, Elsewhere) == 0);
	Check("activate, other window: nothing", DSurface::IsFocused && Defaults().empty() && QueueReached == 0
		&& !MSEngine::RedrawPending);
	// Lost: the focus byte 0, the sound held, the capture kept, the mouse
	// released, a redraw; 0, nothing handed on.
	Check("lost: 0", Send(0x1C, 0) == 0);
	Check("lost: the steps", !DSurface::IsFocused && Audio::PrimaryHolds == 2 && MainWindow::MouseCaptured
		&& TheMouse.Releases == 1 && MSEngine::RedrawPending && Defaults().empty() && QueueReached == 0);
	// No change (any wParam other than 0 is one state): nothing.
	MSEngine::RedrawPending = false;
	Send(0x1C, 0);
	Check("lost again: nothing", TheMouse.Releases == 1 && !MSEngine::RedrawPending);
	// Gained with wParam 2: restored, a redraw.
	int const asks = TheMouse.CaptureAsks;
	Send(0x1C, 2);
	Check("gained: restored", DSurface::IsFocused && Audio::PrimaryHolds == 1 && TheMouse.CaptureAsks == asks + 1
		&& MSEngine::RedrawPending && Defaults().empty() && QueueReached == 0);
	MSEngine::RedrawPending = false;
	Send(0x1C, 1);
	Check("gained again (1 after 2): nothing", !MSEngine::RedrawPending);
	// Lost without a mouse: the capture left as it was.
	WWMouseClass::Instance = nullptr;
	MainWindow::MouseCaptured = true;
	Send(0x1C, 0);
	Check("lost, no mouse", !DSurface::IsFocused && MainWindow::MouseCaptured && Audio::PrimaryHolds == 2
		&& MSEngine::RedrawPending);
	Audio::PrimaryHolds = 0;
	DSurface::IsFocused = false;
	MSEngine::RedrawPending = false;
}

// --- WM_SYSCOMMAND, WM_RBUTTONUP, WM_MOUSEWHEEL, WM_MOVING ---------------------------------

void Test_Rest()
{
	struct Sys
	{
		std::uintptr_t Command;
		bool Before;
		bool After;
		bool On; // handed on
	};
	Sys const sys[] = {
		{0xF020, false, true, true},  // SC_MINIMIZE
		{0xF120, true, false, true},  // SC_RESTORE
		{0xF060, true, true, false},  // SC_CLOSE: 0
		{0xF140, false, false, false}, // SC_SCREENSAVE: 0
		{0xF022, false, false, true}, // whole compare: not SC_MINIMIZE
		{0xF061, false, false, true}, // nor SC_CLOSE
		{0xF100, true, true, true},   // another command
	};
	for (Sys const & s : sys) {
		MainWindow::Minimized = s.Before;
		std::intptr_t const answer = Send(0x112, s.Command);
		char what[48];
		std::snprintf(what, sizeof(what), "syscommand 0x%lX", static_cast<unsigned long>(s.Command));
		Check(what, answer == 0 && MainWindow::Minimized == s.After && (s.On ? Handed_On(0x112, s.Command) && QueueReached == 1
			: Defaults().empty() && QueueReached == 0));
	}
	MainWindow::Minimized = false;

	// WM_RBUTTONUP: the right drag flag cleared, on to the queue.
	ScrollClass::Instance.unknown_byte_554C = true;
	Send(0x205, 0, 0x00320064);
	Check("right up: the flag, the queue", !ScrollClass::Instance.unknown_byte_554C && QueueReached == 1);

	// WM_MOUSEWHEEL: the high word signed: SidebarUp for 0 and up,
	// SidebarDown below; busy: none; on to the queue either way.
	static Command up("SidebarUp");
	static Command down("SidebarDown");
	CommandClass::Array.AddItem(&up);
	CommandClass::Array.AddItem(&down);
	MainWindow::WheelBusy = false;
	Send(0x20A, 0x0000FFFF);
	Check("wheel 0: up", up.Runs == 1 && down.Runs == 0 && !MainWindow::WheelBusy && QueueReached == 1
		&& Handed_On(0x20A, 0x0000FFFF));
	Send(0x20A, 0x7FFF0000);
	Check("wheel 0x7FFF: up", up.Runs == 2 && down.Runs == 0);
	Send(0x20A, 0x80000000u);
	Check("wheel 0x8000: down", up.Runs == 2 && down.Runs == 1);
	MainWindow::WheelBusy = true;
	Send(0x20A, 0x80000000u);
	Check("wheel busy: none, on", down.Runs == 1 && MainWindow::WheelBusy && QueueReached == 1
		&& Handed_On(0x20A, 0x80000000u));
	MainWindow::WheelBusy = false;
	CommandClass::Array.Clear();

	// WM_MOVING: OnWindowMoving's byte, nothing else.
	LTRBStruct rect{-10, 5, 630, 485};
	Check("moving: 1", Send(0x216, 9, reinterpret_cast<std::intptr_t>(&rect)) == 1 && Defaults().empty()
		&& QueueReached == 0);
	Check("moving: moved", rect.Left == 0 && rect.Right == 640);
	Check("moving, inside: 0", Send(0x216, 9, reinterpret_cast<std::intptr_t>(&rect)) == 0 && Defaults().empty());

	// The queue taking the message (a key down): 0, handed on by the queue
	// only.
	int const at = Input.field_318;
	Check("key: 0", Send(0x100, 0x41) == 0);
	Check("key: queued, handed on once", Input.field_318 == at + 1 && Handed_On(0x100, 0x41));
}

// --- WM_IME_CHAR ------------------------------------------------------------------------------

std::string Bytes;
int Capacity = 0;
int Converted = 1;
WideChar Unit = 0;

void Test_IME_Char()
{
	Platform::MultiByteToWideHandler = [](char const * text, int length, WideChar * out, int capacity) {
		Bytes.assign(text, static_cast<std::size_t>(length));
		Capacity = capacity;
		if (Converted == 1) {
			*out = Unit;
		}
		return Converted;
	};
	OwnerDraw::IMEResultString[0] = u'a';
	OwnerDraw::IMEResultString[1] = 0;
	OwnerDraw::IMEResultString[2] = u'x';
	OwnerDraw::IMEResultString[3] = u'x';
	// A single byte (the high byte of the low word 0): that byte alone.
	Unit = 0x1234;
	Converted = 1;
	Check("ime char: 0", Send(0x286, 0x41, 1) == 0 && Defaults().empty() && QueueReached == 1);
	Check("ime char: one byte", Bytes == "A" && Capacity == 1);
	Check("ime char: appended", OwnerDraw::IMEResultString[1] == 0x1234 && OwnerDraw::IMEResultString[2] == 0);
	// A lead byte (bits 8 to 15): lead then trail, only the low word read.
	Unit = 0x3042;
	Send(0x286, 0xFF8241, 1);
	Check("ime char: two bytes", Bytes == std::string("\x82\x41") && OwnerDraw::IMEResultString[2] == 0x3042
		&& OwnerDraw::IMEResultString[3] == 0);
	// Not converted to exactly one unit: 0 stored.
	Converted = 0;
	OwnerDraw::IMEResultString[4] = u'x';
	Send(0x286, 0x42, 1);
	Check("ime char: none converted", OwnerDraw::IMEResultString[3] == 0 && OwnerDraw::IMEResultString[4] == 0);
	Converted = 2;
	OwnerDraw::IMEResultString[3] = u'q';
	OwnerDraw::IMEResultString[4] = 0;
	OwnerDraw::IMEResultString[5] = u'x';
	Send(0x286, 0x42, 1);
	Check("ime char: two converted, 0 stored", OwnerDraw::IMEResultString[3] == u'q'
		&& OwnerDraw::IMEResultString[4] == 0 && OwnerDraw::IMEResultString[5] == 0);
	Platform::MultiByteToWideHandler = nullptr;
	OwnerDraw::IMEResultString[0] = 0;
}

} // namespace

int main()
{
	Install();
	Test_Network();
	Test_Menu_And_IME();
	Test_Table();
	Test_Move();
	Test_Paint();
	Test_Activate();
	Test_Rest();
	Test_IME_Char();
	InputManagerClass::Instance = nullptr;
	WWMouseClass::Instance = nullptr;
	Game::hWnd = nullptr;
	Platform::MenuHandler = nullptr;
	Platform::ValidateRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w27b26_wndproc: all passed\n");
	return 0;
}
