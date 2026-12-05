// OwnerDraw::DefaultHandler (wave 26, C01): the window procedure every
// owner-drawn window is subclassed with. Expected values by hand from the
// disassembly (0x610CA0 to 0x6128FE).
// VERIFIES 0x610CA0
// VERIFIES 0x612860
#include "w25w_od_world.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/gdi.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"

#include <cstring>
#include <string>

namespace {

using W25wOd::Check;

// A surface that logs what is done to it.
struct LogSurface : Surface
{
	std::string Name;
	explicit LogSurface(char const * name) : Surface(640, 480), Name(name) {}
	~LogSurface() override { W19a::Log.push_back("delete " + Name); }
	void * Lock(int x, int y) override
	{
		W19a::Log.push_back("lock " + Name + " " + std::to_string(x) + "," + std::to_string(y));
		return nullptr;
	}
	bool Unlock() override
	{
		W19a::Log.push_back("unlock " + Name);
		return true;
	}
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool a, bool b) override
	{
		auto const box = [](RectangleStruct const * r) {
			return std::to_string(r->X) + "," + std::to_string(r->Y) + "," + std::to_string(r->Width) + ","
				+ std::to_string(r->Height);
		};
		W19a::Log.push_back("copy " + Name + " " + box(to) + " from " + static_cast<LogSurface *>(source)->Name + " "
			+ box(from) + " " + std::to_string(a) + std::to_string(b));
		return true;
	}
};

// What the procedures answer (the owner-draw procedure is logged by the
// handler below), and a hook run inside a call.
std::intptr_t Answer = 0x55;
void (*InsideCall)(std::uintptr_t, void *, unsigned) = nullptr;
int Depth = 0;
std::u16string LastTip;

std::intptr_t (*WorldLong)(void *, int) = nullptr;

void Install()
{
	W25wOd::Reset();
	WorldLong = Platform::WindowLongHandler;
	// DWL_DLGPROC (4): set for the dialogs (class "#32770").
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		if (index == 4) {
			W19a::Win const * const found = W19a::Find(window);
			return found != nullptr && found->Class == "#32770" ? 1 : 0;
		}
		return WorldLong(window, index);
	};
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
		std::uintptr_t wParam, std::intptr_t) -> std::intptr_t {
		W19a::Log.push_back("call " + W19a::Hex(procedure) + " " + W19a::Name(window) + " " + W19a::Hex(message) + " "
			+ W19a::Hex(wParam));
		if (InsideCall != nullptr && Depth == 0) {
			++Depth;
			InsideCall(procedure, window, message);
			--Depth;
		}
		return Answer;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		W19a::Log.push_back("send " + W19a::Name(window) + " " + W19a::Hex(message) + " " + W19a::Hex(wParam));
		if (message == 0x4E8) {
			return 7;
		}
		if (message == 0x4E9) {
			auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
			if (request->Value == -1) {
				request->Text = u"Tip";
			}
		}
		if (message == 0x4B2) {
			LastTip = reinterpret_cast<WideChar const *>(lParam);
		}
		return 0;
	};
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		W19a::Log.push_back("enum " + W19a::Name(parent));
		W19a::Enumerate(parent, proc, param, W19a::Count);
		return 1;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		for (int i = 0; i < W19a::Count; ++i) {
			if (W19a::Windows[i].Parent == dialog && W19a::Windows[i].Id == id) {
				return W19a::Handle(i);
			}
		}
		return nullptr;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		W19a::Log.push_back("focus " + W19a::Name(window));
		return nullptr;
	};
	Platform::WindowPosHandler = [](void * window, void *, int, int, int, int, unsigned flags) {
		W19a::Log.push_back("setpos " + W19a::Name(window) + " " + std::to_string(flags)
			+ (OwnerDraw::AboutToCallSetWindowPos ? " busy" : ""));
		return 1;
	};
	DSurface::IsFocused = true;
	OwnerDraw::LastFocused = true;
	Answer = 0x55;
	InsideCall = nullptr;
}

void Uninstall()
{
	Platform::DialogItemHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::WindowPosHandler = nullptr;
	W25wOd::Uninstall();
	DSurface::IsFocused = false;
}

std::intptr_t Proc(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	W19a::Log.clear();
	return OwnerDraw::DefaultHandlerProc(window, message, wParam, lParam);
}

// w0 a dialog with w1 (a button, id 0x10) and the tooltip control w2
// (id 0x695); w3 a second dialog with w4 (id 5).
void World()
{
	W19a::Add(nullptr, "#32770", 0, W19a::Box(10, 20, 100, 50));
	W19a::Add(W19a::Handle(0), "Button", 0, W19a::Box(15, 25, 30, 10)).Id = 0x10;
	W19a::Add(W19a::Handle(0), "Static", 0, W19a::Box(0, 0, 1, 1)).Id = 0x695;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(20, 22, 100, 50));
	W19a::Add(W19a::Handle(3), "Edit", 0, W19a::Box(65, 35, 10, 10)).Id = 5;
	OwnerDraw::SubclassProcs.Insert(W19a::Handle(1), std::uintptr_t{OwnerDraw::OwnerDrawButtonHandler});
	OwnerDraw::SubclassProcs.Insert(W19a::Handle(0), std::uintptr_t{0x1234});
	OwnerDraw::SubclassProcs.Insert(W19a::Handle(4), std::uintptr_t{0x4444});
}

void TestForwarding()
{
	Install();
	World();
	void * const button = W19a::Handle(1);
	Check(Proc(button, 0x20) == 1 && W19a::Log.empty(), "WM_SETCURSOR: 1");
	Check(Proc(button, 0x201, 1) == 0x55 && W19a::Since(0) == "call 0x612B70 w1 0x201 0x1\n",
		"a message handed to the owner-draw procedure");
	Check(Proc(button, 0x110) == 0 && W19a::Since(0) == "call 0x612B70 w1 0x110 0x0\n", "WM_INITDIALOG: 0");
	Check(Proc(W19a::Handle(2), 0x201) == 0 && W19a::Log.empty(), "no procedure: nothing called, 0");
	Check(Proc(button, 0x105, 9) == 0x55 && W19a::Since(0) == "send null 0x105 0x9\ncall 0x612B70 w1 0x105 0x9\n",
		"Alt+Tab up told to the game window");
	Check(Proc(button, 0x14) == 1 && W19a::Log.empty(), "WM_ERASEBKGND: 1, not handed on");
	Check(Proc(button, 0xD) == 0 && Proc(button, 0x143) == -1 && Proc(button, 0x18C) == -1 && W19a::Log.empty(),
		"the boxes' text messages not handed on");

	// A message already being handled is dropped, WM_COMMAND is not.
	InsideCall = [](std::uintptr_t, void * window, unsigned message) {
		Check(OwnerDraw::DefaultHandlerProc(window, message, 2, 0) == (message == 0x111 ? 0x55 : 0), "nested answer");
	};
	Check(Proc(button, 0x201, 1) == 0x55 && W19a::Since(0) == "call 0x612B70 w1 0x201 0x1\n", "nested: dropped");
	Check(Proc(button, 0x111, 1) == 0x55
			&& W19a::Since(0) == "call 0x612B70 w1 0x111 0x1\ncall 0x612B70 w1 0x111 0x2\n",
		"nested WM_COMMAND: handled");
	InsideCall = nullptr;
	Check(Proc(button, 0x201, 3) == 0x55 && W19a::Since(0) == "call 0x612B70 w1 0x201 0x3\n",
		"the guard's entry gone after the call");
	Uninstall();
}

void TestElement()
{
	Install();
	World();
	void * const button = W19a::Handle(1);
	OwnerDrawDialogElement * const dialog = W25wOd::Enter(W19a::Handle(0), 0xB);
	OwnerDrawDialogElement * const element = W25wOd::Enter(button, 0);
	Check(Proc(button, 0x4A0) == 0 && W19a::Log.empty(), "0x4A0: no linked window");
	element->LinkedWindow = W19a::Handle(0);
	Check(Proc(button, 0x4A0) == 1, "0x4A0: a linked window");
	element->NeedsControlImage = 3;
	Check(Proc(button, 0x49D, 0, 5) == 0x55 && element->NeedsControlImage == 5 && dialog->NeedsControlImage == 5
			&& W19a::Since(0) == "call 0x612B70 w1 0x49D 0x0\n",
		"0x49D: both set, then handed on");
	Answer = 0;
	Check(Proc(W19a::Handle(4), 0x49D, 0, 5) == 0 && W19a::Since(0) == "call 0x4444 w4 0x49D 0x0\n",
		"0x49D without an element: handed on");
	Answer = 0x55;
	LogSurface picture("picture");
	Check(Proc(button, 0x49C, 0, reinterpret_cast<std::intptr_t>(&picture)) == 0 && element->ControlImage == &picture
			&& Proc(button, 0x49C, 0, 0) == reinterpret_cast<std::intptr_t>(&picture) && W19a::Log.empty(),
		"0x49C: ControlImage swapped");
	Check(Proc(button, 0x4AA, 0, 9) == 0 && Proc(button, 0x4AA, 0, 4) == 9 && element->Value018 == 4,
		"0x4AA: swapped");
	Check(Proc(button, 0x49A, 0, 6) == 0 && Proc(button, 0x49A, 0, 0) == 6, "0x49A: swapped");
	Check(Proc(button, 0x4EB, 0, 8) == 0x55 && element->Value050 == 8, "0x4EB: set, handed on");
	Check(Proc(button, 0x4D1, 1) == 0 && element->NewEditAsciiOnly == 1 && Proc(button, 0x4D1, 0) == 1
			&& W19a::Log.empty(),
		"0x4D1: NewEditAsciiOnly swapped, not handed on");
	Check(Proc(button, 0x4CE) == 1 && W19a::Log.empty(), "0x4CE: no text from 0x4B4");
	Check(Proc(button, 0x4B4, 0, reinterpret_cast<std::intptr_t>("Hi\xE9")) == 0x55 && element->HasText == 1
			&& std::u16string(element->TextBuffer) == u"Hié",
		"0x4B4: the narrow text widened");
	Check(Proc(button, 0x4CE) == 0, "0x4CE: text from 0x4B4");
	WideChar wide[8] = {9, 9, 9, 9, 9, 9, 9, 9};
	Proc(button, 0x4B3, 8, reinterpret_cast<std::intptr_t>(wide));
	Check(std::u16string(wide) == u"Hié" && wide[7] == 0, "0x4B3: copied, the rest zeroed");
	Proc(button, 0x4B3, 2, reinterpret_cast<std::intptr_t>(wide));
	Check(std::u16string(wide) == u"H", "0x4B3: the last unit cleared");
	char narrow[8] = {};
	Proc(button, 0x4B5, 8, reinterpret_cast<std::intptr_t>(narrow));
	Check(std::strncmp(narrow, "Hi", 2) == 0, "0x4B5: narrowed");
	Proc(button, 0x4B5, 2, reinterpret_cast<std::intptr_t>(narrow));
	Check(std::strcmp(narrow, "H") == 0, "0x4B5: the last byte cleared");

	// 0x4B2: the wide text set; a changed one stops a running typewriter.
	element->StaticDrawMode = 1;
	element->SetStaticAnimationRunning(true);
	int const kills = Platform::Timer_Kills;
	Check(Proc(button, 0x4B2, 0, reinterpret_cast<std::intptr_t>(u"Hié")) == 0x55 && element->HasText == 0
			&& element->StaticAnimationRunning() && Platform::Timer_Kills == kills,
		"0x4B2: the same text does not stop it");
	Check(Proc(button, 0x4B2, 0, reinterpret_cast<std::intptr_t>(u"Yo")) == 0x55
			&& std::u16string(element->TextBuffer) == u"Yo" && !element->StaticAnimationRunning()
			&& Platform::Timer_Kills == kills + 1 && W19a::Since(0) == "send w1 0x4EE 0x0\ncall 0x612B70 w1 0x4B2 0x0\n",
		"0x4B2: a new text stops it");
	Proc(button, 0x4B2, 0, 0);
	Check(element->TextBuffer == nullptr, "0x4B2: no text");

	// The focus and the hidden window.
	Check(Proc(button, 7, reinterpret_cast<std::uintptr_t>(W19a::Handle(4))) == 0x55 && element->HasFocus == 1
			&& W19a::Since(0).rfind("focus w4\ncall 0x612B70 w1 0x7 0x", 0) == 0,
		"WM_SETFOCUS: the button's focus handed over, HasFocus");
	Check(Proc(button, 8) == 0x55 && element->HasFocus == 0, "WM_KILLFOCUS: HasFocus cleared");
	element->SetWord(0x1FC, 3);
	Proc(button, 0x18, 1);
	Check(element->Word(0x1FC) == 3, "WM_SHOWWINDOW shown: kept");
	Proc(button, 0x18, 0);
	Check(element->Word(0x1FC) == 0, "WM_SHOWWINDOW hidden: cleared");

	// 0x49F and 0x49E: a device context's state saved and put back.
	static int Font = 0;
	static int Stock = 0;
	Platform::StockObjectHandler = [](int index) -> void * { return index == 0xD ? &Stock : nullptr; };
	Platform::SelectObjectHandler = [](void *, void * object) -> void * {
		W19a::Log.push_back(object == &Stock ? "select stock" : object == &Font ? "select font" : "select ?");
		return &Font;
	};
	Platform::BkModeHandler = [](void *) { return 1; };
	Platform::BkColorHandler = [](void *) { return 0x112233u; };
	Platform::TextColorHandler = [](void *) { return 0x445566u; };
	Platform::SetBkModeHandler = [](void *, int mode) {
		W19a::Log.push_back("mode " + std::to_string(mode));
		return 0;
	};
	Platform::SetBkColorHandler = [](void *, unsigned color) {
		W19a::Log.push_back("bk " + W19a::Hex(color));
		return 0u;
	};
	Platform::SetTextColorHandler = [](void *, unsigned color) {
		W19a::Log.push_back("text " + W19a::Hex(color));
		return 0u;
	};
	Check(Proc(button, 0x49F, 0, 1) == 1 && element->SavedObject == &Font && element->Word(0x1EC) == 1
			&& element->Word(0x1F0) == 0x112233 && element->Word(0x1F4) == 0x445566
			&& W19a::Since(0) == "select stock\nselect font\n",
		"0x49F: saved");
	Check(Proc(button, 0x49E, 0, 1) == 1 && W19a::Since(0) == "select font\nmode 1\nbk 0x112233\ntext 0x445566\n",
		"0x49E: put back");
	Platform::StockObjectHandler = nullptr;
	Platform::SelectObjectHandler = nullptr;
	Platform::BkModeHandler = nullptr;
	Platform::BkColorHandler = nullptr;
	Platform::TextColorHandler = nullptr;
	Platform::SetBkModeHandler = nullptr;
	Platform::SetBkColorHandler = nullptr;
	Platform::SetTextColorHandler = nullptr;
	if constexpr (Fixes::Enabled) {
		Check(Proc(W19a::Handle(4), 8) == 0x55, "FIX DefaultHandlerKillFocusUnlisted: no element, no write");
	}
	Uninstall();
}

void TestStack()
{
	Install();
	World();
	void * const first = W19a::Handle(0);
	void * const second = W19a::Handle(3);
	void * const button = W19a::Handle(1);
	void * const edit = W19a::Handle(4);
	Check(Proc(second, 0x4A9, 0, 1) == 0 && W19a::Since(0) == "setpos w3 3 busy\n", "0x4A9: on top, SetWindowPos");
	Check(Proc(button, 0x201) == 0 && W19a::Log.empty(), "a click outside the top dialog dropped");
	Check(Proc(button, 0x100) == 0 && Proc(button, 0xA1) == 0 && Proc(button, 0x113) == 0 && W19a::Log.empty(),
		"a key, a frame click and WM_TIMER dropped");
	Check(Proc(button, 0x104) == 0x55 && Proc(button, 0x7) == 0x55, "WM_SYSKEYDOWN and others pass");
	Check(Proc(edit, 0x201) == 0x55 && W19a::Since(0) == "call 0x4444 w4 0x201 0x0\n", "a click inside it passes");
	Check(Proc(first, 0x201) == 0x55, "a window without a parent passes");

	OwnerDraw::WindowPos position;
	position.InsertAfter = W19a::Handle(2);
	Check(Proc(second, 0x46, 0, reinterpret_cast<std::intptr_t>(&position)) == 0 && position.InsertAfter == nullptr
			&& position.Flags == 0 && W19a::Since(0) == "invalidate w3 all 0\n",
		"WM_WINDOWPOSCHANGING of the top one: HWND_TOP");
	Check(Proc(first, 0x4A9, 0, 1) == reinterpret_cast<std::intptr_t>(second), "0x4A9: the old top answered");
	position = OwnerDraw::WindowPos{};
	position.InsertAfter = W19a::Handle(2);
	Check(Proc(second, 0x46, 0, reinterpret_cast<std::intptr_t>(&position)) == 0
			&& position.InsertAfter == W19a::Handle(2) && position.Flags == 0x204,
		"WM_WINDOWPOSCHANGING below the top: no Z order");
	Check(Proc(button, 0x46, 0, reinterpret_cast<std::intptr_t>(&position)) == 0x55, "not on the stack: handed on");
	Check(Proc(first, 0x4A9, 0, 1) == reinterpret_cast<std::intptr_t>(first), "0x4A9 again: the same top");
	Check(Proc(button, 0x201) == 0x55, "the button's dialog on top: passes");
	Check(Proc(first, 2) == 0x55 && Proc(button, 0x201) == 0, "WM_DESTROY takes the top off");
	Check(Proc(button, 0x4A9, reinterpret_cast<std::uintptr_t>(second), 0) == reinterpret_cast<std::intptr_t>(second)
			&& W19a::Log.empty(),
		"0x4A9 without lParam: wParam's window off");
	Check(Proc(button, 0x201) == 0x55, "an empty stack: passes");
	Uninstall();
}

void TestTooltip()
{
	Install();
	World();
	void * const button = W19a::Handle(1);
	W25wOd::Enter(button, 0);
	LogSurface primary("primary");
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	auto * const backing = new LogSurface("backing");
	OwnerDraw::TooltipBlitStateStruct & state = OwnerDraw::TooltipBlitState;
	state.Rect = RectangleStruct{4, 5, 6, 7};
	state.BackingSurface = backing;
	state.Active = 1;
	state.BackgroundRestored = 0;
	state.OwnerHwnd = button;
	Check(Proc(button, 8) == 0x55
			&& W19a::Since(0) == "copy primary 4,5,6,7 from backing 0,0,6,7 01\ndelete backing\ncall 0x612B70 w1 0x8 0x0\n"
			&& state.BackingSurface == nullptr && state.Active == 0 && state.BackgroundRestored == 0,
		"the tooltip's owner losing the focus: its background back, freed");
	state.OwnerHwnd = nullptr;

	// WM_MOUSEMOVE: the tooltip control told the text.
	LastTip.clear();
	Proc(button, 0x200, 0, 0x00030004);
	Check(LastTip == u"Tip"
			&& W19a::Since(0)
				== "send w1 0x4E8 0x0\nsend w0 0x4E9 0x0\nsend w0 0x4E9 0x0\nsend w2 0x4B2 0x0\ncall 0x612B70 w1 0x200 0x0\n",
		"WM_MOUSEMOVE: the text of value -1");
	DSurface::Primary = savedPrimary;
	Uninstall();
}

void TestPaint()
{
	Install();
	World();
	LogSurface primary("primary");
	LogSurface alternate("alternate");
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Primary = &primary;
	DSurface::Alternate = &alternate;
	void * const first = W19a::Handle(0);
	void * const button = W19a::Handle(1);
	OwnerDrawDialogElement * const dialog = W25wOd::Enter(first, 0xB);
	OwnerDrawDialogElement * const element = W25wOd::Enter(button, 0);

	DSurface::IsFocused = false;
	Check(Proc(first, 0xF) == 0 && W19a::Since(0) == "validate w0 all\n", "WM_PAINT without the focus: validated");
	DSurface::IsFocused = true;
	OwnerDraw::LastFocused = false;
	// A control of a dialog that has not painted: validated, 1.
	Check(Proc(button, 0xF) == 1 && W19a::Since(0) == "invalidate null all 0\nvalidate w1 all\n"
			&& OwnerDraw::PaintDepth == 0 && OwnerDraw::PaintLeft == 0xFFFFFF,
		"a control before its dialog: validated, the focus noticed");

	// The dialog's first paint: the procedure, the children, the open
	// animation's turn, the screen copied and the children told.
	Check(Proc(first, 0xF) == 0x55
			&& W19a::Since(0)
				== "call 0x1234 w0 0xF 0x0\nenum w0\ninvalidate w1 all 0\nupdate w1\ninvalidate w2 all 0\nupdate w2\n"
				   "lock primary 0,0\nlock alternate 0,0\ncopy primary 10,20,100,50 from alternate 10,20,100,50 01\n"
				   "unlock alternate\nunlock primary\nenum w0\nsend w1 0x4AF 0x0\nsend w2 0x4AF 0x0\n"
			&& dialog->Word(0x1FC) == 2 && OwnerDraw::PaintDepth == 0 && OwnerDraw::PaintLeft == 0xFFFFFF
			&& OwnerDraw::PaintRight == 0,
		"a dialog's first paint");

	// A control of it now: its procedure, the dialog above it repainted.
	Platform::GetWindowHandler = [](void * window, unsigned command) -> void * {
		return window == W19a::Handle(0) && command == 3 ? W19a::Handle(3) : nullptr;
	};
	Check(Proc(button, 0xF) == 0x55
			&& W19a::Since(0)
				== "call 0x612B70 w1 0xF 0x0\nenum w1\ninvalidate w3 all 0\nupdate w3\nlock primary 0,0\n"
				   "lock alternate 0,0\ncopy primary 15,25,30,10 from alternate 15,25,30,10 01\nunlock alternate\n"
				   "unlock primary\n",
		"a control's paint: the dialog over it, its rectangle copied");
	W19a::Windows[1].Class = "ComboBox";
	Proc(button, 0xF);
	Check(W19a::Since(0).find("copy primary 14,24,32,12 from alternate 14,24,32,12 01\n") != std::string::npos,
		"a combo box's rectangle one larger");
	Platform::GetWindowHandler = nullptr;
	element->NeedsControlImage = 1;
	Check(Proc(button, 0xF, 2) == 0x55 && W19a::Since(0) == "validate w1 all\ncall 0x612B70 w1 0x4A5 0x2\n",
		"a control making its picture: 0x4A5, nothing copied");
	element->NeedsControlImage = 0;

	// WM_NCDESTROY: the picture and the entries freed.
	auto * const picture = new LogSurface("cache");
	element->CacheSurface = picture;
	int const caches = OwnerDraw::CacheSurfaceCount;
	W19a::Windows[1].UserData = reinterpret_cast<std::intptr_t>(::operator new(8));
	OwnerDraw::DialogProcs.Insert(button, std::uintptr_t{0x9999});
	Check(Proc(button, 0x82) == 0x55
			&& W19a::Since(0) == "call 0x612B70 w1 0x82 0x0\ndelete cache\nsetlong w1 -21 0x0\n"
			&& OwnerDraw::CacheSurfaceCount == caches - 1 && OwnerDraw::Dialogs.Find(button) == nullptr
			&& OwnerDraw::DialogProcs.Find(button) == nullptr && OwnerDraw::SubclassProcs.Find(button) == nullptr
			&& W19a::Windows[1].UserData == 0,
		"WM_NCDESTROY: freed");
	DSurface::Primary = savedPrimary;
	DSurface::Alternate = savedAlternate;
	Uninstall();
}

} // namespace

int main()
{
	TestForwarding();
	TestElement();
	TestStack();
	TestTooltip();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c01_defaulthandler: ok\n");
	return 0;
}
