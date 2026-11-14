// The owner-drawn dialogs laid out again for a new screen size (wave 16a):
// Game::ChangeVideoMode hands each dialog on the stack to
// UpdateControlPosition with the size it was laid out for.
#include "ui/ownerdraw.h"

#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/pending.h"

void * OwnerDraw::PositionedDialog = nullptr; // 0xAC48A8

// gamemd 0x60C4A0 OwnerDraw::UpdateControlPosition(HWND, OwnerDrawLayoutSize *)
void OwnerDraw::UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize)
{
	Platform::Move_Window(window, 0, 0, Drawing::RenderWidth, Drawing::RenderHeight, 0); // 0x7E1398; 0x8A00A4, 0x8A00A8
	PositionedDialog = window; // 0xAC48A8
	// The answer is not read.
	Platform::Enum_Child_Windows(window, &UpdateControlPositionProc, reinterpret_cast<std::intptr_t>(baseSize)); // 0x7E14E4; 0x60C0C0
}

// pending 0x60C0C0 OwnerDraw::UpdateControlPositionProc(HWND, LPARAM) (?)
int OwnerDraw::UpdateControlPositionProc(void * control, std::intptr_t baseSize)
{
	return Pending::Call<int>(0x60C0C0, control, baseSize);
}
