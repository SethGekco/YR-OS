#include "drawing/textprint.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/wprintf.h"
#include "runtime/color.h"

#include <cstdarg>
#include <cstdint>

namespace {

// Surface slot 7 (+0x1C), YRpp FillRectTrans(RectangleStruct *,
// ColorStruct *, int): graphics/surface.h (the upper range's) declared it
// during wave 10b; the call goes through this helper so that the file
// compiles against either state of that header. MERGE: call it directly.
template<class S>
void Fill_Rect_Trans(S * surface, RectangleStruct const & rect, ColorStruct const & color, int opacity)
{
	if constexpr (requires { surface->FillRectTrans(&rect, &color, opacity); }) {
		surface->FillRectTrans(&rect, &color, opacity);
	} else {
		(void)surface;
		(void)rect;
		(void)color;
		(void)opacity;
	}
}

} // namespace

// gamemd 0x4A5EB0 Simple_Text_Print_Wide(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, COLORREF, COLORREF, TextPrintType, bool)
Point2D * Simple_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, unsigned color, unsigned backColor, unsigned style,
	bool unknown)
{
	(void)backColor;
	(void)unknown;
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	int const y = position->Y + rect->Y;
	int x = rect->X + position->X;
	// The executable calls the font unchecked; without one nothing is
	// measured or drawn here and the answer is the position.
	if (font == nullptr) {
		result->X = x;
		result->Y = y;
		return result;
	}
	int width = 0;
	int height = 0;
	font->GetTextDimension(text, &width, &height, rect->Width);
	if ((style & 0x100) != 0) {
		x -= width / 2;
	} else if ((style & 0x200) != 0) {
		x -= width;
	}
	if ((style & 0x8000) != 0) {
		RectangleStruct const box{x - 1, y - 1, width + 2, height + 2};
		ColorStruct const black{0, 0, 0};
		Fill_Rect_Trans(surface, box, black, 0x3C); // slot 7
	} else if ((style & 0x400) != 0) {
		RectangleStruct const box{x - 1, y - 1, width + 2, height + 2};
		surface->FillRect(box, 0); // slot 5
	}
	LTRBStruct const bounds{rect->X, rect->Y, rect->X + rect->Width, rect->Y + rect->Height};
	font->SetField41(true);
	font->SetBounds(&bounds);
	font->SetColor(static_cast<unsigned short>(color));
	// Deliberate: a null text draws nothing (the print loop of the
	// original reads it).
	if (text != nullptr) {
		BitText::Instance.Print(font, surface, text, x, y, 0, 0);
	}
	result->X = x;
	result->Y = y;
	return result;
}

// gamemd 0x4A61C0 Fancy_Text_Print_Wide(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, ColorScheme *, ColorScheme *, TextPrintType, ...)
Point2D * Fancy_Text_Print_Wide(Point2D * result, WideChar const * format, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, ColorScheme * fore, ColorScheme * back, unsigned style,
	...)
{
	// 1,024 bytes of text in the original, written by an unbounded
	// vswprintf; here the text is cut at 511 characters.
	WideChar buffer[512];
	WideChar const * text = nullptr;
	if (format != nullptr) {
		std::va_list args;
		va_start(args, style);
		Platform_Vswprintf(buffer, 512, format, args);
		va_end(args);
		text = buffer;
	}
	HsvColor const hsv{fore->BaseColor.R, fore->BaseColor.G, fore->BaseColor.B}; // +0x308
	ColorStruct rgb;
	hsv.ToRgb(&rgb);
	unsigned const color = Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B);
	Point2D where;
	// The back scheme's pointer travels in the colour argument nothing
	// reads (its low 32 bits here).
	Simple_Text_Print_Wide(&where, text, surface, rect, position, color,
		static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(back)), style, true);
	*result = where;
	return result;
}
