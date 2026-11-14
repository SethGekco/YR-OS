// VERIFIES 0x433990
// VERIFIES 0x433C00
// VERIFIES 0x433C30
// VERIFIES 0x433EF0
// VERIFIES 0x4340A0
// VERIFIES 0x433880
// BitFont's loading and spaced measures (wave 14b, lower range). Expected
// values by hand from the disassembly: font files of both kinds are
// written to disk and read back (the data's fields, the symbol table,
// the glyphs, the count of mapped characters); every short or unknown
// file gives null. The spaced measures are compared with GetTextWidth and
// GetTextDimension (converted) asked with the spacing the original sets.
#include "bitfont/bitfont.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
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

std::vector<unsigned char> bytes;

void Word(int value)
{
	unsigned char raw[4];
	std::memcpy(raw, &value, 4);
	bytes.insert(bytes.end(), raw, raw + 4);
}

void Write(char const * name, std::size_t cut = 0)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		Check("wrote a font file", false);
		return;
	}
	std::size_t const size = bytes.size() - cut;
	std::fwrite(bytes.data(), 1, size, file);
	std::fclose(file);
}

char const OldName[] = "w14l_font_old.fnt";
char const NewName[] = "w14l_font_new.fnt";
char const ShortName[] = "w14l_font_short.fnt";

// "fonT": header, 0x10000 table words ('A' 1, 'B' 2), two glyphs of 7.
void MakeOld()
{
	bytes.clear();
	Word(0x546E6F66);
	Word(9); // FontWidth
	Word(2); // Stride
	Word(3); // FontHeight
	Word(4); // Lines
	Word(2); // Count
	Word(7); // SymbolDataSize
	std::size_t const table = bytes.size();
	bytes.resize(table + 0x20000, 0);
	bytes[table + 'A' * 2] = 1;
	bytes[table + 'B' * 2] = 2;
	for (int i = 0; i < 14; ++i) {
		bytes.push_back(static_cast<unsigned char>(0x30 + i));
	}
}

// "FoNt": header of 9 words, ranges at 0x40, glyphs at 0x80.
void MakeNew(std::vector<int> const & ranges, int glyphBytes)
{
	bytes.clear();
	Word(0x744E6F46);
	Word(8);  // FontWidth
	Word(1);  // Stride
	Word(3);  // FontHeight
	Word(5);  // Lines
	Word(static_cast<int>(ranges.size() / 3));
	Word(4);  // SymbolDataSize
	Word(0x40);
	Word(0x80);
	bytes.resize(0x40, 0xEE);
	for (int value : ranges) {
		Word(value);
	}
	bytes.resize(0x80, 0xEE);
	for (int i = 0; i < glyphBytes; ++i) {
		bytes.push_back(static_cast<unsigned char>(0x80 + i));
	}
}

int Mapped(BitFont::InternalData const * data)
{
	int n = 0;
	for (int i = 0; i < 0x10000; ++i) {
		n += data->SymbolTable[i] != 0;
	}
	return n;
}

void TestOld()
{
	MakeOld();
	Write(OldName);
	BitFont::InternalData * const data = BitFont::LoadInternalData(OldName);
	Check("fonT: loaded", data != nullptr);
	if (data == nullptr) {
		return;
	}
	Check("fonT: the header", data->FontWidth == 9 && data->Stride == 2 && data->FontHeight == 3 && data->Lines == 4
		&& data->Count == 2 && data->SymbolDataSize == 7);
	Check("fonT: the table", data->SymbolTable['A'] == 1 && data->SymbolTable['B'] == 2 && data->SymbolTable['C'] == 0
		&& Mapped(data) == 2 && data->ValidSymbolCount == 2);
	Check("fonT: the glyphs", data->Bitmaps[0] == 0x30 && data->Bitmaps[13] == 0x3D);
	BitFont::FreeInternalData(data);

	// One glyph byte short; the table short; the header short.
	Write(ShortName, 1);
	Check("fonT: glyphs short", BitFont::LoadInternalData(ShortName) == nullptr);
	Write(ShortName, 14 + 1);
	Check("fonT: table short", BitFont::LoadInternalData(ShortName) == nullptr);
	bytes.resize(0x1B);
	Write(ShortName);
	Check("header short", BitFont::LoadInternalData(ShortName) == nullptr);
	// Neither kind.
	MakeOld();
	bytes[0] = 'g';
	Write(ShortName);
	Check("unknown kind", BitFont::LoadInternalData(ShortName) == nullptr);
	std::remove(ShortName);
	Check("missing file", BitFont::LoadInternalData("w14l_font_none.fnt") == nullptr);
}

void TestNew()
{
	// A to C from glyph 0 (1, 2, 3); B again from 5 (6); Z..Y empty; x
	// from 0xFFFF (16 bits: 0, unmapped); 'X' from 9 (10). Six characters
	// counted, four mapped.
	MakeNew({0, 'A', 'C', 5, 'B', 'B', 3, 'Z', 'Y', 0xFFFF, 'x', 'x', 9, 'X', 'X'}, 4 * 6 + 2);
	Write(NewName);
	BitFont::InternalData * const data = BitFont::LoadInternalData(NewName);
	Check("FoNt: loaded", data != nullptr);
	if (data == nullptr) {
		return;
	}
	Check("FoNt: the header", data->FontWidth == 8 && data->Stride == 1 && data->FontHeight == 3 && data->Lines == 5
		&& data->SymbolDataSize == 4);
	Check("FoNt: the ranges numbered", data->SymbolTable['A'] == 1 && data->SymbolTable['B'] == 6
		&& data->SymbolTable['C'] == 3 && data->SymbolTable['X'] == 10 && data->SymbolTable['x'] == 0
		&& data->SymbolTable['Y'] == 0 && data->SymbolTable['Z'] == 0);
	Check("FoNt: Count is the characters walked, the valid ones the table's", data->Count == 6
		&& data->ValidSymbolCount == 4 && Mapped(data) == 4);
	Check("FoNt: Count glyphs read from their offset", data->Bitmaps[0] == 0x80 && data->Bitmaps[23] == 0x97);
	BitFont::FreeInternalData(data);

	// The glyphs short of Count's.
	MakeNew({0, 'A', 'C'}, 4 * 3 - 1);
	Write(ShortName);
	Check("FoNt: glyphs short", BitFont::LoadInternalData(ShortName) == nullptr);
	// The ranges cut off.
	MakeNew({0, 'A', 'C', 1, 'D', 'E'}, 0);
	bytes.resize(0x40 + 12 + 4);
	Write(ShortName);
	Check("FoNt: ranges short", BitFont::LoadInternalData(ShortName) == nullptr);
	// The longer header cut off.
	MakeNew({}, 0);
	bytes.resize(0x20);
	Write(ShortName);
	Check("FoNt: header short", BitFont::LoadInternalData(ShortName) == nullptr);
	// No ranges: nothing counted, nothing to read; the data is there.
	MakeNew({}, 0);
	Write(ShortName);
	BitFont::InternalData * const empty = BitFont::LoadInternalData(ShortName);
	Check("FoNt: no ranges", empty != nullptr && empty->Count == 0 && empty->ValidSymbolCount == 0);
	if (empty != nullptr) {
		BitFont::FreeInternalData(empty);
	}
	std::remove(ShortName);
}

void TestLoadFont()
{
	MakeNew({0, 'A', 'C', 3, 'X', 'X'}, 4 * 4);
	bytes[0x80 + 12] = 3;    // 'X': width 3,
	bytes[0x80 + 13] = 0x0F; // rows inverted into the default glyph
	bytes[0x80 + 14] = 0xF0;
	bytes[0x80 + 15] = 0x55;
	Write(NewName);
	BitFont font;
	font.GlyphRowBytes = 7;
	font.LineHeight = 7;
	Check("load: true", font.LoadFont(NewName) && font.InternalPTR != nullptr);
	Check("load: the row bytes and line height from the data", font.GlyphRowBytes == 1 && font.LineHeight == 5);
	Check("load: the default glyph", font.DefaultGlyph != nullptr && font.DefaultGlyph[0] == 3
		&& font.DefaultGlyph[1] == 0xF0 && font.DefaultGlyph[2] == 0x0F && font.DefaultGlyph[3] == 0xAA);
	BitFont::InternalData * const held = font.InternalPTR;
	std::free(font.DefaultGlyph);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 7;
	Check("load a missing file: false, no data", !font.LoadFont("w14l_font_none.fnt") && font.InternalPTR == nullptr
		&& font.GlyphRowBytes == 7 && font.DefaultGlyph == nullptr);
	BitFont::FreeInternalData(held);

	// The constructor: the defaults, then the data's.
	BitFont made(NewName);
	Check("made: the defaults", made.Color == 0x7FFF && made.DefaultColor2 == 0x3555 && made.TabWidth == 0x40
		&& made.Bool_40 && made.field_41 && made.field_20 == 0 && made.pGraphBuffer == nullptr && made.CharSpacing == 1
		&& made.Bounds.Left == 0 && made.Bounds.Top == 0 && made.Bounds.Right == 0 && made.Bounds.Bottom == 0);
	Check("made: the data's row bytes and line height, the default glyph", made.InternalPTR != nullptr
		&& made.GlyphRowBytes == 1 && made.LineHeight == 5 && made.DefaultGlyph != nullptr && made.DefaultGlyph[0] == 3
		&& made.DefaultGlyph[3] == 0xAA);
	BitFont::FreeInternalData(made.InternalPTR);
	std::free(made.DefaultGlyph);
	made.InternalPTR = nullptr;
	made.DefaultGlyph = nullptr;
	BitFont none("w14l_font_none.fnt");
	Check("made without a file: the defaults alone", none.InternalPTR == nullptr && none.DefaultGlyph == nullptr
		&& none.GlyphRowBytes == 1 && none.LineHeight == 1 && none.Color == 0x7FFF && none.TabWidth == 0x40
		&& none.CharSpacing == 1 && none.Bool_40);
	std::remove(NewName);
	std::remove(OldName);
}

// The spaced measures over a small font: 'A' 5 wide.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char glyphs[4] = {5, 0xA8, 0x50, 0xF8};
BitFont::InternalData fontData{};

void TestSpaced()
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = glyphs;
	symbols[u'A'] = 1;
	BitFont font;
	font.InternalPTR = &fontData;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	WideChar const text[] = u"AAA";

	font.CharSpacing = 2;
	int const two = font.GetTextWidth(text, 0);
	int twoW = 0;
	int twoH = 0;
	bool const twoOk = font.GetTextDimension(text, &twoW, &twoH, 0);
	font.CharSpacing = 3;
	int const three = font.GetTextWidth(text, 0);
	int threeW = 0;
	int threeH = 0;
	font.GetTextDimension(text, &threeW, &threeH, 0);
	Check("the spacings measure apart", two != three && twoOk);

	font.Bool_40 = true;
	font.CharSpacing = 3;
	Check("Bool_40: measured at 2, left at 1", font.GetSpacedTextWidth(text, 0) == two && font.CharSpacing == 1);
	font.CharSpacing = 3;
	int w = -1;
	int h = -1;
	Check("Bool_40: the dimension at 2, left at 1", font.GetSpacedTextDimension(text, &w, &h, 0) == twoOk && w == twoW
		&& h == twoH && font.CharSpacing == 1);
	font.Bool_40 = false;
	font.CharSpacing = 3;
	Check("plain: the spacing as it is", font.GetSpacedTextWidth(text, 0) == three && font.CharSpacing == 3);
	w = h = -1;
	font.GetSpacedTextDimension(text, &w, &h, 0);
	Check("plain: the dimension as it is", w == threeW && h == threeH && font.CharSpacing == 3);
	// No text: GetTextDimension's no; the width slot keeps maxWidth.
	font.Bool_40 = true;
	Check("no text", !font.GetSpacedTextDimension(nullptr, &w, &h, 0) && font.CharSpacing == 1);
	font.InternalPTR = nullptr;
}

} // namespace

int main()
{
	TestOld();
	TestNew();
	TestLoadFont();
	TestSpaced();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
