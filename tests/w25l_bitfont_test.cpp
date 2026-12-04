// The small BitFont and BitText functions no caller reaches (wave 25b,
// lower range): the setters, the space wideners, the defaults, the one-glyph
// print, the bold and shadowed prints and the game font's makers. Drawn by
// the real BitFont on a 16-bit canvas with the made-up font of
// tests/w13l_bittext_test.cpp: one row high, 'A' 3 wide (###), ' ' 1 wide
// and blank; advances are width plus CharSpacing. Expected values by hand
// from the disassembly. 0x435340 (the shadowed DrawText) is no function of
// the ledger and is tested without a VERIFIES line.
// VERIFIES 0x433C80
// VERIFIES 0x433CE0
// VERIFIES 0x434100
// VERIFIES 0x434790
// VERIFIES 0x4347B0
// VERIFIES 0x4347E0
// VERIFIES 0x4349F0
// VERIFIES 0x434B40
// VERIFIES 0x434BF0
// VERIFIES 0x4353F0
// VERIFIES 0x4354D0
// VERIFIES 0x435500
// VERIFIES 0x435530
#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "w15a_ownedfont.h"

#include <cstdio>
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

// A 32 x 12 surface of 16-bit pixels that counts its locks.
class Canvas : public Surface
{
public:
	static constexpr int W = 32;
	static constexpr int H = 12;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (Word & pixel : Pixels) {
			pixel = 0;
		}
		Locks = 0;
		Unlocks = 0;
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
	int GetBytesPerPixel() const override { return 2; }
	Word At(int x, int y) const { return Pixels[y * W + x]; }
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
	int Locks = 0;
	int Unlocks = 0;
};

std::vector<unsigned short> symbols(0x10000, 0);

// The font: 'A' glyph 1, ' ' glyph 2, and (with `wide`) U+3000 glyph 3.
void Make_Font(BitFont & font, bool space, bool wide)
{
	unsigned char bitmaps[3 * 2] = {
		3, 0xE0, // 1 'A'
		1, 0x00, // 2 ' '
		7, 0x00, // 3 U+3000
	};
	BitFont::InternalData data{};
	data.FontWidth = 0x109; // its low byte is 9
	data.SymbolDataSize = 2;
	data.FontHeight = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	for (unsigned short & symbol : symbols) {
		symbol = 0;
	}
	symbols[u'A'] = 1;
	if (space) {
		symbols[u' '] = 2;
	}
	if (wide) {
		symbols[0x3000] = 3;
	}
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 2;
	font.TabWidth = 4;
	font.CharSpacing = 1;
	font.Color = 0x0841;
	font.Bool_40 = false;
}

void TestSetters()
{
	BitFont font;
	font.Color = 0x1234;
	font.DefaultColor2 = 0x0001;
	Check("SetDefaultColor2: answers Color", font.SetDefaultColor2(0x0055) == 0x1234 && font.DefaultColor2 == 0x0055
		&& font.Color == 0x1234);
	font.Bool_40 = true;
	Check("SetBool40: the old flag", font.SetBool40(false) && !font.Bool_40);
	Check("SetBool40: back", !font.SetBool40(true) && font.Bool_40);
	font.TabWidth = 7;
	Check("SetTabWidth: the old width", font.SetTabWidth(12) == 7 && font.TabWidth == 12);

	unsigned char glyph = 0;
	font.DefaultGlyph = &glyph;
	Word color = 0x00FF;
	Check("ToggleColor: 0x5555 flipped, DefaultGlyph", font.ToggleColor(&color) == &glyph && color == 0x55AA);
	Check("ToggleColor: no word", font.ToggleColor(nullptr) == &glyph);
	font.DefaultGlyph = nullptr;
}

void TestSpaces()
{
	BitFont font;
	font.LineHeight = 5;
	font.WidenSpace();
	font.SetWideSpace();
	Check("no data: nothing changes", font.LineHeight == 5);

	Make_Font(font, true, true);
	font.WidenSpace();
	Check("WidenSpace: a line and a space pixel more", font.LineHeight == 3
		&& font.InternalPTR->Bitmaps[2] == 2 && font.InternalPTR->Bitmaps[0] == 3 && font.InternalPTR->Bitmaps[4] == 7);
	font.SetWideSpace();
	Check("SetWideSpace: twice the space", font.LineHeight == 4 && font.InternalPTR->Bitmaps[4] == 4
		&& font.InternalPTR->Bitmaps[2] == 2);

	Make_Font(font, false, true);
	font.SetWideSpace();
	Check("SetWideSpace: without a space, FontWidth's low byte", font.LineHeight == 3
		&& font.InternalPTR->Bitmaps[4] == 9);

	Make_Font(font, true, false);
	font.SetWideSpace();
	Check("SetWideSpace: no wide glyph, the line alone", font.LineHeight == 3 && font.InternalPTR->Bitmaps[2] == 1);

	if constexpr (Fixes::Enabled) {
		Make_Font(font, false, false);
		font.WidenSpace();
		Check("FIX WidenSpace without a space glyph", font.LineHeight == 3 && font.InternalPTR->Bitmaps[0] == 3);
	}
}

void TestDefaults()
{
	BitFont font;
	unsigned char glyph = 0;
	short pixels = 0;
	font.DefaultGlyph = &glyph;
	font.pGraphBuffer = &pixels;
	font.PitchDiv2 = 33;
	font.field_20 = 4;
	font.Color = 1;
	font.DefaultColor2 = 2;
	font.TabWidth = 3;
	font.GlyphRowBytes = 9;
	font.LineHeight = 9;
	font.CharSpacing = 9;
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	font.SetDefaults();
	Check("SetDefaults", font.InternalPTR == nullptr && font.DefaultGlyph == nullptr && font.pGraphBuffer == nullptr
		&& font.field_20 == 0 && font.Color == 0x7FFF && font.DefaultColor2 == 0x3555 && font.TabWidth == 0x40
		&& font.Bool_40 && font.field_41 && font.GlyphRowBytes == 1 && font.LineHeight == 1 && font.CharSpacing == 1
		&& font.Bounds.Left == 0 && font.Bounds.Top == 0 && font.Bounds.Right == 0 && font.Bounds.Bottom == 0);
	Check("SetDefaults: the pitch kept", font.PitchDiv2 == 33);
}

void TestPrints()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font, true, false);

	Check("PrintChar: no font, x", BitText::Instance.PrintChar(nullptr, &canvas, u'A', 3, 0) == 3 && canvas.Locks == 0);
	int end = BitText::Instance.PrintChar(&font, &canvas, u'A', 1, 0);
	Check("PrintChar: A at 1, the pen at 5", end == 5 && canvas.Row(0) == ".###" && canvas.At(1, 0) == 0x0841
		&& canvas.Locks == 1 && canvas.Unlocks == 1 && font.field_20 == 1);

	canvas.Clear();
	Check("PrintBold: no font, 0", BitText::Instance.PrintBold(nullptr, &canvas, u"A", 3, 0, 0) == 0);
	end = BitText::Instance.PrintBold(&font, &canvas, u"AA", 1, 0, 0);
	Check("PrintBold: plain without Bool_40", end == 9 && canvas.Row(0) == ".###.###" && canvas.Locks == 1
		&& font.CharSpacing == 1);
	canvas.Clear();
	font.Bool_40 = true;
	font.CharSpacing = 3;
	end = BitText::Instance.PrintBold(&font, &canvas, u"AA", 1, 0, 0);
	Check("PrintBold: twice, a pixel apart, spaced 2", end == 12 && canvas.Row(0) == ".####.####" && canvas.Locks == 2
		&& canvas.Unlocks == 2 && font.field_20 == 2 && font.CharSpacing == 1);

	canvas.Clear();
	font.Bool_40 = false;
	Check("DrawTextBold: no font", !BitText::Instance.DrawTextBold(nullptr, &canvas, u"A", 0, 0, 0, 0, 0, 0, 0));
	Check("DrawTextBold: plain", BitText::Instance.DrawTextBold(&font, &canvas, u"AA", 1, 0, 0, 0, 0, 0, 0)
		&& canvas.Row(0) == ".###.###" && canvas.Locks == 1);
	canvas.Clear();
	font.Bool_40 = true;
	font.CharSpacing = 1;
	Check("DrawTextBold: bold", BitText::Instance.DrawTextBold(&font, &canvas, u"AA", 1, 0, 0, 0, 0, 0, 0)
		&& canvas.Row(0) == ".####.####" && canvas.Locks == 2 && font.CharSpacing == 1);
	font.Bool_40 = false;

	canvas.Clear();
	font.DefaultColor2 = 0x0002;
	Check("DrawTextShadowed: no font", !BitText::Instance.DrawTextShadowed(nullptr, &canvas, u"A", 0, 0, 0, 0, 0, 0, 0));
	Check("DrawTextShadowed", BitText::Instance.DrawTextShadowed(&font, &canvas, u"A", 1, 0, 0, 0, 0, 0, 0)
		&& canvas.Row(0) == ".###" && canvas.Row(1) == "..###" && canvas.At(1, 0) == 0x0841 && canvas.At(3, 0) == 0x0841
		&& canvas.At(4, 1) == 0x0002 && canvas.At(2, 1) == 0x0002 && font.Color == 0x0841 && canvas.Locks == 2);
}

void TestFonts()
{
	BitFont * const before = BitFont::Instance;
	BitText::MakeFont();
	BitFont * const font = BitFont::Instance;
	Check("MakeFont: no GAME.FNT here, the defaults", font != nullptr && font != before && font->InternalPTR == nullptr
		&& font->Color == 0x7FFF && font->TabWidth == 0x40 && font->LineHeight == 1);
	BitText::FreeFont();
	Check("FreeFont: nulled", BitFont::Instance == nullptr);
	BitText::FreeFont();
	Check("FreeFont: none", BitFont::Instance == nullptr);

	BitFont * const other = new BitFont;
	BitFont * const held = new BitFont;
	BitFont::Instance = held;
	BitText::FreeFont(other);
	Check("FreeFont(font): another font, Instance kept", BitFont::Instance == held);
	BitText::FreeFont(held);
	Check("FreeFont(font): the held one, nulled", BitFont::Instance == nullptr);
	BitText::FreeFont(nullptr);
	Check("FreeFont(null)", BitFont::Instance == nullptr);
	BitFont::Instance = before;
}

} // namespace

int main()
{
	TestSetters();
	TestSpaces();
	TestDefaults();
	TestPrints();
	TestFonts();
	if (failures == 0) {
		std::printf("w25l_bitfont: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
