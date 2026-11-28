// The debug pages' window (wave 20b, middle range; game/debugpages.h): the
// pages made at start-up 0x5BC180, the window shown 0x5BC3C0, every page
// cleared 0x5BC4D0 and the window made 0x5BC530; also the functions the
// ledger does not list (no VERIFIES line): Request 0x5BC370, Wanted
// 0x5BC420, Current 0x5BC440, Select 0x5BC460 and the dialog procedure
// 0x5BC6E0 (its sound keys with the sound system down), and the MulDiv
// stand-in. The Win32 calls go to handlers of this test's that log them.
// Expected values by hand from the disassembly (the window's size: 79
// character widths + 20 across, 25 lines of height + external leading
// + 20 down; the font -MulDiv(8, LOGPIXELSY, 72) high).
// VERIFIES 0x5BC180
// VERIFIES 0x5BC3C0
// VERIFIES 0x5BC4D0
// VERIFIES 0x5BC530
#include "game/debugpages.h"

#include "audio/voxclass.h"
#include "platform/gdi.h"
#include "platform/gdiwindow.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"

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

using V = std::vector<std::string>;
V Log;

char InstanceObject;
char ParentObject;
char WindowObject;
char Dc;
char FontObject;
char OldFont;
int Dpi = 96;

std::string Who(void const * object)
{
	if (object == &ParentObject) {
		return "parent";
	}
	if (object == &WindowObject) {
		return "window";
	}
	if (object == nullptr) {
		return "null";
	}
	return "other";
}

Platform::DialogProc SeenProc = nullptr;
Platform::LogFont SeenFont;

void Install()
{
	Platform::CreateDialogParamHandler = [](void * instance, char const * name, void * parent,
		Platform::DialogProc proc, std::intptr_t param) -> void * {
		SeenProc = proc;
		Log.push_back(std::string("dialog ") + (instance == &InstanceObject ? "instance " : "? ")
			+ std::to_string(reinterpret_cast<std::uintptr_t>(name)) + " " + Who(parent) + " "
			+ std::to_string(param));
		return &WindowObject;
	};
	Platform::GetDCHandler = [](void * window) -> void * {
		Log.push_back("getdc " + Who(window));
		return &Dc;
	};
	Platform::ReleaseDCHandler = [](void * window, void * dc) {
		Log.push_back("release " + Who(window) + (dc == &Dc ? " dc" : " ?"));
		return 1;
	};
	Platform::DeviceCapsHandler = [](void * dc, int index) {
		Log.push_back("caps " + std::to_string(index) + (dc == &Dc ? "" : "?"));
		return Dpi;
	};
	Platform::CreateFontIndirectHandler = [](Platform::LogFont const * font) -> void * {
		SeenFont = *font;
		Log.push_back("font");
		return &FontObject;
	};
	Platform::SelectObjectHandler = [](void * dc, void * object) -> void * {
		Log.push_back(dc != &Dc ? "select?" : object == &FontObject ? "select font" : object == &OldFont ? "select old"
			: "select other");
		return &OldFont;
	};
	Platform::TextMetricsHandler = [](void * dc, Platform::TextMetric * metrics) {
		Log.push_back(dc == &Dc ? "metrics" : "metrics?");
		metrics->Height = 12;
		metrics->ExternalLeading = 2;
		metrics->MaxCharWidth = 8;
		metrics->AveCharWidth = 7;
		return 1;
	};
	Platform::SysColorHandler = [](int index) -> unsigned {
		Log.push_back("syscolor " + std::to_string(index));
		return 0x100u + static_cast<unsigned>(index);
	};
	Platform::AdjustWindowRectPlainHandler = [](LTRBStruct * rect, unsigned style, int menu) {
		char text[96];
		std::snprintf(text, sizeof text, "adjust %d %d %d %d %x %d", rect->Left, rect->Top, rect->Right, rect->Bottom,
			style, menu);
		Log.push_back(text);
		rect->Left -= 3;
		rect->Top -= 22;
		rect->Right += 3;
		rect->Bottom += 3;
		return 1;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		Log.push_back("rect " + Who(window));
		*rect = LTRBStruct{10, 20, 800, 600};
		return 1;
	};
	Platform::MoveWindowHandler = [](void * window, int x, int y, int width, int height, int repaint) {
		char text[96];
		std::snprintf(text, sizeof text, "move %s %d %d %d %d %d", Who(window).c_str(), x, y, width, height, repaint);
		Log.push_back(text);
		return 1;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back("show " + Who(window) + " " + std::to_string(command));
		return 0;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Log.push_back("focus " + Who(window));
		return nullptr;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		Log.push_back("invalidate " + Who(window) + (rect == nullptr ? " all " : " part ") + std::to_string(erase));
		return 1;
	};
	Platform::BeginPaintHandler = [](void * window, Platform::PaintStruct *) -> void * {
		Log.push_back("begin " + Who(window));
		return &Dc;
	};
	Platform::EndPaintHandler = [](void * window, Platform::PaintStruct const *) {
		Log.push_back("end " + Who(window));
		return 1;
	};
}

void Uninstall()
{
	Platform::CreateDialogParamHandler = nullptr;
	Platform::GetDCHandler = nullptr;
	Platform::ReleaseDCHandler = nullptr;
	Platform::DeviceCapsHandler = nullptr;
	Platform::CreateFontIndirectHandler = nullptr;
	Platform::SelectObjectHandler = nullptr;
	Platform::TextMetricsHandler = nullptr;
	Platform::SysColorHandler = nullptr;
	Platform::AdjustWindowRectPlainHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::BeginPaintHandler = nullptr;
	Platform::EndPaintHandler = nullptr;
}

void Reset()
{
	DebugPages::Destroy();
	DebugPages::Window = nullptr;
	DebugPages::Font = nullptr;
	DebugPages::Shown = false;
	DebugPages::Visible = false;
	DebugPages::CurrentPage = nullptr;
	DebugPages::Enabled = false;
	DebugPages::Instance = nullptr;
	DebugPages::Parent = nullptr;
	Log.clear();
}

bool Blank(DebugPage const * page)
{
	for (int i = 0; i < DebugPage::Cells; ++i) {
		if (page->Text[i] != ' ' || page->Colors[i] != 0) {
			return false;
		}
	}
	return page->Changed;
}

void Scribble(DebugPage * page)
{
	page->Text[3] = 'x';
	page->Colors[3] = 1;
	page->Changed = false;
}

V const WindowMade = {
	"dialog instance 248 parent 0",
	"getdc window",
	"caps 90",
	"font",
	"select font",
	"metrics",
	"select old",
	"syscolor 15",
	"syscolor 8",
	// 8 x 79 + 20 = 652; (12 + 2) x 25 + 20 = 370.
	"adjust 0 0 652 370 c00000 0",
	"rect parent",
	// 800 + 5; 652 + 6 across, 370 + 25 down.
	"move window 805 0 658 395 1",
	"show window 0",
	"focus parent",
	"release window dc",
};

void TestMulDiv()
{
	Check("muldiv: exact", Platform::Mul_Div(8, 99, 72) == 11);
	Check("muldiv: rounded down", Platform::Mul_Div(8, 96, 72) == 11); // 10.67
	Check("muldiv: half away from zero", Platform::Mul_Div(5, 3, 2) == 8 && Platform::Mul_Div(-5, 3, 2) == -8
		&& Platform::Mul_Div(5, 3, -2) == -8 && Platform::Mul_Div(-5, -3, -2) == -8);
	Check("muldiv: no denominator", Platform::Mul_Div(1, 1, 0) == -1);
	Check("muldiv: overflow", Platform::Mul_Div(0x40000000, 4, 1) == -1);
	Check("muldiv: 64-bit product", Platform::Mul_Div(0x40000000, 4, 8) == 0x20000000);
}

// The pages' two colours are the heap's bytes after Init in the
// executable (FIX DebugPageColorsZeroed); the tests that draw start them
// at 0.
void ZeroColors()
{
	for (DebugPage * page : DebugPages::Pages) {
		if (page != nullptr) {
			page->Color = 0;
			page->DrawnColor = 0;
		}
	}
}

void TestInit()
{
	Reset();
	Install();
	DebugPages::Init(&InstanceObject, &ParentObject, true);
	Check("init: the arguments kept", DebugPages::Instance == &InstanceObject && DebugPages::Parent == &ParentObject
		&& DebugPages::Enabled);
	bool made = true;
	for (int i = 0; i < 8; ++i) {
		DebugPage const * const page = DebugPages::Pages[i];
		made = made && page != nullptr && page->Index == i && page->CursorX == 0 && page->CursorY == 0
			&& page->WindowX == 0 && page->WindowY == 0 && page->Width == 80 && page->Height == 25
			&& Blank(page);
		// The colours: heap bytes in the executable; FIX
		// DebugPageColorsZeroed starts them at 0.
		if constexpr (Fixes::Enabled) {
			made = made && page != nullptr && page->Color == 0 && page->DrawnColor == 0;
		}
	}
	Check("init: eight blank pages", made);
	ZeroColors();
	Check("init: the first is current", DebugPages::CurrentPage == DebugPages::Pages[0]);
	Check("init: not shown unless asked for", DebugPages::Window == nullptr && !DebugPages::Visible && Log.empty());

	// Show: the window made, then shown.
	Log.clear();
	DebugPages::Show();
	V shown = WindowMade;
	shown.push_back("show window 1");
	shown.push_back("focus parent");
	Check("show: the window made and shown", Log == shown && DebugPages::Window == &WindowObject
		&& DebugPages::Font == &FontObject && DebugPages::Visible);
	Check("show: the procedure", SeenProc == &DebugPages::Dialog_Proc);
	Check("show: the font", SeenFont.Height == -11 && std::strcmp(SeenFont.FaceName, "Courier") == 0
		&& SeenFont.Width == 0 && SeenFont.Weight == 0 && SeenFont.CharSet == 0);
	Check("show: the metrics and colours", DebugPages::CharHeight == 12 && DebugPages::CharLeading == 2
		&& DebugPages::CharWidth == 8 && DebugPages::BackColor == 0x10F && DebugPages::TextColor == 0x108);
	if (Log != shown) {
		for (std::string const & line : Log) {
			std::printf("  %s\n", line.c_str());
		}
	}

	// Again: the window is there, only shown.
	Log.clear();
	DebugPages::Show();
	Check("show: again, only shown", Log == (V{"show window 1", "focus parent"}));

	// Not enabled: nothing.
	Log.clear();
	DebugPages::Enabled = false;
	DebugPages::Show();
	Check("show: not enabled, nothing", Log.empty());
	Uninstall();
}

void TestInitShown()
{
	Reset();
	Install();
	Dpi = 120;
	DebugPages::Shown = true;
	DebugPages::Init(&InstanceObject, &ParentObject, false);
	ZeroColors();
	Check("init: asked for but not enabled, no window", Log.empty() && DebugPages::Window == nullptr);
	Reset();
	DebugPages::Shown = true;
	DebugPages::Init(&InstanceObject, &ParentObject, true);
	ZeroColors();
	Check("init: asked for and enabled, shown", Log.size() == WindowMade.size() + 2 && DebugPages::Visible
		&& Log.back() == "focus parent");
	// The pages are drawn as they are cleared once the window is up: only
	// the current one.
	Check("init: the font for 120 dpi", SeenFont.Height == -13);
	Dpi = 96;
	Uninstall();
}

void TestRequest()
{
	Reset();
	Install();
	DebugPages::Request();
	Check("request: no main window, only asked for", DebugPages::Shown && Log.empty());
	DebugPages::Shown = false;
	DebugPages::Parent = &ParentObject;
	DebugPages::Request();
	Check("request: not enabled, nothing", !DebugPages::Shown && Log.empty());
	DebugPages::Enabled = true;
	DebugPages::Instance = &InstanceObject;
	DebugPages::Request();
	Check("request: shown, not marked", !DebugPages::Shown && DebugPages::Visible
		&& Log.size() == WindowMade.size() + 2);
	Uninstall();
}

void TestWantedCurrent()
{
	Reset();
	Check("wanted: neither", !DebugPages::Wanted());
	DebugPages::Shown = true;
	Check("wanted: asked for", DebugPages::Wanted());
	DebugPages::Shown = false;
	DebugPages::Visible = true;
	Check("wanted: up", DebugPages::Wanted());
	DebugPage page{};
	DebugPages::CurrentPage = &page;
	Check("current", DebugPages::Current() == &page);
	DebugPages::CurrentPage = nullptr;
	DebugPages::Visible = false;
}

void TestSelectClearAll()
{
	Reset();
	DebugPages::Init(&InstanceObject, &ParentObject, false);
	ZeroColors();
	for (DebugPage * page : DebugPages::Pages) {
		Scribble(page);
	}
	DebugPages::Clear_All();
	bool blank = true;
	for (DebugPage * page : DebugPages::Pages) {
		blank = blank && Blank(page);
	}
	Check("clear all: every page blank", blank && DebugPages::CurrentPage == DebugPages::Pages[0]);

	Scribble(DebugPages::Pages[3]);
	DebugPages::Select(3);
	Check("select: current and blank", DebugPages::CurrentPage == DebugPages::Pages[3] && Blank(DebugPages::Pages[3]));
	// Outside the table and pages never made: the executable reads past
	// the table and clears through null; only the fixes run them (FIX
	// DebugPagesIndexBound, DebugPagesNullPage).
	if constexpr (Fixes::Enabled) {
		DebugPages::Select(8);
		DebugPages::Select(-1);
		Check("select: outside the table, nothing (fix)", DebugPages::CurrentPage == DebugPages::Pages[3]);

		DebugPages::Destroy();
		DebugPages::Clear_All();
		DebugPages::Select(2);
		Check("select: a page never made, current null (fix)", DebugPages::CurrentPage == nullptr);
	}
}

std::intptr_t Key(int key)
{
	return DebugPages::Dialog_Proc(&WindowObject, 0x102, static_cast<std::uintptr_t>(key), 0);
}

void TestDialogProc()
{
	Reset();
	Install();
	DebugPages::Init(&InstanceObject, &ParentObject, true);
	ZeroColors();
	DebugPages::Show();

	// WM_PAINT: the page drawn between BeginPaint and EndPaint.
	Log.clear();
	Check("paint: answers 1", DebugPages::Dialog_Proc(&WindowObject, 0x0F, 0, 0) == 1);
	Check("paint: invalidated, painted", Log.size() > 4 && Log[0] == "invalidate window all 1" && Log[1] == "begin window"
		&& Log[2] == "getdc window" && Log.back() == "end window");
	DebugPages::Visible = false;
	Log.clear();
	DebugPages::Dialog_Proc(&WindowObject, 0x0F, 0, 0);
	Check("paint: not up, nothing drawn", Log == (V{"invalidate window all 1", "begin window", "end window"}));
	DebugPages::Visible = true;

	// Other messages answer 0 and do nothing.
	Log.clear();
	Check("other message: 0", DebugPages::Dialog_Proc(&WindowObject, 0x200, 0, 0) == 0 && Log.empty()
		&& DebugPages::Sound == nullptr);

	// The page keys.
	Scribble(DebugPages::Pages[5]);
	Check("key A: answers 0", Key('A') == 0);
	Check("key A: page 5, blank", DebugPages::CurrentPage == DebugPages::Pages[5] && Blank(DebugPages::Pages[5]));
	Check("a key: the sound handle made", DebugPages::Sound != nullptr);
	Key('m');
	Check("key m: page 6", DebugPages::CurrentPage == DebugPages::Pages[6]);
	Key('I');
	Check("key I: page 7", DebugPages::CurrentPage == DebugPages::Pages[7]);
	Key(',');
	Check("key ,: around to page 0", DebugPages::CurrentPage == DebugPages::Pages[0]);
	Key('<');
	Check("key <: page 1", DebugPages::CurrentPage == DebugPages::Pages[1]);
	Key('.');
	Key('>');
	Check("keys . >: back around to page 7", DebugPages::CurrentPage == DebugPages::Pages[7]);

	// The priority and announcement keys (no announcer stream: nothing is
	// spoken).
	Key('3');
	Check("key 3: priority 2", DebugPages::AnnouncementPriority == 2);
	Key('1');
	Check("key 1: priority 0", DebugPages::AnnouncementPriority == 0);
	VoxClass::Array.Count = 20; // only the count is read without a stream
	DebugPages::NextAnnouncement = 0;
	Key('q');
	Key('W');
	Key('e');
	Key('O');
	Check("announcement keys: counted", DebugPages::NextAnnouncement == 4);
	DebugPages::NextAnnouncement = 16;
	Key('q');
	Check("announcement keys: 16 kept", DebugPages::NextAnnouncement == 17);
	Key('q');
	Check("announcement keys: past 16, from 0", DebugPages::NextAnnouncement == 1);
	DebugPages::NextAnnouncement = 7;
	VoxClass::Array.Count = 7;
	Key('Q');
	Check("announcement keys: at the count, from 0", DebugPages::NextAnnouncement == 1);
	VoxClass::Array.Count = 0;

	// N turns the flag over; [ without a device makes no stream; ] with
	// none does nothing; L, T and S with the sound system down do nothing.
	DebugPages::Flag = 0;
	Key('n');
	Check("key n: the flag set", DebugPages::Flag == 1);
	Key('N');
	Check("key N: the flag cleared", DebugPages::Flag == 0);
	DebugPages::Streams[0] = reinterpret_cast<AudioStream *>(&Dc);
	Key('[');
	Check("key [: no device, the slot null, none counted", DebugPages::Streams[0] == nullptr
		&& DebugPages::StreamCount == 0);
	Key(']');
	Check("key ]: none, nothing", DebugPages::StreamCount == 0);
	Key('L');
	Key('t');
	Key('s');
	Key('Z');
	Check("other keys: nothing", DebugPages::CurrentPage == DebugPages::Pages[7] && DebugPages::Flag == 0);

	// WM_COMMAND: hidden.
	Log.clear();
	DebugPages::Shown = true;
	Check("command: answers 1", DebugPages::Dialog_Proc(&WindowObject, 0x111, 2, 0) == 1);
	Check("command: hidden", !DebugPages::Shown && !DebugPages::Visible && Log == (V{"show window 0"}));
	Uninstall();
	Reset();
}

} // namespace

int main()
{
	TestMulDiv();
	TestInit();
	TestInitShown();
	TestRequest();
	TestWantedCurrent();
	TestSelectClearAll();
	TestDialogProc();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
