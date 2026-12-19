// The owner-drawn hot key control's window procedure (wave 25b;
// ui/ownerdraw.h).

#include "platform/systemcall.h"
#include "ui/ownerdraw.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"

// gamemd 0x61ECA0 OwnerDraw::HotkeyHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::HotkeyHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x14) { // WM_ERASEBKGND
		return 1;
	}
	if (message == 0x85) { // WM_NCPAINT
		return 0;
	}
	if (message != 0xF) {
		// The old procedure (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60).
		std::uintptr_t const * const found = DialogProcs.Find(window);
		return Platform::Call_Window_Proc(found != nullptr ? *found : 0, window, message, wParam, lParam); // 0x7E1488
	}

	// WM_PAINT.
	LTRBStruct display; // what the stack held when the call fails (see FIX HotkeyRectUnset)
	if constexpr (Fixes::Enabled) {
		// FIX HotkeyRectUnset: the executable reads its stack (garbage C++
		// cannot reproduce) for the display rectangle when GetDisplayRect
		// fails; this makes it zero.
		display = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &display); // 0x775690
	int const width = display.Right - display.Left + 1;
	int const height = display.Bottom - display.Top + 1;
	RectangleStruct place{display.Left, display.Top, width, height};
	RectangleStruct const whole{0, 0, width, height};
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return 0;
	}
	if (element->CacheSurface == nullptr) { // +0x10
		// operator new(0x20) and the BSurface constructor inline; the
		// executable keeps a failed allocation's null and calls through
		// it. The screen under the control saved once.
		Surface * const picture = new BSurface(width, height);
		element->CacheSurface = picture;
		++CacheSurfaceCount; // 0xAC48B4
		picture->CopyFromPart(&whole, DSurface::Alternate, &place, false, true); // slot 2; 0x887310
	}
	// The key's name (HKM_GETHOTKEY; its low word), into 0x40 characters.
	WideChar text[0x40];
	auto const key = static_cast<unsigned short>(Platform::Send_Message(window, 0x402, 0, 0)); // 0x7E14A4
	UI::GetKeyboardKeyString(key, text); // 0x61EF70
	if (element->CacheSurface != nullptr) {
		DSurface::Alternate->CopyFromPart(&place, element->CacheSurface, &whole, false, true);
	}
	DrawBeveledBorder(DSurface::Alternate, &place, 2, -1); // 0x6208F0; -1: DefaultBorderColor
	std::size_t length = 0; // wcslen (0x7CA405)
	while (text[length] != 0) {
		++length;
	}
	if (length != 0) {
		LTRBStruct inside{display.Left + 4, display.Top + 4, display.Right - 4, display.Bottom - 4};
		// The executable also pushes 0x24, a fourth stack argument
		// DrawPlainText does not read.
		DrawPlainText(DSurface::Alternate, text, &inside, element->Font, PrimaryTextColor); // 0x620F60; +0x64, 0xAC18A4
	}
	Platform::Validate_Rect(window, nullptr); // 0x7E1478
	return 0;
}
