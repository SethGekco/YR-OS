// VERIFIES 0x5D3FC0 (MessageListClass::ConcatMessage)
// VERIFIES 0x5D49A0 (MessageListClass::Draw)
// Expected values by hand from the disassembly. The test font: every
// letter 5 pixels wide (4 and one of spacing), a blank 4, the colon 3, the
// cursor '_' 3 (two columns of three rows set, 6 pixels); the letters draw
// no pixels.
#include "messagelist/messagelistclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "ui/textlabelclass.h"
#include "ui/wwmouseclass.h"
#include "w15a_ownedfont.h"

#include <cstdint>
#include <cstdio>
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

bool Same(WideChar const * left, WideChar const * right)
{
	while (*left != 0 && *left == *right) {
		++left;
		++right;
	}
	return *left == *right;
}

void Put(WideChar * to, WideChar const * text)
{
	while ((*to++ = *text++) != 0) {
	}
}

int DeadlineOf(TextLabelClass const * label)
{
	return static_cast<int>(reinterpret_cast<std::intptr_t>(label->UserData1));
}

std::vector<unsigned short> symbols(0x10000, 0);
// Glyph 1: a letter, 4 wide, no pixels; 2: the blank, 3 wide; 3: the
// colon, 2 wide; 4: the cursor, 2 wide, both columns of all three rows.
unsigned char bitmaps[4 * 4] = {
	4, 0, 0, 0,
	3, 0, 0, 0,
	2, 0, 0, 0,
	2, 0xC0, 0xC0, 0xC0,
};
BitFont::InternalData data{};

void Make_Font(BitFont & font)
{
	data.SymbolDataSize = 4;
	data.FontHeight = 3;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	symbols[u':'] = 3;
	symbols[u'_'] = 4;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// --- 0x5D3FC0 ---------------------------------------------------------------

void TestConcat()
{
	static MessageListClass list;
	// Three lines, at most 100 characters, overflow allowed, 108 wide (100
	// stored).
	list.Init(10, 20, 3, 100, 0, 5, 5, 1, 0, 0, 108);
	TextLabelClass * const ann = list.AddMessage(u"ann", 8, u"x", 0, 0, -1, true);
	TextLabelClass * const bob = list.AddMessage(u"bob", 8, u"x", 0, 0, -1, true);
	Check("concat: set-up, two lines", ann != nullptr && bob != nullptr && Same(bob->Text, u"bob:x"));
	if (ann == nullptr || bob == nullptr) {
		return;
	}
	Put(bob->Text, u"bob:hi you");

	// Refused: no name, no text, another id, a name no line starts with.
	Check("concat: no name, 0", list.ConcatMessage(nullptr, 8, u" ok", -1) == 0);
	Check("concat: no text, 0", list.ConcatMessage(u"bob", 8, nullptr, -1) == 0);
	Check("concat: another id, 0", list.ConcatMessage(u"bob", 9, u" ok", -1) == 0);
	Check("concat: no line of that name, 0", list.ConcatMessage(u"cat", 8, u" ok", -1) == 0);
	Check("concat: refusals leave the lines", Same(ann->Text, u"ann:x") && Same(bob->Text, u"bob:hi you"));

	// Fits: "hi you ok" is 43 wide, the "bob:" in front 18; 61 is below 100.
	// The first line of the id is passed over: its name differs. -1 is no
	// deadline.
	bob->UserData1 = reinterpret_cast<void *>(static_cast<std::intptr_t>(5));
	Check("concat: fits, 1", list.ConcatMessage(u"bob", 8, u" ok", -1) == 1);
	Check("concat: fits, appended to the named line", Same(bob->Text, u"bob:hi you ok") && Same(ann->Text, u"ann:x"));
	Check("concat: -1, no deadline", bob->UserData1 == nullptr);

	// Too wide: "hello there you now" is 92 wide, 110 with the name. Words
	// come off the front, at least ten characters to a blank: "hello there "
	// (12) goes; "you now" is 34 wide, 52 with the name. The deadline is the
	// stopwatch plus the timeout.
	Put(bob->Text, u"bob:hello there you");
	int const before = TickStopwatch::Instance.Value();
	Check("concat: too wide, 1", list.ConcatMessage(u"bob", 8, u" now", 50) == 1);
	int const after = TickStopwatch::Instance.Value();
	Check("concat: too wide, the front words go", Same(bob->Text, u"bob:you now"));
	Check("concat: the deadline", DeadlineOf(bob) >= before + 50 && DeadlineOf(bob) <= after + 50);

	// Quirk kept: an empty name matches any line of the id (the first here),
	// and the text is taken to start one character in ("nn:x").
	Check("concat: an empty name, 1", list.ConcatMessage(u"", 8, u"y", -1) == 1);
	Check("concat: an empty name, the first line", Same(ann->Text, u"ann:xy") && Same(bob->Text, u"bob:you now"));

	// Too many characters (at most 12 now): 15 and 3 are 18, so 15 - 12 + 3
	// = 6 come off the front, to a blank at or after the sixth: "hello "
	// goes; the width is not looked at.
	list.Init(10, 20, 3, 12, 0, 5, 5, 1, 0, 0, 108);
	TextLabelClass * const cut = list.AddMessage(u"bob", 3, u"x", 0, 0, -1, true);
	Check("concat: set-up, one line", cut != nullptr);
	if (cut != nullptr) {
		Put(cut->Text, u"bob:hello there you");
		Check("concat: too many characters, 1", list.ConcatMessage(u"bob", 3, u" ok", -1) == 1);
		Check("concat: too many characters, the front cut", Same(cut->Text, u"bob:there you ok"));
	}

	// Without overflow nothing is joined.
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 108);
	TextLabelClass * const plain = list.AddMessage(u"bob", 8, u"x", 0, 0, -1, true);
	Check("concat: no overflow, 0", plain != nullptr && list.ConcatMessage(u"bob", 8, u"y", -1) == 0
		&& Same(plain->Text, u"bob:x"));
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 108);
}

// --- 0x5D49A0 ---------------------------------------------------------------

enum Event { Hide = 1, EditDrawn, RectAsked, Show, ListDrawn };
std::vector<int> events;
bool lastForced = false;

class Canvas : public Surface
{
public:
	static constexpr int W = 40;
	static constexpr int H = 8;
	Canvas() : Surface(W, H)
	{
		for (unsigned short & pixel : Pixels) {
			pixel = 0;
		}
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	RectangleStruct * GetRect(RectangleStruct * rect) const override
	{
		events.push_back(RectAsked);
		return Surface::GetRect(rect);
	}
	unsigned short At(int x, int y) const { return Pixels[y * W + x]; }
	int Count() const
	{
		int n = 0;
		for (unsigned short pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	unsigned short Pixels[W * H];
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { events.push_back(Hide); }
	void ShowCursor() override { events.push_back(Show); }
};

struct EditLine : TextLabelClass
{
	EditLine(WideChar * text) : TextLabelClass(text, 10, 2, 0, 0) {}
	bool Draw(bool forced) override
	{
		events.push_back(EditDrawn);
		lastForced = forced;
		return true;
	}
	bool IsFocused() override { return Focused; }
	bool Focused = true;
};

struct ListLine : TextLabelClass
{
	ListLine(WideChar * text) : TextLabelClass(text, 0, 0, 0, 0) {}
	void DrawAll(bool forced) override
	{
		events.push_back(ListDrawn);
		lastForced = forced;
	}
};

bool Events(std::vector<int> const & wanted)
{
	bool const same = events == wanted;
	events.clear();
	return same;
}

void TestDraw()
{
	// The scheme's hue / saturation / value 0, 0, 255 is white, packed
	// 5-6-5: 0xFFFF.
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	// Raw storage: ColorScheme's constructors register the object.
	alignas(ColorScheme) static unsigned char schemeStorage[sizeof(ColorScheme)];
	ColorScheme * const scheme = reinterpret_cast<ColorScheme *>(schemeStorage);
	scheme->BaseColor = ColorStruct{0, 0, 255};
	ColorScheme * schemes[1] = {scheme};
	ColorScheme ** const savedItems = ColorScheme::Array.Items;
	int const savedCount = ColorScheme::Array.Count;
	ColorScheme::Array.Items = schemes;
	ColorScheme::Array.Count = 1;
	Canvas canvas;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &canvas;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;

	static MessageListClass list;
	list.Init(10, 20, 3, 6, 0, 5, 5, 0, 0, 0, 108);
	static WideChar typed[8] = u"abc";
	static WideChar shown[8] = u"x";
	EditLine edit(typed);
	ListLine line(shown);

	// Nothing typed, no lines: nothing.
	list.Draw();
	Check("draw: nothing", Events({}));

	// The lines only: the first one draws them all, forced.
	list.MessageList = &line;
	list.Draw();
	Check("draw: the lines, forced", Events({ListDrawn}) && lastForced);

	// A typed line: the mouse hidden around it, the line drawn forced, the
	// cursor printed after the text ("abc", 15 wide: at x 25) in the line's
	// scheme, then the lines.
	list.IsEdit = true;
	list.EditLabel = &edit;
	list.CursorCharacter = u'_';
	list.EditInitialPos = 0;
	list.EditCurrentPos = 4; // 4 below 6 - 1
	list.Draw();
	Check("draw: typed, in order", Events({Hide, EditDrawn, RectAsked, Show, ListDrawn}));
	Check("draw: the cursor after the text", canvas.Count() == 6 && canvas.At(25, 2) == 0xFFFF
		&& canvas.At(26, 4) == 0xFFFF && canvas.At(24, 2) == 0 && canvas.At(27, 2) == 0);

	// No cursor: at MaxCharacters - 1 typed, without a cursor character,
	// or when the line is not focused.
	list.MessageList = nullptr;
	list.EditCurrentPos = 5;
	list.Draw();
	Check("draw: no cursor at the last character", Events({Hide, EditDrawn, Show}));
	list.EditCurrentPos = 4;
	list.CursorCharacter = 0;
	list.Draw();
	Check("draw: no cursor without its character", Events({Hide, EditDrawn, Show}));
	list.CursorCharacter = u'_';
	edit.Focused = false;
	list.Draw();
	Check("draw: no cursor unfocused", Events({Hide, EditDrawn, Show}));
	Check("draw: the cursor printed once", canvas.Count() == 6);

	list.IsEdit = false;
	list.EditLabel = nullptr;
	DSurface::Temp = savedTemp;
	WWMouseClass::Instance = savedMouse;
	ColorScheme::Array.Items = savedItems;
	ColorScheme::Array.Count = savedCount;
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
}

} // namespace

int main()
{
	static BitFont font;
	Make_Font(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	TestConcat();
	TestDraw();

	SessionClass::Instance.GameMode = savedMode;
	RulesClass::Instance = savedRules;
	BitFont::Instance = savedFont;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
