// The Edit control's window procedure (wave 26, w26c13). Expected values
// by hand from the disassembly: the messages' answers, the calls (the
// focus handed on and back, SendMessage, PostMessage, MoveWindow,
// SetWindowLong, the own procedure's, the invalidations and validations,
// in order), the element's three words, the copies 0x4B3 and 0x4B5 make
// and the text WM_SETTEXT gets. WM_PAINT is checked against a twin
// surface the same verified helpers draw on in the executable's order
// (CopyDimmedBackground 0x6214B0's picture, DrawBeveledBorder 0x6208F0,
// DrawEditText 0x623880 with the text and caret Edit_Text 0x6149B0
// gives), the caret's columns by hand.
// VERIFIES 0x614190
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/postmessage.h"
#include "platform/windowops.h"
#include "ui/ownerdrawshims.h"

#include <cstring>
#include <string>

namespace {

using W25wOd::Check;

void * FocusNow = nullptr;     // what GetFocus answers
void * NextTab = nullptr;      // what GetNextDlgTabItem answers
int Selection = 0;             // EM_GETSEL's end (high word)
std::string LastSetText;       // WM_SETTEXT's text

unsigned short PixelAt(Surface & surface, int x, int y)
{
	auto const * const pixels = static_cast<unsigned char const *>(surface.Lock(0, 0));
	unsigned short value;
	std::memcpy(&value, pixels + (y * surface.GetWidth() + x) * 2, 2);
	surface.Unlock();
	return value;
}

void Fill(Surface & surface, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		std::memcpy(pixels + i * 2, &color, 2);
	}
	surface.Unlock();
}

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

std::intptr_t Send(void * edit, unsigned message, std::uintptr_t wParam, std::intptr_t lParam = 0)
{
	return OwnerDraw::EditHandlerProc(edit, message, wParam, lParam);
}

struct Stage
{
	Stage()
	{
		W25wOd::Reset();
		FocusNow = nullptr;
		NextTab = nullptr;
		Selection = 0;
		LastSetText.clear();
		// The control's own procedure: WM_GETTEXT writes the window's
		// text, WM_GETTEXTLENGTH answers its length, EM_GETSEL the
		// selection's end in its high word, WM_SETTEXT keeps the text
		// (0x66); the rest 0x55.
		Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
			std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
			W19a::Log.push_back("call " + W19a::Hex(procedure) + " " + W19a::Name(window) + " " + W19a::Hex(message) + " "
				+ (message == 0xB0 ? std::string("ptr") : W19a::Hex(wParam)));
			W19a::Win const * const found = W19a::Find(window);
			std::string const text = found != nullptr ? found->Text : std::string();
			if (message == 0xD) {
				std::snprintf(reinterpret_cast<char *>(lParam), wParam, "%s", text.c_str());
				return static_cast<std::intptr_t>(text.size());
			}
			if (message == 0xE) {
				return static_cast<std::intptr_t>(text.size());
			}
			if (message == 0xB0) {
				return static_cast<std::intptr_t>(Selection) << 16;
			}
			if (message == 0xC) {
				LastSetText = reinterpret_cast<char const *>(lParam);
				return 0x66;
			}
			return 0x55;
		};
		Platform::GetFocusHandler = []() { return FocusNow; };
		Platform::FocusHandler = [](void * window) -> void * {
			W19a::Log.push_back("focus " + W19a::Name(window));
			return nullptr;
		};
		Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
			W19a::Log.push_back("post " + W19a::Name(window) + " " + W19a::Hex(message) + " " + W19a::Hex(wParam) + " "
				+ W19a::Hex(static_cast<std::uintptr_t>(lParam)));
			return 1;
		};
		Platform::NextDialogTabItemHandler = [](void * dialog, void * control, int previous) -> void * {
			W19a::Log.push_back("nexttab " + W19a::Name(dialog) + " " + W19a::Name(control) + " " + std::to_string(previous));
			return NextTab;
		};
		Platform::UpdateRectHandler = [](void * window, LTRBStruct * rect, int erase) {
			W19a::Log.push_back("updaterect " + W19a::Name(window) + " " + std::to_string(erase));
			*rect = LTRBStruct{1, 2, 3, 4};
			return 1;
		};
		W19a::Add(nullptr, "#32770", 0, W19a::Box(5, 10, 300, 200));
		dialog = W19a::Handle(0);
		W19a::Add(dialog, "Edit", 0x10000, W19a::Box(30, 40, 100, 20)).Id = 0x10123; // WS_TABSTOP
		edit = W19a::Handle(1);
		W19a::Add(dialog, "ComboBox", 0, W19a::Box(30, 100, 120, 20));
		combo = W19a::Handle(2);
		W19a::Add(combo, "Edit", 0, W19a::Box(32, 102, 100, 16)).Id = 0x7;
		inner = W19a::Handle(3);
		W19a::Add(nullptr, "Game", 0, W19a::Box(0, 0, 640, 480));
		game = W19a::Handle(4);
		savedGame = Game::hWnd;
		Game::hWnd = game;
		W25wOd::Enter(edit, 1);
		W25wOd::Enter(inner, 1);
		element = OwnerDraw::Dialogs.Find(edit);
		OwnerDraw::DialogProcs.Insert(edit, std::uintptr_t{0x4321});
		OwnerDraw::DialogProcs.Insert(inner, std::uintptr_t{0x4322});
		count = OwnerDraw::CacheSurfaceCount;
	}
	~Stage()
	{
		for (void * const window : {dialog, edit, combo, inner}) {
			if (OwnerDrawDialogElement * const entry = OwnerDraw::Dialogs.Find(window)) {
				entry->CacheSurface = nullptr;
			}
		}
		OwnerDraw::CacheSurfaceCount = count;
		Game::hWnd = savedGame;
		Platform::FocusHandler = nullptr;
		Platform::PostMessageHandler = nullptr;
		Platform::NextDialogTabItemHandler = nullptr;
		W25wOd::Uninstall();
	}
	W19a::Win & Window(int index) { return W19a::Windows[index]; }
	void * dialog = nullptr;
	void * edit = nullptr;
	void * combo = nullptr;
	void * inner = nullptr;
	void * game = nullptr;
	void * savedGame = nullptr;
	OwnerDrawDialogElement * element = nullptr;
	int count = 0;
};

// ---- the cases ---------------------------------------------------------------

void TestFocus()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;

	// No element: the own procedure (0 without one), nothing else.
	Check(Send(stage.combo, 0x10, 3) == 0x55 && W19a::Since(0) == "call 0x0 w2 0x10 0x3\n", "no element: the own procedure");
	W19a::Log.clear();

	// Not activated, the edit has the focus: the game's window takes it
	// on any message, remembered (+0xF0).
	FocusNow = edit;
	Check(Send(edit, 0x10, 0) == 0x55 && W19a::Since(0) == "focus w4\ncall 0x4321 w1 0x10 0x0\n"
			&& element->Word(0xF0) == 1 && element->Word(0xF4) == 0,
		"before 0x4AF: the focus handed to the game's window");
	W19a::Log.clear();
	// Another window has it: nothing.
	FocusNow = stage.dialog;
	element->SetWord(0xF0, 0);
	Check(Send(edit, 0x10, 0) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x10 0x0\n" && element->Word(0xF0) == 0,
		"the focus elsewhere: kept");
	W19a::Log.clear();

	// 0x497 with the focus: handed on twice (the check at the top, then
	// 0x497's own); moved one in (25 + 1, 30 + 1), its client less 2, not
	// repainted; WS_TABSTOP taken off (+0xF8).
	FocusNow = edit;
	Check(Send(edit, 0x497, 0) == 0
			&& W19a::Since(0) == "focus w4\nmove w1 26,31 98x18 0\nfocus w4\nsetlong w1 -16 0x0\n"
			&& stage.Window(1).Style == 0 && element->Word(0xF8) == 1 && element->Word(0xF0) == 1,
		"0x497: moved, the focus handed on, WS_TABSTOP off");
	W19a::Log.clear();
	// Without WS_TABSTOP: nothing taken, +0xF8 left as it is.
	FocusNow = nullptr;
	Check(Send(edit, 0x497, 0) == 0 && W19a::Since(0) == "move w1 26,31 98x18 0\n" && element->Word(0xF8) == 1,
		"0x497 without WS_TABSTOP: moved only");
	W19a::Log.clear();

	// 0x4AF: activated, the focus given back (+0xF0 cleared), WS_TABSTOP
	// put back; 0.
	stage.Window(1).Style = 0x20;
	Check(Send(edit, 0x4AF, 0) == 0 && W19a::Since(0) == "focus w1\nsetlong w1 -16 0x10020\n" && element->Word(0xF4) == 1
			&& element->Word(0xF0) == 0 && element->Word(0xF8) == 1 && stage.Window(1).Style == 0x10020,
		"0x4AF: the focus back, WS_TABSTOP back");
	W19a::Log.clear();
	// Activated: the focus stays; again 0x4AF with nothing parked and
	// +0xF8 clear does nothing.
	FocusNow = edit;
	Check(Send(edit, 0x10, 0) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x10 0x0\n", "activated: the focus kept");
	W19a::Log.clear();
	element->SetWord(0xF8, 0);
	Check(Send(edit, 0x4AF, 0) == 0 && W19a::Log.empty(), "0x4AF: nothing to give back");
	// 0x497 when activated: handed on once (its own), WS_TABSTOP off.
	Check(Send(edit, 0x497, 0) == 0
			&& W19a::Since(0) == "move w1 26,31 98x18 0\nfocus w4\nsetlong w1 -16 0x20\n" && element->Word(0xF0) == 1,
		"0x497 when activated: handed on by 0x497 only");
	W19a::Log.clear();
	FocusNow = nullptr;

	// WM_SETFOCUS: all selected, 0x4B0 posted before 0x4AF only, the
	// window invalidated, then the own procedure.
	element->SetWord(0xF4, 0);
	Check(Send(edit, 7, 0) == 0x55
			&& W19a::Since(0)
				== "send w1 0xB1 0xFFFFFFFF ptr\npost w1 0x4B0 0x0 0x0\ninvalidate w1 all 0\ncall 0x4321 w1 0x7 0x0\n",
		"WM_SETFOCUS before 0x4AF: 0x4B0 posted");
	W19a::Log.clear();
	element->SetWord(0xF4, 1);
	Check(Send(edit, 7, 0) == 0x55
			&& W19a::Since(0) == "send w1 0xB1 0xFFFFFFFF ptr\ninvalidate w1 all 0\ncall 0x4321 w1 0x7 0x0\n",
		"WM_SETFOCUS after 0x4AF: nothing posted");
	W19a::Log.clear();
}

void TestText()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;
	element->SetWord(0xF4, 1);
	stage.Window(1).Text = "hello";
	std::string const ask = "call 0x4321 w1 0xD 0x400\n"; // Edit_Text's WM_GETTEXT

	// WM_GETTEXTLENGTH: Edit_Text's text, its length.
	Check(Send(edit, 0xE, 0) == 5 && W19a::Since(0) == ask, "WM_GETTEXTLENGTH: the length");
	W19a::Log.clear();
	// Edit_Text's CR LF: one at the end.
	stage.Window(1).Text = "he\r\nllo";
	Check(Send(edit, 0xE, 0) == 7, "WM_GETTEXTLENGTH: as Edit_Text gives it");
	stage.Window(1).Text = "hello";
	W19a::Log.clear();

	// WW_GETTEXTW: wParam units (the rest zero), the last cleared; the
	// length.
	WideChar wide[8];
	for (WideChar & unit : wide) {
		unit = 0xAAAA;
	}
	Check(Send(edit, 0x4B3, 4, reinterpret_cast<std::intptr_t>(wide)) == 3 && wide[0] == u'h' && wide[2] == u'l'
			&& wide[3] == 0 && wide[4] == 0xAAAA && W19a::Since(0) == ask,
		"0x4B3: 4 units, the last cleared");
	Check(Send(edit, 0x4B3, 7, reinterpret_cast<std::intptr_t>(wide)) == 5 && wide[4] == u'o' && wide[5] == 0
			&& wide[6] == 0 && wide[7] == 0xAAAA,
		"0x4B3: the rest zero");
	// WW_GETTEXTA: narrow (the terminator past the count), the last of the
	// count cleared; strlen.
	char narrow[8];
	std::memset(narrow, 'x', sizeof narrow);
	Check(Send(edit, 0x4B5, 4, reinterpret_cast<std::intptr_t>(narrow)) == 3 && std::memcmp(narrow, "hel\0\0x", 6) == 0,
		"0x4B5: 4 bytes, the last cleared");
	Check(Send(edit, 0x4B5, 8, reinterpret_cast<std::intptr_t>(narrow)) == 5 && std::strcmp(narrow, "hello") == 0,
		"0x4B5: the whole text");
	W19a::Log.clear();

	// WW_SETTEXTW, WW_SETTEXTA: the element's text made narrow and set
	// through the own procedure, its answer; empty without one.
	element->SetTextBuffer(u"set me");
	Check(Send(edit, 0x4B2, 0) == 0x66 && LastSetText == "set me" && W19a::Since(0) == "call 0x4321 w1 0xC 0x0\n",
		"0x4B2: WM_SETTEXT with the element's text");
	W19a::Log.clear();
	element->SetTextBuffer(nullptr);
	Check(Send(edit, 0x4B4, 0) == 0x66 && LastSetText.empty() && W19a::Since(0) == "call 0x4321 w1 0xC 0x0\n",
		"0x4B4 without a text: empty");
	W19a::Log.clear();

	// WM_CHAR Enter: not multi-line, the own procedure; multi-line, CR LF
	// appended through it and WM_COMMAND 0x501 to the parent; 0.
	Check(Send(edit, 0x102, 0xD) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x102 0xD\n", "Enter: the own procedure");
	W19a::Log.clear();
	stage.Window(1).Style = 4; // ES_MULTILINE
	Check(Send(edit, 0x102, 0xD) == 0 && LastSetText == "hello\r\n"
			&& W19a::Since(0)
				== "call 0x4321 w1 0xE 0x0\ncall 0x4321 w1 0xD 0x8\ncall 0x4321 w1 0xC 0x0\nsend w0 0x111 0x5010123 ptr\n",
		"Enter, multi-line: CR LF, WM_COMMAND 0x501");
	W19a::Log.clear();
	// WM_CHAR Tab: the parent's next tab stop, or the edit itself.
	NextTab = stage.inner;
	Check(Send(edit, 0x102, 9) == 0 && W19a::Since(0) == "nexttab w0 w1 0\nfocus w3\n", "Tab: the next control");
	W19a::Log.clear();
	NextTab = nullptr;
	Check(Send(edit, 0x102, 9) == 0 && W19a::Since(0) == "nexttab w0 w1 0\nfocus w1\n", "Tab: none, the edit itself");
	W19a::Log.clear();
	// Other characters: the own procedure.
	Check(Send(edit, 0x102, 0x41) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x102 0x41\n", "WM_CHAR: the own procedure");
	W19a::Log.clear();
	// The Tab key down and up: 0, nothing else; 32 bits of wParam.
	Check(Send(edit, 0x100, 9) == 0 && Send(edit, 0x101, 9) == 0 && W19a::Log.empty(), "Tab keys: 0");
	Check(Send(edit, 0x100, 0x100000009) == 0 && W19a::Log.empty(), "Tab keys: the low 32 bits");

	// WM_CONTEXTMENU, WM_MOUSEMOVE: 1, nothing else.
	Check(Send(edit, 0x7B, 0) == 1 && Send(edit, 0x200, 0) == 1 && W19a::Log.empty(), "0x7B, 0x200: 1");

	// The messages that invalidate, then the own procedure.
	for (unsigned const message : {0x100u, 0x101u, 0x104u, 0x105u, 0x106u, 0x107u, 8u, 0x201u}) {
		W19a::Log.clear();
		Check(Send(edit, message, 0x41) == 0x55
				&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 " + W19a::Hex(message) + " 0x41\n",
			"keys, focus and the left button: invalidated, the own procedure");
	}
	for (unsigned const message : {0x103u, 0x108u, 0x202u, 0x10u, 0x4B0u, 0x4B6u, 0xC5u, 0x113u, 0x87u}) {
		W19a::Log.clear();
		Check(Send(edit, message, 0x41) == 0x55 && W19a::Since(0) == "call 0x4321 w1 " + W19a::Hex(message) + " 0x41\n",
			"other messages: the own procedure only");
	}
	W19a::Log.clear();
	// In a combo box: the parent invalidated first.
	OwnerDraw::Dialogs.Find(stage.inner)->SetWord(0xF4, 1);
	Check(Send(stage.inner, 8, 0) == 0x55
			&& W19a::Since(0) == "invalidate w2 all 0\ninvalidate w3 all 0\ncall 0x4322 w3 0x8 0x0\n",
		"in a combo box: the parent invalidated too");
	W19a::Log.clear();
}

void TestPaint()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;
	element->SetWord(0xF4, 1);
	OwnerDraw::Dialogs.Find(stage.inner)->SetWord(0xF4, 1);
	static BitFont font;
	element->Font = &font;
	OwnerDraw::Dialogs.Find(stage.inner)->Font = &font;
	stage.Window(1).Text = "hello";
	Selection = 3;
	element->SetAlpha(0x40);
	element->HasFocus = 1;
	unsigned const savedCaret = OwnerDraw::CaretColor;
	OwnerDraw::CaretColor = 0xFFFF;
	unsigned short const savedMasks[3] = {OwnerDraw::ColorShiftRed, OwnerDraw::ColorShiftGreen, OwnerDraw::ColorShiftBlue};
	InitUIColorShifts(); // the 5-6-5 masks (the game sets them at start-up)

	// The parents' pictures (CopyDimmedBackground reads the parent's).
	BSurface parentPicture(300, 200);
	Fill(parentPicture, 0x4208);
	W25wOd::Enter(stage.dialog, 0xB)->CacheSurface = &parentPicture;
	OwnerDrawDialogElement * const comboEntry = W25wOd::Enter(stage.combo, 3);
	BSurface comboPicture(120, 20);
	Fill(comboPicture, 0x2104);
	comboEntry->CacheSurface = &comboPicture;

	BSurface screen(320, 240);
	BSurface twin(320, 240);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	// WM_PAINT: the update rectangle asked, Edit_Text's two calls (the
	// text, the selection), validated, then the own procedure.
	Check(Send(edit, 0xF, 0) == 0x55
			&& W19a::Since(0)
				== "updaterect w1 0\ncall 0x4321 w1 0xD 0x400\ncall 0x4321 w1 0xB0 ptr\nvalidate w1 all\ncall 0x4321 w1 0xF 0x0\n",
		"paint: the calls");
	Surface * const picture = OwnerDraw::Dialogs.Find(edit)->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 101 && picture->GetHeight() == 21
			&& OwnerDraw::CacheSurfaceCount == stage.count + 1,
		"paint: the picture made");
	Check(std::memcmp(OwnerDraw::EditPaintText, u"hello", 12) == 0 && OwnerDraw::CaretHidden == 0,
		"paint: the text in EditPaintText, CaretHidden cleared");

	// The twin: the display rectangle (30, 40, 130, 60) one more each way,
	// the border, the text over the same rectangle, the caret after 3.
	RectangleStruct box{30, 40, 101, 21};
	RectangleStruct const from{0, 0, 101, 21};
	twin.CopyFromPart(&box, picture, &from, false, true);
	OwnerDraw::DrawBeveledBorder(&twin, &box, 2, -1);
	RectangleStruct area{30, 40, 101, 21};
	int scroll = 0;
	OwnerDraw::CaretHidden = 0;
	OwnerDraw::DrawEditText(&twin, &area, u"hello", 3, &font, OwnerDraw::PrimaryTextColor, &scroll, true, false, false, 0);
	Check(Same(screen, twin) && element->EditTextScrollStart == scroll, "paint: the screen as the twin");
	// By hand: the caret's two columns at 30 and 31 (no glyphs: the box's
	// left), rows 40 to 59; the border 2 wide around the box.
	unsigned short const caret = PixelAt(screen, 30, 45);
	Check(caret == PixelAt(screen, 31, 59) && caret != PixelAt(screen, 32, 45) && PixelAt(screen, 30, 60) != caret
			&& PixelAt(screen, 28, 45) != 0x7BEF && PixelAt(screen, 29, 45) != 0x7BEF && PixelAt(screen, 132, 45) != 0x7BEF
			&& PixelAt(screen, 27, 45) == 0x7BEF && PixelAt(screen, 133, 45) == 0x7BEF,
		"paint: the caret at the box's left, the border around it");

	// ES_PASSWORD read from the style again: the same picture here (no
	// glyphs), no other call.
	stage.Window(1).Style = 0x20;
	W19a::Log.clear();
	Fill(screen, 0x7BEF);
	Send(edit, 0xF, 0);
	Check(Same(screen, twin), "paint, ES_PASSWORD: drawn");
	// Unfocused: no caret.
	element->HasFocus = 0;
	Send(edit, 0xF, 0);
	Check(PixelAt(screen, 30, 45) == PixelAt(screen, 32, 45), "paint, unfocused: no caret");
	element->HasFocus = 1;

	// WM_ERASEBKGND: the same drawing, no update rectangle asked.
	W19a::Log.clear();
	Fill(screen, 0x7BEF);
	Check(Send(edit, 0x14, 0) == 0x55
			&& W19a::Since(0)
				== "call 0x4321 w1 0xD 0x400\ncall 0x4321 w1 0xB0 ptr\nvalidate w1 all\ncall 0x4321 w1 0x14 0x0\n",
		"WM_ERASEBKGND: drawn, then the own procedure");
	Check(Same(screen, twin), "WM_ERASEBKGND: the screen as the twin");
	W19a::Log.clear();

	// In a combo box: no border.
	BSurface twin2(320, 240);
	Fill(screen, 0x7BEF);
	Fill(twin2, 0x7BEF);
	Selection = 0;
	Check(Send(stage.inner, 0xF, 0) == 0x55
			&& W19a::Since(0)
				== "updaterect w3 0\ncall 0x4322 w3 0xD 0x400\ncall 0x4322 w3 0xB0 ptr\nvalidate w3 all\ncall 0x4322 w3 0xF 0x0\n",
		"in a combo box: the calls");
	Surface * const innerPicture = OwnerDraw::Dialogs.Find(stage.inner)->CacheSurface;
	RectangleStruct innerBox{32, 102, 101, 17};
	RectangleStruct const innerFrom{0, 0, 101, 17};
	twin2.CopyFromPart(&innerBox, innerPicture, &innerFrom, false, true);
	RectangleStruct innerArea{32, 102, 101, 17};
	scroll = 0;
	OwnerDraw::CaretHidden = 0;
	OwnerDraw::DrawEditText(&twin2, &innerArea, u"", 0, &font, OwnerDraw::PrimaryTextColor, &scroll, false, false, false, 0);
	Check(Same(screen, twin2) && PixelAt(screen, 32, 102) == PixelAt(*innerPicture, 0, 0)
			&& PixelAt(screen, 31, 110) == 0x7BEF && PixelAt(screen, 30, 110) == 0x7BEF && PixelAt(screen, 80, 101) == 0x7BEF,
		"in a combo box: no border");

	delete picture;
	delete innerPicture;
	DSurface::Alternate = savedAlternate;
	OwnerDraw::CaretColor = savedCaret;
	OwnerDraw::ColorShiftRed = savedMasks[0];
	OwnerDraw::ColorShiftGreen = savedMasks[1];
	OwnerDraw::ColorShiftBlue = savedMasks[2];
}

} // namespace

int main()
{
	TestFocus();
	TestText();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c13_edithandler: ok\n");
	return 0;
}
