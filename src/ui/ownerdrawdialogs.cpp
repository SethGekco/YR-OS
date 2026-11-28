// The owner-drawn dialogs' per-window functions over the HWND dictionary
// (OwnerDraw::Dialogs) and the Win32 shims (wave 14a, dialog pass).
#include "ui/ownerdraw.h"

#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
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
	// FIX ListTextNegativeLength: for a length below -1 (LB_ERR) the
	// executable asks operator new for a negative size (a huge one: the
	// allocation fails); this takes one byte then (here and in every text
	// reader below).
	std::size_t const size = !Fixes::Enabled || length + 2 > 0 ? static_cast<std::size_t>(length + 2) : 1;
	char * const block = static_cast<char *>(::operator new(size)); // 0x7C8E17
	if constexpr (Fixes::Enabled) {
		// FIX ListTextBlockCleared: the executable does not clear the block,
		// so a list that writes nothing gives whatever the heap held
		// (garbage C++ cannot reproduce); this zeroes its first byte (here
		// and in every text reader below), an empty text then.
		block[0] = 0;
	}
	std::intptr_t const answer = Platform::Send_Message(list, 0x4B7, static_cast<std::uintptr_t>(index),
		reinterpret_cast<std::intptr_t>(block));
	*out = block; // 0x7B48D0
	::operator delete(block); // 0x7C8B3D
	return answer;
}

namespace {

// The block the item and window texts are read into (operator new
// 0x7C8E17 of `bytes`), not cleared; a negative size asked as it is (see
// FIX ListTextNegativeLength and ListTextBlockCleared, as in
// Get_List_Item_Text).
template<class Char>
Char * TextBlock(int bytes)
{
	std::size_t const size = !Fixes::Enabled || bytes >= static_cast<int>(sizeof(Char)) ? static_cast<std::size_t>(bytes) : sizeof(Char);
	Char * const block = static_cast<Char *>(::operator new(size));
	if constexpr (Fixes::Enabled) {
		block[0] = 0;
	}
	return block;
}

// The item text of a list or combo box (`lengthMessage` LB_GETTEXTLEN or
// CB_GETLBTEXTLEN, `textMessage` the owner-draw read): `out` released when
// the length is not above 0, the text read in all the same.
template<class Char, class Text>
std::intptr_t ItemText(void * control, int index, Text * out, unsigned lengthMessage, unsigned textMessage)
{
	int const length = static_cast<int>(Platform::Send_Message(control, lengthMessage, static_cast<std::uintptr_t>(index), 0)); // 0x7E14A4
	if (length <= 0) {
		out->ReleaseBuffer(); // 0x7B5340 / 0x7B7040
	}
	// length + 2 bytes narrow, 2 length + 4 wide.
	Char * const block = TextBlock<Char>(static_cast<int>(sizeof(Char)) * (length + 2));
	std::intptr_t const answer = Platform::Send_Message(control, textMessage, static_cast<std::uintptr_t>(index),
		reinterpret_cast<std::intptr_t>(block));
	*out = block; // 0x7B48D0 / 0x7B6880
	::operator delete(block); // 0x7C8B3D
	return answer;
}

// A control's own text: nothing read (0 answered) when the length is not
// above 0.
template<class Char, class Text>
std::intptr_t WindowText(void * window, Text * out, unsigned textMessage)
{
	int const length = static_cast<int>(Platform::Send_Message(window, 0x0E, 0, 0)); // WM_GETTEXTLENGTH; 0x7E14A4
	if (length <= 0) {
		out->ReleaseBuffer(); // 0x7B5340 / 0x7B7040
		return 0;
	}
	Char * const block = TextBlock<Char>(static_cast<int>(sizeof(Char)) * (length + 2));
	std::intptr_t const answer = Platform::Send_Message(window, textMessage, static_cast<std::uintptr_t>(length + 1),
		reinterpret_cast<std::intptr_t>(block));
	*out = block; // 0x7B48D0 / 0x7B6880
	::operator delete(block); // 0x7C8B3D
	return answer;
}

} // namespace

// gamemd 0x623F60 OwnerDraw::Get_List_Item_Wide_Text(HWND, int, WideWstring *) (?)
std::intptr_t OwnerDraw::Get_List_Item_Wide_Text(void * list, int index, WideWstring * out)
{
	return ItemText<WideChar>(list, index, out, 0x18A, 0x4B6); // LB_GETTEXTLEN
}

// gamemd 0x623FC0 OwnerDraw::Get_Combo_Item_Text(HWND, int, Wstring *) (?)
std::intptr_t OwnerDraw::Get_Combo_Item_Text(void * combo, int index, Wstring * out)
{
	return ItemText<char>(combo, index, out, 0x149, 0x4BD); // CB_GETLBTEXTLEN
}

// gamemd 0x624020 OwnerDraw::Get_Combo_Item_Wide_Text(HWND, int, WideWstring *) (?)
std::intptr_t OwnerDraw::Get_Combo_Item_Wide_Text(void * combo, int index, WideWstring * out)
{
	return ItemText<WideChar>(combo, index, out, 0x149, 0x4C3);
}

// gamemd 0x623E40 OwnerDraw::Get_Window_Text(HWND, Wstring *) (?)
std::intptr_t OwnerDraw::Get_Window_Text(void * window, Wstring * out)
{
	return WindowText<char>(window, out, 0x4B5);
}

// gamemd 0x623EA0 OwnerDraw::Get_Window_Wide_Text(HWND, WideWstring *) (?)
std::intptr_t OwnerDraw::Get_Window_Wide_Text(void * window, WideWstring * out)
{
	return WindowText<WideChar>(window, out, 0x4B3);
}

// gamemd 0x603DB0 OwnerDraw::SendFlag4E5(HWND, bool) (?)
void OwnerDraw::SendFlag4E5(void * window, bool flag)
{
	Platform::Send_Message(window, 0x4E5, 0, flag ? 1 : 0); // 0x7E14A4
}

// gamemd 0x603E40 OwnerDraw::SetTooltipVariant(HWND, int) (?)
void OwnerDraw::SetTooltipVariant(void * window, int variant)
{
	// The lookup of 0xAC1B00 inline (hash function 0xAC1B18).
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetTooltipVariant(variant); // +0xC0
	}
}

// gamemd 0x60CBA0 OwnerDraw::EnableTopPanelAnimation(HWND) (?)
void OwnerDraw::EnableTopPanelAnimation(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetHasTopPanelAnimation(true); // +0xD5
	}
}

// gamemd 0x60CC00 OwnerDraw::DisableTopPanelAnimation(HWND) (?)
void OwnerDraw::DisableTopPanelAnimation(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetHasTopPanelAnimation(false);
	}
}

#include "text/stringtable.h"

// gamemd 0x603F60 OwnerDraw::GetDialogTooltip(HWND, HWND) (?)
WideWstring OwnerDraw::GetDialogTooltip(void * dialog, void * control)
{
	TooltipQuery query{control, -1, WideWstring()}; // the text first (0x7B66C0)
	Platform::Send_Message(dialog, 0x4E9, 0, reinterpret_cast<std::intptr_t>(&query)); // 0x7E14A4
	return query.Text; // 0x7B6720, then 0x7B6760 on the query's
}

// gamemd 0x604060 OwnerDraw::GetTooltipString(HWND, HWND) (?)
WideWstring OwnerDraw::GetTooltipString(void * dialog, void * control)
{
	char const * const label = GetTooltipStringLabel(dialog, control); // 0x6040B0
	if (label != nullptr) {
		return WideWstring(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\ownrdraw.cpp", 0x7A5)); // 0x734E60; 0x7B66D0
	}
	return WideWstring(u""); // 0x887734
}

// gamemd 0x6247D0 OwnerDraw::Copy_List_Cell(NetShare::ListCell *, NetShare::ListCell const &) (?)
NetShare::ListCell * OwnerDraw::Copy_List_Cell(void * self, NetShare::ListCell const & other)
{
	// Kind, Label and Text (0x7B6720 each), Color, Image, Extra: the
	// member-wise copy.
	return new (self) NetShare::ListCell(other);
}

// gamemd 0x624460 OwnerDraw::Destroy_List_Cell(NetShare::ListCell *) (?)
void OwnerDraw::Destroy_List_Cell(NetShare::ListCell * cell)
{
	// Text (+0x08), then Label (+0x04): 0x7B6760 each.
	cell->~ListCell();
}

#include <cstring>

// gamemd 0x6244E0 OwnerDraw::ListCellArray::Clear() (?)
void OwnerDraw::ListCellArray::Clear()
{
	for (int i = 0; i < Count; ++i) {
		Items[i].~ListCell(); // +0x08, then +0x04 (0x7B6760)
	}
	Count = 0;
}

// gamemd 0x624810 OwnerDraw::ListCellArray::Grow() (?)
bool OwnerDraw::ListCellArray::Grow()
{
	if (Count < Capacity) {
		return false;
	}
	int const capacity = Count * 2 >= 10 ? Count * 2 : 10;
	std::size_t const bytes = static_cast<std::size_t>(capacity) * sizeof(NetShare::ListCell);
	void * const block = ::operator new(bytes); // 0x7C8E17 (not checked)
	std::memset(block, 0, bytes);
	if (Items != nullptr) {
		// The cells moved bytewise; the old block freed without destructors.
		std::memcpy(block, static_cast<void const *>(Items), static_cast<std::size_t>(Count) * sizeof(NetShare::ListCell));
	}
	::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
	Capacity = capacity;
	Items = static_cast<NetShare::ListCell *>(block);
	return true;
}

// gamemd 0x6248A0 OwnerDraw::ListCellArray::Shrink() (?)
bool OwnerDraw::ListCellArray::Shrink()
{
	if (Count * 3 > Capacity) {
		return false;
	}
	int const half = Capacity / 2; // cdq; sub; sar: toward zero
	int const capacity = half >= 10 ? half : 10;
	if (capacity >= Capacity) {
		return false;
	}
	void * const block = ::operator new(static_cast<std::size_t>(capacity) * sizeof(NetShare::ListCell)); // 0x7C8E17
	if (Items != nullptr) {
		std::memcpy(block, static_cast<void const *>(Items), static_cast<std::size_t>(Count) * sizeof(NetShare::ListCell));
	}
	::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
	Items = static_cast<NetShare::ListCell *>(block);
	Capacity = capacity;
	return true;
}
