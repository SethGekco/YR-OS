// The NewEdit control's window procedure (wave 26, w26c10). Expected
// values by hand from the disassembly: the messages' answers, the calls
// (SendMessage, the procedure's, SetWindowPos, the invalidations and
// validations, in order), the text and caret after each key and
// character, the copies 0x4B3 and 0x4B5 make. WM_PAINT is checked against
// a twin surface the same verified helpers draw on in the executable's
// order (CopyDimmedBackground 0x6214B0's picture, DrawBeveledBorder
// 0x6208F0, DrawEditText 0x623880), the caret's blink by hand (the caret's
// column drawn or not), and the scroll DrawEditText leaves (a font with
// no glyphs: the caret's place).
// VERIFIES 0x614B30
// VERIFIES 0x615390
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "platform/keyboard.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/wstring.h"
#include "ui/ownerdrawshims.h"

#include <cstring>
#include <string>

namespace {

using W25wOd::Check;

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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; *text != 0; ++text) {
		out += *text < 0x80 ? static_cast<char>(*text) : '?';
	}
	return out;
}

std::intptr_t Send(void * edit, unsigned message, std::uintptr_t wParam, std::intptr_t lParam = 0)
{
	return OwnerDraw::NewEditHandlerProc(edit, message, wParam, lParam);
}

struct Stage
{
	Stage()
	{
		W25wOd::Reset();
		Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
			std::uintptr_t wParam, std::intptr_t) -> std::intptr_t {
			W19a::Log.push_back("call " + W19a::Hex(procedure) + " " + W19a::Name(window) + " " + W19a::Hex(message) + " "
				+ W19a::Hex(wParam));
			return 0x55;
		};
		Platform::WindowPosHandler = [](void * window, void * after, int x, int y, int width, int height,
			unsigned flags) {
			W19a::Log.push_back("pos " + W19a::Name(window) + " " + W19a::Name(after) + " " + std::to_string(x) + ","
				+ std::to_string(y) + " " + std::to_string(width) + "x" + std::to_string(height) + " "
				+ W19a::Hex(flags));
			return 1;
		};
		Platform::UpdateRectHandler = [](void * window, LTRBStruct * rect, int erase) {
			W19a::Log.push_back("updaterect " + W19a::Name(window) + " " + std::to_string(erase));
			*rect = LTRBStruct{1, 2, 3, 4};
			return 1;
		};
		W19a::Add(nullptr, "#32770", 0, W19a::Box(5, 10, 300, 200));
		dialog = W19a::Handle(0);
		W19a::Add(dialog, "NewEdit", 0, W19a::Box(30, 40, 100, 20)).Id = 0x10123;
		edit = W19a::Handle(1);
		W19a::Add(dialog, "ComboBox", 0, W19a::Box(30, 100, 120, 20));
		combo = W19a::Handle(2);
		W19a::Add(combo, "NewEdit", 0, W19a::Box(32, 102, 100, 16)).Id = 0x7;
		inner = W19a::Handle(3);
		W25wOd::Enter(edit, 1);
		W25wOd::Enter(inner, 1);
		element = OwnerDraw::Dialogs.Find(edit);
		OwnerDraw::DialogProcs.Insert(edit, std::uintptr_t{0x4321});
		OwnerDraw::DialogProcs.Insert(inner, std::uintptr_t{0x4322});
		savedShift = Platform::Keyboard_AsyncStates[0x10];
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
		Platform::Keyboard_AsyncStates[0x10] = savedShift;
		Platform::WindowPosHandler = nullptr;
		W25wOd::Uninstall();
	}
	// The edit's text and caret.
	bool Is(char const * text, int caret) const
	{
		OwnerDrawDialogElement const * const entry = OwnerDraw::Dialogs.Find(edit);
		return Narrow(entry->NewEditText->PeekBuffer()) == text && entry->NewEditCaretIndex == caret;
	}
	// The edit's text set through WW_SETTEXTW (the element's TextBuffer).
	void SetText(WideChar const * text)
	{
		element->SetTextBuffer(text);
		Send(edit, 0x4B2, 0, 0);
		W19a::Log.clear();
	}
	void * dialog = nullptr;
	void * edit = nullptr;
	void * combo = nullptr;
	void * inner = nullptr;
	OwnerDrawDialogElement * element = nullptr;
	short savedShift = 0;
	int count = 0;
};

// ---- the cases ---------------------------------------------------------------

void TestMessages()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;

	// WM_GETDLGCODE: DLGC_WANTALLKEYS, nothing else.
	Check(Send(edit, 0x87, 0) == 4 && W19a::Log.empty(), "WM_GETDLGCODE: 4");

	// Tab: down tells the parent whether Shift is held; up nothing; 0.
	Platform::Keyboard_AsyncStates[0x10] = 0;
	Check(Send(edit, 0x100, 9) == 0 && W19a::Since(0) == "send w0 0x4DB 0x0 ptr\n", "Tab down: 0x4DB, no Shift");
	W19a::Log.clear();
	Platform::Keyboard_AsyncStates[0x10] = static_cast<short>(0x8001);
	Check(Send(edit, 0x100, 9) == 0 && W19a::Since(0) == "send w0 0x4DB 0x1 ptr\n", "Tab down: 0x4DB, Shift");
	W19a::Log.clear();
	Platform::Keyboard_AsyncStates[0x10] = 1; // pressed since, not down
	Check(Send(edit, 0x100, 9) == 0 && W19a::Since(0) == "send w0 0x4DB 0x0 ptr\n", "Tab down: bit 15 only");
	W19a::Log.clear();
	Check(Send(edit, 0x101, 9) == 0 && W19a::Log.empty(), "Tab up: 0, nothing");

	// 0x497: one in from its place in the parent (25 + 1, 30 + 1), its
	// client size less 2, shown.
	Check(Send(edit, 0x497, 0) == 0 && W19a::Since(0) == "pos w1 null 26,31 98x18 0x40\n", "0x497: SetWindowPos");
	W19a::Log.clear();

	// WW_SETTEXTW: the text from TextBuffer, the caret at its end, the
	// scroll back to 0; then the old procedure.
	element->SetTextBuffer(u"hello world");
	element->EditTextScrollStart = 3;
	Check(Send(edit, 0x4B2, 0) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x4B2 0x0\n" && stage.Is("hello world", 11)
			&& element->EditTextScrollStart == 0,
		"0x4B2: the text set, then the old procedure");
	W19a::Log.clear();

	// EM_LIMITTEXT: the limit kept and the text cut (the caret left past
	// it), then the old procedure; 0 cuts nothing.
	Check(Send(edit, 0xC5, 5) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0xC5 0x5\n" && element->NewEditTextLimit == 5
			&& stage.Is("hello", 11),
		"EM_LIMITTEXT: the limit, the text cut");
	W19a::Log.clear();
	// WW_SETTEXTA: cut to the limit, the caret at the end.
	Check(Send(edit, 0x4B4, 0) == 0x55 && stage.Is("hello", 5), "0x4B4: cut to the limit");
	Send(edit, 0xC5, 0);
	Check(element->NewEditTextLimit == 0 && stage.Is("hello", 5), "EM_LIMITTEXT 0: no limit, nothing cut");
	W19a::Log.clear();

	// WW_GETTEXTW: wParam units (the rest zero), the last cleared; the
	// length.
	WideChar wide[8];
	for (WideChar & unit : wide) {
		unit = 0xAAAA;
	}
	Check(Send(edit, 0x4B3, 4, reinterpret_cast<std::intptr_t>(wide)) == 3 && wide[0] == u'h' && wide[2] == u'l'
			&& wide[3] == 0 && wide[4] == 0xAAAA,
		"0x4B3: 4 units, the last cleared");
	Check(Send(edit, 0x4B3, 7, reinterpret_cast<std::intptr_t>(wide)) == 5 && wide[4] == u'o' && wide[5] == 0
			&& wide[6] == 0 && wide[7] == 0xAAAA,
		"0x4B3: the rest zero");
	// WW_GETTEXTA: narrow (WideToCharString writes its terminator past
	// the count: 'h', 'e', 'l', 'l', 0), the last of the count cleared;
	// strlen.
	char narrow[8];
	std::memset(narrow, 'x', sizeof narrow);
	Check(Send(edit, 0x4B5, 4, reinterpret_cast<std::intptr_t>(narrow)) == 3 && std::memcmp(narrow, "hel\0\0x", 6) == 0,
		"0x4B5: 4 bytes, the last cleared");
	Check(Send(edit, 0x4B5, 8, reinterpret_cast<std::intptr_t>(narrow)) == 5 && std::strcmp(narrow, "hello") == 0,
		"0x4B5: the whole text");
	Check(Send(edit, 0xE, 0) == 5 && W19a::Log.empty(), "WM_GETTEXTLENGTH: the length, no call");

	// WM_CONTEXTMENU, WM_MOUSEMOVE: 1, nothing else.
	Check(Send(edit, 0x7B, 0) == 1 && Send(edit, 0x200, 0) == 1 && W19a::Log.empty(), "0x7B, 0x200: 1");

	// The focus: the blink reset and the timer set, the window
	// invalidated, the old procedure; the timer killed.
	element->NewEditCaretBlinkState = 1;
	Check(Send(edit, 7, 0) == 0x55 && W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x7 0x0\n"
			&& element->NewEditCaretBlinkState == 0 && Platform::Timer_Running && Platform::Timer_Window == edit
			&& Platform::Timer_ID == 0 && Platform::Timer_Delay == 1000,
		"WM_SETFOCUS: the timer, invalidated, the old procedure");
	W19a::Log.clear();
	Check(Send(edit, 8, 0) == 0x55 && W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x8 0x0\n"
			&& !Platform::Timer_Running,
		"WM_KILLFOCUS: the timer killed");
	W19a::Log.clear();
	// WM_TIMER: the blink flipped, invalidated, the old procedure.
	Check(Send(edit, 0x113, 0) == 0x55 && element->NewEditCaretBlinkState == 1
			&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x113 0x0\n",
		"WM_TIMER: the blink on");
	Send(edit, 0x113, 0);
	Check(element->NewEditCaretBlinkState == 0, "WM_TIMER: the blink off");
	W19a::Log.clear();

	// The keys and the mouse that invalidate, then the old procedure.
	for (unsigned const message : {0x101u, 0x104u, 0x105u, 0x106u, 0x107u, 0x201u}) {
		W19a::Log.clear();
		Check(Send(edit, message, 0x41) == 0x55
				&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 " + W19a::Hex(message) + " 0x41\n",
			"keys and the left button: invalidated, the old procedure");
	}
	W19a::Log.clear();
	for (unsigned const message : {0x103u, 0x108u, 0x202u, 0x10u, 0x4B6u}) {
		W19a::Log.clear();
		Check(Send(edit, message, 0x41) == 0x55 && W19a::Since(0) == "call 0x4321 w1 " + W19a::Hex(message) + " 0x41\n",
			"other messages: the old procedure only");
	}
	W19a::Log.clear();

	// In a combo box: the parent invalidated first.
	Check(Send(stage.inner, 7, 0) == 0x55
			&& W19a::Since(0) == "invalidate w2 all 0\ninvalidate w3 all 0\ncall 0x4322 w3 0x7 0x0\n",
		"in a combo box: the parent invalidated too");
	W19a::Log.clear();

	// Without an old procedure: CallWindowProc with 0.
	Check(Send(stage.combo, 0x10, 0) == 0x55 && W19a::Since(0) == "call 0x0 w2 0x10 0x0\n",
		"no old procedure: called with 0");
	W19a::Log.clear();
}

void TestKeys()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;
	stage.SetText(u"hello");
	std::string const notify = "send w0 0x111 0x3000123 ptr\nsend w0 0x111 0x4000123 ptr\n";

	// Left, Home, End, Right: the caret moved (stopped at the ends), the
	// window invalidated first; 0.
	Check(Send(edit, 0x100, 0x25) == 0 && stage.Is("hello", 4) && W19a::Since(0) == "invalidate w1 all 0\n",
		"Left: one back");
	Check(Send(edit, 0x100, 0x24) == 0 && stage.Is("hello", 0), "Home: 0");
	Check(Send(edit, 0x100, 0x25) == 0 && stage.Is("hello", 0), "Left at 0: stays");
	Check(Send(edit, 0x100, 0x23) == 0 && stage.Is("hello", 5), "End: the length");
	Check(Send(edit, 0x100, 0x27) == 0 && stage.Is("hello", 5), "Right at the end: stays");
	element->NewEditCaretIndex = 2;
	Check(Send(edit, 0x100, 0x27) == 0 && stage.Is("hello", 3), "Right: one on");
	W19a::Log.clear();

	// Backspace: the character before the caret, the parent told.
	Check(Send(edit, 0x100, 8) == 0 && stage.Is("helo", 2) && W19a::Since(0) == "invalidate w1 all 0\n" + notify,
		"Backspace: one taken out, EN_CHANGE and EN_UPDATE");
	W19a::Log.clear();
	// Delete: the character at the caret.
	Check(Send(edit, 0x100, 0x2E) == 0 && stage.Is("heo", 2) && W19a::Since(0) == "invalidate w1 all 0\n" + notify,
		"Delete: one taken out");
	W19a::Log.clear();
	// At the ends: nothing, not told.
	element->NewEditCaretIndex = 3;
	Check(Send(edit, 0x100, 0x2E) == 0 && stage.Is("heo", 3) && W19a::Since(0) == "invalidate w1 all 0\n",
		"Delete at the end: nothing");
	W19a::Log.clear();
	element->NewEditCaretIndex = 0;
	Check(Send(edit, 0x100, 8) == 0 && stage.Is("heo", 0) && W19a::Since(0) == "invalidate w1 all 0\n",
		"Backspace at 0: nothing");
	W19a::Log.clear();

	// The other keys of 8 to 0x2E, and those outside: invalidated, then
	// the old procedure.
	for (unsigned const key : {0xAu, 0x26u, 0x28u, 0x2Du, 0x2Fu, 0x7u, 0x41u, 0x10026u}) {
		W19a::Log.clear();
		Check(Send(edit, 0x100, key) == 0x55
				&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x100 " + W19a::Hex(key) + "\n",
			"other keys: the old procedure");
	}
	W19a::Log.clear();

	// Enter: the parent told (0x4DA); 0, not invalidated. Multi-line: CR
	// LF appended and WM_COMMAND 0x501 too.
	Check(Send(edit, 0x100, 0xD) == 0 && W19a::Since(0) == "send w0 0x4DA 0x0 ptr\n" && stage.Is("heo", 0),
		"Enter: 0x4DA");
	W19a::Log.clear();
	element->NewEditStyleFlags = 4; // ES_MULTILINE
	Check(Send(edit, 0x100, 0xD) == 0
			&& W19a::Since(0) == "send w0 0x4DA 0x0 ptr\nsend w0 0x111 0x5010123 ptr\n" && stage.Is("heo\r\n", 0),
		"Enter, multi-line: CR LF, WM_COMMAND 0x501");
	element->NewEditStyleFlags = 0;
	W19a::Log.clear();
}

void TestCharacters()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;
	stage.SetText(u"ab");
	std::string const notify = "send w0 0x111 0x3000123 ptr\nsend w0 0x111 0x4000123 ptr\n";

	// WM_CHAR: put in at the caret, the caret on, the parent told; 0.
	Check(Send(edit, 0x102, u'c') == 0 && stage.Is("abc", 3) && W19a::Since(0) == notify, "WM_CHAR: put in");
	W19a::Log.clear();
	element->NewEditCaretIndex = 1;
	Check(Send(edit, 0x102, u'X') == 0 && stage.Is("aXbc", 2), "WM_CHAR: in the middle");
	W19a::Log.clear();
	// Control characters (32 bits) and a character whose low word is 0
	// go to the old procedure.
	Check(Send(edit, 0x102, 0x1F) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x102 0x1F\n" && stage.Is("aXbc", 2),
		"WM_CHAR 0x1F: the old procedure");
	W19a::Log.clear();
	Check(Send(edit, 0x102, 0x10000) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0x102 0x10000\n",
		"WM_CHAR, low word 0: the old procedure");
	W19a::Log.clear();
	// The low word is the character.
	Check(Send(edit, 0x102, 0x10064) == 0 && stage.Is("aXdbc", 3), "WM_CHAR: the low word");
	W19a::Log.clear();

	// Refused, 0 and nothing told: in the reject list, at the limit.
	WideChar reject[] = u"qr";
	element->Value050 = reinterpret_cast<std::intptr_t>(reject);
	Check(Send(edit, 0x102, u'r') == 0 && stage.Is("aXdbc", 3) && W19a::Log.empty(), "refused: in the reject list");
	Check(Send(edit, 0x102, u's') == 0 && stage.Is("aXdsbc", 4), "the reject list: others put in");
	element->Value050 = 0;
	W19a::Log.clear();
	element->NewEditTextLimit = 6;
	Check(Send(edit, 0x102, u'z') == 0 && stage.Is("aXdsbc", 4) && W19a::Log.empty(), "refused: at the limit");
	element->NewEditTextLimit = 7;
	Check(Send(edit, 0x102, u'z') == 0 && stage.Is("aXdszbc", 5), "below the limit: put in");
	element->NewEditTextLimit = 0;
	W19a::Log.clear();

	// 0x4D9: the character in wParam; ASCII-only refuses 0x100 and up; a
	// control character or 0 answers 0 without the old procedure.
	element->NewEditAsciiOnly = 1;
	Check(Send(edit, 0x4D9, 0x263A) == 0 && stage.Is("aXdszbc", 5) && W19a::Log.empty(), "0x4D9: ASCII-only refuses");
	Check(Send(edit, 0x4D9, 0xFF) == 0 && W19a::Since(0) == notify, "0x4D9: ASCII-only takes 0xFF");
	element->NewEditAsciiOnly = 0;
	W19a::Log.clear();
	Check(Send(edit, 0x4D9, 0x263A) == 0 && W19a::Since(0) == notify
			&& element->NewEditText->PeekBuffer()[6] == 0x263A && element->NewEditCaretIndex == 7,
		"0x4D9: any character");
	W19a::Log.clear();
	Check(Send(edit, 0x4D9, 0) == 0 && Send(edit, 0x4D9, 0x10) == 0 && Send(edit, 0x4D9, 0x10000) == 0
			&& W19a::Log.empty() && element->NewEditCaretIndex == 7,
		"0x4D9 0, 0x10: 0, no call");

	// WM_IME_CHAR: the code page character widened (one byte: itself).
	element->NewEditCaretIndex = 0;
	Check(Send(edit, 0x286, u'k', 1) == 0 && W19a::Since(0) == notify && element->NewEditText->PeekBuffer()[0] == u'k'
			&& element->NewEditCaretIndex == 1,
		"WM_IME_CHAR: widened, put in");
	W19a::Log.clear();
}

void TestPaint()
{
	Stage stage;
	void * const edit = stage.edit;
	OwnerDrawDialogElement * const element = stage.element;
	static BitFont font;
	element->Font = &font;
	OwnerDraw::Dialogs.Find(stage.inner)->Font = &font;
	stage.SetText(u"hello");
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

	// WM_PAINT: the update rectangle asked, validated, then the old
	// procedure.
	Check(Send(edit, 0xF, 0) == 0x55 && W19a::Since(0) == "updaterect w1 0\nvalidate w1 all\ncall 0x4321 w1 0xF 0x0\n",
		"paint: the calls");
	Surface * const picture = OwnerDraw::Dialogs.Find(edit)->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 101 && picture->GetHeight() == 21
			&& OwnerDraw::CacheSurfaceCount == stage.count + 1,
		"paint: the picture made");
	// The scroll DrawEditText leaves (no glyphs: at the caret); the blink
	// given to CaretHidden, which it clears.
	Check(element->EditTextScrollStart == 5 && OwnerDraw::CaretHidden == 0, "paint: the scroll, CaretHidden cleared");

	// The twin: the display rectangle (30, 40, 130, 60) one more each way,
	// the border, the text 2 in.
	RectangleStruct box{30, 40, 101, 21};
	RectangleStruct const from{0, 0, 101, 21};
	twin.CopyFromPart(&box, picture, &from, false, true);
	OwnerDraw::DrawBeveledBorder(&twin, &box, 2, -1);
	RectangleStruct area{32, 40, 99, 21};
	int scroll = 0;
	OwnerDraw::CaretHidden = 0;
	OwnerDraw::DrawEditText(&twin, &area, u"hello", 5, &font, OwnerDraw::PrimaryTextColor, &scroll, true, false, false, 0);
	Check(Same(screen, twin), "paint: the screen as the twin");
	// By hand: the caret's two columns at 32 and 33, rows 40 to 59; the
	// border 2 wide around the box (28 to 132, 38 to 62), nothing past it.
	unsigned short const caret = PixelAt(screen, 32, 45);
	Check(caret == PixelAt(screen, 33, 59) && caret != PixelAt(screen, 34, 45) && PixelAt(screen, 32, 60) != caret
			&& PixelAt(screen, 28, 45) != 0x7BEF && PixelAt(screen, 29, 45) != 0x7BEF && PixelAt(screen, 132, 45) != 0x7BEF
			&& PixelAt(screen, 80, 62) != 0x7BEF && PixelAt(screen, 80, 38) != 0x7BEF && PixelAt(screen, 27, 45) == 0x7BEF
			&& PixelAt(screen, 133, 45) == 0x7BEF && PixelAt(screen, 80, 63) == 0x7BEF && PixelAt(screen, 80, 37) == 0x7BEF,
		"paint: the caret, the border around the box, nothing past it");

	// The blink on: no caret (the picture put back under it).
	element->NewEditCaretBlinkState = 1;
	W19a::Log.clear();
	Send(edit, 0xF, 0);
	Check(PixelAt(screen, 32, 45) != caret && PixelAt(screen, 32, 45) == PixelAt(screen, 34, 45)
			&& OwnerDraw::CaretHidden == 0 && element->NewEditCaretBlinkState == 1,
		"paint, blink on: no caret");
	// Unfocused: no caret either.
	element->NewEditCaretBlinkState = 0;
	element->HasFocus = 0;
	Send(edit, 0xF, 0);
	Check(PixelAt(screen, 32, 45) == PixelAt(screen, 34, 45), "paint, unfocused: no caret");
	element->HasFocus = 1;

	// WM_ERASEBKGND: the same drawing, no update rectangle asked.
	W19a::Log.clear();
	Fill(screen, 0x7BEF);
	Check(Send(edit, 0x14, 0) == 0x55 && W19a::Since(0) == "validate w1 all\ncall 0x4321 w1 0x14 0x0\n",
		"WM_ERASEBKGND: drawn, then the old procedure");
	Check(Same(screen, twin), "WM_ERASEBKGND: the screen as the twin");
	W19a::Log.clear();

	// In a combo box: no border.
	BSurface twin2(320, 240);
	Fill(screen, 0x7BEF);
	Fill(twin2, 0x7BEF);
	Check(Send(stage.inner, 0xF, 0) == 0x55
			&& W19a::Since(0) == "updaterect w3 0\nvalidate w3 all\ncall 0x4322 w3 0xF 0x0\n",
		"in a combo box: the calls");
	Surface * const innerPicture = OwnerDraw::Dialogs.Find(stage.inner)->CacheSurface;
	RectangleStruct innerBox{32, 102, 101, 17};
	RectangleStruct const innerFrom{0, 0, 101, 17};
	twin2.CopyFromPart(&innerBox, innerPicture, &innerFrom, false, true);
	RectangleStruct innerArea{34, 102, 99, 17};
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
	TestMessages();
	TestKeys();
	TestCharacters();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c10_newedit: ok\n");
	return 0;
}
