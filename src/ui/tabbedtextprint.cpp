#include "ui/tabbedtextprint.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "runtime/color.h"

// gamemd 0x4A6360 Simple_Tabbed_Text_Print_Wide(Point2D*, const wchar_t*, Surface*, RectangleStruct*, Point2D*, unsigned int, unsigned int, TextPrintType, unsigned int, unsigned int*) (?)
Point2D * Simple_Tabbed_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * clip, Point2D const * position, unsigned color, unsigned backColor, unsigned style,
	unsigned width, unsigned const * tabs)
{
	int lastX = position->X;
	int lastY = position->Y;
	if (text != nullptr) {
		// wcscpy (0x7CA489) into 512 characters, unbounded in the
		// original; here the text is cut at 511.
		WideChar buffer[512];
		int length = 0;
		while (length < 511 && text[length] != 0) {
			buffer[length] = text[length];
			++length;
		}
		buffer[length] = 0;
		BitFont const * const font = BitFont::Instance; // 0x89C4D0
		WideChar * segment = buffer;
		unsigned offset = 0;
		bool more = true;
		do {
			if (offset >= width) {
				break;
			}
			// wcschr (0x7CA8C6) for the tab.
			WideChar * tab = segment;
			while (*tab != 0 && *tab != u'\t') {
				++tab;
			}
			if (*tab == 0) {
				tab = nullptr;
			} else {
				*tab = 0;
			}
			if (*segment != 0) {
				unsigned used = 0;
				WideChar * at = segment;
				for (;;) {
					used += font->GetCharacterWidth(*at); // 0x4349B0
					++at;
					if (*at == 0 || used + offset >= width) {
						break;
					}
				}
				if (used + offset >= width) {
					--at;
					used -= font->GetCharacterWidth(*at);
					*at = 0;
					more = false;
				}
				Point2D const where{position->X + static_cast<int>(offset), position->Y};
				Point2D printed;
				Simple_Text_Print_Wide(&printed, segment, surface, clip, &where, color, backColor, style, true); // 0x4A5EB0
				lastX = printed.X;
				lastY = printed.Y;
				offset += used;
			}
			if (tab == nullptr) {
				break;
			}
			if (tabs != nullptr) {
				while (offset > *tabs) {
					++tabs;
				}
				offset = *tabs;
			} else {
				offset = (offset * 5 + 5) * 10;
			}
			segment = tab + 1;
		} while (more);
	}
	result->X = lastX;
	result->Y = lastY;
	return result;
}

// gamemd 0x4A6500 Tabbed_Text_Print_Wide(Point2D*, const wchar_t*, Surface*, RectangleStruct*, Point2D*, ColorScheme*, unsigned int, TextPrintType, unsigned int, unsigned int*) (?)
Point2D * Tabbed_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * clip, Point2D const * position, ColorScheme * scheme, unsigned backColor,
	unsigned style, unsigned width, unsigned const * tabs)
{
	// The colour is converted into the scheme argument's own stack slot.
	HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
	ColorStruct rgb;
	hsv.ToRgb(&rgb); // 0x517440
	unsigned const color = Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B); // the shifts at 0x8A0DD0
	Point2D printed;
	Simple_Tabbed_Text_Print_Wide(&printed, text, surface, clip, position, color, backColor, style, width, tabs);
	*result = printed;
	return result;
}
