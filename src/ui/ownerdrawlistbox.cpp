// The owner-drawn list box's window procedure (wave 25b; ui/ownerdrawhandlers2.h).
//
// The executable's body runs from 0x618D40 to 0x61C4FB. Ghidra cut it:
// FUN_00619E80 starts inside the `mov 0x8(%ebp),%ecx` at 0x619E7E (the
// end of LB_DELETESTRING's loop over the columns), FUN_0061B530 inside the
// `mov 0x2d4c(%esp),%ebx` at 0x61B52E (the insert and add messages, from
// the stock procedure's answer on), and the code from 0x61BBF8 (the end
// every message shares: the scroll bar made or destroyed, the stock
// procedure called, the arrays freed again after WM_NCDESTROY, ret 0x10)
// is a gap row; its five jump tables and their index tables follow at
// 0x61C4FC-0x61C689. All of it is here, converted from the disassembly
// (the _alloca_probe frame of 0x2D2C bytes made Ghidra lose the stack).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdrawhandlers2.h"
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/gdi.h"
#include "platform/gdiwindow.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wcsicmp.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "text/convert.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdrawshims.h"
#include "ui/pcx.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"

#include <cstring>
#include <new>
#include <unordered_map>

namespace {

using OwnerDraw::CountedArray;
using OwnerDraw::ListBoxPointers;
using OwnerDraw::ListCellArray;
using OwnerDraw::ListRow;
using ListNode = OwnerDrawDialogElement::ListNode;

// The list box's words in its element (named by behavior).
int const ListTopIndex = 0xF0; // (?) the first item shown (LB_GETTOPINDEX)
int const ListCurrent = 0xF4;  // (?) the selected item of a single-selection list, -1 none

int const WsDisabled = 0x08000000;
int const LbsMultipleSel = 0x8;
int const LbsNoSel = 0x4000;

// The text buffers of the frame: an item's text (0x13C, 0x200 characters;
// four more here for the "..." the cutting appends past a text of 0x1FF:
// the executable writes them into the next buffer of its frame) and a
// narrow text widened for the find messages (0x53C, 0x1400 characters,
// one more here: see FIX ListBoxFindTextOverrun).
int const ItemTextSize = 0x200;
int const WideTextSize = 0x1400;

std::unordered_map<void *, ListBoxPointers> & PointerTable()
{
	static std::unordered_map<void *, ListBoxPointers> table;
	return table;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return Platform::Send_Message(window, message, wParam, lParam); // 0x7E14A4
}

int SendInt(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return static_cast<int>(Send(window, message, wParam, lParam));
}

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
}

// A COLORREF as a pixel, as the body inlines it: -1 stays -1; red, green
// and blue each shifted right and then left by the Drawing shifts.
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

// A colour of three components made a pixel inline (sar for each).
unsigned Pixel(int red, int green, int blue)
{
	return static_cast<unsigned>((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| static_cast<unsigned>((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
		| static_cast<unsigned>((red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));
}

// The runtime's wide string calls the body makes (wcslen 0x7CA405, wcscpy
// 0x7CA489, wcsncpy 0x7CA422, wcscat 0x7CA45F, _wcsnicmp 0x7DDE80).
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

void WideCopy(WideChar * to, WideChar const * from)
{
	while ((*to++ = *from++) != 0) {
	}
}

// wcscpy into a buffer of `size` characters. Quirk not reproducible: the
// executable's copy runs on past the buffer (its frame) for a longer text;
// it stops at the end here.
void WideCopyBounded(WideChar * to, WideChar const * from, int size)
{
	int i = 0;
	for (; i < size - 1 && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	to[i] = 0;
}

// wcsncpy: at most `count` characters, the rest of them zeros.
void WideCopyN(WideChar * to, WideChar const * from, int count)
{
	int i = 0;
	for (; i < count && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	for (; i < count; ++i) {
		to[i] = 0;
	}
}

void WideAppend(WideChar * to, WideChar const * from)
{
	WideCopy(to + WideLength(to), from);
}

int WideCompareNoCaseN(WideChar const * left, WideChar const * right, int count)
{
	for (int i = 0; i < count; ++i) {
		int a = left[i];
		int b = right[i];
		if (a >= 'A' && a <= 'Z') {
			a += 'a' - 'A';
		}
		if (b >= 'A' && b <= 'Z') {
			b += 'a' - 'A';
		}
		if (a != b) {
			return a - b;
		}
		if (a == 0) {
			return 0;
		}
	}
	return 0;
}

// The items shown in `pixels` of `height` each (idiv).
int RowsIn(int pixels, int height)
{
	if constexpr (Fixes::Enabled) {
		// FIX ListBoxZeroItemHeight: the executable divides by the item
		// height the stock procedure answers and faults on 0; this counts
		// 0 as 1.
		if (height == 0) {
			height = 1;
		}
	}
	return pixels / height;
}

// An index kept within an array of `count` items, as the body clamps.
int Clamp(int index, int count)
{
	if (index < 0) {
		index = 0;
	}
	if (index >= count) {
		index = count - 1;
	}
	return index;
}

// The parent told of a selection change: WM_COMMAND with the control's ID
// and LBN_SELCHANGE (1), the list box as lParam (GetParent, then
// GetWindowLongA GWL_ID).
void NotifySelectionChange(void * window)
{
	void * const parent = Platform::Get_Parent(window); // 0x7E14EC
	std::intptr_t const id = Platform::Get_Window_Long(window, -12); // 0x7E1474
	Send(parent, 0x111, static_cast<std::uintptr_t>((id & 0xFFFF) | 0x10000), reinterpret_cast<std::intptr_t>(window));
}

// A new empty array (operator new, 0xC bytes zeroed; the executable keeps
// null when the allocation fails and then writes through it: operator new
// throws here).
template<class T>
CountedArray<T> * NewArray()
{
	return new CountedArray<T>{0, 0, nullptr}; // 0x7C8E17
}

// An int array freed (WM_NCDESTROY, LB_RESETCONTENT): its Count 0, its block
// and itself deleted. Nothing for null.
void FreeInts(CountedArray<int> * array)
{
	if (array == nullptr) {
		return;
	}
	delete array; // ~CountedArray inline (Count 0, the block freed, 0x7C8B3D), then 0x7C8B3D
}

// The int array made `last + 1` long when `last` is at or past its end
// (the inline growth of LB_SETSEL and 0x498): Count set first; while it is
// above Capacity a new zeroed block of twice Count items (at least 10)
// takes the old items and the old block is freed; the new items get `fill`
// (from the old Count on); then the inline Shrink test.
void ExtendInts(CountedArray<int> & array, int last, int fill)
{
	int const old = array.Count;
	if (last < old) {
		return;
	}
	int const count = last + 1;
	if (count < 0) {
		return;
	}
	array.Count = count;
	while (count > array.Capacity) {
		if (array.Count < array.Capacity) {
			continue;
		}
		int const capacity = array.Count * 2 >= 10 ? array.Count * 2 : 10;
		std::size_t const bytes = static_cast<std::size_t>(capacity) * sizeof(int);
		void * const block = ::operator new(bytes); // 0x7C8E17
		std::memset(block, 0, bytes);
		if (array.Items != nullptr) {
			// The executable copies Count items, the new count: past the
			// old block (the words after the old items are given `fill`
			// next). The copy stops at the old block's end here: the same
			// array.
			int const kept = array.Capacity < array.Count ? array.Capacity : array.Count;
			std::memcpy(block, static_cast<void const *>(array.Items), static_cast<std::size_t>(kept) * sizeof(int));
		}
		::operator delete(static_cast<void *>(array.Items)); // 0x7C8B3D
		array.Items = static_cast<int *>(block);
		array.Capacity = capacity;
	}
	for (int i = old; i < array.Count; ++i) {
		array.Items[i] = fill; // (the address's test against null left out)
	}
	if (array.Count * 3 <= array.Capacity) {
		array.Shrink(); // 0x625440
	}
}

// LB_DELETESTRING's removal from an int array (inline): nothing without
// the array, when its Count is at or below `at` (signed) or 0; else the
// item at `at` (clamped) removed (memmove 0x7CA090) and the inline Shrink.
void RemoveInt(CountedArray<int> * array, int at)
{
	if (array == nullptr) {
		return;
	}
	int const count = array->Count;
	if (count <= at || count == 0) {
		return;
	}
	int const index = Clamp(at, count);
	std::memmove(array->Items + index, array->Items + index + 1, static_cast<std::size_t>(count - (index + 1)) * sizeof(int));
	--array->Count;
	if (array->Count * 3 <= array->Capacity) {
		array->Shrink(); // inline, as 0x625440
	}
}

// The insert messages' insertion into an int array (inline): only when the
// array is there and `at` is below its Count (an item added at the end is
// not given one: quirk kept); Grow when full (the inline growth before it
// cannot run: `at` is below Count), the items from `at` moved up one,
// `value` put there, Count one more.
void InsertInt(CountedArray<int> * array, int at, int value)
{
	if (array == nullptr || at >= array->Count) {
		return;
	}
	if (array->Count >= array->Capacity) {
		array->Grow(); // 0x6253B0
	}
	if (at < array->Count) {
		std::memmove(array->Items + at + 1, array->Items + at, static_cast<std::size_t>(array->Count - at) * sizeof(int));
	}
	array->Items[at] = value;
	++array->Count;
}

// An empty cell as the body makes one on its stack: Kind 0, two empty
// texts (0x7B66C0 each), Color -1, Image null, Extra -1.
NetShare::ListCell EmptyCell()
{
	return NetShare::ListCell{0, WideWstring(), WideWstring(), -1, nullptr, -1};
}

// The text of item `index` into `text` (0x200 characters): the stock
// procedure's node for it (LB_GETITEMDATA, then the combo box's 0x150 when
// that answers -1 or 0), its text copied (wcsncpy 0x200, the last
// character zeroed); `text` empty without a node. The procedure is looked
// up again each time (inline).
void ReadItemText(void * window, int index, WideChar * text)
{
	std::uintptr_t const procedure = OldProcedure(window);
	text[0] = 0;
	std::intptr_t node = Platform::Call_Window_Proc(procedure, window, 0x199, static_cast<std::uintptr_t>(index), 0); // 0x7E1488
	if (node == -1 || node == 0) {
		node = Platform::Call_Window_Proc(procedure, window, 0x150, static_cast<std::uintptr_t>(index), 0);
	}
	if (node != -1 && node != 0) {
		WideCopyN(text, reinterpret_cast<ListNode const *>(node)->Text, ItemTextSize); // 0x7CA422
		text[ItemTextSize - 1] = 0;
		// (wcslen 0x7CA405 follows; its answer is not used.)
	}
}

// The scroll bar's width in the element (+0x04, the first bytes of
// Unknown_004).
void SetScrollBarWidth(OwnerDrawDialogElement * element, int width)
{
	std::memcpy(element->Unknown_004, &width, sizeof(width));
}

} // namespace

OwnerDraw::ListBoxPointers & OwnerDraw::ListBoxPointersOf(void * window)
{
	return PointerTable()[window];
}

void OwnerDraw::ForgetListBoxPointers(void * window)
{
	PointerTable().erase(window);
}

// gamemd 0x618D40 OwnerDraw::ListBoxHandler(HWND, UINT, WPARAM, LPARAM)
// gamemd 0x61B530 OwnerDraw::ListBoxHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x618D40)
// gamemd 0x619E80 OwnerDraw::ListBoxHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x618D40)
std::intptr_t OPENYR_CALLBACK OwnerDraw::ListBoxHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::uintptr_t const old = OldProcedure(window); // 0x40
	void * const parent = Platform::Get_Parent(window); // 0x7E14EC; 0x28
	int wide = 1;               // 0x24: texts given wide
	bool forward = true;        // 0x1F: the stock procedure called at the end
	std::intptr_t result = 0;   // 0x20: the answer when it is not
	int needsBar = -1;          // 0x6C: the items overflow (1), do not (0), not asked (-1)
	int barRange = 0;           // 0x2C: the scroll bar's range

	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return 0;
	}
	ListBoxPointers & pointers = ListBoxPointersOf(window);
	int const inset = ControlInsetPx; // 0xAC1DF0
	int const barWidth = 2 * inset + 0x12; // 0x84
	LTRBStruct client;  // what the stack held when the calls fail (see FIX ListBoxRectsUnset)
	LTRBStruct display;
	if constexpr (Fixes::Enabled) {
		// FIX ListBoxRectsUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for the client and display rectangles when
		// GetClientRect or GetDisplayRect fails; this makes them zero.
		client = LTRBStruct{};
		display = LTRBStruct{};
	}
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	UI::GetDisplayRect(window, &display); // 0x775690
	display.Right -= inset;
	display.Top += inset;
	client.Bottom -= 2 * inset;
	client.Right -= 2 * inset;
	display.Left += inset;
	display.Bottom -= inset;
	RectangleStruct const area{display.Left, display.Top, client.Right - client.Left, client.Bottom - client.Top}; // 0xFC

	if (message != 0x18B && message != 0x1A1 && message != 0x115) { // LB_GETCOUNT, LB_GETITEMHEIGHT, WM_VSCROLL
		int const count = SendInt(window, 0x18B);
		int height = SendInt(window, 0x1A1);
		if (height <= 1) {
			height = 1;
		}
		needsBar = height * count > client.Bottom - client.Top ? 1 : 0;
		barRange = count - (client.Bottom - client.Top) / height;
		if (reinterpret_cast<std::uintptr_t>(pointers.ScrollBar) > 1) { // unsigned: not while it is made
			// SBM_SETSCROLLINFO. The executable leaves nPage and nTrackPos
			// as its stack held them; the mask leaves them out and the
			// scroll bar does not read them (zero here).
			ScrollInfo info;
			info.Size = 0x1C;
			info.Mask = 5;
			info.Min = 0;
			info.Max = barRange;
			info.Pos = element->Word(ListTopIndex);
			Send(pointers.ScrollBar, 0xE9, 0, reinterpret_cast<std::intptr_t>(&info));
		}
	}

	switch (message) {
	case 0x5: { // WM_SIZE
		if (reinterpret_cast<std::intptr_t>(pointers.ScrollBar) > 1) { // signed here
			LTRBStruct owner;
			LTRBStruct own;
			if constexpr (Fixes::Enabled) {
				owner = LTRBStruct{}; // (see FIX ListBoxRectsUnset)
				own = LTRBStruct{};
			}
			UI::GetDisplayRect(Platform::Get_Parent(window), &owner);
			UI::GetDisplayRect(window, &own);
			Platform::Move_Window(pointers.ScrollBar, own.Right - owner.Left, own.Top - owner.Top, barWidth,
				own.Bottom - own.Top, 1); // 0x7E1398
		}
		Surface * const cache = element->CacheSurface; // +0x10
		if (cache == nullptr) {
			break;
		}
		auto const size = static_cast<std::uint32_t>(lParam);
		if (static_cast<int>(size & 0xFFFF) == cache->GetWidth() && static_cast<int>(size >> 16) == cache->GetHeight()) { // slots 31, 32
			break;
		}
		FreeCacheSurface(window); // inline: the entry found again, its picture deleted, CacheSurfaceCount one less
		break;
	}

	case 0xF: { // WM_PAINT
		forward = false;
		BitFont * const font = element->Font; // +0x64
		RectangleStruct place = area;
		CopyDimmedBackground(&place, window, static_cast<unsigned>(element->Alpha())); // 0x6214B0; +0xC8
		DrawBeveledBorder(DSurface::Alternate, &place, 2, -1); // 0x6208F0; 0x887310
		unsigned selection = ListSelectionFillColor; // 0xAC4604
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 [UISettings] Color.List.Selection= (Ares 0.2).
			selection = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_List, selection);
		}
		unsigned const fill = PixelOf(selection);
		LTRBStruct update{};
		if (Platform::Get_Update_Rect(window, &update, 0) == 0) { // 0x7E139C
			break;
		}
		int const count = SendInt(window, 0x18B);
		auto const style = static_cast<int>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE
		WideChar text[ItemTextSize + 4];
		for (int index = SendInt(window, 0x18E); index < count; ++index) {
			LTRBStruct item;
			if constexpr (Fixes::Enabled) {
				item = LTRBStruct{}; // (see FIX ListBoxRectsUnset)
			}
			if (Send(window, 0x198, static_cast<std::uintptr_t>(index), reinterpret_cast<std::intptr_t>(&item)) == -1) { // LB_GETITEMRECT
				continue;
			}
			if (item.Bottom + client.Top > client.Bottom) {
				break;
			}
			ReadItemText(window, index, text);
			CountedArray<ListRow> * const columns = pointers.Columns; // +0xF8
			if (columns != nullptr) {
				if (Send(window, 0x187, static_cast<std::uintptr_t>(index), 0) > 0) { // LB_GETSEL
					RectangleStruct const box{item.Left + display.Left, item.Top + display.Top, item.Right - item.Left,
						item.Bottom - item.Top};
					DSurface::Alternate->FillRect(box, fill); // slot 5
				}
				void * const dc = Platform::Get_DC(window); // 0x7E13A4
				ListRow * column = nullptr;
				for (int c = 0; c < columns->Count; ++c) {
					if (c >= 0 && c < columns->Count) {
						column = &columns->Items[c];
					}
					if (index < 0 || index >= column->Cells.Count) {
						continue;
					}
					NetShare::ListCell * const cell = &column->Cells.Items[index];
					int const kind = cell->Kind;
					if (kind == 0) {
						continue;
					}
					if (kind == 2) {
						if (cell->Image == nullptr) {
							continue;
						}
						int const height = cell->Image->GetHeight(); // slot 32
						int const width = cell->Image->GetWidth();   // slot 31
						RectangleStruct picture{item.Left + display.Left + column->Item, 0, width, height};
						picture.Y = (item.Bottom - item.Top - height) / 2 + item.Top + display.Top;
						PCX::Instance.BlitToSurface(&picture, DSurface::Alternate, cell->Image,
							static_cast<unsigned short>(Pixel(0xFF, 0, 0xFF))); // 0x6BA580; 0xAC4848
						continue;
					}
					if (kind == 3) {
						RectangleStruct bar{item.Left + display.Left + column->Item, item.Top + display.Top, 0x20, 0xC};
						int const value = cell->Extra; // +0x14
						unsigned color;
						int amount;
						if (value < 0) {
							color = Pixel(0, 0, 0xC0);
							amount = 1000;
						} else if (value < 300) {
							color = Pixel(0, 0xC0, 0);
							amount = value;
						} else if (value < 500) {
							color = Pixel(0xC0, 0xC0, 0);
							amount = value;
						} else {
							color = Pixel(0xC0, 0, 0);
							amount = value;
						}
						// (amount << 16) / 1000 (imul by the reciprocal, toward zero).
						int const share = static_cast<int>(static_cast<std::uint32_t>(amount) << 16) / 1000;
						BlendGradientRect(&bar, DSurface::Alternate, static_cast<unsigned short>(color), share); // 0x6217E0
						continue;
					}
					if (kind != 1 && kind != 4) {
						continue;
					}
					RectangleStruct box{item.Left + display.Left + column->Item, item.Top + display.Top, item.Right - item.Left,
						item.Bottom - item.Top};
					if (kind == 1) {
						WideCopyBounded(text, cell->Label.PeekBuffer(), ItemTextSize); // 0x7B7100; wcscpy
					} else {
						ReadItemText(window, index, text);
					}
					unsigned color = static_cast<unsigned>(cell->Color); // +0x0C
					if (color == 0xFFFFFFFFu) {
						color = PrimaryTextColor; // 0xAC18A4
					}
					if ((style & WsDisabled) != 0) {
						color = DisabledTextColor; // 0xAC1CB4
					}
					if constexpr (Library::Points) {
						// LIBRARY Gamma2 [UISettings] Color.List.Text=, .Disabled= (Ares 0.2).
						color = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_List, color);
					}
					int width = box.Width;
					if (column->Data != 0) {
						box.Width = column->Data;
						width = column->Data;
					}
					int room = width != 0 ? width : 0xFFFF;
					int const spare = display.Right - room - item.Left - display.Left - column->Item;
					if (spare < 0) {
						room += spare;
					}
					Send(window, 0x49E, 0, reinterpret_cast<std::intptr_t>(dc));
					int length = WideLength(text);
					int measured = 0;
					int high = 0;
					bool measure = true;
					if constexpr (Fixes::Enabled) {
						// FIX ListBoxNoFont: the executable measures through
						// the element's font (and 0x497 reads its line height)
						// while BitFont::Instance is still null, and faults;
						// this measures nothing then (the text is not cut).
						measure = font != nullptr;
					}
					if (measure) {
						font->GetTextDimension(text, &measured, &high, 0); // 0x433CF0
					}
					if (length != 0 && measure) {
						// Cut one character at a time from the end, "..."
						// (0x8357D8) appended after each cut, until it fits.
						WideChar * end = text + length;
						while (measured > room) {
							--end;
							--length;
							*end = 0;
							WideAppend(text, u"..."); // 0x7CA45F
							font->GetTextDimension(text, &measured, &high, 0);
							if (length == 0) {
								break;
							}
						}
					}
					PrintTextFixedLength(color, font, &box, text, WideLength(text), 0, 0, nullptr, 0); // 0x6211D0
				}
				Platform::Release_DC(window, dc); // 0x7E1464
			} else {
				CountedArray<int> const * const colors = pointers.Colors; // +0xE8
				unsigned color;
				if (colors != nullptr && index >= 0 && index < colors->Count && colors->Items[index] != -1) {
					color = static_cast<unsigned>(colors->Items[index]);
				} else {
					color = PrimaryTextColor;
				}
				if ((style & WsDisabled) != 0) {
					color = DisabledTextColor;
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 [UISettings] Color.List.Text=, .Disabled= (Ares 0.2).
					color = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_List, color);
				}
				if (Send(window, 0x187, static_cast<std::uintptr_t>(index), 0) > 0) {
					RectangleStruct const box{item.Left + display.Left, item.Top + display.Top, item.Right - item.Left,
						item.Bottom - item.Top};
					DSurface::Alternate->FillRect(box, fill); // slot 5
				}
				RectangleStruct box{item.Left + display.Left + 2, item.Top + display.Top, item.Right - item.Left,
					item.Bottom - item.Top};
				PrintTextFixedLength(color, font, &box, text, WideLength(text), 0, 0, nullptr, 0);
			}
		}
		Platform::Validate_Rect(window, &update); // 0x7E1478
		if (pointers.ScrollBar != nullptr) {
			Platform::Invalidate_Rect(pointers.ScrollBar, nullptr, 0); // 0x7E149C
		}
		break;
	}

	case 0x14: // WM_ERASEBKGND
		return 0;

	case 0x2D: { // WM_DELETEITEM: the item's node freed (the stock procedure is called after)
		auto const * const deleted = reinterpret_cast<DeleteItemStruct const *>(lParam);
		auto * const node = reinterpret_cast<ListNode *>(deleted->ItemData); // +0x10
		ListNode * previous = nullptr;
		for (ListNode * at = element->List; at != nullptr; previous = at, at = at->Next) { // +0x34
			if (at == node) {
				if (previous != nullptr) {
					previous->Next = at->Next;
				} else {
					element->List = at->Next;
				}
				::operator delete(at); // 0x7C8B3D
				break;
			}
		}
		result = 1;
		break;
	}

	case 0x30: { // WM_SETFONT: the item height from the font's metrics
		void * const dc = Platform::Get_DC(window); // 0x7E13A4
		Platform::TextMetric metrics;
		Platform::Get_Text_Metrics(dc, &metrics); // 0x7E1064
		Platform::Release_DC(window, dc); // 0x7E1464
		Send(window, 0x1A0, static_cast<std::uintptr_t>(-1), (metrics.Height + 2) & 0xFFFF); // LB_SETITEMHEIGHT
		pointers.FontHandle = wParam; // +0x1E8
		return 0;
	}

	case 0x82:    // WM_NCDESTROY
	case 0x184: { // LB_RESETCONTENT
		FreeInts(pointers.Colors);
		FreeInts(pointers.Selections);
		pointers.Colors = nullptr;
		pointers.Selections = nullptr;
		element->SetWord(ListTopIndex, 0);
		element->SetWord(ListCurrent, -1);
		CountedArray<ListRow> * const columns = pointers.Columns;
		if (columns != nullptr) {
			ListRow * column = nullptr;
			for (int c = 0; c < columns->Count; ++c) {
				if (c >= 0 && c < columns->Count) {
					column = &columns->Items[c];
				}
				column->Cells.Clear(); // inline: each cell's texts destroyed, Count 0
			}
		}
		if (message == 0x82) {
			if (columns != nullptr) {
				for (int c = 0; c < columns->Count; ++c) {
					ListCellArray & cells = columns->Items[c].Cells;
					for (int i = 0; i < cells.Count; ++i) { // none: cleared above
						Destroy_List_Cell(cells.Items + i); // 0x624460
					}
					cells.Count = 0;
					::operator delete(static_cast<void *>(cells.Items)); // 0x7C8B3D
				}
				delete columns; // ~CountedArray inline (Count 0, the block freed), then the array
			}
			pointers.Columns = nullptr;
			break;
		}
		NotifySelectionChange(window);
		break;
	}

	case 0x115: { // WM_VSCROLL: to the scroll bar's position
		forward = false;
		int const position = SendInt(pointers.ScrollBar, 0xE1); // SBM_GETPOS
		if (position != SendInt(window, 0x18E)) {
			Send(window, 0x197, static_cast<std::uintptr_t>(position), 0); // LB_SETTOPINDEX
		}
		break;
	}

	case 0x182: { // LB_DELETESTRING: the item's colour, flag and cells removed
		int const at = static_cast<int>(wParam);
		RemoveInt(pointers.Colors, at);
		RemoveInt(pointers.Selections, at);
		CountedArray<ListRow> * const columns = pointers.Columns;
		if (columns == nullptr || columns->Count <= 0) {
			break;
		}
		ListRow * column = nullptr;
		for (int c = 0; c < columns->Count; ++c) {
			if (c >= 0 && c < columns->Count) {
				column = &columns->Items[c];
			}
			ListCellArray & cells = column->Cells;
			if (cells.Count == 0) {
				continue;
			}
			// No test of the count against `at` here: an item past a
			// column's cells removes its last cell (quirk kept).
			int const index = Clamp(at, cells.Count);
			cells.Items[index].~ListCell(); // +0x08, then +0x04 (0x7B6760)
			std::memmove(static_cast<void *>(cells.Items + index), static_cast<void const *>(cells.Items + index + 1),
				static_cast<std::size_t>(cells.Count - (index + 1)) * sizeof(NetShare::ListCell)); // the cells moved bytewise
			--cells.Count;
			if (cells.Count * 3 <= cells.Capacity) {
				cells.Shrink(); // inline, as 0x6248A0
			}
		}
		break;
	}

	case 0x185: { // LB_SETSEL: wParam the flag, lParam the item (-1 all)
		int index = static_cast<int>(lParam);
		if (index < -1) {
			return -1;
		}
		if (pointers.Selections == nullptr) {
			pointers.Selections = NewArray<int>();
		}
		CountedArray<int> & flags = *pointers.Selections;
		if (index >= SendInt(window, 0x18B) - 1) {
			index = SendInt(window, 0x18B) - 1;
		}
		int const lastItem = SendInt(window, 0x18B) - 1;
		int const last = index > lastItem ? index : SendInt(window, 0x18B) - 1;
		ExtendInts(flags, last, 0);
		if (index == -1) {
			for (int i = 0; i < flags.Count; ++i) {
				if (flags.Count != 0) {
					flags.Items[Clamp(i, flags.Count)] = static_cast<int>(wParam);
				}
			}
		} else if (flags.Count != 0) {
			flags.Items[Clamp(index, flags.Count)] = static_cast<int>(wParam);
		}
		NotifySelectionChange(window);
		Platform::Invalidate_Rect(window, nullptr, 0);
		return 0;
	}

	case 0x186: { // LB_SETCURSEL
		int const index = static_cast<int>(wParam);
		if (index >= -1 && index < SendInt(window, 0x18B)) {
			int const current = element->Word(ListCurrent);
			if (current != -1) {
				Send(window, 0x185, 0, current);
			}
			element->SetWord(ListCurrent, index);
			if (index != -1) {
				Send(window, 0x185, 1, index);
			}
		}
		NotifySelectionChange(window);
		Platform::Invalidate_Rect(window, nullptr, 0);
		return 0;
	}

	case 0x187: { // LB_GETSEL
		CountedArray<int> const * const flags = pointers.Selections;
		int const index = static_cast<int>(wParam);
		if (flags == nullptr || index >= flags->Count || index < 0) {
			return 0;
		}
		return flags->Items[index];
	}

	case 0x188: // LB_GETCURSEL
		return element->Word(ListCurrent);

	case 0x18E: // LB_GETTOPINDEX
		return element->Word(ListTopIndex);

	case 0x190: { // LB_GETSELCOUNT
		CountedArray<int> const * const flags = pointers.Selections;
		if (flags == nullptr) {
			return 0;
		}
		int selected = 0;
		for (int i = 0; i < flags->Count; ++i) {
			if (flags->Items[i] != 0) {
				++selected;
			}
		}
		return selected;
	}

	case 0x191: { // LB_GETSELITEMS: wParam the room, lParam the ints
		CountedArray<int> const * const flags = pointers.Selections;
		if (flags == nullptr || flags->Count <= 0) {
			return 0;
		}
		auto * out = reinterpret_cast<int *>(lParam);
		int written = 0;
		for (int i = 0; i < flags->Count; ++i) {
			if (flags->Items[i] != 0) {
				if constexpr (Fixes::Enabled) {
					// FIX ListBoxSelItemsNoRoom: the executable tests the
					// room only after writing, so with no room (wParam 0
					// or below) the first selected item is written past
					// the caller's ints; this writes nothing then.
					if (written >= static_cast<int>(wParam)) {
						return written;
					}
				}
				*out++ = i;
				++written;
			}
			if (written >= static_cast<int>(wParam)) {
				return written;
			}
		}
		return written;
	}

	case 0x197: { // LB_SETTOPINDEX
		int top = static_cast<int>(wParam);
		int const count = SendInt(window, 0x18B);
		int const height = SendInt(window, 0x1A1);
		if (count == 0 || height == 0) {
			break;
		}
		int const shown = (client.Bottom - client.Top) / height;
		if (top < 0) {
			top = 0;
		}
		int const most = count - shown;
		if (most <= 0) {
			top = 0;
		} else if (top > most) {
			top = most;
		}
		if (top == element->Word(ListTopIndex)) {
			return 0;
		}
		element->SetWord(ListTopIndex, top);
		Platform::Invalidate_Rect(window, nullptr, 0);
		return 0;
	}

	case 0x198: { // LB_GETITEMRECT: the item's rectangle in the client area
		int const index = static_cast<int>(wParam);
		if (index < element->Word(ListTopIndex)) {
			return -1;
		}
		if (index >= SendInt(window, 0x18B)) {
			return -1;
		}
		int const height = SendInt(window, 0x1A1);
		int const row = index - element->Word(ListTopIndex);
		if (row > RowsIn(client.Bottom - client.Top, height)) {
			return -1;
		}
		auto * const rect = reinterpret_cast<LTRBStruct *>(lParam);
		rect->Top = height * row;
		rect->Bottom = height * row + height;
		rect->Left = client.Left;
		rect->Right = client.Right - client.Left; // the width, not the right edge (quirk kept)
		return 0;
	}

	case 0x150:   // CB_GETITEMDATA
	case 0x151:   // CB_SETITEMDATA
	case 0x199:   // LB_GETITEMDATA
	case 0x19A: { // LB_SETITEMDATA: the value kept in the item's node
		forward = false;
		std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x199, wParam, 0); // 0x7E1488
		result = node;
		if (node == -1) {
			break;
		}
		if (node == 0) {
			result = -1;
			break;
		}
		auto * const item = reinterpret_cast<ListNode *>(node);
		if (message == 0x199 || message == 0x150) {
			result = item->Value; // +0x04
		} else {
			item->Value = static_cast<int>(lParam); // the node answered (quirk kept)
		}
		break;
	}

	case 0x19B: { // LB_SELITEMRANGE (0x61A6D1): items LOWORD(lParam) to HIWORD(lParam) given flag wParam
		int const first = static_cast<int>(static_cast<std::uintptr_t>(lParam) & 0xFFFF);
		int last = static_cast<int>((static_cast<std::uintptr_t>(lParam) >> 16) & 0xFFFF);
		int const count = SendInt(window, 0x18B);
		if (first < 0 || last < 0 || last < first) {
			return -1; // (the halves are never negative)
		}
		if (last >= count) {
			last = count - 1;
		}
		if (pointers.Selections == nullptr) {
			pointers.Selections = NewArray<int>();
		}
		CountedArray<int> & flags = *pointers.Selections;
		ExtendInts(flags, last, 0);
		for (int i = first; i <= last; ++i) {
			if (flags.Count != 0) {
				flags.Items[Clamp(i, flags.Count)] = static_cast<int>(wParam);
			}
		}
		NotifySelectionChange(window);
		return 0; // not repainted, not forwarded, the scroll bar left (the tail skipped)
	}

	case 0x201: { // WM_LBUTTONDOWN
		int const top = SendInt(window, 0x18E);
		int const height = SendInt(window, 0x1A1);
		int const index = RowsIn(static_cast<int>(static_cast<std::uint32_t>(lParam) >> 16), height) + top;
		if (index >= SendInt(window, 0x18B)) {
			return 0;
		}
		auto const style = static_cast<int>(Platform::Get_Window_Long(window, -16));
		Platform::Set_Focus(window); // 0x7E13CC
		std::intptr_t const saved = Send(window, 0x49D, 0, 1);
		if ((style & LbsMultipleSel) != 0) {
			int const toggled = Send(window, 0x187, static_cast<std::uintptr_t>(index), 0) == 0 ? 1 : 0;
			VocClass::PlayGlobal(RulesClass::Instance->GenericClick, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x70C
			Send(window, 0x185, static_cast<std::uintptr_t>(toggled), index);
		} else if ((style & LbsNoSel) == 0) {
			VocClass::PlayGlobal(RulesClass::Instance->GenericClick, 0x2000, 1.0f, nullptr);
			Send(window, 0x186, static_cast<std::uintptr_t>(index), 0);
		}
		Send(window, 0x49D, 0, saved);
		Platform::Invalidate_Rect(window, nullptr, 0);
		NotifySelectionChange(window);
		return 0;
	}

	case 0x203: { // WM_LBUTTONDBLCLK: LBN_DBLCLK posted to the parent
		std::intptr_t const id = Platform::Get_Window_Long(window, -12);
		Platform::Post_Message(parent, 0x111, static_cast<std::uintptr_t>((id & 0xFFFF) | 0x20000),
			reinterpret_cast<std::intptr_t>(window)); // 0x7E14AC
		return 0;
	}

	case 0x204: { // WM_RBUTTONDOWN: a multiple selection cleared
		if ((Platform::Get_Window_Long(window, -16) & LbsMultipleSel) == 0) {
			break;
		}
		Send(window, 0x185, 0, -1);
		Send(window, 0x186, static_cast<std::uintptr_t>(-1), 0);
		NotifySelectionChange(window);
		Platform::Invalidate_Rect(window, nullptr, 0);
		return 0;
	}

	case 0x497: // (?) the item height from the font (+0x64: its LineHeight, +0x1C)
		element->SetWord(ListCurrent, -1);
		if constexpr (Fixes::Enabled) {
			if (element->Font == nullptr) { // (see FIX ListBoxNoFont)
				break;
			}
		}
		Send(window, 0x1A0, static_cast<std::uintptr_t>(-1), (element->Font->LineHeight + 2) & 0xFFFF);
		break;

	case 0x498: { // (?) item wParam's colour (a COLORREF, lParam)
		if (pointers.Colors == nullptr) {
			pointers.Colors = NewArray<int>();
		}
		CountedArray<int> & colors = *pointers.Colors;
		int const at = static_cast<int>(wParam);
		ExtendInts(colors, at, -1);
		if (colors.Count != 0) {
			colors.Items[Clamp(at, colors.Count)] = static_cast<int>(lParam);
		}
		Platform::Invalidate_Rect(window, nullptr, 0);
		break;
	}

	case 0x4A6: { // (?) a column added: lParam its x, wParam its width; lParam answered
		if (pointers.Columns == nullptr) {
			pointers.Columns = NewArray<ListRow>();
		}
		CountedArray<ListRow> & columns = *pointers.Columns;
		int const x = static_cast<int>(lParam);
		for (int c = 0; c < columns.Count; ++c) {
			if (columns.Items[c].Item == x) {
				return x;
			}
		}
		ListRow row{x, static_cast<int>(wParam), ListCellArray{0, 0, nullptr}};
		int const at = columns.Count;
		if (at >= columns.Capacity) {
			columns.Grow(); // 0x625A20
		}
		if (columns.Count >= columns.Capacity) {
			columns.Grow();
		}
		// (The insertion's move, 0x7CA090, never runs: `at` is the count;
		// the address's test against null is left out.)
		Copy_List_Row(columns.Items + at, row); // 0x6255F0
		++columns.Count;
		for (int i = 0; i < row.Cells.Count; ++i) { // the local row's cells (none)
			Destroy_List_Cell(row.Cells.Items + i);
		}
		row.Cells.Count = 0;
		::operator delete(static_cast<void *>(row.Cells.Items)); // 0x7C8B3D
		return x;
	}

	case 0x4A7: { // (?) the column at x lParam removed; lParam answered, -1 without it
		CountedArray<ListRow> * const columns = pointers.Columns;
		if (columns == nullptr) {
			return -1;
		}
		int const x = static_cast<int>(lParam);
		if (columns->Count <= 0) {
			return -1;
		}
		int found = -1;
		for (int c = 0; c < columns->Count; ++c) {
			if (columns->Items[c].Item == x) {
				found = c;
				break;
			}
		}
		if (found == -1) {
			return -1;
		}
		int const index = Clamp(found, columns->Count);
		ListRow & column = columns->Items[index];
		column.Cells.Clear(); // 0x6244E0
		::operator delete(static_cast<void *>(column.Cells.Items)); // 0x7C8B3D
		std::memmove(static_cast<void *>(columns->Items + index), static_cast<void const *>(columns->Items + index + 1),
			static_cast<std::size_t>(columns->Count - (index + 1)) * sizeof(ListRow));
		--columns->Count;
		if (columns->Count * 3 <= columns->Capacity) {
			columns->Shrink(); // 0x6254D0
		}
		return x;
	}

	case 0x4A8: { // (?) a cell set: wParam the column's x (low) and the item (high), lParam the cell
		CountedArray<ListRow> * const columns = pointers.Columns;
		if (columns == nullptr) {
			return -1;
		}
		int const x = static_cast<int>(wParam & 0xFFFF);
		int const row = static_cast<int>(static_cast<std::uint32_t>(wParam) >> 16);
		if (columns->Count <= 0) {
			return -1;
		}
		int found = -1;
		for (int c = 0; c < columns->Count; ++c) {
			if (columns->Items[c].Item == x) {
				found = c;
				break;
			}
		}
		if (found == -1) {
			return -1;
		}
		if (row < 0 || row >= SendInt(window, 0x18B)) {
			return -1;
		}
		NetShare::ListCell fill = EmptyCell();
		if (found == 0) {
			fill.Kind = 4; // the first column shows the item's text
		}
		ListCellArray & cells = columns->Items[found].Cells;
		int const old = cells.Count;
		if (row >= old && row + 1 >= 0) {
			cells.Count = row + 1;
			while (cells.Count > cells.Capacity) {
				int const capacity = cells.Count * 2 >= 10 ? cells.Count * 2 : 10;
				std::size_t const bytes = static_cast<std::size_t>(capacity) * sizeof(NetShare::ListCell);
				void * const block = ::operator new(bytes); // 0x7C8E17
				std::memset(block, 0, bytes);
				if (cells.Items != nullptr) {
					// The executable copies Count cells, the new count: past
					// the old block (those cells are made next). The copy
					// stops at the old cells here: the same array.
					std::memcpy(block, static_cast<void const *>(cells.Items), static_cast<std::size_t>(old) * sizeof(NetShare::ListCell));
				}
				::operator delete(static_cast<void *>(cells.Items)); // 0x7C8B3D
				cells.Items = static_cast<NetShare::ListCell *>(block);
				cells.Capacity = capacity;
			}
			for (int i = old; i < cells.Count; ++i) {
				Copy_List_Cell(cells.Items + i, fill); // 0x6247D0
			}
			if (cells.Count * 3 <= cells.Capacity) {
				cells.Shrink(); // 0x6248A0
			}
		}
		if (cells.Count != 0) {
			int const index = row >= cells.Count ? cells.Count - 1 : row;
			cells.Items[index].~ListCell(); // 0x7B6760 twice
			Copy_List_Cell(cells.Items + index, *reinterpret_cast<NetShare::ListCell const *>(lParam));
		}
		return x;
	}

	case 0x4AD: { // (?) the text of the cell at a point (wParam: x low, y high) into lParam; 1 when it is empty
		int const count = SendInt(window, 0x18B);
		int const height = SendInt(window, 0x1A1);
		CountedArray<ListRow> * const columns = pointers.Columns;
		if (columns == nullptr) {
			return 0;
		}
		int const x = static_cast<int>(wParam & 0xFFFF);
		int const row = RowsIn(static_cast<int>(static_cast<std::uint32_t>(wParam) >> 16), height) + element->Word(ListTopIndex);
		if (columns->Count <= 0) {
			return 0;
		}
		// The column of the greatest x at or left of the point; one at x 0
		// is never chosen (the best starts at 0 and must be passed: quirk
		// kept).
		int best = 0;
		int chosen = -1;
		for (int c = 0; c < columns->Count; ++c) {
			int const left = columns->Items[c].Item;
			if (left <= x && left > best) {
				best = left;
				chosen = c;
			}
		}
		if (chosen == -1) {
			return 0;
		}
		if (row < 0 || row >= count) {
			return 0;
		}
		ListRow const & column = columns->Items[chosen];
		if (row >= column.Cells.Count) {
			return 0;
		}
		NetShare::ListCell const & cell = column.Cells.Items[row];
		auto * const out = reinterpret_cast<WideChar *>(lParam);
		if (out == nullptr) {
			return 0;
		}
		WideCopy(out, cell.Text.PeekBuffer()); // +0x08; 0x7CA489
		if (WideLength(cell.Text.PeekBuffer()) != 0) {
			return 0; // (quirk kept: 0 for a text, 1 for none)
		}
		return 1;
	}

	case 0x4B5: // (?) the item's text narrow, as 0x4B7
	case 0x4B7: // (?) the item's text narrow
		wide = 0;
		[[fallthrough]];
	case 0x18A:   // LB_GETTEXTLEN
	case 0x4B3:   // (?) the item's text wide, as 0x4B6
	case 0x4B6:   // (?) the item's text wide
	case 0x4CF: { // (?) whether the item's text was given wide
		forward = false;
		void * const buffer = reinterpret_cast<void *>(lParam);
		if (buffer != nullptr && message != 0x18A && message != 0x4CF) {
			if (wide != 0) {
				*static_cast<WideChar *>(buffer) = 0;
			} else {
				*static_cast<char *>(buffer) = 0;
			}
		}
		std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x199, wParam, 0);
		result = node;
		if (node == -1) {
			result = 0;
			break;
		}
		if (node == 0) {
			break;
		}
		auto const * const item = reinterpret_cast<ListNode const *>(node);
		if (message == 0x4CF) {
			result = item->Data >= 0 ? item->Data : 0; // +0x0C
			break;
		}
		result = WideLength(item->Text); // +0x08
		if (message == 0x18A) {
			break;
		}
		if constexpr (Fixes::Enabled) {
			// FIX ListBoxTextNoBuffer: the executable copies into a null
			// buffer (and faults); this copies nothing.
			if (buffer == nullptr) {
				break;
			}
		}
		if (wide != 0) {
			WideCopy(static_cast<WideChar *>(buffer), item->Text); // 0x7CA489
		} else {
			WideToCharString(static_cast<char *>(buffer), item->Text, -1); // 0x735090
		}
		break;
	}

	case 0x4C4:   // (?) find a narrow prefix
	case 0x4C5:   // (?) find a narrow text
	case 0x4C6:   // (?) find a narrow text and select it
	case 0x4C9:   // (?) find a wide prefix
	case 0x4CA:   // (?) find a wide text
	case 0x4CB: { // (?) find a wide text (not selected: quirk kept)
		WideChar wideText[WideTextSize + 1];
		WideChar const * text = reinterpret_cast<WideChar const *>(lParam);
		if (message <= 0x4C6) {
			int capacity = WideTextSize;
			if constexpr (Fixes::Enabled) {
				// FIX ListBoxFindTextOverrun: the executable widens up to
				// 0x1400 characters into its last buffer of 0x1400 and
				// then its terminator, over the return address (a text
				// of 0x1400 or more crashes it at the return); this keeps
				// the terminator inside.
				capacity = WideTextSize - 1;
			}
			CharToWideString(wideText, reinterpret_cast<char const *>(lParam), capacity); // 0x735060
			text = wideText;
		}
		forward = false;
		int const count = SendInt(window, 0x18B);
		if (count == -1) {
			break;
		}
		int index = static_cast<int>(wParam);
		if (index >= count) {
			result = -1;
			break;
		}
		bool found = false;
		for (; !found && index < count; ++index) {
			std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x199, static_cast<std::uintptr_t>(index), 0);
			result = node;
			if (node == -1) {
				continue;
			}
			if constexpr (Fixes::Enabled) {
				// FIX ListBoxFindNoNode: the executable reads the text of
				// an item without a node (data 0) through null; this
				// passes over it.
				if (node == 0) {
					continue;
				}
			}
			WideChar const * const itemText = reinterpret_cast<ListNode const *>(node)->Text;
			int const difference = message == 0x4C5 || message == 0x4CA
				? Platform_Wcsicmp(text, itemText) // 0x7DD0F8
				: WideCompareNoCaseN(text, itemText, WideLength(text)); // 0x7DDE80
			found = difference == 0;
			result = index;
		}
		if (!found) {
			result = -1;
			break;
		}
		if (message == 0x4C6) {
			result = Send(window, 0x186, static_cast<std::uintptr_t>(result), 0); // LB_SETCURSEL
		}
		break;
	}

	case 0x4C7:   // (?) a narrow text inserted at wParam
	case 0x4C8:   // (?) a narrow text added
	case 0x4CC:   // (?) a wide text inserted at wParam
	case 0x4CD: { // (?) a wide text added
		if (message == 0x4C7 || message == 0x4C8) {
			wide = 0;
		}
		forward = false;
		bool const add = message == 0x4C8 || message == 0x4CD;
		char const * const narrow = wide != 0 ? WideToCharRing(reinterpret_cast<WideChar const *>(lParam))
											  : reinterpret_cast<char const *>(lParam); // 0x7350C0
		std::intptr_t const placed = add
			? Platform::Call_Window_Proc(old, window, 0x180, 0, reinterpret_cast<std::intptr_t>(narrow)) // LB_ADDSTRING
			: Platform::Call_Window_Proc(old, window, 0x181, wParam, reinterpret_cast<std::intptr_t>(narrow)); // LB_INSERTSTRING
		result = placed;
		if (placed == -1 || placed == -2) {
			break;
		}
		int const at = static_cast<int>(placed);
		int row = at; // 0x30
		std::size_t const length = wide != 0 ? static_cast<std::size_t>(WideLength(reinterpret_cast<WideChar const *>(lParam)))
											 : std::strlen(reinterpret_cast<char const *>(lParam));
		// One block: the node (0x10 bytes in the executable, its native
		// size here), then the characters (length * 2 + 0x12 bytes there).
		auto * const block = static_cast<unsigned char *>(
			::operator new(sizeof(ListNode) + length * 2 + 2, std::nothrow)); // 0x7C8E17
		auto * const node = reinterpret_cast<ListNode *>(block);
		if (node == nullptr) {
			result = -2;
			Platform::Call_Window_Proc(old, window, 0x182, static_cast<std::uintptr_t>(at), 0); // LB_DELETESTRING
			break;
		}
		node->Text = reinterpret_cast<WideChar *>(block + sizeof(ListNode));
		node->Next = element->List; // +0x34
		element->List = node;
		node->Value = 0;
		node->Data = wide;
		if (wide != 0) {
			WideCopy(node->Text, reinterpret_cast<WideChar const *>(lParam));
		} else {
			CharToWideString(node->Text, reinterpret_cast<char const *>(lParam), -1);
		}
		std::intptr_t const set = Platform::Call_Window_Proc(old, window, 0x19A, static_cast<std::uintptr_t>(result),
			reinterpret_cast<std::intptr_t>(node)); // LB_SETITEMDATA
		result = set;
		if (set == -1 || set == -2) {
			Platform::Call_Window_Proc(old, window, 0x182, static_cast<std::uintptr_t>(at), 0);
			ListNode * previous = nullptr;
			for (ListNode * walk = element->List; walk != nullptr; previous = walk, walk = walk->Next) {
				if (walk == node) {
					if (previous != nullptr) {
						previous->Next = walk->Next;
					} else {
						element->List = walk->Next;
					}
					::operator delete(walk); // 0x7C8B3D
					break;
				}
			}
			break;
		}
		result = at;
		if (message == 0x4C8) {
			// A narrow text added: no colour or flag for it, and its cells
			// go in at the item count (quirk kept).
			row = SendInt(window, 0x18B);
		} else {
			if (at != -1) {
				InsertInt(pointers.Colors, at, -1);
				InsertInt(pointers.Selections, at, 0);
			}
			if (at < 0) {
				row = SendInt(window, 0x18B);
			}
		}
		CountedArray<ListRow> * const columns = pointers.Columns;
		NetShare::ListCell fill = EmptyCell();
		if (columns == nullptr || columns->Count <= 0) {
			break;
		}
		ListRow * column = nullptr;
		for (int c = 0; c < columns->Count; ++c) {
			if (c >= 0 && c < columns->Count) {
				column = &columns->Items[c];
			}
			fill.Kind = c == 0 ? 4 : 0;
			ListCellArray & cells = column->Cells;
			int position = row;
			if (position > cells.Count) {
				position = cells.Count;
			}
			if (position >= cells.Capacity) {
				cells.Grow(); // inline (its test of Count against Capacity in it)
			}
			if (cells.Count >= cells.Capacity) {
				cells.Grow(); // 0x624810
			}
			if (position < cells.Count) {
				std::memmove(static_cast<void *>(cells.Items + position + 1), static_cast<void const *>(cells.Items + position),
					static_cast<std::size_t>(cells.Count - position) * sizeof(NetShare::ListCell));
			}
			Copy_List_Cell(cells.Items + position, fill); // 0x6247D0
			++cells.Count;
		}
		break;
	}

	case 0x4E8: { // (?) the item at a client point (lParam: x low, y high), -1 for none
		int const x = static_cast<int>(lParam & 0xFFFF);
		int const y = static_cast<int>(static_cast<std::uint32_t>(lParam) >> 16);
		if (x < 0 || y < 0 || x >= client.Right || y >= client.Bottom) {
			return -1;
		}
		int const height = SendInt(window, 0x1A1);
		int const count = SendInt(window, 0x18B);
		int const index = RowsIn(y, height) + element->Word(ListTopIndex);
		if (index < 0 || index > count - 1) {
			return -1;
		}
		return index;
	}

	case 0x4EF: // (?) the scroll bar
		return reinterpret_cast<std::intptr_t>(pointers.ScrollBar);

	default:
		break;
	}

	// The end every message shares (0x61BBF8).
	if (needsBar == 1) {
		if (pointers.ScrollBar == nullptr) {
			pointers.ScrollBar = reinterpret_cast<void *>(1);
			Platform::Get_Window_Long(window, -12); // (not used)
			void * const owner = Platform::Get_Parent(window);
			LTRBStruct ownerRect;
			LTRBStruct own;
			if constexpr (Fixes::Enabled) {
				ownerRect = LTRBStruct{}; // (see FIX ListBoxRectsUnset)
				own = LTRBStruct{};
			}
			UI::GetDisplayRect(owner, &ownerRect);
			UI::GetDisplayRect(window, &own);
			int const x = own.Left - ownerRect.Left;
			int const y = own.Top - ownerRect.Top;
			void * const bar = Platform::Create_Window_Ex(0, "Scrollbar", nullptr, 0x50010001, x - barWidth + 1 + client.Right,
				y + client.Top, barWidth, own.Bottom - own.Top, owner, nullptr, Game::hInstance, nullptr); // 0x7E14D4; 0x8357B0, 0xB732F0
			pointers.ScrollBar = bar;
			SetScrollBarWidth(element, barWidth);
			RegisterChildControlProc(bar, 0); // 0x60F9A0
			OwnerDrawDialogElement * const barElement = Dialogs.Find(bar);
			bool write = true;
			if constexpr (Fixes::Enabled) {
				// FIX ListBoxScrollBarUnlisted: the executable writes the
				// scroll bar's owner and look through null when the bar
				// has no entry in Dialogs; this writes nothing then.
				write = barElement != nullptr;
			}
			if (write) {
				barElement->ScrollOwner = window; // +0x08
				barElement->SetByte(0xCD, 0);     // the plain look
			}
			ScrollInfo info;
			info.Size = 0x1C;
			info.Mask = 5;
			info.Min = 0;
			info.Max = barRange;
			info.Pos = element->Word(ListTopIndex);
			Send(bar, 0xE9, 0, reinterpret_cast<std::intptr_t>(&info));
			Platform::Set_Window_Pos(window, nullptr, 0, 0, own.Right - own.Left - barWidth, own.Bottom - own.Top, 2); // 0x7E13F0; SWP_NOMOVE
			Platform::Show_Window(bar, 5); // 0x7E1498
			Platform::Bring_Window_To_Top(bar); // 0x7E14CC
			Platform::Invalidate_Rect(bar, nullptr, 0);
			Platform::Update_Window(bar); // 0x7E146C
			LTRBStruct const covered{x, y, x + client.Right + 1, client.Bottom + y + 1};
			Platform::Validate_Rect(owner, &covered);
		}
	} else if (needsBar == 0) {
		void * const bar = pointers.ScrollBar;
		if (bar != nullptr && element->NeedsControlImage == 0) { // +0x20
			Platform::Destroy_Window(bar); // 0x7E13F4
			std::uintptr_t procedure = 0;
			DialogProcs.Remove(bar, &procedure); // inline (0xAC1B48)
			{
				OwnerDrawDialogElement removed; // inline constructor and destructor
				Dialogs.Remove(bar, &removed); // inline (0xAC1B00; 0x623610, 0x625560, 0x625830)
			}
			SubclassProcs.Remove(bar, &procedure); // inline (0xAC18C0)
			std::intptr_t const info = Platform::Get_Window_Long(bar, -21); // GWL_USERDATA
			if (info != 0) {
				::operator delete(reinterpret_cast<void *>(info)); // 0x7C8B3D
			}
			Platform::Set_Window_Long(bar, -21, 0); // 0x7E1470
			SessionIpb::UnregisterHwnd(bar); // 0x53E420
			pointers.ScrollBar = nullptr;
			SetScrollBarWidth(element, 0);
			Platform::Set_Window_Pos(window, nullptr, 0, 0, inset - client.Left + client.Right + barWidth + 1,
				2 * inset - client.Top + client.Bottom, 2);
			void * const owner = Platform::Get_Parent(window);
			LTRBStruct ownerRect;
			if constexpr (Fixes::Enabled) {
				ownerRect = LTRBStruct{}; // (see FIX ListBoxRectsUnset)
			}
			UI::GetDisplayRect(owner, &ownerRect);
			int const left = display.Left - ownerRect.Left;
			int const top = display.Top - ownerRect.Top;
			LTRBStruct const covered{left - 1, top - 1, left + client.Right + barWidth, top + 1 + client.Bottom};
			Platform::Validate_Rect(owner, &covered);
		}
	}

	std::intptr_t const answer = forward ? Platform::Call_Window_Proc(old, window, message, wParam, lParam) : result;
	if (message == 0x82) {
		// The two arrays freed again (null by now; their words are not
		// cleared this time).
		FreeInts(pointers.Colors);
		FreeInts(pointers.Selections);
		// (Modelling) The entry goes with the element.
		ForgetListBoxPointers(window);
	}
	return answer;
}
