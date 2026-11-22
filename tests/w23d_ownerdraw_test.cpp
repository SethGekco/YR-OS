// The owner-drawn dialogs' leftovers (wave 23a, dialog pass): the dialogs'
// dictionary's Remove and its out-of-line shrink, the same three members
// of the window procedure dictionaries (Remove, KeyHash, Shrink), and an
// edit control's
// line of text (DrawEditText) drawn by the real BitFont, PrintTextFixedLength
// and DrawBlendedLine on a 16-bit canvas, the input method's composition
// read through the IMM shim. Expected values by hand from the disassembly.
// The font is a made-up one, one row high: 'A' 3 wide (###), 'B' 2 wide
// (##), '*' and 'C' 1 wide (#); one pixel between glyphs, so the advances
// are A 4, B 3, '*' and C 2.
// VERIFIES 0x624CA0
// VERIFIES 0x625830
// VERIFIES 0x623880
// VERIFIES 0x6249A0
// VERIFIES 0x624C80
// VERIFIES 0x625780
// VERIFIES 0x620F60
// VERIFIES 0x621150
#include "ui/ownerdraw.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/ime.h"
#include "w15a_ownedfont.h"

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

// ---- The dictionary.

using Table = Dictionary<void *, OwnerDrawDialogElement>;

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key));
}

void * Key(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

// An element of the dialog `id` put in under `key` (the elements cannot be
// copied, only assigned).
void Put(Table & table, std::uintptr_t key, int id)
{
	OwnerDrawDialogElement element;
	element.DialogID = id;
	table.Insert(Key(key), element);
}

// Every node freed, then the buckets.
template <typename Dict>
void Empty(Dict & table)
{
	for (unsigned i = 0; i < table.TableSize; ++i) {
		while (table.Table[i] != nullptr) {
			typename Dict::Node * const node = table.Table[i];
			table.Table[i] = node->Next;
			delete node;
		}
	}
	::operator delete(table.Table);
	table.Table = nullptr;
	table.Count = 0;
}

int Found(Table & table, std::uintptr_t key)
{
	OwnerDrawDialogElement * element = nullptr;
	return table.FindValue(Key(key), &element) ? element->DialogID : -1;
}

void TestRemove()
{
	Table table(4, &Hash);
	table.MinTableSize = 1;
	Put(table, 1, 11);
	Put(table, 5, 15); // the same bucket as 1, at its head
	Put(table, 2, 12);
	Check("three in four buckets", table.Count == 3 && table.TableSize == 4);

	OwnerDrawDialogElement out;
	out.DialogID = 0;
	Check("missing key", !table.Remove(Key(9), &out) && out.DialogID == 0 && table.Count == 3);
	// 1 is behind 5 in its chain; the load before, 2/4, keeps the size.
	Check("removed from the chain", table.Remove(Key(1), &out) && out.DialogID == 11 && table.Count == 2
		&& table.TableSize == 4);
	Check("chain kept", Found(table, 5) == 15 && Found(table, 1) == -1);
	// The load before, 1/4, keeps the size too (above 0.2).
	Check("removed from the head", table.Remove(Key(5), &out) && out.DialogID == 15 && table.Count == 1
		&& table.TableSize == 4);
	// 0/4: halved (TableSize above MinTableSize, KeepSize clear).
	Check("removed and shrunk", table.Remove(Key(2), &out) && out.DialogID == 12 && table.Count == 0
		&& table.TableSize == 2 && table.TableBits == 1);
	Check("empty table", !table.Remove(Key(2), &out));

	// KeepSize: no shrink.
	Put(table, 3, 13);
	table.KeepSize = true;
	Check("kept size", table.Remove(Key(3), &out) && out.DialogID == 13 && table.TableSize == 2);
	table.KeepSize = false;
	// At MinTableSize: no shrink.
	Put(table, 3, 13);
	table.MinTableSize = 2;
	Check("at the least size", table.Remove(Key(3), &out) && table.TableSize == 2);
	Empty(table);
}

void TestShrink()
{
	Table table(8, &Hash);
	for (std::uintptr_t key = 1; key <= 4; ++key) {
		Put(table, key, static_cast<int>(10 + key));
	}
	// MinTableSize 8: nothing.
	OwnerDraw::Shrink_Dialogs(table);
	Check("shrink: at the least size", table.TableSize == 8 && table.TableBits == 3);
	table.MinTableSize = 2;
	table.KeepSize = true;
	OwnerDraw::Shrink_Dialogs(table);
	Check("shrink: kept size", table.TableSize == 8);
	table.KeepSize = false;
	OwnerDraw::Shrink_Dialogs(table);
	Check("shrink: halved", table.TableSize == 4 && table.TableBits == 2 && table.Count == 4);
	Check("shrink: all found", Found(table, 1) == 11 && Found(table, 2) == 12 && Found(table, 3) == 13
		&& Found(table, 4) == 14);
	OwnerDraw::Shrink_Dialogs(table);
	Check("shrink: halved again", table.TableSize == 2 && Found(table, 3) == 13 && Found(table, 4) == 14);
	OwnerDraw::Shrink_Dialogs(table);
	Check("shrink: stops at the least size", table.TableSize == 2);
	Empty(table);
}

// ---- The window procedure dictionaries.

std::uintptr_t FoundProc(OwnerDraw::WindowProcDict & table, std::uintptr_t key)
{
	std::uintptr_t * value = nullptr;
	return table.FindValue(Key(key), &value) ? *value : 0;
}

void TestWindowProcs()
{
	OwnerDraw::WindowProcDict procs(8, &OwnerDraw::HashWindow);
	// The bucket: the handle masked by TableSize - 1.
	Check("procs: key hash", procs.KeyHash(Key(0x13)) == 3 && procs.KeyHash(Key(0x1000)) == 0
		&& procs.KeyHash(Key(0xFFFFFFFF)) == 7);
	procs.Insert(Key(0x11), 0x610CA0);
	procs.Insert(Key(0x19), 0x618D40); // bucket 1 too, at its head
	procs.Insert(Key(0x22), 0x617250);
	procs.Insert(Key(0x2B), 0x61C690);
	std::uintptr_t out = 0;
	// The load before, 3/8, keeps the size (and MinTableSize is 8).
	Check("procs: removed from the head", procs.Remove(Key(0x19), &out) && out == 0x618D40 && procs.Count == 3
		&& procs.TableSize == 8);
	procs.MinTableSize = 2;
	// 2/8 = 0.25: above 0.2, kept.
	Check("procs: removed from the chain", procs.Remove(Key(0x11), &out) && out == 0x610CA0 && procs.Count == 2
		&& procs.TableSize == 8);
	// 1/8: halved.
	Check("procs: removed and shrunk", procs.Remove(Key(0x22), &out) && out == 0x617250 && procs.Count == 1
		&& procs.TableSize == 4 && procs.TableBits == 2 && procs.KeyHash(Key(0x13)) == 3);
	// A missing key whose bucket is empty: false before the load test.
	out = 0;
	Check("procs: empty bucket", !procs.Remove(Key(0x40), &out) && out == 0 && procs.TableSize == 4);
	// A missing key in a bucket that holds another: the load (0/4) still
	// halves the table (the quirk).
	Check("procs: missing key shrinks", !procs.Remove(Key(0x2F), &out) && out == 0 && procs.Count == 1
		&& procs.TableSize == 2 && FoundProc(procs, 0x2B) == 0x61C690);
	Empty(procs);

	OwnerDraw::WindowProcDict table(8, &OwnerDraw::HashWindow);
	for (std::uintptr_t key = 1; key <= 4; ++key) {
		table.Insert(Key(key * 0x10 + key), 0x600000 + key);
	}
	OwnerDraw::Shrink_Window_Procs(table);
	Check("procs shrink: at the least size", table.TableSize == 8 && table.TableBits == 3);
	table.MinTableSize = 2;
	table.KeepSize = true;
	OwnerDraw::Shrink_Window_Procs(table);
	Check("procs shrink: kept size", table.TableSize == 8);
	table.KeepSize = false;
	OwnerDraw::Shrink_Window_Procs(table);
	Check("procs shrink: halved", table.TableSize == 4 && table.TableBits == 2 && table.Count == 4
		&& FoundProc(table, 0x11) == 0x600001 && FoundProc(table, 0x22) == 0x600002 && FoundProc(table, 0x33) == 0x600003
		&& FoundProc(table, 0x44) == 0x600004);
	OwnerDraw::Shrink_Window_Procs(table);
	OwnerDraw::Shrink_Window_Procs(table);
	Check("procs shrink: stops at the least size", table.TableSize == 2 && FoundProc(table, 0x33) == 0x600003);
	Empty(table);
}

// ---- The edit text.

using Word = unsigned short;

// A 48 x 8 surface of 16-bit pixels; Lock answers the pixel asked for and
// FillRect is recorded.
class Canvas : public Surface
{
public:
	static constexpr int W = 48;
	static constexpr int H = 8;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (Word & pixel : Pixels) {
			pixel = 0;
		}
		Fills.clear();
	}
	void * Lock(int x, int y) override { return &Pixels[y * W + x]; }
	bool Unlock() override { return true; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(rect);
		FillColor = color;
		return true;
	}
	int GetPitch() const override { return W * 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	int GetBytesPerPixel() const override { return 2; }
	Word At(int x, int y) const { return Pixels[y * W + x]; }
	// Row `y` as '#' for a set pixel and '.' for a clear one, trailing
	// clear pixels dropped.
	std::string Row(int y) const
	{
		std::string row;
		for (int x = 0; x < W; ++x) {
			row += At(x, y) != 0 ? '#' : '.';
		}
		row.erase(row.find_last_not_of('.') + 1);
		return row;
	}
	Word Pixels[W * H];
	std::vector<RectangleStruct> Fills;
	unsigned FillColor = 0xDEAD;
};

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4 * 2] = {
	3, 0xE0, // 1 'A'
	2, 0xC0, // 2 'B'
	1, 0x80, // 3 '*'
	1, 0x80, // 4 'C'
};

void Make_Font(BitFont & font)
{
	BitFont::InternalData data{};
	data.SymbolDataSize = 2;
	data.FontHeight = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	symbols[u'*'] = 3;
	symbols[u'C'] = 4;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 2;
	font.TabWidth = 4;
	font.CharSpacing = 1;
}

// The composition the IMM shim hands out: its bytes and its cursor.
char const * Composition = "";
long Cursor = 0;

long Composition_Handler(void *, unsigned index, void * buffer, unsigned length)
{
	if (index == 8) { // GCS_COMPSTR
		long const count = static_cast<long>(std::strlen(Composition));
		if (buffer != nullptr && static_cast<unsigned>(count) <= length) {
			std::memcpy(buffer, Composition, static_cast<std::size_t>(count));
		}
		return count;
	}
	return Cursor; // GCS_CURSORPOS
}

constexpr unsigned Red = 0x0000FF;  // a pixel of 0xF800 (5:6:5)
constexpr unsigned Blue = 0xFF0000; // 0x001F
constexpr Word RedPixel = 0xF800;
constexpr Word BluePixel = 0x001F;
// 0xFFFF blended in at 0xFF out of 255 through the 5:6:5 masks: red
// (0xF800 * 255 >> 8) & 0xF800 = 0xF000, green (0x7E0 * 255 >> 8) & 0x7E0
// = 0x7C0, blue 0x1F * 255 >> 8 = 0x1E.
constexpr Word CaretPixel = 0xF7DE;

bool Same(RectangleStruct const & rect, int x, int y, int w, int h)
{
	return rect.X == x && rect.Y == y && rect.Width == w && rect.Height == h;
}

void TestEdit()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	InitUIColorShifts();
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = true;
	unsigned const savedIme = OwnerDraw::ImeCompositionTextColor;
	unsigned const savedCaret = OwnerDraw::CaretColor;
	OwnerDraw::ImeCompositionTextColor = Blue;
	OwnerDraw::CaretColor = 0xFFFF;

	Canvas canvas;
	BitFont font;
	Make_Font(font);
	auto draw = [&](RectangleStruct & rect, WideChar const * text, int caret, int & scroll, bool focused,
		bool password = false, bool background = false) {
		canvas.Clear();
		OwnerDraw::DrawEditText(&canvas, &rect, text, caret, &font, Red, &scroll, focused, password, background, 0);
	};

	// Unfocused: "AB" before the caret and "AB" after it, in the colour,
	// the box moved on by each part's width (7 and 7); no caret.
	RectangleStruct rect{2, 1, 30, 5};
	int scroll = 0;
	draw(rect, u"ABAB", 2, scroll, false);
	Check("plain: drawn", canvas.Row(1) == "..###.##.###.##" && canvas.At(2, 1) == RedPixel && canvas.At(13, 1) == RedPixel);
	Check("plain: box moved", Same(rect, 16, 1, 16, 5) && scroll == 0);
	Check("plain: no caret", canvas.Row(2).empty() && canvas.Fills.empty());

	// Focused without an input method: the caret after "AB" (x 9), two
	// columns from the top to two above the bottom (rows 1 to 4), over the
	// text.
	rect = RectangleStruct{2, 1, 30, 5};
	draw(rect, u"ABAB", 2, scroll, true);
	Check("caret: text", canvas.Row(1) == "..###.##.###.##");
	Check("caret: lines", canvas.At(9, 1) == CaretPixel && canvas.At(10, 1) == CaretPixel
		&& canvas.Row(2) == ".........##" && canvas.Row(4) == ".........##" && canvas.Row(5).empty());
	Check("caret: flag cleared", OwnerDraw::CaretHidden == 0);
	// CaretHidden: none drawn, the flag cleared.
	rect = RectangleStruct{2, 1, 30, 5};
	OwnerDraw::CaretHidden = 1;
	draw(rect, u"ABAB", 2, scroll, true);
	Check("hidden caret", canvas.Row(2).empty() && canvas.At(10, 1) == RedPixel && OwnerDraw::CaretHidden == 0);
	// A caret out of range is 0: the caret at the box's left (x 2).
	rect = RectangleStruct{2, 1, 30, 5};
	draw(rect, u"AB", 7, scroll, true);
	Check("caret out of range", canvas.Row(2) == "..##" && canvas.Row(1) == "..###.##");
	// A caret at x 0 is not drawn (the place must be right of 0).
	rect = RectangleStruct{0, 1, 30, 5};
	draw(rect, u"AB", 0, scroll, true);
	Check("caret at 0", canvas.Row(2).empty() && canvas.Row(1) == "###.##");
	// A null text is empty.
	rect = RectangleStruct{2, 1, 30, 5};
	draw(rect, nullptr, 3, scroll, false);
	Check("null text", canvas.Row(1).empty() && Same(rect, 2, 1, 30, 5));

	// Password and background: "**", the box one pixel out, the text's
	// width plus 5, filled with 0.
	rect = RectangleStruct{2, 1, 30, 5};
	draw(rect, u"AB", 0, scroll, false, true, true);
	int const starWidth = font.GetTextWidth(u"**", 0);
	Check("password", canvas.Row(1) == "..#.#" && Same(rect, 6, 1, 26, 5));
	Check("background", canvas.Fills.size() == 1 && Same(canvas.Fills[0], 1, 0, starWidth + 5, 7) && canvas.FillColor == 0);

	// Scrolling: ten A's, the caret at the end, 15 wide (10 for the fit:
	// two A's). The first shown moves on from 0 until two reach the caret:
	// 8.
	rect = RectangleStruct{2, 1, 15, 5};
	scroll = 0;
	draw(rect, u"AAAAAAAAAA", 10, scroll, false);
	Check("scrolled on", scroll == 8 && canvas.Row(1) == "..###.###" && Same(rect, 10, 1, 7, 5));
	// The caret back at 1: fewer than five past the first shown, so 0;
	// one A before it, nine after, cut at the box's right (17) and the
	// width not below 0.
	rect = RectangleStruct{2, 1, 15, 5};
	draw(rect, u"AAAAAAAAAA", 1, scroll, true);
	Check("scrolled back", scroll == 0 && canvas.Row(1) == "..###.###.###.###" && Same(rect, 42, 1, 0, 5));
	Check("scrolled back: caret", canvas.Row(2) == "......##");
	// Five before the place when it is fewer than five past the first.
	rect = RectangleStruct{2, 1, 40, 5};
	scroll = 7;
	draw(rect, u"AAAAAAAAAA", 8, scroll, false);
	Check("five before", scroll == 3);

	// The composition "CC" (its cursor 1) at the caret 1 of "AB": "A" in
	// the colour, "C" in the composition's colour, the caret, "C", "B".
	void * const savedContext = Unsorted::hIMC;
	int const savedComposing = OwnerDraw::IMEComposing;
	auto * const savedHandler = Platform::ImeCompositionHandler;
	int dummy = 0;
	Unsorted::hIMC = &dummy;
	Platform::ImeCompositionHandler = &Composition_Handler;
	OwnerDraw::IMEComposing = 1;
	Composition = "CC";
	Cursor = 1;
	rect = RectangleStruct{2, 1, 30, 5};
	scroll = 0;
	draw(rect, u"AB", 1, scroll, true);
	Check("composition: read", OwnerDraw::IMECompositionStringLength == 2 && OwnerDraw::IMECompositionCursorPos == 1);
	Check("composition: drawn", canvas.Row(1) == "..###.#.####" && canvas.At(2, 1) == RedPixel
		&& canvas.At(6, 1) == BluePixel && canvas.At(10, 1) == RedPixel && canvas.At(11, 1) == RedPixel);
	Check("composition: caret at its cursor", canvas.At(8, 1) == CaretPixel && canvas.At(9, 1) == CaretPixel
		&& canvas.Row(2) == "........##");
	Check("composition: box", Same(rect, 13, 1, 19, 5));
	// Unfocused: the composition is not read.
	rect = RectangleStruct{2, 1, 30, 5};
	draw(rect, u"AB", 1, scroll, false);
	Check("composition: unfocused", canvas.Row(1) == "..###.##" && canvas.Row(2).empty());

	// Eight C's (the cursor at their end) before "AB" at the caret 0, 13
	// wide (8 for the fit: four C's): the first shown moves to 4, past the
	// caret, so four C's in the composition's colour, the caret after
	// them (x 10) and "AB" cut at the box's right (15).
	Composition = "CCCCCCCC";
	Cursor = 8;
	rect = RectangleStruct{2, 1, 13, 5};
	scroll = 0;
	draw(rect, u"AB", 0, scroll, true);
	Check("composition scrolled", scroll == 4 && canvas.Row(1) == "..#.#.#.#.###.##" && canvas.At(8, 1) == BluePixel
		&& canvas.At(12, 1) == RedPixel && canvas.At(10, 1) == CaretPixel);
	Check("composition scrolled: caret", canvas.Row(3) == "..........##" && Same(rect, 17, 1, 0, 5));
	// Password covers the composition too.
	Composition = "C";
	Cursor = 1;
	rect = RectangleStruct{2, 1, 30, 5};
	scroll = 0;
	draw(rect, u"AB", 2, scroll, true, true);
	Check("composition: password", canvas.Row(1) == "..#.#.#.##" && canvas.At(4, 1) == RedPixel && canvas.At(6, 1) == BluePixel
		&& canvas.At(8, 1) == CaretPixel);

	Unsorted::hIMC = savedContext;
	Platform::ImeCompositionHandler = savedHandler;
	OwnerDraw::IMEComposing = savedComposing;
	OwnerDraw::UpdateIMECompositionString();
	OwnerDraw::ImeCompositionTextColor = savedIme;
	OwnerDraw::CaretColor = savedCaret;
	DSurface::IsFocused = savedFocus;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
	InitUIColorShifts();
}

// DrawPlainText: the text at the box's top left in the colour, the font's
// bounds and colour set; a null font is BitFont::Instance.
void TestPlainText()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = true;
	Canvas canvas;
	BitFont font;
	Make_Font(font);
	LTRBStruct box{2, 1, 30, 5};
	Check("plain text: answer", OwnerDraw::DrawPlainText(&canvas, u"AB", &box, &font, Red) == 0);
	Check("plain text: drawn", canvas.Row(1) == "..###.##" && canvas.At(2, 1) == RedPixel && canvas.At(7, 1) == RedPixel
		&& canvas.Row(0).empty() && canvas.Row(2).empty());
	Check("plain text: font set", font.Color == RedPixel && font.field_41 && font.Bounds.Right == 30 && font.Bounds.Bottom == 5);
	// Another box: from its top left, no centring.
	canvas.Clear();
	box = LTRBStruct{5, 3, 40, 7};
	OwnerDraw::DrawPlainText(&canvas, u"BA", &box, &font, Blue);
	Check("plain text: moved", canvas.Row(3) == ".....##.###" && canvas.At(5, 3) == BluePixel && canvas.Row(1).empty());
	// A null font: BitFont::Instance.
	BitFont * const savedInstance = BitFont::Instance;
	BitFont other;
	Make_Font(other);
	BitFont::Instance = &other;
	canvas.Clear();
	box = LTRBStruct{0, 0, 40, 4};
	OwnerDraw::DrawPlainText(&canvas, u"C", &box, nullptr, Red);
	Check("plain text: default font", canvas.Row(0) == "#" && other.Color == RedPixel && font.Color == BluePixel);
	BitFont::Instance = savedInstance;
	DSurface::IsFocused = savedFocus;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
}

// Notch_Factor: expected values from a small Python model (exact
// fractions, each x87 step chopped to 53 bits, the constants as floats).
void TestNotch()
{
	struct Case
	{
		int Value;
		double Factor;
	};
	Case const cases[] = {
		{27, 1.0}, {28, 0x1.eccccdcp-1}, {43, 0x1.99999ap-2}, {44, 0x1.c000008p-2}, {59, 0x1.0000008p+0}, {60, 1.0},
		{133, 0x1.2ccccd4p-1}, {200, 0x1.c666674p-1}, {229, 0x1.0000008p+0}, {230, 1.0}, {0, 1.0}, {-5, 1.0},
	};
	bool all = true;
	for (Case const & test : cases) {
		double const got = OwnerDraw::Notch_Factor(test.Value);
		if (got != test.Factor) {
			std::printf("notch %d: %a\n", test.Value, got);
			all = false;
		}
	}
	Check("notch factor", all);
}

} // namespace

int main()
{
	TestRemove();
	TestShrink();
	TestWindowProcs();
	TestEdit();
	TestPlainText();
	TestNotch();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
