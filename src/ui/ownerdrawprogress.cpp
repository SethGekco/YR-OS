// The owner-drawn progress bar's window procedure (wave 25b; ui/ownerdraw.h).

#include "platform/systemcall.h"
#include "ui/ownerdraw.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"

namespace {

// The progress bar's fields in its element (named by behavior).
int const ProgressLow = 0xE8;      // (?) the range's low end
int const ProgressHigh = 0xEC;     // (?) the range's high end
int const ProgressPosition = 0xF0; // (?) the position

} // namespace

// gamemd 0x61D6D0 OwnerDraw::ProgressHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::ProgressHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	LTRBStruct display; // what the stack held when the call fails (see FIX ProgressRectUnset)
	if constexpr (Fixes::Enabled) {
		// FIX ProgressRectUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for the display rectangle when
		// GetDisplayRect fails; this makes it zero.
		display = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &display); // 0x775690, for every message
	// The lookup of 0xAC1B00 inline (its hash through 0xAC1B18).
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return 0;
	}
	switch (message) {
	case 0x401: { // PBM_SETRANGE
		auto const range = static_cast<unsigned>(lParam);
		element->SetWord(ProgressLow, static_cast<int>(range & 0xFFFF));
		element->SetWord(ProgressHigh, static_cast<int>(range >> 16));
		return 0;
	}
	case 0x402: { // PBM_SETPOS
		int position = static_cast<int>(wParam);
		if (position < element->Word(ProgressLow)) {
			position = element->Word(ProgressLow);
		}
		if (position > element->Word(ProgressHigh)) {
			position = element->Word(ProgressHigh);
		}
		element->SetWord(ProgressPosition, position);
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		return 0;
	}
	case 0xF: { // WM_PAINT
		int const width = display.Right - display.Left + 1;
		int const height = display.Bottom - display.Top + 1;
		RectangleStruct const place{display.Left, display.Top, width, height};
		RectangleStruct const whole{0, 0, width, height};
		Surface * picture = element->CacheSurface; // +0x10
		if (picture == nullptr) {
			// operator new(0x20) and the BSurface constructor inline; the
			// executable keeps a failed allocation's null and calls
			// through it.
			picture = new BSurface(width, height);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			picture->CopyFromPart(&whole, DSurface::Alternate, &place, false, true); // slot 2; 0x887310
		}
		DSurface::Alternate->CopyFromPart(&place, picture, &whole, false, true); // slot 2
		int const high = element->Word(ProgressHigh);
		int const low = element->Word(ProgressLow);
		int const position = element->Word(ProgressPosition);
		int share;
		if constexpr (Fixes::Enabled) {
			// FIX ProgressZeroRange: the executable divides by the range's
			// width (idiv), a fault for an empty range; this draws nothing
			// of the bar then.
			share = high != low ? (position << 16) / (high - low) : 0;
		} else {
			share = (position << 16) / (high - low); // quirk kept: the position is not taken from the low end
		}
		// Red, its blue and green parts shifted as the other channels.
		unsigned const red = ((0u >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
			| ((0u >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
			| static_cast<unsigned>((0xFF >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));
		RectangleStruct bar = place;
		BlendGradientRect(&bar, DSurface::Alternate, static_cast<unsigned short>(red), share); // 0x6217E0
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}
	case 0x497:
		element->SetWord(ProgressHigh, 100);
		return 0;
	default:
		return 0;
	}
}
