// VERIFIES 0x4A5A50
// The dialog box drawn on DSurface::Temp (wave 13b): each style's shades
// and the primitives in the executable's order, with the scheme's table at
// two bytes and at one byte a pixel. Expected values by hand from the
// disassembly (the stack table at esp+0x70, four shades a style).
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"
#include "ui/gadgetclass.h"

#include <cstdio>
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

// One primitive asked of the surface: 'F' FillRect, 'L' DrawLine (a, b to
// c, d), 'P' SetPixel (a, b), 'R' DrawRect.
struct Call
{
	char Kind;
	int A, B, C, D;
	unsigned Color;
	bool operator==(Call const & other) const
	{
		return Kind == other.Kind && A == other.A && B == other.B && C == other.C && D == other.D
			&& Color == other.Color;
	}
};

struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Call{'F', rect.X, rect.Y, rect.Width, rect.Height, color});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Calls.push_back(Call{'L', start->X, start->Y, end->X, end->Y, color});
		return true;
	}
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		Calls.push_back(Call{'P', point->X, point->Y, 0, 0, color});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Call{'R', rect->X, rect->Y, rect->Width, rect->Height, color});
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	std::vector<Call> Calls;
};

bool Drew(Recorder const & surface, std::vector<Call> const & expected)
{
	return surface.Calls == expected;
}

} // namespace

int main()
{
	Recorder surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;

	// The gadgets' scheme (none is named so: Array's first) with shade
	// entries 1 to 5, its LightConvert's table answering 0x300 + i (two
	// bytes) or 0x40 + i (one byte) for entry i.
	ColorScheme * const scheme = new ColorScheme();
	// Named, as every scheme of the game is (the executable hands each
	// listed name to _stricmp), and not the gadgets' "Grey".
	scheme->ID = strdup("Plain");
	Check("the gadgets' scheme is the first", ColorScheme::Array.Items[GadgetClass::GetColorScheme()] == scheme);
	scheme->unknown_31C = 1;
	scheme->unknown_320 = 2;
	scheme->unknown_324 = 3;
	scheme->unknown_328 = 4;
	scheme->unknown_32C = 5;
	static unsigned short words[16];
	static unsigned char bytes[16];
	for (int i = 0; i < 16; ++i) {
		words[i] = static_cast<unsigned short>(0x300 + i);
		bytes[i] = static_cast<unsigned char>(0x40 + i);
	}
	BytePalette palette = {};
	LightConvertClass * const convert = new LightConvertClass(&palette, &palette, &surface, 1000, 1000, 1000, false,
		nullptr, 1);
	void * const savedData = convert->PaletteData;
	int const savedBytes = convert->BytesPerPixel;
	convert->PaletteData = words;
	convert->BytesPerPixel = 2;
	scheme->LightConvert = convert;

	RectangleStruct const rect{10, 20, 30, 8};
	// Style 0, filled: +0x320 fill, +0x328 bottom and right, +0x31C top
	// and left, +0x324 corners.
	Draw_Box(&rect, 0, true);
	Check("style 0, filled", Drew(surface, {
		Call{'F', 10, 20, 30, 8, 0x302},
		Call{'L', 10, 28, 40, 28, 0x304},
		Call{'L', 40, 20, 40, 28, 0x304},
		Call{'L', 10, 20, 40, 20, 0x301},
		Call{'L', 10, 20, 10, 28, 0x301},
		Call{'P', 10, 28, 0, 0, 0x303},
		Call{'P', 40, 20, 0, 0, 0x303},
	}));
	// Style 1, not filled: the edges' shades swapped.
	surface.Calls.clear();
	Draw_Box(&rect, 1, false);
	Check("style 1", Drew(surface, {
		Call{'L', 10, 28, 40, 28, 0x301},
		Call{'L', 40, 20, 40, 28, 0x301},
		Call{'L', 10, 20, 40, 20, 0x304},
		Call{'L', 10, 20, 10, 28, 0x304},
		Call{'P', 10, 28, 0, 0, 0x303},
		Call{'P', 40, 20, 0, 0, 0x303},
	}));
	// Styles 2 and 3: palette entries 13, 15, 12, 13 and 13, 12, 14, 13.
	surface.Calls.clear();
	Draw_Box(&rect, 2, true);
	Check("style 2", Drew(surface, {
		Call{'F', 10, 20, 30, 8, 0x30D},
		Call{'L', 10, 28, 40, 28, 0x30F},
		Call{'L', 40, 20, 40, 28, 0x30F},
		Call{'L', 10, 20, 40, 20, 0x30C},
		Call{'L', 10, 20, 10, 28, 0x30C},
		Call{'P', 10, 28, 0, 0, 0x30D},
		Call{'P', 40, 20, 0, 0, 0x30D},
	}));
	surface.Calls.clear();
	Draw_Box(&rect, 3, true);
	Check("style 3", Drew(surface, {
		Call{'F', 10, 20, 30, 8, 0x30D},
		Call{'L', 10, 28, 40, 28, 0x30C},
		Call{'L', 40, 20, 40, 28, 0x30C},
		Call{'L', 10, 20, 40, 20, 0x30E},
		Call{'L', 10, 20, 10, 28, 0x30E},
		Call{'P', 10, 28, 0, 0, 0x30D},
		Call{'P', 40, 20, 0, 0, 0x30D},
	}));
	// Style 4: the outline in +0x32C; style 5 one pixel in from the top
	// left (the width and height one less).
	surface.Calls.clear();
	Draw_Box(&rect, 4, true);
	Check("style 4", Drew(surface, {Call{'F', 10, 20, 30, 8, 0x302}, Call{'R', 10, 20, 30, 8, 0x305}}));
	surface.Calls.clear();
	Draw_Box(&rect, 5, true);
	Check("style 5", Drew(surface, {Call{'F', 10, 20, 30, 8, 0x302}, Call{'R', 11, 21, 29, 7, 0x305}}));
	surface.Calls.clear();
	Draw_Box(&rect, 5, false);
	Check("style 5, not filled", Drew(surface, {Call{'R', 11, 21, 29, 7, 0x305}}));
	// One byte a pixel: the byte table.
	convert->PaletteData = bytes;
	convert->BytesPerPixel = 1;
	surface.Calls.clear();
	Draw_Box(&rect, 4, true);
	Check("style 4, a byte a pixel", Drew(surface, {Call{'F', 10, 20, 30, 8, 0x42}, Call{'R', 10, 20, 30, 8, 0x45}}));
	if constexpr (Fixes::Enabled) {
		// FIX DrawBoxStyleBound: a style outside 0 to 5 draws nothing (the
		// executable reads its shades past its stack table).
		surface.Calls.clear();
		Draw_Box(&rect, 6, true);
		Draw_Box(&rect, -1, true);
		Check("styles outside 0 to 5: nothing", surface.Calls.empty());
	}

	convert->PaletteData = savedData;
	convert->BytesPerPixel = savedBytes;
	delete scheme; // frees its LightConvert
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
