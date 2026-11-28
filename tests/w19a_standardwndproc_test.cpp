// The dialogs' common procedure (wave 19a): UI::StandardWndProc over the
// small window world of w19a_windowworld.h. Every message it answers:
// WM_DESTROY (the modeless list, the dialog count, the focus), WM_PAINT
// (nothing for a window not entered, SkipDraw, Paint, the fade's menu
// slide), WM_ERASEBKGND, WM_DRAWITEM, WM_NCHITTEST (the tooltip's text
// asked three ways), WM_INITDIALOG (with an id and without: the set-up
// passes in order, the layout band, the focus), 0x497, 0x4EC and the
// WM_CTLCOLOR range. The enumerations are logged by procedure. Expected
// values by hand from the disassembly.
// VERIFIES 0x622B50
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/dialogcontrol.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include "w19a_windowworld.h"
#include "w19l_callbackprobe.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckLog(std::string const & got, std::string const & expected, char const * what)
{
	if (got != expected) {
		std::printf("FAIL %s\n--- got\n%s--- expected\n%s", what, got.c_str(), expected.c_str());
		++failures;
	}
}

template<class T>
T * Fake(std::uintptr_t value)
{
	return reinterpret_cast<T *>(value);
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

char const * ProcName(Platform::EnumChildProc proc)
{
	using namespace OwnerDraw;
	struct Named
	{
		Platform::EnumChildProc Proc;
		char const * Name;
	};
	Named const names[] = {
		{&SetNeedsControlImage, "image"},
		{&ReplaceEditWithListboxProc, "listbox"},
		{&RegisterChildControlProc, "register"},
		{&ScaleControl, "scale"},
		{&InitCompactDialogControlsProc, "compact"},
		{&UpdateControlPositionProc, "position"},
		{&ClassifyLayoutBand, "band"},
		{&ResetControlDrawModeAndTimerProc, "drawmode"},
		{&SendTransitionCompleteToCustomTextChildProc, "transition"},
		{&CountLayoutButtonA, "countA"},
		{&CountLayoutButtonB, "countB"},
	};
	for (Named const & named : names) {
		if (named.Proc == proc) {
			return named.Name;
		}
	}
	return "?";
}

// What the dialog answers the tooltip text requests (0x4E9): the first for
// the control's own value, the second for -1.
WideChar const * firstText = u"";
WideChar const * secondText = u"";
void * underMouse = nullptr;
char brush = 0;
int sleeps = 0;

void InstallExtras()
{
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		W19a::Log.push_back(std::string("enum ") + ProcName(proc) + " "
			+ (param == 0 || param == 1 ? std::to_string(param) : std::string("ptr")));
		W19a::Enumerate(parent, proc, param, W19a::Count);
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x4E8) {
			W19a::Log.push_back("send " + W19a::Name(window) + " 0x4E8 " + W19a::Hex(wParam) + " "
				+ W19a::Hex(static_cast<std::uintptr_t>(lParam)));
			return 7;
		}
		if (message == 0x4E9) {
			auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
			W19a::Log.push_back("ask " + W19a::Name(window) + " " + W19a::Name(request->Control) + " "
				+ std::to_string(request->Value) + (Narrow(request->Text.PeekBuffer()).empty() ? "" : " filled?"));
			request->Text = request->Value == -1 ? secondText : firstText;
			return 0;
		}
		if (message == 0x4B2) {
			W19a::Log.push_back("tooltip " + W19a::Name(window) + " '"
				+ Narrow(reinterpret_cast<WideChar const *>(lParam)) + "'");
			return 0;
		}
		if (message == 0x4A9) {
			W19a::Log.push_back("send " + W19a::Name(window) + " 0x4A9 "
				+ W19a::Name(reinterpret_cast<void *>(wParam)) + " " + std::to_string(lParam));
			return 0;
		}
		W19a::Log.push_back("send " + W19a::Name(window) + " " + W19a::Hex(message) + " " + W19a::Hex(wParam)
			+ (lParam != 0 ? " ptr" : " 0"));
		return 0;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		for (int i = 0; i < W19a::Count; ++i) {
			if (W19a::Windows[i].Parent == dialog && W19a::Windows[i].Id == id) {
				return W19a::Handle(i);
			}
		}
		return nullptr;
	};
	Platform::DialogControlIdHandler = [](void * window) {
		W19a::Win const * const found = W19a::Find(window);
		return found != nullptr ? static_cast<int>(found->Id) : 0;
	};
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		W19a::Log.push_back("validate " + W19a::Name(window) + (rect != nullptr ? " rect" : " all"));
		return 1;
	};
	Platform::ChildWindowFromPointHandler = [](void * parent, Point2D point, unsigned flags) -> void * {
		W19a::Log.push_back("point " + W19a::Name(parent) + " " + std::to_string(point.X) + "," + std::to_string(point.Y)
			+ " " + std::to_string(flags));
		return underMouse;
	};
	Platform::StockObjectHandler = [](int index) -> void * { return index == 4 ? &brush : nullptr; };
	Platform::FocusHandler = [](void * window) -> void * {
		W19a::Log.push_back("focus " + W19a::Name(window));
		return nullptr;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		if (milliseconds == 30) {
			++sleeps;
		}
	};
}

void UninstallExtras()
{
	Platform::DialogItemHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
	Platform::ValidateRectHandler = nullptr;
	Platform::ChildWindowFromPointHandler = nullptr;
	Platform::StockObjectHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::SleepHandler = nullptr;
	W19a::Uninstall();
}

// A fresh world: the dialog w0 at (30, 20), 40 x 10, its procedure 0x1000.
void * Fresh()
{
	W19a::Reset();
	InstallExtras();
	W19a::Win & dialog = W19a::Add(nullptr, "#32770", 0x10000000, W19a::Box(30, 20, 40, 10));
	dialog.Procedure = 0x1000;
	return W19a::Handle(0);
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return UI::StandardWndProc(window, message, wParam, lParam);
}

void TestSimple()
{
	void * const dialog = Fresh();
	Check(Send(dialog, 0x14) == 1, "WM_ERASEBKGND: 1");
	OwnerDraw::DrawItemStruct item;
	Check(Send(dialog, 0x2B, 0, reinterpret_cast<std::intptr_t>(&item)) == 1, "WM_DRAWITEM: 1 (no screens: nothing drawn)");
	for (unsigned message = 0x132; message <= 0x138; ++message) {
		Check(Send(dialog, message) == reinterpret_cast<std::intptr_t>(&brush), "WM_CTLCOLOR*: the black brush");
	}
	Check(Send(dialog, 0x131) == 0 && Send(dialog, 0x139) == 0 && Send(dialog, 0x200) == 0 && Send(dialog, 0x111, 1) == 0
			&& Send(dialog, 0x498) == 0 && Send(dialog, 0x4ED) == 0,
		"other messages: 0");
	CheckLog(W19a::Since(0), "", "other messages: nothing done");

	Check(Send(dialog, 0x497, 5, 6) == 0, "0x497: 0");
	Check(Send(dialog, 0x4EC) == 0, "0x4EC: 0");
	CheckLog(W19a::Since(0), "send w0 0x4A9 w0 1\nenum transition 0\n",
		"0x497: 0x4A9 to itself (the window, 1); 0x4EC: the transition pass");

	// WM_DESTROY: off the modeless list, one dialog fewer, the focus to
	// the game's window.
	UI::ModelessDialogs.AddItem(dialog);
	int const count = Unsorted::WSDialogCount;
	void * const savedGame = Game::hWnd;
	Game::hWnd = W19a::Handle(9);
	std::size_t const mark = W19a::Log.size();
	Check(Send(dialog, 0x2) == 0, "WM_DESTROY: 0");
	Check(UI::ModelessDialogs.FindItemIndex(dialog) == -1 && Unsorted::WSDialogCount == count - 1,
		"WM_DESTROY: off the list, the count one less");
	CheckLog(W19a::Since(mark), "focus w9\n", "WM_DESTROY: the focus to the game's window");
	Game::hWnd = savedGame;
	Unsorted::WSDialogCount = count;
	UninstallExtras();
}

void TestPaint()
{
	using namespace OwnerDraw;
	void * const dialog = Fresh();
	W19a::Win & fadeControl = W19a::Add(dialog, "Button", 0, W19a::Box(0, 0, 1, 1));
	fadeControl.Id = 0x71A;

	Check(Send(dialog, 0xF) == 0, "WM_PAINT: 0 for a window not entered");
	CheckLog(W19a::Since(0), "", "WM_PAINT: not validated then");

	Dialogs.Insert(dialog, OwnerDrawDialogElement{});
	OwnerDrawDialogElement * element = Dialogs.Find(dialog);
	element->SetSkipDraw(true);
	element->SetHasFadeAnimation(true);
	Check(Send(dialog, 0xF) == 1, "WM_PAINT SkipDraw: 1");
	CheckLog(W19a::Since(0), "validate w0 all\n", "WM_PAINT SkipDraw: validated, nothing more");

	// Painted (Paint does nothing while NeedsControlImage is set), the fade
	// not set: validated, 0.
	element->SetSkipDraw(false);
	element->SetHasFadeAnimation(false);
	element->NeedsControlImage = 1;
	std::size_t mark = W19a::Log.size();
	Check(Send(dialog, 0xF) == 0, "WM_PAINT: 0");
	CheckLog(W19a::Since(mark), "validate w0 all\n", "WM_PAINT: validated");

	// The fade: control 0x71A sent 0x4E2, the menu slides out (no rows, no
	// pieces, no screens: 0 + 3 + 6 = 9 ticks, two counts, then 0x4ED),
	// the flag cleared.
	static RectangleStruct none{0, 0, 0, 0};
	MainScreenRect = &none;
	SideTopRect = &none;
	MapButtonRect = &none;
	WarningTemplateRect = &none;
	SmallButtonAnimRect = &none;
	SideBottomRect = &none;
	ButtonBackgroundCount = 0;
	int idles = 0;
	// The slide's sound service each tick (Audio::Service, 0x406F70, real
	// since wave 19b) seen through its clock (tests/w19l_callbackprobe.h).
	CallBackProbe::ClockProbe idle([&idles]() { ++idles; });
	element->SetHasFadeAnimation(true);
	sleeps = 0;
	mark = W19a::Log.size();
	Check(Send(dialog, 0xF) == 0, "WM_PAINT fade: 0");
	CheckLog(W19a::Since(mark),
		"send w1 0x4E2 0x0 0\n"
		"enum countA 0\n"
		"enum countB 0\n"
		"send w0 0x4ED 0x0 0\n"
		"validate w0 all\n",
		"WM_PAINT fade: 0x4E2 to control 0x71A, the slide out (0x4ED), validated");
	Check(sleeps == 9 && idles == 9, "WM_PAINT fade: nine ticks");
	Check(!Dialogs.Find(dialog)->HasFadeAnimation(), "WM_PAINT fade: the flag cleared");

	// Without control 0x71A: the slide alone.
	fadeControl.Id = 0x71B;
	Dialogs.Find(dialog)->SetHasFadeAnimation(true);
	mark = W19a::Log.size();
	Send(dialog, 0xF);
	CheckLog(W19a::Since(mark), "enum countA 0\nenum countB 0\nsend w0 0x4ED 0x0 0\nvalidate w0 all\n",
		"WM_PAINT fade: no 0x4E2 without the control");
	UninstallExtras();
}

void TestHitTest()
{
	void * const dialog = Fresh();
	W19a::Win & tooltip = W19a::Add(dialog, "Static", 0, W19a::Box(0, 0, 1, 1));
	tooltip.Id = 0x695;
	W19a::Win & button = W19a::Add(dialog, "Button", 0, W19a::Box(60, 40, 10, 10));
	button.Id = 0x501;
	void * const child = W19a::Handle(2);
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 10, 10)); // w3: no tooltip control
	std::intptr_t const at = (50 << 16) | 100;

	Check(Send(W19a::Handle(3), 0x84, 0, at) == 0, "WM_NCHITTEST without a tooltip: 0");
	CheckLog(W19a::Since(0), "", "WM_NCHITTEST without a tooltip: nothing");

	// No child under the point (100 - 30, 50 - 20): an empty text.
	underMouse = nullptr;
	std::size_t mark = W19a::Log.size();
	Check(Send(dialog, 0x84, 0, at) == 0, "WM_NCHITTEST: 0");
	CheckLog(W19a::Since(mark), "point w0 70,30 1\ntooltip w1 ''\n", "WM_NCHITTEST: no child, \"\"");

	// The child's own answer (7, to 0x4E8 with the position) asked first.
	underMouse = child;
	firstText = u"Hello";
	secondText = u"Again";
	mark = W19a::Log.size();
	Send(dialog, 0x84, 0, at);
	CheckLog(W19a::Since(mark), "point w0 70,30 1\nsend w2 0x4E8 0x0 0x320064\nask w0 w2 7\ntooltip w1 'Hello'\n",
		"WM_NCHITTEST: the text for the child's value");

	// Empty: asked again with -1.
	firstText = u"";
	mark = W19a::Log.size();
	Send(dialog, 0x84, 0, at);
	CheckLog(W19a::Since(mark),
		"point w0 70,30 1\nsend w2 0x4E8 0x0 0x320064\nask w0 w2 7\nask w0 w2 -1\ntooltip w1 'Again'\n",
		"WM_NCHITTEST: then for -1");

	// Both empty: the label (none for a dialog not entered): "".
	secondText = u"";
	mark = W19a::Log.size();
	Send(dialog, 0x84, 0, at);
	CheckLog(W19a::Since(mark), "point w0 70,30 1\nsend w2 0x4E8 0x0 0x320064\nask w0 w2 7\nask w0 w2 -1\ntooltip w1 ''\n",
		"WM_NCHITTEST: then the label");

	// The coordinates unsigned: x 0xFFF0 is 65520.
	underMouse = nullptr;
	mark = W19a::Log.size();
	Send(dialog, 0x84, 0, (5 << 16) | 0xFFF0);
	CheckLog(W19a::Since(mark), "point w0 65490,-15 1\ntooltip w1 ''\n", "WM_NCHITTEST: x read unsigned");
	firstText = u"";
	UninstallExtras();
}

void TestInitDialog()
{
	using namespace OwnerDraw;
	int const savedBaseWidth = ScaleBaseWidth;
	int const savedBaseHeight = ScaleBaseHeight;
	int const savedTargetWidth = ScaleTargetWidth;
	int const savedTargetHeight = ScaleTargetHeight;
	ScaleBaseWidth = 100;
	ScaleBaseHeight = 100;
	ScaleTargetWidth = 100;
	ScaleTargetHeight = 100;
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	ConvertClass * const savedShell = ShellConvert;
	ShellConvert = Fake<ConvertClass>(0x6003);
	int const count = Unsorted::WSDialogCount;

	// With an id (0x10C, a band 1 dialog), out of the in-game frame.
	void * dialog = Fresh();
	ExtraClassesRegistered = 0;
	SessionClass::Instance.InGameFrameActive = false;
	static std::uint16_t const id = 0x10C;
	Check(Send(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(&id)) == 0, "WM_INITDIALOG: 0");
	CheckLog(W19a::Since(0),
		"register ComboDropWin 0x3 0x60D540 ComboDropWin\n"
		"register NewEdit 0x83 0x60D520 nomenu\n"
		"enum image 1\n"
		"enum listbox 1\n"
		"enum register 0\n"
		"setlong w0 -4 0x610CA0\n"
		"call 0x1000 w0 0xD 0x800\n"
		"send w0 0x497 0x0 0\n"
		"enum image 0\n"
		"enum scale 1\n"
		"move w0 30,20 41x11 1\n"
		"enum compact 0\n"
		"move w0 0,0 800x600 0\n"
		"enum position ptr\n"
		"enum band 0\n"
		"enum drawmode 0\n"
		"focus w0\n",
		"WM_INITDIALOG with an id: the set-up, scaled, band 1 placed from 640 x 480, the passes, the focus");
	OwnerDrawDialogElement const * element = Dialogs.Find(dialog);
	Check(element != nullptr && element->DialogID == 0x10C && element->LayoutBand() == 1
			&& element->NeedsControlImage == 0,
		"WM_INITDIALOG with an id: the id, band 1");
	Check(element != nullptr && element->StaticShapeDrawer == Fake<ConvertClass>(0x6003),
		"WM_INITDIALOG: the not-in-game art");
	Check(PositionedDialog == dialog && Unsorted::WSDialogCount == count + 1, "WM_INITDIALOG: one dialog more");
	UninstallExtras();

	// Without one, in the in-game frame: the entered element's id is 0
	// again (no band), no art.
	dialog = Fresh();
	ExtraClassesRegistered = 1;
	SessionClass::Instance.InGameFrameActive = true;
	OwnerDrawDialogElement entered;
	entered.DialogID = 0x10C;
	Dialogs.Insert(dialog, entered);
	Send(dialog, 0x110, 0, 0);
	CheckLog(W19a::Since(0),
		"enum image 1\n"
		"enum listbox 1\n"
		"enum register 0\n"
		"setlong w0 -4 0x610CA0\n"
		"call 0x1000 w0 0xD 0x800\n"
		"send w0 0x497 0x0 0\n"
		"enum image 0\n"
		"enum scale 1\n"
		"move w0 30,20 41x11 1\n"
		"enum compact 0\n"
		"enum band 0\n"
		"enum drawmode 0\n"
		"focus w0\n",
		"WM_INITDIALOG without an id: the set-up, no band");
	element = Dialogs.Find(dialog);
	Check(element != nullptr && element->DialogID == 0 && element->LayoutBand() == 0
			&& element->StaticShapeDrawer == nullptr,
		"WM_INITDIALOG without an id: the id 0, no band, no art");
	Check(Unsorted::WSDialogCount == count + 2, "WM_INITDIALOG: counted again");
	UninstallExtras();

	SessionClass::Instance.InGameFrameActive = false;
	Unsorted::WSDialogCount = count;
	ShellConvert = savedShell;
	ScaleBaseWidth = savedBaseWidth;
	ScaleBaseHeight = savedBaseHeight;
	ScaleTargetWidth = savedTargetWidth;
	ScaleTargetHeight = savedTargetHeight;
}

} // namespace

int main()
{
	// The screens the slide (DrawCampaignMenuTransition) draws on and copies
	// between: the executable reads them unchecked (FIX TransitionNoScreens).
	static BSurface primaryScreen(640, 480);
	static BSurface alternateScreen(640, 480);
	DSurface::Primary = &primaryScreen;
	DSurface::Alternate = &alternateScreen;
	TestSimple();
	TestPaint();
	TestHitTest();
	TestInitDialog();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_standardwndproc: ok\n");
	return 0;
}
