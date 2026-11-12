#include "tactical/tacticalclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "game/game.h"
#include "graphics/surface.h"
#include "platform/wprintf.h"

#include <cstdarg>
#include <cstddef>

namespace {

// swprintf (0x7CA564) into a 256-character buffer of the original's
// stack; unbounded there, cut at 255 characters here.
void Format(WideChar (&out)[256], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 256, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x6D4B50 TacticalClass::DrawTimer(int, ColorScheme *, int, wchar_t *, unsigned long long *, bool *)
void TacticalClass::DrawTimer(int index, ColorScheme * scheme, int seconds, WideChar const * text,
	unsigned long long * blinkTimer, bool * blinkState)
{
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	// The original measures with the font unchecked; without one nothing
	// is done here.
	if (font == nullptr) {
		return;
	}
	int const hours = seconds / 60 / 60;
	int const minutes = seconds / 60 % 60;
	int const secs = seconds % 60;

	// The original also formats the label and the time into one buffer
	// ("%s  %d:%02d:%02d" or "%s  %02d:%02d") that it never reads; that
	// is left out here.
	WideChar label[256];
	WideChar time[256];
	if (hours != 0) {
		Format(label, u"%s  ", text);                          // 0x842ACC
		Format(time, u"%d:%02d:%02d", hours, minutes, secs);  // 0x842AB0
	} else {
		Format(label, u"%s  ", text);                          // 0x842ACC
		Format(time, u"%02d:%02d", minutes, secs);            // 0x842A80
	}
	int width = 0;
	font->GetTextDimension(time, &width, nullptr, DSurface::ViewBounds.Width); // 0x886FA8

	ColorScheme * timeScheme = scheme;
	if (seconds == 0 && blinkTimer != nullptr && blinkState != nullptr) {
		if (Game::AudioGetTime() >= *blinkTimer) {
			*blinkTimer = Game::AudioGetTime() + 1000;
			*blinkState = !*blinkState;
		}
		if (*blinkState) {
			// Items[5] read unchecked in the original; a shorter list keeps
			// the scheme here.
			if (ColorScheme::Array.Count > 5) {
				timeScheme = ColorScheme::Array.Items[5]; // 0xB054D4 + 0x14
			}
		}
	}

	Surface * const surface = DSurface::Composite; // 0x88731C
	// Called through unchecked in the original.
	if (surface == nullptr) {
		return;
	}
	int const top = DSurface::ViewBounds.Height - (font->LineHeight + 2) * (index + 1); // 0x886FAC, +0x1C
	// The two buffers are handed on as formats (a '%' in the label is
	// formatted a second time, with no arguments, as in the original).
	Point2D where;
	RectangleStruct whole;
	Point2D const labelAt{DSurface::ViewBounds.Width - width - 3, top};
	Fancy_Text_Print_Wide(&where, label, surface, surface->GetRect(&whole), &labelAt, scheme, nullptr, 0x4618);
	Point2D const timeAt{DSurface::ViewBounds.Width - 3, top};
	Fancy_Text_Print_Wide(&where, time, surface, surface->GetRect(&whole), &timeAt, timeScheme, nullptr, 0x4618);
}
