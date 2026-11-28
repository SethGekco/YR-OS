// Fancy_Text_Print_Wide's colour without its formatting (wave 18, lower
// range): Simple_Text_Print_Wide_Scheme.
//
// Expected values by hand, on the made-up font of w15g_textprint_test
// (glyph 'A' 5 wide with 10 pixels set, 'B' 3 wide with 8, one pixel
// between glyphs) and the 5-6-5 pixel format: hue 0, saturation 255,
// value 255 (pure red) packs as 0xF800, saturation 0 (white) as 0xFFFF.
// VERIFIES 0x4A6010
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "w15a_ownedfont.h"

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

using Word = unsigned short;

// A 20 x 10 surface of 16-bit pixels that counts its fills.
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
		Fills = 0;
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		++Fills;
		LastFillColor = color;
		static_cast<void>(rect);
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
	int Fills = 0;
	unsigned LastFillColor = 99;
};

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[3 * 4] = {
	5, 0xA8, 0x50, 0xF8,
	3, 0xE0, 0xA0, 0xE0,
	0, 0x80, 0x80, 0x80,
};
BitFont::InternalData data{};

void Make_Font(BitFont & font)
{
	data.SymbolDataSize = 4;
	data.FontHeight = 3;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

void Test()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	int const width = font.GetTextWidth(u"AB", 0);
	RectangleStruct const rect{1, 2, 18, 7};
	Point2D const position{3, 1};

	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	// Raw storage: ColorScheme's constructors register the object.
	alignas(ColorScheme) static unsigned char redStorage[sizeof(ColorScheme)];
	alignas(ColorScheme) static unsigned char whiteStorage[sizeof(ColorScheme)];
	ColorScheme * const red = reinterpret_cast<ColorScheme *>(redStorage);
	ColorScheme * const white = reinterpret_cast<ColorScheme *>(whiteStorage);
	red->BaseColor = ColorStruct{0, 255, 255};
	white->BaseColor = ColorStruct{0, 0, 255};

	// Red: "AB" as given (no formatting: a '%' would print as it is).
	Point2D where{-1, -1};
	Point2D * const answer = Simple_Text_Print_Wide_Scheme(&where, u"AB", &canvas, &rect, &position, red, white, 0, false);
	Check("scheme: the answer", answer == &where && where.X == 4 && where.Y == 3);
	Check("scheme: drawn in red", canvas.At(4, 3) == 0xF800 && canvas.Count() == 18);
	// White, and the style goes through: centred, the box filled with 0.
	canvas.Clear();
	Simple_Text_Print_Wide_Scheme(&where, u"AB", &canvas, &rect, &position, white, red, 0x500, true);
	// The text starts at 4 - 5 = -1, left of the rectangle: clipped there.
	bool allWhite = canvas.Count() > 0;
	for (Word pixel : canvas.Pixels) {
		allWhite = allWhite && (pixel == 0 || pixel == 0xFFFF);
	}
	Check("scheme: white, centred and filled", where.X == 4 - width / 2 && where.Y == 3 && canvas.Fills == 1
		&& canvas.LastFillColor == 0 && allWhite && canvas.At(0, 3) == 0);
	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNullText: no text, nothing drawn, the place still
		// answered (the executable's print loop reads the null text).
		canvas.Clear();
		where = Point2D{-1, -1};
		Simple_Text_Print_Wide_Scheme(&where, nullptr, &canvas, &rect, &position, red, nullptr, 0, false);
		Check("scheme: no text", canvas.Count() == 0 && where.X == 4 && where.Y == 3);
	}

	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	BitFont::Instance = savedFont;
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_textscheme: all passed\n");
	return 0;
}
