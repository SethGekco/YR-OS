#include "shell/msfont.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"

#include <new>

int MSFont::InstanceCount = 0;           // 0xABFBE0
MSFont::Slot MSFont::Slots[3] = {};      // 0xABFBE8
// gamemd 0x40D8A0 MSFont::Palette initializer (?)
// (The 256 entries' three bytes zeroed: BytePalette's default, all black.)
BytePalette MSFont::Palette;             // 0x886080

// gamemd 0x5CB590 MSFont::Load_Palette(Wstring const &) (?)
ConvertClass * MSFont::Load_Palette(Wstring const & name)
{
	if (name == nullptr) { // 0x7B4710
		return nullptr;
	}
	CCFileClass file(name); // 0x473A30
	if (!file.Exists(false)) { // 0x473C50
		return nullptr;
	}
	auto * const data = static_cast<unsigned char *>(file.ReadWholeFile()); // 0x4A3890
	if (data == nullptr) {
		return nullptr;
	}
	for (int index = 0; index < 0x100; ++index) {
		// The index as the original takes it: index & 0x800000FF with the
		// sign's correction (a remainder by 256), the index itself here.
		unsigned char const * const entry = data + index * 3;
		Palette.Entries[index].R = static_cast<unsigned char>(entry[0] << 2);
		Palette.Entries[index].G = static_cast<unsigned char>(entry[1] << 2);
		Palette.Entries[index].B = static_cast<unsigned char>(entry[2] << 2);
	}
	operator delete(data); // 0x7C8B3D
	return new ConvertClass(Palette, Palette, DSurface::Primary, 1, false); // 0x7C8E17 (0x188 bytes), 0x48E740; 0x887308
}

namespace {

// CharToOemBuffA (the import at 0x7E14FC) on one byte. The executable gets
// the system's ANSI-to-OEM table; this port takes the two code pages as
// the same: the byte is returned as it is (every Windows pair of code pages
// agrees below 0x80, where the font's glyphs are).
unsigned char OemOf(unsigned char character)
{
	return character;
}

// The glyph number of an OEM byte above the space, as GetCharWidth and
// DrawChar compute it: from '!' on, cut to 0 to 0xD8.
int GlyphOf(unsigned char oem)
{
	int glyph = oem - 0x21;
	if (glyph <= 0) {
		glyph = 0;
	} else if (glyph >= 0xD8) {
		glyph = 0xD8;
	}
	return glyph;
}

// The bounds of frame `frame` of `shape`, read through the font's Shape
// unchecked, as in the executable. Modelling: the executable leaves the
// field of a second font, or of one whose loading failed, as the memory
// had it and reads the frame through that; here it starts null (the
// heap's leftover cannot be had), which faults as a stale pointer would.
RectangleStruct BoundsOf(SHPStruct * shape, int frame)
{
	RectangleStruct bounds{0, 0, 0, 0};
	shape->GetFrameBounds(&bounds, frame); // 0x69E7E0
	return bounds;
}

// One glyph drawn as the slots draw it (CC_Draw_Shape, 0x4AED70, within
// the surface's rectangle, slot 30): flag 0x400, full brightness, nothing
// else.
void DrawGlyph(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, int x, int y)
{
	Point2D const where{x, y};
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	CC_Draw_Shape(surface, convert, shape, frame, &where, &bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

} // namespace

// gamemd 0x5D2E00 MSFont::MSFont(bool) (?)
MSFont::MSFont(bool sidebar)
{
	Load(sidebar);
	++InstanceCount;
}

// gamemd 0x5D3450 MSFont::~MSFont() (deleting)
// gamemd 0x5D2E30 MSFont::~MSFont()
MSFont::~MSFont()
{
	--InstanceCount;
	if (InstanceCount != 0) {
		return;
	}
	for (Slot & slot : Slots) {
		if (slot.Pointer != nullptr) {
			slot.Pointer = nullptr;
			slot.Flag = false;
		}
	}
	delete Convert; // slot 0 with 1
	// Quirk: Convert is not cleared.
	if (Shape != nullptr && ShapeAllocated) {
		::operator delete(Shape); // 0x7C8B3D
	}
	Shape = nullptr;
	ShapeAllocated = false;
}

// gamemd 0x5D2E90 MSFont::Load(bool) (?)
bool MSFont::Load(bool sidebar)
{
	CCFileClass file; // 0x473A80
	if (InstanceCount != 0) {
		// The executable also calls 0x407000 here and on success below and
		// drops its answer.
		return true;
	}
	ShapeAllocated = false;
	Shape = static_cast<SHPStruct *>(MixFileClass::Retrieve("FULLFNT3.SHP", false)); // 0x5B40B0; 0x830664
	if (Shape == nullptr) {
		file.CCFileClass::SetFileName("FULLFNT3.SHP"); // 0x473FC0
		Shape = static_cast<SHPStruct *>(file.ReadWholeFile()); // 0x4A3890
		ShapeAllocated = true;
		// (A debug print, 0x4068E0, "MSFont::AllocLoaded FULLFNT3.SHP",
		// compiled out.)
	}
	if (Shape == nullptr) {
		return false;
	}
	file.CCFileClass::SetFileName(sidebar ? "SIDEFNT3.PAL" : "FULLFNT3.PAL"); // 0x830630, 0x830620
	unsigned char * const data = static_cast<unsigned char *>(file.ReadWholeFile());
	if (data == nullptr) {
		return false;
	}
	// Six bits a channel to eight (the shift keeps the low byte).
	for (int i = 0; i < 0x100; ++i) {
		Palette.Entries[i].R = static_cast<unsigned char>(data[i * 3] << 2);
		Palette.Entries[i].G = static_cast<unsigned char>(data[i * 3 + 1] << 2);
		Palette.Entries[i].B = static_cast<unsigned char>(data[i * 3 + 2] << 2);
	}
	Red = static_cast<unsigned char>(data[0xCC] << 2);
	Green = static_cast<unsigned char>(data[0xCD] << 2);
	Blue = static_cast<unsigned char>(data[0xCE] << 2);
	// Quirk: the packed colour shifts the whole 32-bit value, so a channel
	// above 63 is not cut to a byte here.
	int const red = data[0xCC] << 2;
	int const green = data[0xCD] << 2;
	int const blue = data[0xCE] << 2;
	Color = ((red >> Drawing::RedShiftRight) << Drawing::RedShiftLeft)
		| ((blue >> Drawing::BlueShiftRight) << Drawing::BlueShiftLeft)
		| ((green >> Drawing::GreenShiftRight) << Drawing::GreenShiftLeft);
	::operator delete(data); // 0x7C8B3D
	Convert = new ConvertClass(Palette, Palette, DSurface::Primary, 1, false); // 0x48E740; 0x887308
	Width = Shape->Width;
	Height = Shape->Height;
	return true;
}

// gamemd 0x5D31D0 MSFont::GetCharWidth(wchar_t) (?)
int MSFont::GetCharWidth(WideChar character)
{
	unsigned char const oem = OemOf(static_cast<unsigned char>(character));
	if (oem == 0x20) {
		return 8;
	}
	if (oem < 0x20) {
		return 0;
	}
	if constexpr (Fixes::Enabled) {
		// FIX MSFontNoShape: the executable reads the frame's bounds through
		// the Shape a second font (or one whose loading failed) leaves as
		// the heap had it (null here); this gives a font without a shape
		// frames of no size.
		if (Shape == nullptr) {
			return 1;
		}
	}
	return BoundsOf(Shape, GlyphOf(oem) * 3 + 2).Width + 1;
}

// gamemd 0x5D30C0 MSFont::GetTextRect(wchar_t const *, RectangleStruct *) (?)
RectangleStruct * MSFont::GetTextRect(WideChar const * text, RectangleStruct * result)
{
	int widest = 0;
	if (text == nullptr || text[0] == 0) { // wcslen (0x7CA405) == 0
		*result = RectangleStruct{0, 0, 0, 0};
		return result;
	}
	int height = Height; // +0x08
	do {
		int width = 0;
		while (*text != 0 && *text != 10) {
			width += GetCharWidth(*text); // slot 1
			++text;
		}
		if (width > widest) {
			widest = width;
		}
		if (*text == 10) {
			++text;
			height += Height;
		}
	} while (*text != 0);
	*result = RectangleStruct{0, 0, Width + widest, height}; // +0x04
	return result;
}

// gamemd 0x5D3170 MSFont::GetTextWidth(wchar_t const *) (?)
int MSFont::GetTextWidth(WideChar const * text)
{
	int widest = 0;
	if (text == nullptr) {
		return 0;
	}
	do {
		int width = 0;
		while (*text != 0 && *text != u'\n') {
			width += GetCharWidth(*text++); // slot 1
		}
		if (*text == u'\n') {
			++text;
		}
		if (width > widest) {
			widest = width;
		}
	} while (*text != 0);
	return widest;
}

// gamemd 0x5D3330 MSFont::Print(Surface*, wchar_t const*, int, int, int) (?)
void MSFont::Print(Surface * surface, WideChar const * text, int x, int y, int frameOffset)
{
	if constexpr (Fixes::Enabled) {
		// FIX MSFontPrintNullText: the executable reads the first character
		// of a null text; this prints nothing.
		if (text == nullptr) {
			return;
		}
	}
	int pen = x;
	for (; *text != 0; ++text) {
		WideChar const character = *text;
		if (character == u'\n') {
			y += Height;
			pen = x;
			continue;
		}
		if (character > 0x20) {
			// The converted byte sign-extended (movsx): 0x80 and up give
			// negative glyph numbers, which are not cut (only the top is).
			int glyph = static_cast<signed char>(OemOf(static_cast<unsigned char>(character))) - 0x21;
			if (glyph >= 0xD8) {
				glyph = 0xD8;
			}
			RectangleStruct bounds{0, 0, 0, 0};
			if (!Fixes::Enabled || Shape != nullptr) { // FIX MSFontNoShape (frames of no size)
				bounds = BoundsOf(Shape, glyph * 3 + 2);
			}
			DrawGlyph(surface, Convert, Shape, glyph * 3 + frameOffset, pen - bounds.X, y);
		}
		pen += GetCharWidth(character); // slot 1
	}
}

// gamemd 0x5D3250 MSFont::DrawChar(Surface*, char, int, int, int, int) (?)
void MSFont::DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused)
{
	(void)unused;
	// (A debug print for 0xB0, "Denzil", 0x4068E0, compiled out; the
	// test compares the sign-extended character with 176 and never holds.)
	unsigned char const oem = OemOf(static_cast<unsigned char>(character));
	if (oem <= 0x20) {
		return;
	}
	int const glyph = GlyphOf(oem);
	RectangleStruct bounds{0, 0, 0, 0};
	if (!Fixes::Enabled || Shape != nullptr) { // FIX MSFontNoShape (frames of no size)
		bounds = BoundsOf(Shape, glyph * 3 + 2);
	}
	DrawGlyph(surface, Convert, Shape, glyph * 3 + frameOffset, x - bounds.X, y);
}
