// VERIFIES 0x434CD0
// VERIFIES 0x4355B0
// VERIFIES 0x6D1800
// BitText::DrawText (wave 13b): wrapping, placing, line breaks, the height
// and character limits and the fade, drawn by the real BitFont on a
// 16-bit canvas; the three-byte colour constructor; DisplayClass's
// tooltip lookup. Expected values by hand from the disassembly. The font
// is a made-up one, one row high: 'A' 3 wide (###), 'B' 2 wide (##), ' '
// 1 wide and blank, '?' 1 wide (#); one pixel between glyphs, lines 2
// apart, tab stops every 4. Advances: A 4, B 3, ' ' 2, '?' 2.
#include "bitfont/bitfont.h"
#include "color/colorstruct.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/pending.h"
#include "game/initialvalues.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/shapebuttonclass.h"
#include "w15a_ownedfont.h"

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

// A 32 x 12 surface of 16-bit pixels.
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
	bool Blank(int y) const { return Row(y).empty(); }
	Word Pixels[W * H];
	int Locks = 0;
	int Unlocks = 0;
};

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4 * 2] = {
	3, 0xE0, // 1 'A'
	2, 0xC0, // 2 'B'
	1, 0x00, // 3 ' '
	1, 0x80, // 4 '?'
};
BitFont::InternalData data{};

void Make_Font(BitFont & font)
{
	data.SymbolDataSize = 2;
	data.FontHeight = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	symbols[u' '] = 3;
	symbols[u'?'] = 4;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 2;
	font.TabWidth = 4;
	font.CharSpacing = 1;
	font.Color = 0x0841;
}

// DrawText with the canvas cleared first.
bool Draw(Canvas & canvas, BitFont & font, WideChar const * text, int x, int y, int width, int height, char flags,
	int maxChars, int fade)
{
	canvas.Clear();
	return BitText::Instance.DrawText(&font, &canvas, text, x, y, width, height, flags, maxChars, fade);
}

void Test_DrawText()
{
	Canvas canvas;
	BitFont font;
	Make_Font(font);

	canvas.Clear();
	Check("no font", !BitText::Instance.DrawText(nullptr, &canvas, u"A", 0, 0, 0, 0, 0, 0, 0) && canvas.Locks == 0);
	Check("no text", !BitText::Instance.DrawText(&font, &canvas, nullptr, 0, 0, 0, 0, 0, 0, 0) && canvas.Locks == 0);

	// One line: A at 1, B at 5, in the font's colour; locked and unlocked
	// once, the line start noted.
	Check("one line", Draw(canvas, font, u"AB", 1, 0, 0, 0, 0, 0, 0) && canvas.Row(0) == ".###.##"
		&& canvas.At(1, 0) == 0x0841 && canvas.At(5, 0) == 0x0841);
	Check("one line: locked once", canvas.Locks == 1 && canvas.Unlocks == 1 && font.field_20 == 1
		&& font.pGraphBuffer == nullptr);
	Check("empty text", Draw(canvas, font, u"", 1, 0, 0, 0, 0, 0, 0) && canvas.Blank(0) && canvas.Unlocks == 1);

	// The line measures 7 (with the spacing after B): in a box 11 wide,
	// bit 0 centres it (2 in), bit 1 puts it on the right (4 in), bit 0
	// wins; a box as wide as the line starts it at x.
	Draw(canvas, font, u"AB", 1, 0, 11, 0, 1, 0, 0);
	Check("centred", canvas.Row(0) == "...###.##");
	Draw(canvas, font, u"AB", 1, 0, 11, 0, 2, 0, 0);
	Check("on the right", canvas.Row(0) == ".....###.##");
	Draw(canvas, font, u"AB", 1, 0, 11, 0, 3, 0, 0);
	Check("bit 0 wins", canvas.Row(0) == "...###.##");
	Draw(canvas, font, u"AB", 1, 0, 7, 0, 1, 0, 0);
	Check("as wide as the box", canvas.Row(0) == ".###.##" && canvas.Blank(2));

	// Line breaks: LF, CR LF as one, CR CR as one too (quirk), LF LF as two;
	// a break first leaves the first line empty.
	Draw(canvas, font, u"A\nB", 0, 0, 0, 0, 0, 0, 0);
	Check("LF", canvas.Row(0) == "###" && canvas.Row(2) == "##");
	Draw(canvas, font, u"A\r\nB", 0, 0, 0, 0, 0, 0, 0);
	Check("CR LF", canvas.Row(0) == "###" && canvas.Row(2) == "##" && canvas.Blank(4));
	Draw(canvas, font, u"A\r\rB", 0, 0, 0, 0, 0, 0, 0);
	Check("CR CR", canvas.Row(0) == "###" && canvas.Row(2) == "##" && canvas.Blank(4));
	Draw(canvas, font, u"A\n\nB", 0, 0, 0, 0, 0, 0, 0);
	Check("LF LF", canvas.Row(0) == "###" && canvas.Blank(2) && canvas.Row(4) == "##");
	Draw(canvas, font, u"\nA", 0, 0, 0, 0, 0, 0, 0);
	Check("a break first", canvas.Blank(0) && canvas.Row(2) == "###");

	// The height: the call ends when the finished lines reach it.
	Check("height 4", Draw(canvas, font, u"A\nB\nA", 0, 0, 0, 4, 0, 0, 0) && canvas.Row(0) == "###"
		&& canvas.Row(2) == "##" && canvas.Blank(4) && canvas.Unlocks == 1);
	Draw(canvas, font, u"A\nB\nA", 0, 0, 0, 3, 0, 0, 0);
	Check("height 3", canvas.Row(2) == "##" && canvas.Blank(4));
	Draw(canvas, font, u"A\nB\nA", 0, 0, 0, 2, 0, 0, 0);
	Check("height 2", canvas.Row(0) == "###" && canvas.Blank(2) && canvas.Unlocks == 1);

	// Wrapping at the space: "AB" (7) fits 9, the space makes 9, the
	// second A 13: the line ends before the space, which is dropped.
	Draw(canvas, font, u"AB AB", 0, 0, 9, 0, 0, 0, 0);
	Check("wrapped at the space", canvas.Row(0) == "###.##" && canvas.Row(2) == "###.##" && canvas.Blank(4));
	Draw(canvas, font, u"AB AB", 0, 0, 9, 0, 2, 0, 0);
	Check("wrapped, on the right", canvas.Row(0) == "..###.##" && canvas.Row(2) == "..###.##");

	// Without a space the third A does not fit (12): quirk kept, the
	// second A goes to the next line with it, its width not counted.
	Draw(canvas, font, u"AAA", 0, 0, 9, 0, 0, 0, 0);
	Check("wrapped without a space", canvas.Row(0) == "###" && canvas.Row(2) == "###.###" && canvas.Blank(4));
	// A first character wider than the box: an empty line, then it.
	Draw(canvas, font, u"A", 0, 0, 2, 0, 0, 0, 0);
	Check("too wide", canvas.Blank(0) && canvas.Row(2) == "###");
	// Quirk kept: the space of the first line is still the last space
	// when the second ("AAA") overflows: nothing is drawn, the text after
	// that space is measured again, and the line start has moved past
	// the second line's first two A's, which are never drawn.
	Draw(canvas, font, u"A B\nAAA", 0, 0, 9, 0, 0, 0, 0);
	Check("an old space", canvas.Row(0) == "###...##" && canvas.Blank(2) && canvas.Blank(4) && canvas.Blank(6)
		&& canvas.Row(8) == "###" && canvas.Blank(10));

	// A tab: to the next stop 4 apart (8 after A), counted from x by Blit.
	Draw(canvas, font, u"A\tB", 0, 0, 0, 0, 0, 0, 0);
	Check("tab", canvas.Row(0) == "###.....##");

	// A character the font lacks is measured as '?' (2), and Blit draws
	// nothing for it (no default glyph): "AQ" on the right of 10 starts
	// at 4; without '?' it takes no room and starts at 6.
	Draw(canvas, font, u"AQ", 0, 0, 10, 0, 2, 0, 0);
	Check("measured as '?'", canvas.Row(0) == "....###");
	font.InternalPTR->SymbolTable[u'?'] = 0; // the font's own table
	Draw(canvas, font, u"AQ", 0, 0, 10, 0, 2, 0, 0);
	Check("no '?' either", canvas.Row(0) == "......###");
	font.InternalPTR->SymbolTable[u'?'] = 4;

	// The character limit: the third character reaches 3 and is not drawn.
	Check("maxChars", Draw(canvas, font, u"ABAB", 0, 0, 0, 0, 0, 3, 0) && canvas.Row(0) == "###.##"
		&& canvas.Unlocks == 1);

	// The fade, at 5:6:5: the colour 0x0841 is (8, 8, 8) taken apart.
	// "ABAB" with a limit of 5 and a fade of 2: the first two plain, the
	// third 127/256 toward white (130: 0x8410), the fourth 254/256 (253:
	// 0xFFFF).
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Draw(canvas, font, u"ABAB", 0, 0, 0, 0, 0, 5, 2);
	Check("fade", canvas.Row(0) == "###.##.###.##" && canvas.At(0, 0) == 0x0841 && canvas.At(4, 0) == 0x0841
		&& canvas.At(7, 0) == 0x8410 && canvas.At(11, 0) == 0xFFFF && font.Color == 0x0841);
	// The count runs across lines: B, second, is the last before a limit
	// of 3, 255/256 toward white with a fade of 1 (254: 0xFFFF).
	Draw(canvas, font, u"A\nB", 0, 0, 0, 0, 0, 3, 1);
	Check("fade across lines", canvas.At(0, 0) == 0x0841 && canvas.At(0, 2) == 0xFFFF);
	// Without a limit there is no fade.
	Draw(canvas, font, u"AB", 0, 0, 0, 0, 0, 0, 5);
	Check("no limit, no fade", canvas.At(0, 0) == 0x0841 && canvas.At(4, 0) == 0x0841);
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
}

void Test_MakeColor()
{
	ColorStruct color{9, 9, 9};
	Check("MakeColor", Drawing::MakeColor(&color, 1, 2, 3) == &color && color == ColorStruct{1, 2, 3});
}

void Test_GetToolTip()
{
	// The sidebar layer's answer (0x6AC210, real since wave 14a): gadget
	// 201 is the scroll-down button, enabled, whose tip is the string
	// table's "Tip:ScrollDown"; nobody knows gadget 202.
	static CSFLabel label{};
	std::strcpy(label.Name, "Tip:ScrollDown");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	static WideChar hello[] = u"hi";
	static WideChar * values[1] = {hello};
	static char * extras[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::LabelCount = 1;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	InitialValues::g_b0b328.Disabled = false;
	Check("GetToolTip: the sidebar's answer", DisplayClass::Instance.GetToolTip(201) == hello);
	Check("GetToolTip: an id nobody knows", DisplayClass::Instance.GetToolTip(202) == nullptr);
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
}

} // namespace

int main()
{
	Test_DrawText();
	Test_MakeColor();
	Test_GetToolTip();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
