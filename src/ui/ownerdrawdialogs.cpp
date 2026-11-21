// The owner-drawn dialogs' per-window functions over the HWND dictionary
// (OwnerDraw::Dialogs) and the Win32 shims (wave 14a, dialog pass).
#include "ui/ownerdraw.h"

#include "graphics/surface.h"
#include "platform/windowops.h"
#include "ui/netshare.h"

#include <new>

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

#include "platform/window.h"

// gamemd 0x603DD0 OwnerDraw::SendFlag4E6(HWND, bool) (?)
void OwnerDraw::SendFlag4E6(void * window, bool flag)
{
	// The flag's low byte (and 0xFF on EDX) as lParam.
	Platform::Send_Message(window, 0x4E6, 0, flag ? 1 : 0); // 0x7E14A4
}

// gamemd 0x608380 OwnerDraw::EnableOpenAnimation(HWND) (?)
void OwnerDraw::EnableOpenAnimation(void * window)
{
	// The lookup of 0xAC1B00 inline (hash function 0xAC1B18).
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetHasOpenAnimation(true); // +0xBD
	}
}

// gamemd 0x6083E0 OwnerDraw::DisableOpenAnimation(HWND) (?)
void OwnerDraw::DisableOpenAnimation(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetHasOpenAnimation(false);
	}
}

// gamemd 0x608440 OwnerDraw::MarkDialog(HWND) (?)
void OwnerDraw::MarkDialog(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetUnknown0D4(true); // +0xD4
	}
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

// gamemd 0x600630 OwnerDraw::Construct_List_Cell(NetShare::ListCell *) (?)
NetShare::ListCell * OwnerDraw::Construct_List_Cell(void * self)
{
	// The two texts made first (0x7B66C0 each), then the words.
	NetShare::ListCell * const cell = new (self) NetShare::ListCell{0, WideWstring(), WideWstring(), -1, nullptr, -1};
	return cell;
}

// gamemd 0x623F00 OwnerDraw::Get_List_Item_Text(HWND, int, Wstring *) (?)
std::intptr_t OwnerDraw::Get_List_Item_Text(void * list, int index, Wstring * out)
{
	int const length = static_cast<int>(Platform::Send_Message(list, 0x18A, static_cast<std::uintptr_t>(index), 0)); // LB_GETTEXTLEN; 0x7E14A4
	if (length <= 0) {
		out->ReleaseBuffer(); // 0x7B5340
	}
	// Deliberate change: a length below -1 (LB_ERR) would ask operator new
	// for a negative size; one byte is taken then.
	std::size_t const size = length + 2 > 0 ? static_cast<std::size_t>(length + 2) : 1;
	char * const block = static_cast<char *>(::operator new(size)); // 0x7C8E17
	// Deliberate change: the block is not cleared in the executable; its
	// first byte is zeroed here, so a list that writes nothing gives an
	// empty text rather than whatever the heap held.
	block[0] = 0;
	std::intptr_t const answer = Platform::Send_Message(list, 0x4B7, static_cast<std::uintptr_t>(index),
		reinterpret_cast<std::intptr_t>(block));
	*out = block; // 0x7B48D0
	::operator delete(block); // 0x7C8B3D
	return answer;
}
