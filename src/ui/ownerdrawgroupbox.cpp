// The owner-drawn group box's window procedure (wave 26, w26c17;
// ui/ownerdraw.h).
//
// Converted from the disassembly: the pseudocode loses the loop's stack
// rectangles and points. The executable's body runs from 0x61E700 to
// 0x61EC93 (HotkeyHandler follows at 0x61ECA0).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"

#include <cstdint>

namespace {

// A COLORREF as a pixel of the display (the shifts at 0x8A0DD0, in line):
// -1 stays -1.
unsigned PixelOf(unsigned colorRef)
{
	if (colorRef == 0xFFFFFFFFu) {
		return 0xFFFFFFFFu;
	}
	unsigned const red = colorRef & 0xFF;
	unsigned const green = (colorRef >> 8) & 0xFF;
	unsigned const blue = (colorRef >> 16) & 0xFF;
	return ((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| ((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
		| static_cast<unsigned>(static_cast<int>(red) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
}

// The empty wide string the executable uses for a box without text
// (0x887734).
WideChar const EmptyText[1] = {0};

} // namespace

// gamemd 0x61E700 OwnerDraw::GroupBoxButtonHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::GroupBoxButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x14) { // WM_ERASEBKGND
		return 1;
	}
	if (message == 0x85) { // WM_NCPAINT
		return 0;
	}
	if (message != 0xF) {
		// The control's own procedure (DialogProcs, inline: 0xAC1B48, hash
		// 0xAC1B60; 0 without one), its answer answered.
		std::uintptr_t const * const found = DialogProcs.Find(window);
		return Platform::Call_Window_Proc(found != nullptr ? *found : 0, window, message, wParam, lParam); // 0x7E1488
	}

	// WM_PAINT: nothing (not even ValidateRect) for a window not in
	// Dialogs (its Find, 0x624760, out of line).
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return 0;
	}
	WideChar const * const text = element->TextBuffer != nullptr ? element->TextBuffer : EmptyText; // +0x28
	LTRBStruct display; // what the stack held when the call fails (see FIX GroupBoxRectUnset)
	if constexpr (Fixes::Enabled) {
		// FIX GroupBoxRectUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for the display rectangle when
		// GetDisplayRect fails; this makes it zero.
		display = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &display); // 0x775690
	int const left = display.Left;
	int const top = display.Top;
	int const right = display.Right;
	int const bottom = display.Bottom;
	// The frame's top runs through the middle of the font's line (its
	// LineHeight halved toward zero).
	int const middle = element->Font->LineHeight / 2 + top; // +0x64, +0x1C; cdq / sub / sar
	// The title's width in the element's font, wrapped at the box's width
	// (its height is not read).
	int textWidth = 0;
	int textHeight = 0;
	element->Font->GetTextDimension(text, &textWidth, &textHeight, right - left); // 0x433CF0
	// The title in BitFont::Instance (no font given) 10 right of the
	// corner, in the box's width and height, no alignment.
	RectangleStruct title{left + 10, top, right - left, bottom - top};
	std::size_t length = 0; // wcslen (0x7CA405)
	while (text[length] != 0) {
		++length;
	}
	unsigned ink = PrimaryTextColor; // 0xAC18A4
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [UISettings] Color.Groupbox.Text= (Ares 0.2).
		ink = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Groupbox, ink);
	}
	PrintTextFixedLength(ink, nullptr, &title, text, static_cast<int>(length), 0, 0, DSurface::Alternate, 0); // 0x6211D0; 0x887310

	// Two rings, light outside and shadow inside on the top and left and
	// the other way round on the bottom and right (the stack pair at
	// esp+0x38 and esp+0x3C read upward for the one side and downward for
	// the other). The corners where light meets shadow take the
	// COLORREFs' average channel by channel, each sum halved toward zero
	// (it has no top byte, so it is never the -1 the body tests).
	unsigned const shadowRef = BevelShadowColor; // 0xAC1B94
	unsigned const lightRef = BevelLightColor;   // 0xAC1B98
	unsigned const ring[2] = {PixelOf(lightRef), PixelOf(shadowRef)};
	unsigned const average = (((shadowRef & 0xFF) + (lightRef & 0xFF)) / 2 & 0xFF)
		+ (((shadowRef & 0xFF0000) + (lightRef & 0xFF0000)) / 2 & 0xFF0000)
		+ (((shadowRef & 0xFF00) + (lightRef & 0xFF00)) / 2 & 0xFF00);
	// The gap the title leaves in the top line: from 8 right of the
	// corner to the title's width (12 more once a title has a width) right
	// of it. Set in the first ring, kept for the second.
	int gap = 0;
	for (int i = 0; i < 2; ++i) {
		unsigned const outer = ring[i];
		int const row = middle + i;
		if (text[0] == 0) { // wcslen, each ring
			Point2D const start{left + i, row};
			Point2D const end{right - i - 1, row};
			DSurface::Alternate->DrawLine(&start, &end, outer); // 0x887310, slot 12
		} else {
			Point2D const start{left + i, row};
			Point2D const end{left + 8, row};
			DSurface::Alternate->DrawLine(&start, &end, outer);
			if (textWidth != 0) {
				gap = 0xC;
			}
			// Quirk kept: the title is drawn 10 right of the corner, the
			// line goes on its width plus 12 right of the corner.
			Point2D const rest{left + textWidth + gap, row};
			Point2D const restEnd{right - i - 1, row};
			DSurface::Alternate->DrawLine(&rest, &restEnd, outer);
		}
		Point2D const leftStart{left + i, row + 1};
		Point2D const leftEnd{left + i, bottom - i - 1};
		DSurface::Alternate->DrawLine(&leftStart, &leftEnd, outer);
		unsigned const inner = ring[1 - i];
		Point2D const bottomStart{left + i, bottom - i - 1};
		Point2D const bottomEnd{right - i - 1, bottom - i - 1};
		DSurface::Alternate->DrawLine(&bottomStart, &bottomEnd, inner);
		Point2D const rightStart{right - i - 1, row};
		Point2D const rightEnd{right - i - 1, bottom - i - 2};
		DSurface::Alternate->DrawLine(&rightStart, &rightEnd, inner);
		unsigned const corner = average == 0xFFFFFFFFu ? 0xFFFFFFFFu : PixelOf(average);
		Point2D const topRight{right - i - 1, row};
		DSurface::Alternate->SetPixel(&topRight, corner); // slot 9
		Point2D const bottomLeft{left + i, bottom - i - 1};
		DSurface::Alternate->SetPixel(&bottomLeft, corner);
	}
	Platform::Validate_Rect(window, nullptr); // 0x7E1478
	return 0;
}
