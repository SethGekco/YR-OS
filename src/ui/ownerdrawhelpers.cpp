// The subclassed controls' helpers (wave 24d, dialogs): the tab order,
// DefaultHandler's message table, a static's animation step, the edit's
// text, the scroll arrows, the list box's rows and arrays, a dialog
// node's deleting destructor and a rectangle's inset. Their callers, the
// window procedures (OwnerDraw::DefaultHandler and the others), are not in
// the ledger and not converted.
#include "ui/ownerdraw.h"

#include "graphics/surface.h"
#include "platform/dialogcontrol.h"
#include "platform/ime.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/pcx.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

// gamemd 0x600C70 OwnerDraw::Focus_Next_Tab_Item(HWND, bool) (?)
bool OwnerDraw::Focus_Next_Tab_Item(void * control, bool previous)
{
	void * const parent = Platform::Get_Parent(control); // 0x7E14EC
	void * const next = Platform::Get_Next_Dialog_Tab_Item(parent, control, previous ? 1 : 0); // 0x7E14F0, DL zero-extended
	if (next != control) {
		Platform::Set_Focus(next); // 0x7E13CC
		return true;
	}
	return false;
}

// gamemd 0x600670 OwnerDraw::Hash_Message_Key(MessageKey const &) (?)
unsigned OwnerDraw::Hash_Message_Key(MessageKey const & key)
{
	// imul of the two words: the window's (+0x04) times the message's.
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key.Window)) * key.Message;
}

// gamemd 0x600680 OwnerDraw::MessageKey::operator==(MessageKey const &) const (?)
bool OwnerDraw::MessageKey::operator==(MessageKey const & other) const
{
	return other.Window == Window && other.Message == Message;
}

// DefaultHandler's table's out-of-line members (its constructor 0x610DD0
// and lookups are inline in DefaultHandler: ui/ownerdrawdefault.cpp).
// gamemd 0x625090 Dictionary<MessageKey, bool>::Remove(MessageKey const &, bool *) (?)
template bool Dictionary<OwnerDraw::MessageKey, bool>::Remove(OwnerDraw::MessageKey const &, bool *);
// gamemd 0x6252F0 Dictionary<MessageKey, bool>::Expand() (?)
template void Dictionary<OwnerDraw::MessageKey, bool>::Expand();
// gamemd 0x625390 Dictionary<MessageKey, bool>::KeyHash(MessageKey const &) const (?)
template unsigned Dictionary<OwnerDraw::MessageKey, bool>::KeyHash(OwnerDraw::MessageKey const &) const;
// gamemd 0x6258E0 Dictionary<MessageKey, bool>::Shrink() (?)
void OwnerDraw::Shrink_Message_Keys(Dictionary<MessageKey, bool> & table)
{
	if (static_cast<unsigned>(table.MinTableSize) < table.TableSize && !table.KeepSize) { // jbe; cmp byte 1
		table.Shrink();
	}
}

// gamemd 0x6033F0 OwnerDraw::Static_Animation_Interval(HWND, HWND) (?)
int OwnerDraw::Static_Animation_Interval(void * dialog, void * control)
{
	// The dialog's DialogID (+0x6C of its entry), the lookup inline.
	int dialogId = 0;
	if (OwnerDrawDialogElement const * const element = Dialogs.Find(dialog)) { // 0xAC1B00
		dialogId = element->DialogID;
	}
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	switch (dialogId) {
	case 0x94: case 0xD8: case 0xF5: case 0xE2: case 0xD5: case 0x101: case 0x129: case 0xD7: case 0xBB:
	case 0x100: case 0xD6: case 0x125: case 0x122: case 0x112: case 0xE7: case 0x116: case 0x11D: case 0x11C:
	case 0xFE: case 0x10F: case 0x117: case 0x114: case 0xE6: case 0xF3: case 0xF4: case 0x2BC: case 0x10E:
	case 0x108: case 0xBC6: case 0xBC7:
		if (id == 0x71C) {
			return 100;
		}
		break;
	default:
		break;
	}
	if (dialogId == 0x94) {
		return id == 0x6EA || id == 0x6EC || id == 0x6EB ? 100 : 0;
	}
	if (dialogId == 0x103 || dialogId == 0xBC7) {
		return id == 0x72B ? 100 : 0;
	}
	if (dialogId == 0xC4 && id == 0x7A9) {
		return 0x32;
	}
	return 0;
}

namespace {

// _mbsnbcnt (0x7CBB8D): the bytes of the first `count` characters of
// `text` (fewer at its terminator). Modelling: the runtime reads lead
// bytes from the code page's table; this port's code page has none (one
// byte, one character), as in ui/ownerdrawime.cpp.
int Mbs_Byte_Count(char const * text, unsigned count)
{
	unsigned bytes = 0;
	while (bytes < count && text[bytes] != '\0') {
		++bytes;
	}
	return static_cast<int>(bytes);
}

// wcslen (0x7CA405) on 16-bit units.
int Wide_Length(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x6149B0 OwnerDraw::Edit_Text(HWND, WideChar *, int, int *) (?)
int OwnerDraw::Edit_Text(void * edit, WideChar * out, int size, int * caret)
{
	// The control's own procedure: its entry in DialogProcs (0xAC1B48),
	// the lookup inline; 0 without one.
	std::uintptr_t procedure = 0;
	if (std::uintptr_t const * const found = DialogProcs.Find(edit)) {
		procedure = *found;
	}
	char text[0x400];
	text[0] = '\0';
	Platform::Call_Window_Proc(procedure, edit, 0xD, 0x400, reinterpret_cast<std::intptr_t>(text)); // WM_GETTEXT; 0x7E1488
	unsigned selection = 0;
	if (caret != nullptr) {
		int start = 0;
		int end = 0;
		std::intptr_t const answer = Platform::Call_Window_Proc(procedure, edit, 0xB0,
			reinterpret_cast<std::uintptr_t>(&end), reinterpret_cast<std::intptr_t>(&start)); // EM_GETSEL
		selection = static_cast<unsigned>(answer) >> 16;
	}
	out[0] = 0;
	Platform::Multi_Byte_To_Wide(text, -1, out, size); // MultiByteToWideChar(CP_ACP, 0) 0x7E11C4
	if (caret != nullptr) {
		*caret = Mbs_Byte_Count(text, selection); // 0x7CBB8D
	}
	if (size > 0) {
		out[size - 1] = 0;
	}
	// A zeroed block of length * 2 + 6 bytes (operator new) takes the text
	// without its CRs and LFs; when any was taken out, CR LF (0x835950) is
	// put at its end. The block is copied back (wcscpy) and freed.
	int const length = Wide_Length(out);
	std::size_t const bytes = static_cast<std::size_t>(length) * 2 + 6;
	auto * const block = static_cast<WideChar *>(::operator new(bytes)); // 0x7C8E17 (not checked)
	std::memset(block, 0, bytes);
	int kept = 0;
	for (int i = 0; i < length; ++i) {
		if (out[i] != u'\r' && out[i] != u'\n') {
			block[kept++] = out[i];
		}
	}
	if (length > 0 && kept != length) {
		block[kept] = u'\r'; // wcscat 0x7CA45F of L"\r\n"
		block[kept + 1] = u'\n';
		block[kept + 2] = 0;
	}
	int n = 0;
	do {
		out[n] = block[n]; // wcscpy 0x7CA489
	} while (block[n++] != 0);
	::operator delete(block); // 0x7C8B3D
	return Wide_Length(out);
}

// gamemd 0x620720 OwnerDraw::Draw_Scroll_Arrow(Surface *, RectangleStruct const *, bool, bool, bool) (?)
void OwnerDraw::Draw_Scroll_Arrow(Surface * surface, RectangleStruct const * rect, bool up, bool pressed, bool framed)
{
	if (surface == nullptr) {
		return;
	}
	char const state = pressed ? 'p' : 'r';
	char name[0x20];
	std::snprintf(name, sizeof name, up ? "guparrow%c.pcx" : "gdnarrow%c.pcx", state); // 0x8363E0, 0x8363D0; sprintf 0x7C8EF4
	Surface * const picture = PCX::Instance.GetSurface(name + (framed ? 0 : 1), nullptr); // 0xAC4848; 0x6BA140
	if (picture == nullptr) {
		return;
	}
	// The rectangle's corner with the picture's size, and the whole
	// picture (its width and height asked twice, slots 31 and 32).
	RectangleStruct to = *rect;
	to.Width = picture->GetWidth();
	to.Height = picture->GetHeight();
	RectangleStruct from{0, 0, 0, 0};
	from.Width = picture->GetWidth();
	from.Height = picture->GetHeight();
	surface->CopyFromPart(&to, picture, &from, false, true); // slot 2 (+0x08)
}

// gamemd 0x6255F0 OwnerDraw::Copy_List_Row(void *, ListRow const &) (?)
OwnerDraw::ListRow * OwnerDraw::Copy_List_Row(void * self, ListRow const & other)
{
	auto * const row = static_cast<ListRow *>(self);
	row->Item = other.Item;
	row->Data = other.Data;
	row->Cells.Count = 0;
	row->Cells.Capacity = 0;
	row->Cells.Items = nullptr;
	// The local cell: Kind 0, its two texts made empty (0x7B66C0 each),
	// Color -1, Image null, Extra -1.
	NetShare::ListCell cell{0, WideWstring(), WideWstring(), -1, nullptr, -1};
	// The array's assignment inline: its made cells destroyed (none yet),
	// then each of `other`'s put at the end.
	row->Cells.Clear();
	for (int i = 0; i < other.Cells.Count; ++i) {
		NetShare::ListCell const & from = other.Cells.Items[i];
		cell.Kind = from.Kind;
		cell.Label = from.Label; // 0x7B68E0
		cell.Text = from.Text;
		cell.Color = from.Color;
		cell.Image = from.Image;
		cell.Extra = from.Extra;
		int const at = row->Cells.Count;
		if (row->Cells.Capacity <= at) {
			row->Cells.Grow(); // 0x624810
		}
		if (row->Cells.Capacity <= row->Cells.Count) {
			row->Cells.Grow();
		}
		// (The insertion's move of the cells after `at`, 0x7CA090, never
		// runs: `at` is the count.)
		// (The placement's test of the cell's address against null is
		// left out: after Grow the block is there.)
		Copy_List_Cell(row->Cells.Items + at, cell); // 0x6247D0
		++row->Cells.Count;
	}
	return row; // the local cell's texts destroyed (0x7B6760 twice)
}

// The arrays' members, one instantiation for each copy.
template<class T>
bool OwnerDraw::CountedArray<T>::Grow()
{
	if (Count < Capacity) {
		return false;
	}
	int const capacity = Count * 2 >= 10 ? Count * 2 : 10;
	std::size_t const bytes = static_cast<std::size_t>(capacity) * sizeof(T);
	void * const block = ::operator new(bytes); // 0x7C8E17 (not checked)
	std::memset(block, 0, bytes);
	if (Items != nullptr) {
		std::memcpy(block, static_cast<void const *>(Items), static_cast<std::size_t>(Count) * sizeof(T));
	}
	::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
	Capacity = capacity;
	Items = static_cast<T *>(block);
	return true;
}

template<class T>
bool OwnerDraw::CountedArray<T>::Shrink()
{
	if (Capacity < Count * 3) {
		return false;
	}
	int const half = Capacity / 2; // cdq; sub; sar: toward zero
	int const capacity = half >= 10 ? half : 10;
	if (capacity >= Capacity) {
		return false;
	}
	void * const block = ::operator new(static_cast<std::size_t>(capacity) * sizeof(T)); // 0x7C8E17
	if (Items != nullptr) {
		std::memcpy(block, static_cast<void const *>(Items), static_cast<std::size_t>(Count) * sizeof(T));
	}
	::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
	Items = static_cast<T *>(block);
	Capacity = capacity;
	return true;
}

// gamemd 0x6253B0 OwnerDraw::CountedArray<int>::Grow() (?)
template bool OwnerDraw::CountedArray<int>::Grow();
// gamemd 0x625440 OwnerDraw::CountedArray<int>::Shrink() (?)
template bool OwnerDraw::CountedArray<int>::Shrink();
// gamemd 0x625990 OwnerDraw::CountedArray<HWND>::Grow() (?)
template bool OwnerDraw::CountedArray<void *>::Grow();
// (CountedArray<HWND>::Shrink has no copy of its own: inline in
// DefaultHandler, 0x610CA0.)
template bool OwnerDraw::CountedArray<void *>::Shrink();
// gamemd 0x625A20 OwnerDraw::CountedArray<ListRow>::Grow() (?)
template bool OwnerDraw::CountedArray<OwnerDraw::ListRow>::Grow();
// gamemd 0x6254D0 OwnerDraw::CountedArray<ListRow>::Shrink() (?)
template bool OwnerDraw::CountedArray<OwnerDraw::ListRow>::Shrink();

// gamemd 0x625560 OwnerDraw::Delete_Dialog_Node(Dictionary<HWND, OwnerDrawDialogElement>::Node *, unsigned) (?)
void OwnerDraw::Delete_Dialog_Node(Dictionary<void *, OwnerDrawDialogElement>::Node * node, unsigned flags)
{
	node->~Node(); // ~OwnerDrawDialogElement inline (0x6233A0's steps)
	if ((flags & 1) != 0) {
		::operator delete(static_cast<void *>(node)); // 0x7C8B3D
	}
}

// gamemd 0x72AA10 OwnerDraw::Inset_Rect(RectangleStruct *, int, int) (?)
void OwnerDraw::Inset_Rect(RectangleStruct * rect, int dx, int dy)
{
	rect->X += dx;
	rect->Y += dy;
	rect->Width -= dx * 2;
	rect->Height -= dy * 2;
}

// gamemd 0x623730 OwnerDrawDialogElement::Assign_Unchecked(OwnerDrawDialogElement const &) (?)
void OwnerDrawDialogElement::Assign_Unchecked(OwnerDrawDialogElement const & other)
{
	if constexpr (Fixes::Enabled) {
		// FIX self-assign-unchecked: the executable copies an element given
		// itself, freeing its text before copying from it; this does
		// nothing for it, as operator= (0x623610) does.
		if (this == &other) {
			return;
		}
	}
	ListNode * const list = List;               // +0x34
	WideChar * const text = TextBuffer;          // +0x28
	WideWstring * const editText = NewEditText;  // +0x3C
	// The element's 0x200 bytes (rep movsd, 0x80 words): the whole object
	// here, its pointers at their native width.
	std::memmove(static_cast<void *>(this), static_cast<void const *>(&other), sizeof(OwnerDrawDialogElement));
	NewEditText = editText;
	TextBuffer = text;
	List = list;
	SetTextBuffer(other.TextBuffer); // inline: other's +0x28 read after the copy
	CopyList(other.List);            // inline
}
