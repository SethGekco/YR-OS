// The owner-drawn dialogs' per-window functions over the HWND dictionary
// (OwnerDraw::Dialogs) and the Win32 shims (wave 14a, dialog pass).
#include "ui/ownerdraw.h"

#include "platform/windowops.h"

// gamemd 0x603D30 OwnerDraw::SetStaticPCX(HWND, Surface*) (?)
void OwnerDraw::SetStaticPCX(void * window, Surface * picture)
{
	// The dictionary lookup is inline in the executable (the bucket walk
	// of 0xAC1B00, hash function 0xAC1B18).
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return;
	}
	element->StaticDrawMode = 2;    // +0x70  PCX
	element->ControlImage = picture; // +0x14
	Platform::Invalidate_Rect(window, nullptr, 1); // 0x7E149C
}
