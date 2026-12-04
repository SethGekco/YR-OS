#pragma once

// Not a test: the stage the wave 25b owner-draw window procedure tests run
// on. The windows are tests/w19a_windowworld.h's (W19a::Add, Handle, Log);
// this adds the calls those procedures make that the world does not
// answer (ValidateRect, the shims of ui/ownerdrawshims.h), a failure count
// with Check, and an element put into OwnerDraw::Dialogs for a window.
#include "w19a_windowworld.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ownerdrawshims.h"

#include <cstdio>
#include <string>

namespace W25wOd {

inline int Failures = 0;

inline void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++Failures;
	}
}

// The world reset (W19a::Reset), ValidateRect logged as "validate wN all"
// (or the rectangle), the drawing shifts of a 5-6-5 screen.
inline void Reset()
{
	W19a::Reset();
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		auto const * const box = static_cast<LTRBStruct const *>(rect);
		W19a::Log.push_back("validate " + W19a::Name(window) + " "
			+ (box != nullptr ? std::to_string(box->Left) + "," + std::to_string(box->Top) + ","
					+ std::to_string(box->Right) + "," + std::to_string(box->Bottom)
							  : std::string("all")));
		return 1;
	};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

inline void Uninstall()
{
	Platform::ValidateRectHandler = nullptr;
	Platform::UpdateRectHandler = nullptr;
	Platform::GetWindowHandler = nullptr;
	Platform::GetFocusHandler = nullptr;
	Platform::LockWindowUpdateHandler = nullptr;
	Platform::BringWindowToTopHandler = nullptr;
	Platform::WindowFromPointHandler = nullptr;
	Platform::ScreenToClientHandler = nullptr;
	W19a::Uninstall();
}

// A default element (the real constructor) put into Dialogs for `window`;
// the stored element answered.
inline OwnerDrawDialogElement * Enter(void * window, int controlType)
{
	OwnerDrawDialogElement element;
	element.ControlType = controlType;
	OwnerDraw::Dialogs.Insert(window, element);
	return OwnerDraw::Dialogs.Find(window);
}

} // namespace W25wOd
