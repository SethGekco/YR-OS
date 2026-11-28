// The game window's procedure (wave 24a, foundation): MainWindow::
// Main_Window_Procedure (0x7775C0, not in the ledger: not pinned by
// address) and the command run by the mouse wheel (Execute_Command). Each
// message is sent to the procedure over a recording network interface, a
// real input queue, a recording mouse and recording screens; DefWindowProcA
// is the platform's record (it answers 0). Expected values by hand from the
// disassembly: the window's client area is 640 x 480 at (10, 20) on the
// screen; SM_CXFULLSCREEN 1024, SM_CYFULLSCREEN 768.
//
// VERIFIES 0x533F50
#include "audio/audiocontroller.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "platform/com.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "shell/mainwindow.h"
#include "shell/msengine.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/cctooltip.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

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

char WindowObject = 0;
void * const Window = &WindowObject;
char ElsewhereObject = 0;

// The network interface: its socket message and its share of the window
// procedure, recorded.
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

// The mouse: whether it is captured, what is asked of it.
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
	void func_44(int *, int *) override {}
	void func_3C(Surface * surface, bool) override { DrawnOn.push_back(surface); }
	void func_40(Surface *, bool) override {}
	mutable int CaptureAsks = 0;
	int Releases = 0;
	std::vector<Surface *> DrawnOn;
};

// A surface that records what is copied onto it.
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

// A keyboard command with a name, counting its runs.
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
int MenuAsks = 0;
std::vector<void const *> Validated;

std::vector<Platform::Message> & Defaults()
{
	return Platform_DefaultMessages();
}

// The message sent, the records emptied first.
std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0, void * window = Window)
{
	Defaults().clear();
	Validated.clear();
	return MainWindow::Main_Window_Procedure(window, message, wParam, lParam);
}

// Exactly one message handed to Windows: this one.
bool Handed_On(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return Defaults().size() == 1 && Defaults()[0].Window == Window && Defaults()[0].Id == message
		&& Defaults()[0].WParam == wParam && Defaults()[0].LParam == lParam;
}

void Install()
{
	Platform::MenuHandler = [](void *) -> void * {
		++MenuAsks;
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
	Platform::ClientToScreenHandler = [](void *, Point2D * point) {
		point->X += 10;
		point->Y += 20;
		return 1;
	};
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 1024 : index == 0x11 ? 768 : 0; };
	InputManagerClass::Instance = &Input;
	Game::hWnd = Window;
	// The battlefield's mouse handling stays out (no tactical view).
	Unsorted::TacticalActive = false;
	TacticalClass::Instance = nullptr;
	Unsorted::WSDialogCount = 0;
	GameOptionsClass::Instance.SidebarMode = true;
	DisplayClass::KeepBottomStrip = false;
}

void TestNetwork()
{
	Net * const net = new Net;
	WinsockInterfaceClass::Instance = net;
	MenuAsks = 0;
	// Its socket message: to slot 16, then to Windows.
	Check("net: 0", Send(0x4321, 7, 8) == 0);
	Check("net: asked with -1", net->Asked.size() == 1 && net->Asked[0] == -1);
	Check("net: handled", net->Handled.size() == 1 && net->Handled[0].Window == Window
		&& net->Handled[0].Id == 0x4321 && net->Handled[0].WParam == 7 && net->Handled[0].LParam == 8);
	Check("net: handed on", Handed_On(0x4321, 7, 8));
	Check("net: no menu asked", MenuAsks == 0);
	// 0x475, the slot answering 0: not handed on.
	net->Answer = 0;
	Check("net 0x475: 0", Send(0x475, 1, 2) == 0);
	Check("net 0x475: handled, not handed on", net->Handled.size() == 2 && net->Handled[1].Id == 0x475
		&& Defaults().empty());
	// Another message: asked, not handled; the usual way (menu, Windows).
	Send(0x400, 3, 4);
	Check("net, other: asked only", net->Asked.size() == 3 && net->Handled.size() == 2);
	Check("net, other: handed on", Handed_On(0x400, 3, 4) && MenuAsks == 1);
	WinsockInterfaceClass::Instance = nullptr;
	delete net;
	// Without the interface 0x475 is an ordinary message.
	Send(0x475, 1, 2);
	Check("no net, 0x475: handed on", Handed_On(0x475, 1, 2) && MenuAsks == 2);
	// No game window: no menu asked.
	Game::hWnd = nullptr;
	Send(0x400);
	Check("no game window: no menu", MenuAsks == 2);
	Game::hWnd = Window;
}

void TestIME()
{
	// An input method message: OwnerDraw::ServiceIMEMessage hands it on and
	// its answer (IMEResult) comes back at once.
	OwnerDraw::IMEResult = 55;
	OwnerDraw::IMEComposing = 0;
	Check("ime: IMEResult", Send(0x10D) == 0 && OwnerDraw::IMEResult == 0);
	Check("ime: handed on once", Handed_On(0x10D) && OwnerDraw::IMEComposing != 0);
	OwnerDraw::IMEComposing = 0;

	// WM_IME_CHAR: appended to IMEResultString, not handed on.
	OwnerDraw::IMEResultString[0] = u'a';
	OwnerDraw::IMEResultString[1] = u'b';
	OwnerDraw::IMEResultString[2] = 0;
	OwnerDraw::IMEResultString[3] = u'x';
	Check("ime char: 0", Send(0x286, 'c', 1) == 0 && Defaults().empty());
	Check("ime char: appended", OwnerDraw::IMEResultString[2] == u'c' && OwnerDraw::IMEResultString[3] == 0);
	// A lead byte (0x82) the code page here does not join: unit 0.
	OwnerDraw::IMEResultString[4] = u'x';
	Send(0x286, 0x8241, 1);
	Check("ime char, two bytes: 0 appended", OwnerDraw::IMEResultString[3] == 0
		&& OwnerDraw::IMEResultString[4] == 0 && OwnerDraw::IMEResultString[2] == u'c');
	// A full string runs on into the composition string (the default
	// build; FIX IMEResultBound drops the characters).
	std::size_t const units = sizeof(OwnerDraw::IMEResultString) / sizeof(WideChar);
	for (std::size_t i = 0; i + 1 < units; ++i) {
		OwnerDraw::IMEResultString[i] = u'x';
	}
	OwnerDraw::IMEResultString[units - 1] = 0;
	OwnerDraw::IMECompositionString[0] = u'q';
	OwnerDraw::IMECompositionString[1] = u'r';
	Send(0x286, 'y');
	if constexpr (!Fixes::Enabled) {
		Check("ime char, full: the last unit", OwnerDraw::IMEResultString[units - 1] == u'y'
			&& OwnerDraw::IMECompositionString[0] == 0 && OwnerDraw::IMECompositionString[1] == u'r');
		Send(0x286, 'z');
		Check("ime char, past the end: in the composition string", OwnerDraw::IMECompositionString[0] == u'z'
			&& OwnerDraw::IMECompositionString[1] == 0);
	}
	OwnerDraw::IMEResultString[0] = 0;
	OwnerDraw::IMECompositionString[0] = 0;
}

void TestSimple()
{
	// WM_SHOWWINDOW 0, WM_ERASEBKGND 1, neither handed on.
	Check("show: 0", Send(0x18, 1) == 0 && Defaults().empty());
	Check("erase: 1", Send(0x14) == 1 && Defaults().empty());
	// WM_MOVING: the rectangle kept on the screen; the answer whether it
	// moved.
	LTRBStruct rect{-10, 5, 630, 485};
	Check("moving: 1", Send(0x216, 9, reinterpret_cast<std::intptr_t>(&rect)) == 1 && Defaults().empty());
	Check("moving: moved", rect.Left == 0 && rect.Top == 5 && rect.Right == 640 && rect.Bottom == 485);
	Check("moving, inside: 0", Send(0x216, 9, reinterpret_cast<std::intptr_t>(&rect)) == 0);
	// A key: into the input queue (which hands it on itself), 0.
	int const at = Input.field_318;
	Check("key: 0", Send(0x100, 0x41) == 0);
	Check("key: queued", Input.field_318 == at + 1 && Input.Keycodes_w[at] == 0x41);
	Check("key: handed on by the queue only", Handed_On(0x100, 0x41));
	// The right button up: ScrollClass's right drag flag cleared, the
	// release queued with its screen position.
	ScrollClass::Instance.unknown_byte_554C = true;
	int const from = Input.field_318;
	Send(0x205, 0, 0x00320064); // (100, 50)
	Check("right up: the drag flag", !ScrollClass::Instance.unknown_byte_554C);
	Check("right up: queued", Input.field_318 == from + 3 && Input.Keycodes_w[from] == 0x802
		&& Input.Keycodes_w[from + 1] == 110 && Input.Keycodes_w[from + 2] == 70);
	Check("right up: handed on by the queue only", Handed_On(0x205, 0, 0x00320064));
}

void TestCreateDestroy()
{
	ToolTipManager::GameInstance = nullptr;
	Check("create: handed on", Send(0x1) == 0 && Handed_On(0x1));
	auto * const tips = dynamic_cast<CCToolTip *>(ToolTipManager::GameInstance);
	Check("create: the tool tips", tips != nullptr && tips->hWnd == Window && tips->Delay == 7
		&& tips->ToolTipDelay == 1000 && tips->ToolTipLifeTime == 10000 && !tips->IsActive);
	Game::ShutdownState = 1;
	Check("destroy: 0", Send(0x2) == 0 && Defaults().empty());
	Check("destroy: the tips gone, no window, shutting down", ToolTipManager::GameInstance == nullptr
		&& Game::hWnd == nullptr && Game::ShutdownState == 2);
	Game::ShutdownState = 0;
	Send(0x2);
	Check("destroy again: the state stays 0", Game::ShutdownState == 0 && ToolTipManager::GameInstance == nullptr);
	Game::hWnd = Window;
}

void TestMove()
{
	WWMouseClass::Instance = &TheMouse;
	TheMouse.Window = Window;
	TheMouse.ConfiningRect = RectangleStruct{1, 2, 3, 4};
	DSurface::WindowedMode = false;
	Send(0x3);
	Check("move, full screen: not confined again", TheMouse.ConfiningRect.X == 1 && Handed_On(0x3));
	DSurface::WindowedMode = true;
	Send(0x3);
	Check("move, windowed: confined to the client area", TheMouse.ConfiningRect.X == 10
		&& TheMouse.ConfiningRect.Y == 20 && TheMouse.ConfiningRect.Width == 640
		&& TheMouse.ConfiningRect.Height == 480 && Handed_On(0x3));
	WWMouseClass::Instance = nullptr;
	Send(0x3);
	Check("move, no mouse: handed on", Handed_On(0x3));
	DSurface::WindowedMode = false;
}

// The screens ready for WM_PAINT.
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
}

bool Validated_Whole()
{
	return Validated.size() == 2 && Validated[0] == Window && Validated[1] == nullptr;
}

void TestPaint()
{
	// The menus: the hidden surface shown (the mouse captured: drawn on it
	// first), validated, handed on.
	Paint_Ready();
	Check("paint: 0", Send(0xF) == 0);
	Check("paint: the hidden surface", Primary.From.size() == 1 && Primary.From[0] == &Hidden
		&& TheMouse.DrawnOn.size() == 1 && TheMouse.DrawnOn[0] == &Hidden);
	Check("paint: validated, handed on", Validated_Whole() && Handed_On(0xF));
	// The scenario started: the composite surface and the sidebar (not
	// active: only its flag cleared).
	Paint_Ready();
	Game::ScenarioStarted = true;
	SidebarClass::ActiveStripChanged = true;
	TheMouse.Captured = false;
	Send(0xF);
	Check("paint, scenario: the composite surface", Primary.From.size() == 1 && Primary.From[0] == &Composite
		&& TheMouse.DrawnOn.empty());
	Check("paint, scenario: the sidebar", !SidebarClass::ActiveStripChanged && Validated_Whole());
	// A special dialog up: only validated.
	Paint_Ready();
	Game::ScenarioStarted = true;
	SidebarClass::ActiveStripChanged = true;
	Game::SpecialDialog = 1;
	Send(0xF);
	Check("paint, special dialog: validated only", Primary.From.empty() && SidebarClass::ActiveStripChanged
		&& Validated_Whole() && Handed_On(0xF));
	// A movie playing (nothing to blit here): no surface shown.
	Paint_Ready();
	static char movie = 0;
	Game::CurrentVQA = &movie;
	int const asks = TheMouse.CaptureAsks;
	Send(0xF);
	Check("paint, movie: nothing shown", Primary.From.empty() && TheMouse.CaptureAsks == asks && Validated_Whole());
	Game::CurrentVQA = nullptr;
	// Without the focus: nothing, unless in a window.
	Paint_Ready();
	DSurface::IsFocused = false;
	Send(0xF);
	Check("paint, no focus: nothing", Primary.From.empty() && Validated_Whole());
	DSurface::WindowedMode = true;
	Send(0xF);
	Check("paint, no focus, windowed: shown", Primary.From.size() == 1);
	// Without a composite surface or a mouse: nothing.
	Paint_Ready();
	DSurface::Composite = nullptr;
	Send(0xF);
	Check("paint, no composite: nothing", Primary.From.empty() && Validated_Whole());
	Paint_Ready();
	WWMouseClass::Instance = nullptr;
	Send(0xF);
	Check("paint, no mouse: nothing", Primary.From.empty() && Validated_Whole());
	DSurface::Primary = nullptr;
	DSurface::Hidden = nullptr;
	DSurface::Composite = nullptr;
	DSurface::WindowedMode = false;
	Game::ScenarioStarted = false;
}

void TestActivate()
{
	WWMouseClass::Instance = &TheMouse;
	TheMouse.Captured = true;
	TheMouse.Releases = 0;
	Audio::PrimaryHolds = 1;
	MainWindow::MouseCaptured = false;
	DSurface::IsFocused = true;
	MSEngine::RedrawPending = false;
	// Another window: nothing.
	Check("activate, other window: 0", Send(0x1C, 0, 0, &ElsewhereObject) == 0);
	Check("activate, other window: nothing", DSurface::IsFocused && Defaults().empty() && !MSEngine::RedrawPending);
	// The focus lost: the sound held, the capture kept, the mouse given
	// back, a redraw asked for; not handed on.
	Check("focus lost: 0", Send(0x1C, 0) == 0);
	Check("focus lost: the steps", !DSurface::IsFocused && Audio::PrimaryHolds == 2 && MainWindow::MouseCaptured
		&& TheMouse.Releases == 1 && MSEngine::RedrawPending && Defaults().empty());
	// No change: nothing.
	MSEngine::RedrawPending = false;
	Send(0x1C, 0);
	Check("focus lost again: nothing", TheMouse.Releases == 1 && !MSEngine::RedrawPending);
	// The focus back: Focus_Restore (its steps are pinned by
	// w24u_a_focus_test: here the hold let go and the capture asked
	// again), a redraw.
	int const asks = TheMouse.CaptureAsks;
	Send(0x1C, 1);
	Check("focus gained: restored", DSurface::IsFocused && Audio::PrimaryHolds == 1
		&& TheMouse.CaptureAsks == asks + 1 && MSEngine::RedrawPending && TheMouse.Releases == 1
		&& Defaults().empty());
	// Lost without a mouse: the capture kept as it was.
	WWMouseClass::Instance = nullptr;
	MainWindow::MouseCaptured = true;
	Send(0x1C, 0);
	Check("focus lost, no mouse", !DSurface::IsFocused && MainWindow::MouseCaptured && Audio::PrimaryHolds == 2);
	Audio::PrimaryHolds = 0;
	DSurface::IsFocused = false;
	MSEngine::RedrawPending = false;
}

void TestSysCommand()
{
	MainWindow::Minimized = false;
	Send(0x112, 0xF020);
	Check("minimize: set, handed on", MainWindow::Minimized && Handed_On(0x112, 0xF020));
	Send(0x112, 0xF120);
	Check("restore: cleared, handed on", !MainWindow::Minimized && Handed_On(0x112, 0xF120));
	Check("close: 0", Send(0x112, 0xF060) == 0 && Defaults().empty());
	Check("screen saver: 0", Send(0x112, 0xF140) == 0 && Defaults().empty());
	// The low bits not masked off (quirk): handed on, nothing set.
	Send(0x112, 0xF062);
	Check("close with low bits: handed on", Handed_On(0x112, 0xF062));
	Send(0x112, 0xF022);
	Check("minimize with low bits: not set", !MainWindow::Minimized && Handed_On(0x112, 0xF022));
}

void TestWheel()
{
	static Command unnamed("Other");
	static Command up("SidebarUp");
	static Command down("SidebarDown");
	CommandClass::Array.AddItem(&unnamed);
	CommandClass::Array.AddItem(&up);
	CommandClass::Array.AddItem(&down);
	// A turn away from the user (positive): SidebarUp, with key 0.
	MainWindow::WheelBusy = false;
	Send(0x20A, 0x00780000);
	Check("wheel up: SidebarUp", up.Runs == 1 && up.Key == 0 && down.Runs == 0 && unnamed.Runs == 0
		&& !MainWindow::WheelBusy && Handed_On(0x20A, 0x00780000));
	// Towards the user (negative high word): SidebarDown.
	Send(0x20A, 0xFF880000u);
	Check("wheel down: SidebarDown", down.Runs == 1 && up.Runs == 1);
	// While a turn is handled: nothing run, still handed on.
	MainWindow::WheelBusy = true;
	Send(0x20A, 0x00780000);
	Check("wheel busy: nothing", up.Runs == 1 && MainWindow::WheelBusy && Handed_On(0x20A, 0x00780000));
	MainWindow::WheelBusy = false;
	// The command by name: the first of that name only; none, nothing.
	static Command twin("SidebarUp");
	CommandClass::Array.AddItem(&twin);
	MainWindow::Execute_Command("SidebarUp");
	Check("command: the first", up.Runs == 2 && twin.Runs == 0);
	MainWindow::Execute_Command("sidebarup");
	MainWindow::Execute_Command("Nothing");
	Check("command: case counts, none", up.Runs == 2 && twin.Runs == 0 && down.Runs == 1 && unnamed.Runs == 0);
	CommandClass::Array.Clear();
}

void TestOther()
{
	// Anything else: handed on.
	Check("other: handed on", Send(0x7E, 5, 6) == 0 && Handed_On(0x7E, 5, 6));
}

} // namespace

int main()
{
	Install();
	TestNetwork();
	TestIME();
	TestSimple();
	TestCreateDestroy();
	TestMove();
	TestPaint();
	TestActivate();
	TestSysCommand();
	TestWheel();
	TestOther();
	InputManagerClass::Instance = nullptr;
	WWMouseClass::Instance = nullptr;
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24a_wndproc: all passed\n");
	return 0;
}
