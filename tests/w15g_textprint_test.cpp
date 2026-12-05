// The two text prints of wave 15g: Fancy_Text_Print_Wide with packed
// colours (0x4A60E0: formats, then prints in `fore` as given) and the
// scheme print (0x4A66D0: prints in `color`, or in the colour of scheme
// `scheme` when that is not -1). Expected values by hand: the made-up font
// of the wave 10l test (glyph 'A' 5 wide with 10 pixels set, 'B' 3 wide
// with 8, one pixel between glyphs); the pixel format 5-6-5, so the scheme
// colour hue 0, saturation 255, value 255 (pure red) packs as 0xF800.
// VERIFIES 0x4A60E0
// VERIFIES 0x4A66D0
// VERIFIES 0x4A65C0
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
		LastFill = rect;
		LastFillColor = color;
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
	RectangleStruct LastFill{0, 0, 0, 0};
	unsigned LastFillColor = 99;
};

std::vector<unsigned short> symbols(0x10000, 0);
// Glyph 1 'A': #.#.# / .#.#. / #####; glyph 2 'B': ### / #.# / ###.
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
	symbols[u'7'] = 2;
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

	// 0x4A60E0: formatted, drawn in the colour as given; the back colour
	// is not used.
	Point2D where{-1, -1};
	Point2D * answer = Fancy_Text_Print_Wide(&where, u"%c%s", &canvas, &rect, &position, 0x0F0F, 0x5555, 0, u'A', u"B");
	Check("fancy: the answer", answer == &where && where.X == 4 && where.Y == 3);
	Check("fancy: formatted and drawn in the colour", canvas.At(4, 3) == 0x0F0F && canvas.Count() == 18);
	canvas.Clear();
	Fancy_Text_Print_Wide(&where, u"%d", &canvas, &rect, &position, 0x0F0F, 0, 0, 77);
	Check("fancy: a number", canvas.Count() == 16);
	// The style goes through: centred, and the box filled with colour 0.
	canvas.Clear();
	Fancy_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0x5555, 0x500);
	Check("fancy: the style", where.X == 4 - width / 2 && where.Y == 3 && canvas.Fills == 1 && canvas.LastFillColor == 0
		&& canvas.LastFill.X == 4 - width / 2 - 1 && canvas.LastFill.Width == width + 2);
	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNullText: no format, nothing drawn, the place still
		// answered (the executable's print loop reads the null text).
		canvas.Clear();
		where = Point2D{-1, -1};
		Fancy_Text_Print_Wide(&where, nullptr, &canvas, &rect, &position, 0x0F0F, 0, 0);
		Check("fancy: no format", canvas.Count() == 0 && where.X == 4 && where.Y == 3);
	}

	// 0x4A66D0: scheme -1, the colour as given.
	canvas.Clear();
	where = Point2D{-1, -1};
	answer = Scheme_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0, -1, true);
	Check("scheme: the answer", answer == &where && where.X == 4 && where.Y == 3);
	Check("scheme: none, the colour", canvas.At(4, 3) == 0x0F0F && canvas.Count() == 18);

	// A scheme: its +0x308 colour as HSV, packed through the pixel format.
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
	ColorScheme * lent[3] = {white, white, red};
	DynamicVectorClass<ColorScheme *> & schemes = ColorScheme::Array;
	ColorScheme ** const savedItems = schemes.Items;
	int const savedCount = schemes.Count;
	int const savedCapacity = schemes.Capacity;
	schemes.Items = lent;
	schemes.Count = 3;
	schemes.Capacity = 3;
	canvas.Clear();
	Scheme_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0, 2, false);
	Check("scheme: 2, red", canvas.At(4, 3) == 0xF800 && canvas.Count() == 18 && where.X == 4);
	canvas.Clear();
	Scheme_Text_Print_Wide(&where, u"AB", &canvas, &rect, &position, 0x0F0F, 0, 0, 0, false);
	Check("scheme: 0, white", canvas.At(4, 3) == 0xFFFF);
	// The style goes through: right-aligned.
	Point2D const farRight{15, 1};
	canvas.Clear();
	Scheme_Text_Print_Wide(&where, u"AB", &canvas, &rect, &farRight, 0x0F0F, 0, 0x200, -1, true);
	Check("scheme: the style", where.X == 16 - width && where.Y == 3);
	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNullText: no text, nothing drawn.
		canvas.Clear();
		Scheme_Text_Print_Wide(&where, nullptr, &canvas, &rect, &position, 0x0F0F, 0, 0, 2, true);
		Check("scheme: no text", canvas.Count() == 0 && where.X == 4 && where.Y == 3);
	}
	schemes.Items = savedItems;
	schemes.Count = savedCount;
	schemes.Capacity = savedCapacity;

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
	std::printf("ok\n");
	return 0;
}
