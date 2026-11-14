// The owner-drawn dialogs' per-window functions over the HWND dictionary
// (OwnerDraw::Dialogs) and the Win32 shims (wave 14a, dialog pass).
#include "ui/ownerdraw.h"

#include "graphics/surface.h"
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

int OwnerDraw::CacheSurfaceCount = 0; // 0xAC48B4

// gamemd 0x6223C0 OwnerDraw::FreeCacheSurface(HWND) (?)
void OwnerDraw::FreeCacheSurface(void * dialog)
{
	// The lookup of 0xAC1B00 inline (hash function 0xAC1B18).
	OwnerDrawDialogElement * const element = Dialogs.Find(dialog);
	if (element == nullptr || element->CacheSurface == nullptr) { // +0x10
		return;
	}
	delete element->CacheSurface; // slot 0 with 1
	element->CacheSurface = nullptr;
	--CacheSurfaceCount;
}
