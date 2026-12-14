#include "library/gamma3.h"

#include "bitfont/bitfont.h"
#include "core/basicstructures.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "game/fpscounter.h"
#include "graphics/surface.h"

// Not game functions: library Gamma 3, Ares 0.3, the FPS counter
// (ui-features/keyboardcommandshotkeys); gamma3.h.

namespace Library {
namespace Gamma3 {

namespace {

bool Shown = false;

// `value` in decimal at `out` (no terminator); the characters written.
unsigned Put_Number(WideChar * out, unsigned room, unsigned value)
{
	char digits[12];
	unsigned count = 0;
	do {
		digits[count++] = static_cast<char>('0' + value % 10);
		value /= 10;
	} while (value != 0 && count < sizeof digits);
	unsigned written = 0;
	while (count > 0 && written < room) {
		out[written++] = static_cast<WideChar>(digits[--count]);
	}
	return written;
}

unsigned Put_Text(WideChar * out, unsigned room, char const * text)
{
	unsigned written = 0;
	while (*text != '\0' && written < room) {
		out[written++] = static_cast<WideChar>(*text++);
	}
	return written;
}

} // namespace

void Toggle_Fps()
{
	Shown = !Shown;
}

bool Fps_Shown()
{
	return In_Series() && Shown;
}

void Fps_Text(WideChar * text, unsigned size)
{
	if (text == nullptr || size == 0) {
		return;
	}
	unsigned const seconds = FPSCounter::TotalTimeElapsed;
	unsigned const average = seconds == 0 ? 0 : FPSCounter::TotalFramesElapsed / seconds;
	unsigned const room = size - 1;
	unsigned at = Put_Text(text, room, "FPS: ");
	at += Put_Number(text + at, room - at, FPSCounter::CurrentFrameRate);
	at += Put_Text(text + at, room - at, "  Average: ");
	at += Put_Number(text + at, room - at, average);
	text[at] = 0;
}

void Draw_Fps(Surface * surface)
{
	if (!Fps_Shown() || surface == nullptr) {
		return;
	}
	WideChar text[0x40];
	Fps_Text(text, sizeof text / sizeof text[0]);
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	BitFont * const font = BitFont::Instance;
	int const line = font != nullptr && font->InternalPTR != nullptr ? font->InternalPTR->FontHeight : 16;
	Point2D const at{2, bounds.Height - line - 2};
	Point2D printed;
	Simple_Text_Print_Wide(&printed, text, surface, &bounds, &at, Drawing::RGB_To_Int(255, 255, 255), 0, 0, true);
}

void Reset_Fps()
{
	Shown = false;
}

} // namespace Gamma3
} // namespace Library
