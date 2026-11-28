// The main menu's shape font (wave 13a, surface pass): its loading from a
// shape and two palettes written to the working directory, the counting of
// the fonts alive, the widths, and the drawing (seen as the surface's
// rectangle questions: a surface of no size stops the shape drawer after
// it asks, so each glyph drawn is two questions, one from the font and one
// from the drawer).
// VERIFIES 0x5D2E00
// VERIFIES 0x5D2E30
// VERIFIES 0x5D3450
// VERIFIES 0x5D2E90
// VERIFIES 0x5D31D0
// VERIFIES 0x5D3170
// VERIFIES 0x5D3330
// VERIFIES 0x5D3250
//
// Expected values by hand from the disassembly (5:6:5 shifts: red 11/3,
// green 5/2, blue 0/3).
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "shell/msfont.h"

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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// A surface of no size that counts the rectangle questions and answers 2
// bytes a pixel (for the convert's construction).
struct Counter : Surface
{
	Counter() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	RectangleStruct * GetRect(RectangleStruct * rect) const override
	{
		++Rects;
		return Surface::GetRect(rect);
	}
	mutable int Rects = 0;
};

bool Write(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * file = std::fopen(name, "wb");
	if (file == nullptr) {
		return false;
	}
	std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
	return true;
}

// FULLFNT3.SHP: 10 x 12, 100 frames; frame 2 ('!' measured) is 3 wide,
// frame 98 ('A') 6 wide at left 2, the rest empty.
std::vector<unsigned char> Shape()
{
	std::vector<unsigned char> bytes(8 + 100 * 0x18, 0);
	auto put16 = [&](int at, int value) {
		bytes[at] = static_cast<unsigned char>(value & 0xFF);
		bytes[at + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
	};
	put16(2, 10);
	put16(4, 12);
	put16(6, 100);
	put16(8 + 2 * 0x18 + 4, 3);
	put16(8 + 2 * 0x18 + 6, 5);
	put16(8 + 98 * 0x18 + 0, 2);
	put16(8 + 98 * 0x18 + 4, 6);
	put16(8 + 98 * 0x18 + 6, 9);
	return bytes;
}

// A palette whose entry n is (n & 63, (n + 1) & 63, (n + 2) & 63), entry
// 68 being (`red`, 20, 63).
std::vector<unsigned char> Palette(int red)
{
	std::vector<unsigned char> bytes(0x300, 0);
	for (int i = 0; i < 0x100; ++i) {
		bytes[i * 3] = static_cast<unsigned char>(i & 63);
		bytes[i * 3 + 1] = static_cast<unsigned char>((i + 1) & 63);
		bytes[i * 3 + 2] = static_cast<unsigned char>((i + 2) & 63);
	}
	bytes[0xCC] = static_cast<unsigned char>(red);
	bytes[0xCD] = 20;
	bytes[0xCE] = 63;
	return bytes;
}

void Fonts()
{
	int marker = 0;
	MSFont::Slots[1] = MSFont::Slot{&marker, true};
	MSFont::Slots[2] = MSFont::Slot{nullptr, true};

	MSFont * const font = new MSFont(false);
	CheckIs("count", MSFont::InstanceCount, 1);
	Check("shape from the archive cache", font->Shape != nullptr && !font->ShapeAllocated);
	Check("convert", font->Convert != nullptr);
	CheckIs("width", font->Width, 10);
	CheckIs("height", font->Height, 12);
	// Entry 68: 70 << 2 is 280, its low byte 24; 20 << 2 is 80; 63 << 2
	// is 252.
	CheckIs("red", font->Red, 24);
	CheckIs("green", font->Green, 80);
	CheckIs("blue", font->Blue, 252);
	// (280 >> 3) << 11 | (80 >> 2) << 5 | 252 >> 3: the red is not cut.
	CheckIs("color", font->Color, 71680 | 640 | 31);
	Check("palette", MSFont::Palette.Entries[1].R == 4 && MSFont::Palette.Entries[1].G == 8
		&& MSFont::Palette.Entries[1].B == 12 && MSFont::Palette.Entries[68].R == 24);

	// A second font loads nothing (its fields stay as made; the executable
	// leaves them as the heap had them and reads frames through them: FIX
	// MSFontNoShape gives it frames of no size).
	MSFont * const second = new MSFont(true);
	CheckIs("count two", MSFont::InstanceCount, 2);
	Check("second empty", second->Shape == nullptr && second->Convert == nullptr && second->Width == 0);
	if constexpr (Fixes::Enabled) {
		CheckIs("second width of A (fix)", second->GetCharWidth(u'A'), 1);
	}

	// Widths: space 8, controls 0, '!' 3 + 1, 'A' 6 + 1, beyond the
	// glyphs (frame 650) 0 + 1; only the low byte counts.
	CheckIs("space", font->GetCharWidth(u' '), 8);
	CheckIs("tab", font->GetCharWidth(u'\t'), 0);
	CheckIs("bang", font->GetCharWidth(u'!'), 4);
	CheckIs("A", font->GetCharWidth(u'A'), 7);
	CheckIs("0xFF", font->GetCharWidth(static_cast<WideChar>(0xFF)), 1);
	CheckIs("low byte", font->GetCharWidth(static_cast<WideChar>(0x0141)), 7);

	CheckIs("text width", font->GetTextWidth(u"A!\nAAA"), 21);
	CheckIs("text width null", font->GetTextWidth(nullptr), 0);
	CheckIs("text width empty", font->GetTextWidth(u""), 0);
	CheckIs("text width blank lines", font->GetTextWidth(u"\n\nA"), 7);
	CheckIs("text width trailing", font->GetTextWidth(u"AA\n"), 14);

	// Print: 'A', 'A', 'B' and '!' are drawn (two questions each); the
	// space, the line break and the control character are not.
	Counter screen;
	font->Print(&screen, u"A A\nB\x01!", 5, 6, 0);
	CheckIs("print draws", screen.Rects, 8);
	screen.Rects = 0;
	// A null text: the executable reads it (FIX MSFontPrintNullText).
	if constexpr (Fixes::Enabled) {
		font->Print(&screen, nullptr, 0, 0, 0);
		CheckIs("print null (fix)", screen.Rects, 0);
	}

	// DrawChar: nothing for a space or a control character.
	font->DrawChar(&screen, ' ', 0, 0, 1, 99);
	font->DrawChar(&screen, '\x05', 0, 0, 1, 99);
	CheckIs("draw char blank", screen.Rects, 0);
	font->DrawChar(&screen, 'A', 3, 4, 1, 99);
	CheckIs("draw char", screen.Rects, 2);

	// The first font goes first: nothing is freed (the count is not 0).
	SHPStruct * const shape = font->Shape;
	delete font;
	CheckIs("count after first", MSFont::InstanceCount, 1);
	Check("slots kept", MSFont::Slots[1].Pointer == &marker && MSFont::Slots[1].Flag);
	// The last one clears the slots that hold a pointer.
	delete second;
	CheckIs("count after last", MSFont::InstanceCount, 0);
	Check("slots cleared", MSFont::Slots[1].Pointer == nullptr && !MSFont::Slots[1].Flag);
	Check("slot without pointer kept", MSFont::Slots[2].Flag);
	MSFont::Slots[2].Flag = false;
	(void)shape;

	// A font on the stack, alone: the sidebar palette, then its
	// destruction frees and clears.
	{
		MSFont sidebar(true);
		CheckIs("sidebar red", sidebar.Red, 40);
		CheckIs("sidebar color", sidebar.Color, (40 >> 3) << 11 | 640 | 31);
		Check("sidebar shape", sidebar.Shape != nullptr);
	}
	CheckIs("count after stack", MSFont::InstanceCount, 0);
}

} // namespace

int main()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Counter primary;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;

	if (!Write("FULLFNT3.SHP", Shape()) || !Write("FULLFNT3.PAL", Palette(70)) || !Write("SIDEFNT3.PAL", Palette(10))) {
		std::printf("FAIL scratch files\n");
		return 1;
	}
	Fonts();
	std::remove("FULLFNT3.SHP");
	std::remove("FULLFNT3.PAL");
	std::remove("SIDEFNT3.PAL");

	DSurface::Primary = savedPrimary;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w13s_msfont_test: all passed\n");
	return 0;
}
