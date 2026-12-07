// The small callees the other ranges wait on (wave 10b, lower range).
// VERIFIES 0x49FA70 (CounterClass::Decrement)
// VERIFIES 0x4F4C20 (HashString::HashString)
// VERIFIES 0x4F4C30 (HashString::HashString(char const *))
// VERIFIES 0x4F4C70 (HashString copy constructor)
// VERIFIES 0x4F4CA0 (HashString::IsEmpty)
// VERIFIES 0x4F4CB0 (HashString::operator=)
// VERIFIES 0x4F4CE0 (HashString::operator==)
// VERIFIES 0x4AEAD0 (DisplayClass::CancelBand)
// VERIFIES 0x49F740 (CopyProtection::DispatchLauncherMessage)
// VERIFIES 0x434840 (BitFont::ClipBounds)
// VERIFIES 0x4348F0 (BitFont::Lock)
// VERIFIES 0x434120 (BitFont::Blit)
// VERIFIES 0x434500 (BitFont::PrintFaded)
// VERIFIES 0x434B90 (BitText::Print)
// VERIFIES 0x4A5EB0 (Simple_Text_Print_Wide)
// VERIFIES 0x4A61C0 (Fancy_Text_Print_Wide)
//
// Expected values by hand from the pseudocode and the disassembly. The
// font is a made-up one: glyphs 'A' (5 wide) and 'B' (3 wide), 3 rows of
// one byte, one pixel between glyphs. The pixel format is 5-6-5: a black
// pen moved 217/256 toward white is (216, 216, 216), packed 0xDEDB; moved
// 248/256 it is (247, 247, 247), packed 0xF7BE. The width of text left
// out by a fade is asked of the font's own (separately verified)
// GetTextWidth.
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "copyprotection/copyprotection.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/hashstring.h"
#include "runtime/vectorclass.h"
#include "tactical/tacticalclass.h"
#include "w15a_ownedfont.h"

#include <cstdarg>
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

using Word = unsigned short;

// A 20 x 10 surface of 16-bit pixels.
class Canvas : public Surface
{
public:
	static constexpr int W = 20;
	static constexpr int H = 10;
	Canvas() { Clear(); }
	void Clear()
	{
		for (Word & pixel : Pixels) {
			pixel = 0;
		}
	}
	void * Lock(int, int) override
	{
		++Locks;
		return Pixels;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetPitch() const override { return W * 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		++Fills;
		LastFill = rect;
		LastFillColor = color;
		return true;
	}
	// Slot 7.
	bool FillRectTrans(RectangleStruct const * clip, ColorStruct const * color, int opacity) override
	{
		++Dims;
		LastDim = *clip;
		LastDimColor = *color;
		LastDimOpacity = opacity;
		return true;
	}
	Word At(int x, int y) const { return Pixels[y * W + x]; }
	int Count() const
	{
		int n = 0;
		for (Word pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	Word Pixels[W * H];
	int Locks = 0;
	int Unlocks = 0;
	int Fills = 0;
	RectangleStruct LastFill{0, 0, 0, 0};
	unsigned LastFillColor = 99;
	int Dims = 0;
	RectangleStruct LastDim{0, 0, 0, 0};
	ColorStruct LastDimColor{9, 9, 9};
	int LastDimOpacity = 0;
};

std::vector<unsigned short> symbols(0x10000, 0);
// Glyph 1 'A': 5 wide: #.#.# / .#.#. / #####; glyph 2 'B': 3 wide:
// ### / #.# / ###; glyph 3 'Z': 0 wide with the first column set.
unsigned char bitmaps[3 * 4] = {
	5, 0xA8, 0x50, 0xF8,
	3, 0xE0, 0xA0, 0xE0,
	0, 0x80, 0x80, 0x80,
};
unsigned char fallback[4] = {2, 0xC0, 0xC0, 0xC0};
BitFont::InternalData data{};

void Make_Font(BitFont & font)
{
	data.SymbolDataSize = 4;
	data.FontHeight = 3;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	symbols[u'Z'] = 3;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

void Test_Counter()
{
	CounterClass counter;
	Check("Decrement: grows and counts below zero", counter.Decrement(3) == -1);
	Check("Decrement: grown to index + 10", counter.Capacity == 13);
	Check("Decrement: the total follows", counter.Total == -1);
	Check("Decrement: new counts are zero", counter.Items[0] == 0 && counter.Items[12] == 0);
	counter.Increment(3);
	counter.Increment(3);
	counter.Increment(5);
	Check("Decrement: answers the new count", counter.Decrement(3) == 0);
	Check("Decrement: total after", counter.Total == 1);
	Check("Decrement: other counts untouched", counter.Items[5] == 1);
}

void Test_HashString()
{
	HashString empty;
	Check("HashString(): empty", empty.IsEmpty() && empty.Text[0] == '\0');
	HashString key("Gold_a1");
	Check("HashString(text): upper-cased", std::strcmp(key.Text, "GOLD_A1") == 0);
	Check("IsEmpty: a text is not", !key.IsEmpty());
	HashString copy(key);
	Check("copy constructor: same text", std::strcmp(copy.Text, "GOLD_A1") == 0);
	HashString other("x");
	other = key;
	Check("operator=: same text", std::strcmp(other.Text, "GOLD_A1") == 0);
	Check("operator==: equal", key == other);
	HashString different("GOLD_A2");
	Check("operator==: different", !(key == different));
	HashString shorter("GOLD");
	Check("operator==: a prefix is different", !(key == shorter) && !(shorter == key));
	// No fold in the comparison: a key built by copying keeps its case.
	HashString lower;
	std::strcpy(lower.Text, "gold");
	Check("operator==: no case fold", !(lower == shorter));
	if constexpr (Fixes::Enabled) {
		// FIX HashStringKeyBound: a text of 256 characters or more is cut
		// to 255 (the executable runs past the key).
		std::string const big(300, 'q');
		HashString cut(big.c_str());
		Check("HashString(text): cut to 255", std::strlen(cut.Text) == 255 && cut.Text[254] == 'Q');
	}
}

void Test_CancelBand()
{
	static TacticalClass tactical;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	tactical.Band = LTRBStruct{5, 6, 7, 8};
	TacticalClass::Instance = &tactical;
	display.DraggingRectangle = true;
	display.unknown_bool_11D0 = true;
	display.MouseCursorLastIndex = 5;
	DisplayClass::BandJustEnded = false;
	display.CancelBand();
	Check("CancelBand: the band is cleared",
		tactical.Band.Left == 0 && tactical.Band.Top == 0 && tactical.Band.Right == 0 && tactical.Band.Bottom == 0);
	Check("CancelBand: no longer dragging", !display.DraggingRectangle && !display.unknown_bool_11D0);
	Check("CancelBand: the flag is set", DisplayClass::BandJustEnded);
	Check("CancelBand: the default cursor is asked for", display.MouseCursorLastIndex == 0);

	// Without a tactical view the rest still happens.
	TacticalClass::Instance = nullptr;
	display.DraggingRectangle = true;
	DisplayClass::BandJustEnded = false;
	display.CancelBand();
	Check("CancelBand: no view", !display.DraggingRectangle && DisplayClass::BandJustEnded);
	TacticalClass::Instance = savedTactical;
	DisplayClass::BandJustEnded = false;
}

std::intptr_t lastHandle = 0;
char section[16] = "launcher";

void * Map_Section(std::intptr_t handle)
{
	lastHandle = handle;
	return section;
}

void Test_CopyProtection()
{
	Platform::Message message;
	message.Id = 0x100;
	message.LParam = 77;
	CopyProtection::ProtectedData = nullptr;
	Platform::SharedSectionMapper = Map_Section;
	CopyProtection::DispatchLauncherMessage(&message);
	Check("DispatchLauncherMessage: other messages are left alone",
		CopyProtection::ProtectedData == nullptr && lastHandle == 0);
	message.Id = 0xBEEF;
	CopyProtection::DispatchLauncherMessage(&message);
	Check("DispatchLauncherMessage: the section is mapped", CopyProtection::ProtectedData == section);
	Check("DispatchLauncherMessage: by the handle in lParam", lastHandle == 77);
	// A mapping that fails leaves null.
	Platform::SharedSectionMapper = nullptr;
	CopyProtection::DispatchLauncherMessage(&message);
	Check("DispatchLauncherMessage: a failed mapping", CopyProtection::ProtectedData == nullptr);
}

void Test_ClipBounds()
{
	LTRBStruct const a{2, 3, 10, 12};
	LTRBStruct const b{5, 1, 20, 8};
	LTRBStruct result{9, 9, 9, 9};
	Check("ClipBounds: overlap", BitFont::ClipBounds(&result, &a, &b));
	Check("ClipBounds: a cut to b", result.Left == 5 && result.Top == 3 && result.Right == 10 && result.Bottom == 8);
	LTRBStruct const far{11, 13, 30, 30};
	Check("ClipBounds: apart", !BitFont::ClipBounds(&result, &a, &far));
	Check("ClipBounds: apart gives (0, 0, -1, -1)",
		result.Left == 0 && result.Top == 0 && result.Right == -1 && result.Bottom == -1);
	// The edges are inclusive: sharing one column is an overlap.
	LTRBStruct const touching{10, 12, 30, 30};
	Check("ClipBounds: one shared pixel", BitFont::ClipBounds(&result, &a, &touching));
	Check("ClipBounds: that pixel", result.Left == 10 && result.Top == 12 && result.Right == 10 && result.Bottom == 12);
	// The result may be the first box.
	LTRBStruct inPlace{2, 3, 10, 12};
	BitFont::ClipBounds(&inPlace, &inPlace, &b);
	Check("ClipBounds: in place", inPlace.Left == 5 && inPlace.Top == 3 && inPlace.Right == 10 && inPlace.Bottom == 8);
}

void Test_Lock()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font);
	font.Lock(&canvas);
	Check("Lock: the pixels", font.pGraphBuffer == reinterpret_cast<short *>(canvas.Pixels) && canvas.Locks == 1);
	Check("Lock: half the pitch", font.PitchDiv2 == 20);
	Check("Lock: zero bounds become the surface",
		font.Bounds.Left == 0 && font.Bounds.Top == 0 && font.Bounds.Right == 19 && font.Bounds.Bottom == 9);
	font.Bounds = LTRBStruct{5, 5, 100, 100};
	font.Lock(&canvas);
	Check("Lock: bounds cut to the surface",
		font.Bounds.Left == 5 && font.Bounds.Top == 5 && font.Bounds.Right == 19 && font.Bounds.Bottom == 9);
	font.Bounds = LTRBStruct{30, 30, 40, 40};
	font.Lock(&canvas);
	Check("Lock: bounds off the surface",
		font.Bounds.Left == 0 && font.Bounds.Top == 0 && font.Bounds.Right == -1 && font.Bounds.Bottom == -1);
}

void Test_Blit()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font);

	// Not locked: nothing, the pen stays.
	Check("Blit: no surface", font.Blit(u'A', 2, 1, -1) == 2 && canvas.Count() == 0);
	font.Lock(&canvas);

	// 'A' at (2, 1) in the font's colour.
	Check("Blit: the pen moves by width and spacing", font.Blit(u'A', 2, 1, -1) == 8);
	bool rows = canvas.At(2, 1) == 0x1234 && canvas.At(3, 1) == 0 && canvas.At(4, 1) == 0x1234 && canvas.At(5, 1) == 0
		&& canvas.At(6, 1) == 0x1234;
	rows = rows && canvas.At(2, 2) == 0 && canvas.At(3, 2) == 0x1234 && canvas.At(4, 2) == 0 && canvas.At(5, 2) == 0x1234
		&& canvas.At(6, 2) == 0;
	rows = rows && canvas.At(2, 3) == 0x1234 && canvas.At(3, 3) == 0x1234 && canvas.At(4, 3) == 0x1234
		&& canvas.At(5, 3) == 0x1234 && canvas.At(6, 3) == 0x1234;
	Check("Blit: the glyph's pixels", rows && canvas.Count() == 10);

	// An explicit colour.
	canvas.Clear();
	font.Blit(u'B', 0, 0, 0x00F0);
	Check("Blit: the colour given", canvas.At(0, 0) == 0x00F0 && canvas.At(1, 1) == 0 && canvas.At(2, 2) == 0x00F0
		&& canvas.Count() == 8);

	// A tab: the next stop of 8 counted from where the line began.
	font.SetField20(3);
	Check("Blit: tab", font.Blit(9, 5, 0, -1) == 11);
	Check("Blit: tab on a stop", font.Blit(9, 3, 0, -1) == 11);
	if constexpr (Fixes::Enabled) {
		// FIX BitFontBlitTabZero (the executable divides by zero).
		font.TabWidth = 0;
		Check("Blit: tab width 0 leaves the pen", font.Blit(9, 5, 0, -1) == 5);
		font.TabWidth = 8;
	}

	// A character the table lacks: nothing without a default glyph; with
	// one, the default glyph in the colour xor 0x5555.
	canvas.Clear();
	Check("Blit: unknown character, no default", font.Blit(u'?', 4, 4, -1) == 4 && canvas.Count() == 0);
	W15aFont::Glyph(font, fallback, sizeof fallback);
	Check("Blit: unknown character, default glyph", font.Blit(u'?', 4, 4, -1) == 7);
	Check("Blit: default glyph in the other colour",
		canvas.At(4, 4) == (0x1234 ^ 0x5555) && canvas.At(5, 6) == (0x1234 ^ 0x5555) && canvas.Count() == 6);
	W15aFont::Glyph(font, nullptr, 0);

	// Quirk: a glyph of width 0 still draws its first column.
	canvas.Clear();
	Check("Blit: width 0, the pen moves by the spacing", font.Blit(u'Z', 9, 0, -1) == 10);
	Check("Blit: width 0 draws the first column", canvas.At(9, 0) == 0x1234 && canvas.At(9, 2) == 0x1234 && canvas.Count() == 3);

	// Clipped: 'A' at (2, 1) against (3, 2)-(5, 2) keeps the middle row's
	// two pixels.
	canvas.Clear();
	font.SetField41(true);
	font.Bounds = LTRBStruct{3, 2, 5, 2};
	Check("Blit: clipped, the pen moves all the same", font.Blit(u'A', 2, 1, -1) == 8);
	Check("Blit: clipped pixels", canvas.At(3, 2) == 0x1234 && canvas.At(5, 2) == 0x1234 && canvas.Count() == 2);
	// Cut on the left only.
	canvas.Clear();
	font.Bounds = LTRBStruct{4, 0, 19, 9};
	font.Blit(u'A', 2, 1, -1);
	Check("Blit: cut on the left", canvas.At(2, 1) == 0 && canvas.At(4, 1) == 0x1234 && canvas.At(6, 3) == 0x1234
		&& canvas.Count() == 6);
	// Outside the bounds: nothing.
	canvas.Clear();
	font.Bounds = LTRBStruct{15, 0, 19, 9};
	Check("Blit: outside the bounds", font.Blit(u'A', 2, 1, -1) == 8 && canvas.Count() == 0);
	// Inside the bounds: as unclipped.
	font.Bounds = LTRBStruct{0, 0, 19, 9};
	font.Blit(u'A', 2, 1, -1);
	Check("Blit: inside the bounds", canvas.Count() == 10);
}

void Test_PrintFaded()
{
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	Canvas canvas;
	BitFont font;
	Make_Font(font);
	font.Lock(&canvas);

	// "AB\nA": CR and LF are skipped; A at 1, B at 7, A at 11.
	Check("PrintFaded: the pen after the text", font.PrintFaded(u"AB\nA", 1, 0, 0, 0) == 17);
	Check("PrintFaded: the glyphs", canvas.At(1, 0) == 0x1234 && canvas.At(7, 0) == 0x1234 && canvas.At(11, 0) == 0x1234
		&& canvas.Count() == 28);
	Check("PrintFaded: the colour is kept", font.Color == 0x1234);

	// At most two characters.
	canvas.Clear();
	Check("PrintFaded: maxChars", font.PrintFaded(u"ABA", 1, 0, 2, 0) == 11 && canvas.Count() == 18);
	Check("PrintFaded: empty text", font.PrintFaded(u"", 6, 0, 0, 0) == 6);

	// A fade of 2 with a black pen: the first character 217/256 toward
	// white, the second 248/256, the third is not drawn, and the width of
	// what follows it is added.
	canvas.Clear();
	font.Color = 0;
	int const rest = font.GetTextWidth(u"B", 0);
	Check("PrintFaded: fade, the pen", font.PrintFaded(u"ABAB", 1, 4, 0, 2) == 11 + rest);
	Check("PrintFaded: fade, first colour", canvas.At(1, 4) == 0xDEDB);
	Check("PrintFaded: fade, second colour", canvas.At(7, 4) == 0xF7BE);
	Check("PrintFaded: fade, the rest is not drawn", canvas.Count() == 18);
	Check("PrintFaded: fade, the colour is restored", font.Color == 0);
	// A long fade leaves early characters in the pen's colour: with a fade
	// of 10 the first two of "AB" are 0 and 1 of 10, more than 8 from the
	// end.
	canvas.Clear();
	font.Color = 0x0841;
	font.PrintFaded(u"AB", 1, 4, 0, 10);
	Check("PrintFaded: a long fade starts plain", canvas.At(1, 4) == 0x0841 && canvas.At(7, 4) == 0x0841);

	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
}

void Test_BitText()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font);
	Check("BitText::Print: no font", BitText::Instance.Print(nullptr, &canvas, u"A", 4, 0, 0, 0) == 4 && canvas.Locks == 0);
	Check("BitText::Print: the pen", BitText::Instance.Print(&font, &canvas, u"AB", 2, 5, 0, 0) == 12);
	Check("BitText::Print: locked and unlocked once", canvas.Locks == 1 && canvas.Unlocks == 1);
	Check("BitText::Print: the line start is noted", font.field_20 == 2);
	Check("BitText::Print: drawn", canvas.At(2, 5) == 0x1234 && canvas.Count() == 18);
	Check("BitText::Print: unlocked", font.pGraphBuffer == nullptr && font.PitchDiv2 == 0);
}

void Test_TextPrint()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	int const width = font.GetTextWidth(u"AB", 0);

	RectangleStruct const rect{1, 2, 18, 7};
	Point2D const position{3, 1};
	Point2D where{-1, -1};
	Point2D * const answer = Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0, false);
	Check("Simple_Text_Print_Wide: answers the result", answer == &where);
	Check("Simple_Text_Print_Wide: starts at rectangle plus position", where.X == 4 && where.Y == 3);
	Check("Simple_Text_Print_Wide: drawn in the colour", canvas.At(4, 3) == 0x0F0F && canvas.Count() == 18);
	Check("Simple_Text_Print_Wide: clipped to the rectangle",
		font.field_41 && font.Bounds.Left == 1 && font.Bounds.Top == 2 && font.Bounds.Right == 19 && font.Bounds.Bottom == 9);
	Check("Simple_Text_Print_Wide: no fill without the style", canvas.Fills == 0);

	// Centred (0x100) and right-aligned (0x200).
	canvas.Clear();
	Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0x100, false);
	Check("Simple_Text_Print_Wide: centred", where.X == 4 - width / 2 && where.Y == 3);
	Point2D const farRight{15, 1};
	Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &farRight, 0x0F0F, 0, 0x200, false);
	Check("Simple_Text_Print_Wide: right-aligned", where.X == 16 - width && where.Y == 3);
	// Both bits: centred wins.
	Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &farRight, 0x0F0F, 0, 0x300, false);
	Check("Simple_Text_Print_Wide: centre before right", where.X == 16 - width / 2);

	// Background (0x400): the text's box, one pixel larger all round,
	// filled with colour 0 first.
	Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0x400, false);
	Check("Simple_Text_Print_Wide: background fill", canvas.Fills == 1 && canvas.LastFillColor == 0
		&& canvas.LastFill.X == 3 && canvas.LastFill.Y == 2 && canvas.LastFill.Width == width + 2
		&& canvas.LastFill.Height == font.LineHeight + 2);
	// 0x8000 dims the same box instead (Surface slot 7): black at 60.
	Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0x8400, false);
	Check("Simple_Text_Print_Wide: 0x8000 goes before 0x400", canvas.Fills == 1 && canvas.Dims == 1);
	Check("Simple_Text_Print_Wide: the dimmed box", canvas.LastDim.X == 3 && canvas.LastDim.Y == 2
		&& canvas.LastDim.Width == width + 2 && canvas.LastDim.Height == font.LineHeight + 2
		&& canvas.LastDimColor.R == 0 && canvas.LastDimColor.G == 0 && canvas.LastDimColor.B == 0
		&& canvas.LastDimOpacity == 0x3C);

	// Fancy: the scheme's hue / saturation / value 0, 0, 255 is white,
	// packed through the pixel format (5-6-5 here: 0xFFFF).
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
	canvas.Clear();
	Point2D fancy{-1, -1};
	Point2D * const fancyAnswer
		= Fancy_Text_Print_Wide(&fancy, u"%c%s", &canvas, &rect, &position, scheme, nullptr, 0, u'A', u"B");
	Check("Fancy_Text_Print_Wide: answers the result", fancyAnswer == &fancy && fancy.X == 4 && fancy.Y == 3);
	Check("Fancy_Text_Print_Wide: formatted and drawn in the scheme's colour",
		canvas.At(4, 3) == 0xFFFF && canvas.At(10, 3) == 0xFFFF && canvas.Count() == 18);
	// A number.
	symbols[u'7'] = 2;
	font.InternalPTR->SymbolTable[u'7'] = 2; // the font's own table
	canvas.Clear();
	Fancy_Text_Print_Wide(&fancy, u"%d", &canvas, &rect, &position, scheme, nullptr, 0, 77);
	Check("Fancy_Text_Print_Wide: a number", canvas.Count() == 16);
	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNullText: no format, nothing is drawn; the position
		// is still answered (the executable's print loop reads the null).
		canvas.Clear();
		fancy = Point2D{-1, -1};
		Fancy_Text_Print_Wide(&fancy, nullptr, &canvas, &rect, &position, scheme, nullptr, 0);
		Check("Fancy_Text_Print_Wide: no format", canvas.Count() == 0 && fancy.X == 4 && fancy.Y == 3);
	}

	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNoFont: without a font nothing is drawn (the
		// executable measures through the null font: a fault).
		BitFont::Instance = nullptr;
		where = Point2D{-1, -1};
		canvas.Clear();
		Simple_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0, false);
		Check("Simple_Text_Print_Wide: no font", where.X == 4 && where.Y == 3 && canvas.Count() == 0);
	}

	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	BitFont::Instance = savedFont;
}

void Test_Wprintf()
{
	WideChar out[32];
	auto const format = [&out](WideChar const * text, ...) {
		std::va_list args;
		va_start(args, text);
		int const n = Platform_Vswprintf(out, 32, text, args);
		va_end(args);
		return n;
	};
	auto const is = [&out](char const * expected) {
		std::size_t i = 0;
		for (; expected[i] != '\0'; ++i) {
			if (out[i] != static_cast<WideChar>(expected[i])) {
				return false;
			}
		}
		return out[i] == 0;
	};
	Check("wprintf: text and %%", format(u"a%%b") == 3 && is("a%b"));
	Check("wprintf: %d and %5d", format(u"%d|%5d|%-3d|", -7, 42, 5) == 13 && is("-7|   42|5  |"));
	Check("wprintf: %s is wide, %hs narrow", format(u"%s/%hs/%S", u"wide", "thin", "cap") == 13 && is("wide/thin/cap"));
	Check("wprintf: %c", format(u"%c%hc", u'x', 'y') == 2 && is("xy"));
	Check("wprintf: %x and %04X", format(u"%x %04X", 255, 0xAB) == 7 && is("ff 00AB"));
	Check("wprintf: precision cuts a string", format(u"%.2s", u"abcdef") == 2 && is("ab"));
	WideChar small[4];
	auto const cut = [&small](WideChar const * text, ...) {
		std::va_list args;
		va_start(args, text);
		int const n = Platform_Vswprintf(small, 4, text, args);
		va_end(args);
		return n;
	};
	Check("wprintf: bounded", cut(u"abcdefg") == 3 && small[3] == 0 && small[2] == u'c');
}

} // namespace

int main()
{
	Test_Counter();
	Test_HashString();
	Test_CancelBand();
	Test_CopyProtection();
	Test_ClipBounds();
	Test_Lock();
	Test_Blit();
	Test_PrintFaded();
	Test_BitText();
	Test_TextPrint();
	Test_Wprintf();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
