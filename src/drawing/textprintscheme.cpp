// Fancy_Text_Print_Wide's colour without its formatting (wave 18, lower
// range).

#include "drawing/textprint.h"

#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "runtime/color.h"

#include <cstdint>

// gamemd 0x4A6010 Simple_Text_Print_Wide_Scheme(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, ColorScheme *, ColorScheme *, TextPrintType, bool) (?)
Point2D * Simple_Text_Print_Wide_Scheme(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, ColorScheme * fore, ColorScheme * back, unsigned style,
	bool unknown)
{
	// ToRgb (0x517440) on fore's +0x308 colour, written over the stack
	// argument that held `fore`; the shifts of 0x8A0DD0 in line.
	HsvColor const hsv{fore->BaseColor.R, fore->BaseColor.G, fore->BaseColor.B};
	ColorStruct rgb;
	hsv.ToRgb(&rgb);
	unsigned const color = Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B);
	Point2D where;
	// The back scheme's pointer travels in the colour argument nothing
	// reads (its low 32 bits here).
	Simple_Text_Print_Wide(&where, text, surface, rect, position, color, // 0x4A5EB0
		static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(back)), style, unknown);
	*result = where;
	return result;
}
