// VERIFIES 0x433CF0 (BitFont::GetTextDimension) and VERIFIES 0x433C70
// (BitFont::SetColor). Expected sizes come from a Python model of the
// pseudocode run over a made-up font: glyph widths a=5, b=6, c=7, space=3,
// W=12, line height 10, tab stops every 8 pixels, 1 pixel between glyphs.
#include "bitfont/bitfont.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

// Symbol table over the whole 16-bit range, as the game's is; glyph data
// is one byte of width each (the function reads nothing else).
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[8] = {};
unsigned char fallback[1] = {4};

void Make_Font(BitFont & font)
{
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	// glyph numbers are 1-based
	symbols[u'a'] = 1; bitmaps[0] = 5;
	symbols[u'b'] = 2; bitmaps[1] = 6;
	symbols[u'c'] = 3; bitmaps[2] = 7;
	symbols[u' '] = 4; bitmaps[3] = 3;
	symbols[u'W'] = 5; bitmaps[4] = 12;

	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

void Check(char const * what, BitFont const & font, char16_t const * text, int maxWidth, int wantWidth, int wantHeight)
{
	int width = -1;
	int height = -1;
	bool const ok = font.GetTextDimension(text, &width, &height, maxWidth);
	if (!ok || width != wantWidth || height != wantHeight) {
		std::printf("FAIL %s: got %s %dx%d want %dx%d\n", what, ok ? "true" : "false", width, height, wantWidth, wantHeight);
		++failures;
	}
}

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	BitFont font;
	Make_Font(font);

	Check("three glyphs", font, u"abc", 0, 21, 10);
	Check("empty text", font, u"", 0, 0, 10);
	Check("tab to the next stop", font, u"a\tb", 0, 15, 10);
	Check("line feed", font, u"a\nb", 0, 7, 20);
	Check("carriage return and line feed count once", font, u"a\r\nb", 0, 7, 20);
	Check("two line feeds", font, u"a\n\nb", 0, 7, 30);
	Check("unknown glyph without fallback takes no room", font, u"x", 0, 0, 10);
	Check("wrap at the space", font, u"ab cab", 15, 14, 30);
	Check("wrap without a space breaks before the glyph", font, u"abc", 15, 13, 20);
	Check("a lone glyph wider than the limit still adds a line", font, u"W", 5, 13, 20);
	Check("wrap words", font, u"aa bb", 14, 14, 20);
	Check("wrap words, second line fits", font, u"aa bbb", 20, 14, 30);

	W15aFont::Glyph(font, fallback, sizeof fallback);
	Check("unknown glyph uses the fallback", font, u"x", 0, 5, 10);
	W15aFont::Glyph(font, nullptr, 0);

	int width = 7;
	int height = 9;
	Check("null text fails", !font.GetTextDimension(nullptr, &width, &height, 0) && width == 0 && height == 0);
	BitFont noFont;
	width = 7;
	height = 9;
	Check("no font data fails", !noFont.GetTextDimension(u"a", &width, &height, 0) && width == 0 && height == 0);
	Check("null out-parameters are allowed", font.GetTextDimension(u"a", nullptr, nullptr, 0));

	font.Color = 3;
	Check("set colour returns the old one", font.SetColor(9) == 3 && font.Color == 9);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
