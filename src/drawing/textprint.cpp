#include "drawing/textprint.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/wprintf.h"
#include "runtime/color.h"
#include "runtime/fixes.h"

#include <cstdarg>
#include <cstdint>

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
	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNoFont: the executable measures and draws through
		// the font unchecked (BitFont::GetTextDimension reads its +0x04
		// first: through null, a fault); without one this measures and
		// draws nothing and answers the position.
		if (font == nullptr) {
			result->X = x;
			result->Y = y;
			return result;
		}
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
		surface->FillRectTrans(&box, &black, 0x3C); // slot 7
	} else if ((style & 0x400) != 0) {
		RectangleStruct const box{x - 1, y - 1, width + 2, height + 2};
		surface->FillRect(box, 0); // slot 5
	}
	LTRBStruct const bounds{rect->X, rect->Y, rect->X + rect->Width, rect->Y + rect->Height};
	font->SetField41(true);
	font->SetBounds(&bounds);
	font->SetColor(static_cast<unsigned short>(color));
	// A null text (Fancy_Text_Print_Wide without a format) is read by the
	// print loop (BitFont::PrintFaded, 0x434500): a fault.
	bool print = true;
	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNullText: the executable's print loop reads a null
		// text (a fault); this draws nothing for it.
		print = text != nullptr;
	}
	if (print) {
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
	// 1,024 bytes of text on the stack, written by an unbounded vswprintf
	// (0x7CA858): a longer text runs on past the buffer (FIX
	// FancyTextPrintBound cuts it at 511 characters).
	WideChar buffer[512];
	WideChar const * text = nullptr;
	if (format != nullptr) {
		std::va_list args;
		va_start(args, style);
		Platform_Vswprintf(buffer, Fixes::Enabled ? std::size_t{512} : static_cast<std::size_t>(-1) / 2, format, args);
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

// 0x4A65C0 is the same instructions again (no caller).
// gamemd 0x4A66D0 Scheme_Text_Print_Wide(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, COLORREF, COLORREF, TextPrintType, int, bool) (?)
// gamemd 0x4A65C0 Scheme_Text_Print_Wide(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, COLORREF, COLORREF, TextPrintType, int, bool) (?)
Point2D * Scheme_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, unsigned color, unsigned backColor, unsigned style,
	int scheme, bool unknown)
{
	if (scheme != -1) {
		// The scheme's +0x308 colour as HSV (0x517440), each component
		// shifted right then left by the pixel format's shifts.
		ColorScheme const * const entry = ColorScheme::Array.Items[scheme]; // 0xB054D4
		HsvColor const hsv{entry->BaseColor.R, entry->BaseColor.G, entry->BaseColor.B}; // +0x308
		ColorStruct rgb;
		hsv.ToRgb(&rgb);
		color = Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B);
	}
	Point2D where;
	Simple_Text_Print_Wide(&where, text, surface, rect, position, color, backColor, style, unknown); // 0x4A5EB0
	*result = where;
	return result;
}

// gamemd 0x4A60E0 Fancy_Text_Print_Wide(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, COLORREF, COLORREF, TextPrintType, ...)
Point2D * Fancy_Text_Print_Wide(Point2D * result, WideChar const * format, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, unsigned fore, unsigned back, unsigned style, ...)
{
	// FIX FancyTextPrintBound: the executable formats the text with an
	// unbounded vswprintf (0x7CA858) into 1,024 bytes on the stack (a
	// text of 512 characters or more runs on past them); this cuts it at
	// 511 characters (here and in the overload above).
	WideChar buffer[512];
	WideChar const * text = nullptr;
	if (format != nullptr) {
		std::va_list args;
		va_start(args, style);
		Platform_Vswprintf(buffer, Fixes::Enabled ? std::size_t{512} : static_cast<std::size_t>(-1) / 2, format, args);
		va_end(args);
		text = buffer;
	}
	Point2D where;
	Simple_Text_Print_Wide(&where, text, surface, rect, position, fore, back, style, true); // 0x4A5EB0
	*result = where;
	return result;
}
