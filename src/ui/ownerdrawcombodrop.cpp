// The owner-drawn combo box's drop window procedure, the ComboDropWin
// class's (wave 26, w26c11; ui/ownerdraw.h).
//
// The executable's body runs from 0x60D540 to 0x60F313 (ret 0x10, nop
// padding to 0x60F320); the messages are told apart by compares, no jump
// table. The ledger's 0x60DF90 lies inside the instruction at 0x60DF8E
// (lea edx, [esp+0x128]) in the paint loop's cutting of the text: part of
// this function. Converted from the disassembly (Ghidra lost the frame of
// 0x37C bytes); the comments give the frame offsets of the locals (esp
// after the four pushes).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/com.h"
#include "platform/mouse.h"
#include "platform/postmessage.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawhandlers2.h"
#include "ui/ownerdrawshims.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstring>

void * OwnerDraw::ComboDropComboBox = nullptr; // 0xAC48D0

namespace {

using ListNode = OwnerDrawDialogElement::ListNode;

// The drop window's words in its element (named by behavior).
int const DropHover = 0xE8; // (?) the item under the cursor (0x4E8), at first the combo box's selection (0x7E8)
int const DropTop = 0xF0;   // (?) the first item shown

// The combo box's words (ComboBoxHandlerProc's, ui/ownerdrawcombobox.cpp).
int const ComboShowColors = 0xCC; // (?) a byte: the item colours are shown
int const ComboAltLook = 0xCD;    // (?) a byte: the alternate look
int const ComboColors = 0x110;    // (?) the item colours (COLORREFs, -1 none), 0x32 of them
int const ComboColorCount = 0x32;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return Platform::Send_Message(window, message, wParam, lParam); // 0x7E14A4
}

// An answer as the executable's 32-bit LRESULT.
int SendInt(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return static_cast<int>(Send(window, message, wParam, lParam));
}

// (?) The width of the drop window's scroll bar (+0x04, inside
// Unknown_004): set when the bar is made, 0 when it goes. Named by
// behavior.
int ScrollWidthOf(OwnerDrawDialogElement const * element)
{
	int width = 0;
	std::memcpy(&width, element->Unknown_004, sizeof(width));
	return width;
}

void SetScrollWidth(OwnerDrawDialogElement * element, int width)
{
	std::memcpy(element->Unknown_004, &width, sizeof(width));
}

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
}

// The runtime's wide string calls (wcslen 0x7CA405, wcsncpy 0x7CA422,
// wcscat 0x7CA45F).
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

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
	WideChar * end = to + WideLength(to);
	while ((*end++ = *from++) != 0) {
	}
}

// A 32-bit WPARAM or LPARAM word as the host's.
std::uintptr_t Word32(int value)
{
	return static_cast<std::uintptr_t>(static_cast<unsigned>(value));
}

} // namespace

// gamemd 0x60D540 OwnerDraw::ComboDropWindowHandler(HWND, UINT, WPARAM, LPARAM)
// gamemd 0x60DF90 OwnerDraw::ComboDropWindowHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x60D540)
std::intptr_t OPENYR_CALLBACK OwnerDraw::ComboDropWindowHandlerProc(void * window, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	// (?) A brush made the first time (bit 1 of 0xAC1B9C guards it) and
	// never used.
	static void * const UnusedBrush = Platform::Create_Solid_Brush(0x306030); // 0x7E1078; 0xAC18A0
	static_cast<void>(UnusedBrush);

	LTRBStruct display; // 0xAC
	LTRBStruct client;  // 0x3C
	if constexpr (Fixes::Enabled) {
		// FIX ComboDropRectsUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for a rectangle a call fails to fill (the
		// window's display and client rectangles here, its window
		// rectangle and the display rectangles of the window and its
		// parent below); this makes them zero.
		display = LTRBStruct{};
		client = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &display);       // 0x775690
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	LTRBStruct dialogDisplay{};                 // 0xDC, zeroed first
	int const barWidth = ControlInsetPx * 2 + 0x12; // 0x2C; 0xAC1DF0
	int needsBar = -1;  // 0x18: -1 for the three messages that do not measure
	int barRange = 0;   // 0x38: the items less the rows that fit
	void * const dialog = ComboDropComboBox != nullptr ? Platform::Get_Parent(ComboDropComboBox) : nullptr; // 0x1C; 0x7E14EC
	OwnerDrawDialogElement * dialogElement = nullptr; // 0x34
	if (dialog != nullptr) {
		dialogElement = Dialogs.Find(dialog); // inline, hash 0xAC1B18
		UI::GetDisplayRect(dialog, &dialogDisplay);
	}
	ComboDropActiveParentHwnd = dialog; // 0xAC48C4
	ComboDropActiveDropHwnd = window;   // 0xAC48C0
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // ebp, 0x30
	// (Without one, "ComboBox dropdown windata = NULL\n" (0x8357E0) goes to
	// the compiled-out print 0x4068E0.)
	OwnerDrawDialogElement * const comboElement
		= ComboDropComboBox != nullptr ? Dialogs.Find(ComboDropComboBox) : nullptr; // 0x10

	if (message != 0x146 && message != 0x154 && message != 0x115) { // CB_GETCOUNT, CB_GETITEMHEIGHT, WM_VSCROLL
		int const count = SendInt(ComboDropComboBox, 0x146);
		int height = SendInt(ComboDropComboBox, 0x154);
		if (height <= 1) {
			height = 1;
		}
		int const high = client.Bottom - client.Top;
		needsBar = height * count > high ? 1 : 0;
		barRange = count - high / height;
		if (element != nullptr) {
			if (reinterpret_cast<std::uintptr_t>(element->LinkedWindow) > 1) { // unsigned: not while it is made
				// SBM_SETSCROLLINFO. The executable leaves nPage and
				// nTrackPos as its stack held them; the mask leaves them
				// out and the scroll bar does not read them (zero here).
				ScrollInfo info; // 0xBC
				info.Size = 0x1C;
				info.Mask = 5; // SIF_RANGE | SIF_POS
				info.Min = 0;
				info.Max = barRange;
				info.Pos = element->Word(DropTop);
				Send(element->LinkedWindow, 0xE9, 0, reinterpret_cast<std::intptr_t>(&info));
			}
			if (element->LinkedWindow != nullptr) {
				// Quirk kept: also the 1 that stands for the bar while it
				// is made.
				Platform::Bring_Window_To_Top(element->LinkedWindow); // 0x7E14CC
			}
		}
	}

	switch (message) {
	case 0xF: { // WM_PAINT
		BitFont * const font = dialogElement->Font; // +0x64 (the dialog's element unchecked); 0x20
		int const count = SendInt(ComboDropComboBox, 0x146);      // 0x38
		int const itemHeight = SendInt(ComboDropComboBox, 0x154); // 0x30: not made at least 1 here
		int const high = client.Bottom - client.Top;              // 0xD8, 0x60
		int const hover = element->Word(DropHover);               // 0x78 (the element unchecked)
		int const width = display.Right - display.Left;           // 0x5C
		RectangleStruct const behind{display.Left - dialogDisplay.Left, display.Top - dialogDisplay.Top, client.Right,
			client.Bottom}; // 0x118: the list's place in the dialog's picture
		if (element->CacheSurface == nullptr) {
			// The list's picture (+0x10): the dialog's picture under it,
			// darkened. operator new(0x20) and the BSurface constructor
			// inline; the executable keeps a failed allocation's null and
			// calls through it. Quirk kept: a picture already made is used
			// whatever its size.
			RectangleStruct const whole{0, 0, client.Right, client.Bottom}; // 0x7C
			Surface * const picture = new BSurface(client.Right, client.Bottom);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			if (dialogElement != nullptr && dialogElement->CacheSurface != nullptr) {
				picture->CopyFromPart(&whole, dialogElement->CacheSurface, &behind, false, true); // slot 2
			}
			int pixels = client.Right * client.Bottom;
			auto * pixel = static_cast<unsigned short *>(picture->Lock(0, 0)); // slot 23
			while (pixels > 0) {
				// Each channel times 255 less the element's alpha (its low
				// byte, read again for every pixel), over 256; red and green
				// masked again, blue not (red with the dword at 0xAC48B8,
				// red and green: the same here).
				unsigned const alpha = static_cast<unsigned char>(element->Alpha()); // +0xC8
				unsigned const inverse = 0xFF - alpha;
				BlendAlpha = static_cast<int>(alpha);     // 0xB78834
				BlendInverse = static_cast<int>(inverse); // 0xB78838
				unsigned const oldPixel = *pixel;
				unsigned const green = (((ColorShiftGreen & oldPixel) * inverse) >> 8) & ColorShiftGreen; // 0xAC48BA
				unsigned const red = (((ColorShiftRed & oldPixel) * inverse) >> 8) & ColorShiftRed;       // 0xAC48B8
				unsigned const blue = ((ColorShiftBlue & oldPixel) * inverse) >> 8;                       // 0xAC48BC
				*pixel++ = static_cast<unsigned short>(green | red | blue);
				--pixels;
			}
			picture->Unlock(); // slot 24, also when nothing was darkened
		}
		RectangleStruct const shown{display.Left, display.Top, width, high}; // 0x54
		RectangleStruct const part{0, 0, width, high};                       // 0x7C
		DSurface::Alternate->CopyFromPart(&shown, element->CacheSurface, &part, false, true); // slot 2; 0x887310

		// The frame (ColorRefToPixel's arithmetic inline), widened over the
		// scroll bar while there is one.
		unsigned border = ColorRefToPixel(DefaultBorderColor); // 0xAC4624
		if (comboElement != nullptr && comboElement->Byte(ComboAltLook) != 0) {
			border = ColorRefToPixel(AltBorderColor); // 0xAC1DD8
		}
		RectangleStruct frame{display.Left, display.Top, width, high}; // 0xEC
		DrawBeveledBorder(DSurface::Alternate, &frame, 2, static_cast<int>(border)); // 0x6208F0
		if (needsBar != 0 && element != nullptr && element->LinkedWindow != nullptr) {
			RectangleStruct wider{display.Left, display.Top, width + barWidth, high}; // 0x9C
			DrawBeveledBorder(DSurface::Alternate, &wider, 2, static_cast<int>(border));
		}

		// The rows from the first shown, each while it fits whole.
		int index = element->Word(DropTop); // 0x2C
		int const first = index * itemHeight; // 0x64
		for (int offset = first; index < count; ++index, offset += itemHeight) { // 0x34; the colour pointer 0x4C
			int const left = display.Left;                  // 0x9C
			int const rowWidth = display.Right - display.Left; // esi
			int const top = offset - first + display.Top;   // 0xA0
			if (offset - first + itemHeight > high) {
				break;
			}
			// The item's text from its node (the stock procedure's item
			// data: LB_GETITEMDATA, then CB_GETITEMDATA).
			std::uintptr_t const procedure = OldProcedure(ComboDropComboBox); // inline
			// The text (0x128, 0x80 characters). Quirk kept: cutting a text
			// of 0x7F characters writes "..." and its terminator two
			// characters past the 0x80, into frame bytes this path does not
			// use; two more here.
			WideChar text[0x80 + 2];
			text[0] = 0;
			std::intptr_t node = Platform::Call_Window_Proc(procedure, ComboDropComboBox, 0x199, Word32(index), 0); // 0x7E1488
			if (node == -1 || node == 0) {
				node = Platform::Call_Window_Proc(procedure, ComboDropComboBox, 0x150, Word32(index), 0);
			}
			if (node != -1 && node != 0) {
				WideCopyN(text, reinterpret_cast<ListNode const *>(node)->Text, 0x80); // 0x7CA422; +0x08
				text[0x7F] = 0;
				// (wcslen 0x7CA405 follows; its answer is not used.)
			}
			if (index == hover) {
				RectangleStruct const fill{left, top, rowWidth, itemHeight}; // 0x108
				unsigned color = comboElement != nullptr && comboElement->Byte(ComboAltLook) != 0
					? AltSelectionFillColor   // 0xAC4880
					: ListSelectionFillColor; // 0xAC4604
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 [UISettings] Color.Combobox.Selection= (Ares 0.2).
					color = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Combobox, color);
				}
				DSurface::Alternate->FillRect(fill, ColorRefToPixel(color)); // slot 5
			}
			LTRBStruct area{left + 3, top, left + rowWidth, top + itemHeight}; // 0x8C
			unsigned color = PrimaryTextColor; // 0xAC18A4
			if (comboElement != nullptr && comboElement->Byte(ComboAltLook) != 0) {
				color = AltComboTextColor; // 0xAC1CB0
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 [UISettings] Color.Combobox.Text= (Ares 0.2).
				color = Library::Gamma2::Ui_Color(comboElement != nullptr && comboElement->Byte(ComboAltLook) != 0 ? Library::Gamma2::Ui_Observer : Library::Gamma2::Ui_Combobox, color);
			}
			if (index < ComboColorCount && comboElement != nullptr && comboElement->Word(ComboColors + index * 4) >= 0) {
				// The item's colour is the text's (quirk kept: also when the
				// combo box does not show the colours); filled two pixels
				// inside the row when it does.
				color = static_cast<unsigned>(comboElement->Word(ComboColors + index * 4));
				if (comboElement->Byte(ComboShowColors) != 0) {
					RectangleStruct fill{left, top, rowWidth, itemHeight}; // 0x7C
					InsetRect(&fill, 2); // 0x72A9E0
					DSurface::Alternate->FillRect(fill, ColorRefToPixel(color)); // ColorRefToPixel's arithmetic inline
				}
			}
			// The text cut to the client width less 0x14: while it is wider
			// its last character goes and "..." (0x8357D8) is put on the end
			// (BitFont::GetTextWidth 0x433ED0 with 0); nothing for an empty
			// text, and the cutting stops when no character is left.
			int const room = client.Right - 0x14; // 0x18
			int length = WideLength(text);        // 0x7CA405
			int textWidth = font->GetTextWidth(text, 0);
			if (length != 0) {
				while (textWidth > room) {
					--length;
					text[length] = 0;
					WideAppend(text, u"..."); // 0x7CA45F
					textWidth = font->GetTextWidth(text, 0);
					if (length == 0) {
						break;
					}
				}
			}
			DrawWideText(DSurface::Alternate, text, &area, font, color, 4, 0xC, 0, 0, 0); // 0x621040
		}

		// The list copied from the screen to the Primary where the window is.
		DSurface::Alternate->Lock(0, 0); // slot 23
		DSurface::Primary->Lock(0, 0);   // 0x887308
		LTRBStruct windowRect; // 0xBC
		if constexpr (Fixes::Enabled) {
			windowRect = LTRBStruct{}; // (see FIX ComboDropRectsUnset)
		}
		Platform::Get_Window_Rect(window, &windowRect); // 0x7E13BC
		// (The executable adds the window rectangle less the display
		// rectangle to the display rectangle's corner.)
		RectangleStruct const to{display.Left + (windowRect.Left - display.Left),
			display.Top + (windowRect.Top - display.Top), width, high}; // 0x68
		DSurface::Primary->CopyFromPart(&to, DSurface::Alternate, &shown, false, true); // slot 2
		DSurface::Primary->Unlock();   // slot 24
		DSurface::Alternate->Unlock();
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}

	case 0x14: // WM_ERASEBKGND
		return 0;

	case 0x1: { // WM_CREATE: the combo box is lpCreateParams (the CREATESTRUCT's first word)
		Platform::Mouse_SetCapture(window); // 0x7E13FC
		ComboDropComboBox = *reinterpret_cast<void * const *>(lParam);
		// "Dropd=%p  Master=%p  Dlg=%p" (0x8357BC) with the window, the
		// combo box and its parent, sprintf'd (0x7C8EF4) for the
		// compiled-out print 0x4068E0: only the parent is asked.
		static_cast<void>(Platform::Get_Parent(ComboDropComboBox));
		Platform::Timer_Set(window, 0, 0x14); // 0x7E1494
		return 0;
	}

	case 0x2: // WM_DESTROY
		SessionIpb::UnregisterHwnd(window); // 0x53E420
		break;

	case 0x82: // WM_NCDESTROY
		ComboDropActiveDropHwnd = nullptr;
		ComboDropActiveParentHwnd = nullptr;
		Platform::Mouse_ReleaseCapture(); // 0x7E13F8
		Platform::Timer_Kill(window, 0);  // 0x7E148C
		break;

	case 0x113: { // WM_TIMER: the capture taken again while the window has it
		void * const captured = Platform::Mouse_GetCapture(); // 0x7E13B0
		if (captured == window) {
			Platform::Mouse_ReleaseCapture();
			Platform::Sleep_For(0); // 0x7E11F0
			Platform::Mouse_SetCapture(captured);
		}
		break;
	}

	case 0x115: { // WM_VSCROLL: the first item shown follows the scroll bar (the element unchecked)
		int const position = SendInt(element->LinkedWindow, 0xE1); // SBM_GETPOS
		if (position != SendInt(window, 0x15B)) {
			Send(window, 0x15C, Word32(position), 0);
		}
		break;
	}

	case 0x15B: // (?) the first item shown
		if (element != nullptr) {
			return element->Word(DropTop);
		}
		break;

	case 0x15C: { // (?) the first item shown set (within the items; the element unchecked)
		int const count = SendInt(ComboDropComboBox, 0x146);
		int const itemHeight = SendInt(ComboDropComboBox, 0x154);
		if (count == 0 || itemHeight == 0) {
			break;
		}
		int const rows = (client.Bottom - client.Top) / itemHeight;
		int top = static_cast<int>(wParam);
		if (top < 0) {
			top = 0;
		}
		int const most = count - rows;
		if (most <= 0) {
			top = 0;
		} else if (top > most) {
			top = most;
		}
		if (top != element->Word(DropTop)) {
			element->SetWord(DropTop, top);
			Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		}
		return 0;
	}

	case 0x200: { // WM_MOUSEMOVE (the element unchecked)
		// The point's two words put together again.
		auto const point = static_cast<std::uint32_t>(lParam);
		int const item = SendInt(window, 0x4E8, 0, static_cast<std::intptr_t>(static_cast<std::int32_t>(point)));
		if (item == -1) {
			return 0;
		}
		if (element->Word(DropHover) != item) {
			Platform::Invalidate_Rect(window, nullptr, 0);
		}
		element->SetWord(DropHover, item);
		void * const tip = Platform::Get_Dialog_Item(dialog, 0x695); // 0x7E14A8; 0x38
		if (tip == nullptr) {
			return 0;
		}
		// The item's tooltip text from the dialog, else the combo box's
		// (GetTooltipText 0x603F00 inline twice: 0x7B66C0, 0x7B6720,
		// 0x7B6760, 0x7B68E0).
		WideWstring text = GetTooltipText(dialog, ComboDropComboBox, item); // 0x10
		if (text.PeekBuffer()[0] == 0) { // wcscmp against u"" (0x7CA5D3; 0x887734)
			text = GetTooltipText(dialog, ComboDropComboBox, -1);
			if (text.PeekBuffer()[0] == 0) {
				return 0;
			}
		}
		Send(tip, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7B7140
		return 0;
	}

	case 0x201:   // WM_LBUTTONDOWN
	case 0x203: { // WM_LBUTTONDBLCLK
		auto const point = static_cast<std::uint32_t>(lParam);
		int const x = static_cast<int>(point & 0xFFFF); // ebx
		int const y = static_cast<int>(point >> 16);    // esi
		if (x > client.Right && x < client.Right + ScrollWidthOf(element) && y > 0 && y < client.Bottom) {
			// On the scroll bar beside the list: the bar gets the click.
			Send(element->LinkedWindow, message, wParam, lParam);
			break;
		}
		VocClass::PlayGlobal(RulesClass::Instance->GUIComboCloseSound, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x1A8
		// (The words are never negative: the first two tests always pass.)
		if (x >= 0 && y >= 0 && x <= client.Right && y <= client.Bottom) {
			// In the list: the item there picked, the drop closed, the
			// dialog told (CBN_SELCHANGE).
			int itemHeight = SendInt(ComboDropComboBox, 0x154);
			int const count = SendInt(ComboDropComboBox, 0x146);
			if constexpr (Fixes::Enabled) {
				// FIX ComboDropZeroItemHeight: the executable divides by the
				// item height the combo box answers (CB_GETITEMHEIGHT) and
				// faults on 0 (here and for message 0x4E8); this counts 0
				// as 1.
				if (itemHeight == 0) {
					itemHeight = 1;
				}
			}
			int item = y / itemHeight; // idiv
			if (element != nullptr) {
				item += element->Word(DropTop);
			}
			if (item < 0) {
				item = 0;
			}
			if (count - 1 < item) {
				item = count - 1;
			}
			Send(ComboDropComboBox, 0x14E, Word32(item), 0); // CB_SETCURSEL
			auto const id = static_cast<unsigned>(Platform::Get_Window_Long(ComboDropComboBox, -12)); // 0x7E1474; GWL_ID
			if (needsBar != 0) {
				Platform::Destroy_Window(element->LinkedWindow); // 0x7E13F4
			}
			Platform::Mouse_ReleaseCapture();
			Send(ComboDropComboBox, 0x14F, 0, 0); // CB_SHOWDROPDOWN
			Platform::Post_Message(dialog, 0x111, (id & 0xFFFF) | 0x10000,
				reinterpret_cast<std::intptr_t>(ComboDropComboBox)); // 0x7E14AC; WM_COMMAND, CBN_SELCHANGE
			return 0;
		}
		if (needsBar != 0) {
			Platform::Destroy_Window(element->LinkedWindow);
		}
		Platform::Mouse_ReleaseCapture();
		Send(ComboDropComboBox, 0x14F, 0, 0);
		return 0;
	}

	case 0x4E8: { // (?) the item at the point lParam (x low, y high); -1 outside the list (the element unchecked)
		auto const point = static_cast<std::uint32_t>(lParam);
		int const x = static_cast<int>(point & 0xFFFF);
		int const y = static_cast<int>(point >> 16);
		int item = -1;
		if (x >= 0 && y >= 0 && x < client.Right && y < client.Bottom) {
			int itemHeight = SendInt(ComboDropComboBox, 0x154);
			int const count = SendInt(ComboDropComboBox, 0x146);
			if constexpr (Fixes::Enabled) {
				if (itemHeight == 0) { // (see FIX ComboDropZeroItemHeight)
					itemHeight = 1;
				}
			}
			item = y / itemHeight + element->Word(DropTop);
			if (item < 0) {
				item = 0;
			}
			if (count - 1 < item) {
				item = count - 1;
			}
		}
		return item;
	}

	case 0x4EA: // (?) the combo box
		return reinterpret_cast<std::intptr_t>(ComboDropComboBox);

	case 0x7E8: // (?) the combo box's selection as the hovered item (the element unchecked)
		element->SetWord(DropHover, SendInt(ComboDropComboBox, 0x147)); // CB_GETCURSEL
		return 0;

	default:
		break;
	}

	// The scroll bar made when the items overflow, destroyed when they fit.
	if (needsBar == 1) {
		if (element != nullptr && element->LinkedWindow == nullptr) {
			element->LinkedWindow = reinterpret_cast<void *>(1); // while it is made
			static_cast<void>(Platform::Get_Window_Long(window, -12)); // GWL_ID, not used
			void * const owner = Platform::Get_Parent(window); // 0x1C
			LTRBStruct ownerRect; // 0xBC
			LTRBStruct own;       // 0x68
			if constexpr (Fixes::Enabled) {
				ownerRect = LTRBStruct{}; // (see FIX ComboDropRectsUnset)
				own = LTRBStruct{};
			}
			UI::GetDisplayRect(owner, &ownerRect);
			UI::GetDisplayRect(window, &own);
			int const x = own.Left - ownerRect.Left; // ebp
			int const y = own.Top - ownerRect.Top;   // ebx
			unsigned char look = 0; // 0x50: the combo box's look
			if (comboElement != nullptr) {
				look = comboElement->Byte(ComboAltLook);
			}
			void * const bar = Platform::Create_Window_Ex(0, "Scrollbar", nullptr, 0x50010001, x - barWidth + client.Right,
				y + client.Top, barWidth, own.Bottom - own.Top, owner, nullptr, Game::hInstance, nullptr); // 0x7E14D4; 0x8357B0, 0xB732F0
			element->LinkedWindow = bar;
			SetScrollWidth(element, barWidth);
			RegisterChildControlProc(bar, 0); // 0x60F9A0: it puts the bar in Dialogs
			// The bar's element (inline, unchecked): the drop window as its
			// owner, the drop window's own look byte (not the combo box's).
			OwnerDrawDialogElement * const barElement = Dialogs.Find(element->LinkedWindow); // 0x14
			barElement->ScrollOwner = window;                               // +0x08
			barElement->SetByte(ComboAltLook, element->Byte(ComboAltLook)); // +0xCD
			ScrollInfo info; // 0xEC (nPage and nTrackPos as above)
			info.Size = 0x1C;
			info.Mask = 5;
			info.Min = 0;
			info.Max = barRange;
			info.Pos = element->Word(DropTop);
			Send(element->LinkedWindow, 0xE9, 0, reinterpret_cast<std::intptr_t>(&info)); // SBM_SETSCROLLINFO
			Send(element->LinkedWindow, 0x4F1, 0, look); // the alternate look
			Platform::Set_Window_Pos(window, nullptr, 0, 0, own.Right - own.Left - barWidth, own.Bottom - own.Top, 2); // 0x7E13F0; SWP_NOMOVE
			Platform::Show_Window(element->LinkedWindow, 5); // 0x7E1498; SW_SHOW
			Platform::Bring_Window_To_Top(element->LinkedWindow);
			Platform::Invalidate_Rect(element->LinkedWindow, nullptr, 0);
			Platform::Update_Window(element->LinkedWindow); // 0x7E146C
			Send(element->LinkedWindow, 0x4A9, reinterpret_cast<std::uintptr_t>(element->LinkedWindow), 1); // to the top
			Send(element->LinkedWindow, 0x4D2, 0, 1); // the capture return
			LTRBStruct const covered{x, y, client.Right + x + 1, client.Bottom + y + 1}; // 0x8C
			Platform::Validate_Rect(owner, &covered);
		}
	} else if (needsBar == 0) {
		if (element != nullptr && element->LinkedWindow != nullptr && element->NeedsControlImage == 0) { // +0x0C, +0x20
			Platform::Destroy_Window(element->LinkedWindow);
			void * const bar = element->LinkedWindow; // read again; 0x10
			std::uintptr_t procedure = 0;
			DialogProcs.Remove(bar, &procedure); // inline (0xAC1B48)
			{
				OwnerDrawDialogElement removed; // 0x128: the constructor inline, the destructor inline
				Dialogs.Remove(bar, &removed);  // inline (0xAC1B00; 0x623560, 0x6234B0, 0x6233A0, 0x625070, 0x625830)
			}
			SubclassProcs.Remove(bar, &procedure); // inline (0xAC18C0)
			std::intptr_t const info = Platform::Get_Window_Long(bar, -21); // GWL_USERDATA
			if (info != 0) {
				::operator delete(reinterpret_cast<void *>(info)); // 0x7C8B3D
			}
			Platform::Set_Window_Long(bar, -21, 0); // 0x7E1470
			SessionIpb::UnregisterHwnd(bar);        // 0x53E420
			element->LinkedWindow = nullptr;
			SetScrollWidth(element, 0);
			Platform::Set_Window_Pos(window, nullptr, 0, 0, client.Right - client.Left + barWidth, client.Bottom - client.Top, 2);
			void * const owner = Platform::Get_Parent(window); // 0x1C
			LTRBStruct ownerRect; // 0xBC
			if constexpr (Fixes::Enabled) {
				ownerRect = LTRBStruct{}; // (see FIX ComboDropRectsUnset)
			}
			UI::GetDisplayRect(owner, &ownerRect);
			int const left = display.Left - ownerRect.Left;
			int const top = display.Top - ownerRect.Top;
			LTRBStruct const covered{left, top, left + client.Right + barWidth, top + client.Bottom + 1}; // 0x8C
			Platform::Validate_Rect(owner, &covered);
		}
	}
	return Platform_DefWindowProc(window, message, static_cast<unsigned long>(wParam), static_cast<long>(lParam)); // 0x7E1394
}
