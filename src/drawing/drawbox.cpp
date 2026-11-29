#include "drawing/drawing.h"

#include "convert/colorscheme.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"
#include "ui/gadgetclass.h"

// gamemd 0x4A5A50 Draw_Box(RectangleStruct const *, int, bool) (?)
void Draw_Box(RectangleStruct const * rect, int style, bool filled)
{
	ColorScheme const * const scheme = ColorScheme::Array.Items[GadgetClass::GetColorScheme()]; // 0x4E12D0; 0xB054D4
	if constexpr (Fixes::Enabled) {
		// FIX DrawBoxStyleBound: the executable reads a style outside 0 to 5's shades past its stack table (the frame's other words, garbage C++ cannot reproduce) and looks them up in the palette as indexes; this draws nothing then.
		if (style < 0 || style > 5) {
			return;
		}
	}
	// The table the executable builds on its stack, four shades a style
	// (a style outside 0 to 5 reads past it).
	int const s320 = scheme->unknown_320; // +0x320
	int const s31C = scheme->unknown_31C; // +0x31C
	int const s328 = scheme->unknown_328; // +0x328
	int const s324 = scheme->unknown_324; // +0x324
	int const s32C = scheme->unknown_32C; // +0x32C
	int const shades[6][4] = {
		{s320, s328, s31C, s324},
		{s320, s31C, s328, s324},
		{13, 15, 12, 13},
		{13, 12, 14, 13},
		{s320, s32C, s32C, s320},
		{s320, s32C, s32C, s320},
	};
	int const * const row = shades[style];
	ConvertClass const * const convert = scheme->LightConvert; // +0x30C
	// A palette entry's pixel: a byte of the table at 1 byte a pixel, else
	// a word (+0x04, +0x174).
	auto pixel = [convert](int index) -> unsigned {
		if (convert->BytesPerPixel == 1) {
			return static_cast<unsigned char const *>(convert->PaletteData)[index];
		}
		return static_cast<unsigned short const *>(convert->PaletteData)[index];
	};
	Surface * const surface = DSurface::Temp; // 0x887314
	if (filled) {
		surface->FillRect(*rect, pixel(row[0])); // slot 5
	}
	if (style == 4) {
		surface->DrawRect(rect, pixel(row[2])); // slot 22
		return;
	}
	if (style == 5) {
		RectangleStruct const inside{rect->X + 1, rect->Y + 1, rect->Width - 1, rect->Height - 1};
		surface->DrawRect(&inside, pixel(row[2])); // slot 22
		return;
	}
	int const right = rect->X + rect->Width;
	int const bottom = rect->Y + rect->Height;
	Point2D start{rect->X, bottom};
	Point2D end{right, bottom};
	surface->DrawLine(&start, &end, pixel(row[1])); // slot 12: the bottom edge
	start = Point2D{right, rect->Y};
	end = Point2D{right, bottom};
	surface->DrawLine(&start, &end, pixel(row[1])); // the right edge
	start = Point2D{rect->X, rect->Y};
	end = Point2D{right, rect->Y};
	surface->DrawLine(&start, &end, pixel(row[2])); // the top edge
	start = Point2D{rect->X, rect->Y};
	end = Point2D{rect->X, bottom};
	surface->DrawLine(&start, &end, pixel(row[2])); // the left edge
	Point2D const bottomLeft{rect->X, bottom};
	surface->SetPixel(&bottomLeft, pixel(row[3])); // slot 9
	Point2D const topRight{right, rect->Y};
	surface->SetPixel(&topRight, pixel(row[3]));
}
