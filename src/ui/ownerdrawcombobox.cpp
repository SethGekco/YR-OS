// The owner-drawn combo box's window procedure (wave 26; ui/ownerdrawhandlers2.h).
//
// The executable's body runs from 0x617250 to 0x618BB3 (ret 0x10); its three
// jump tables and their index tables follow in the gap run after it,
// 0x618BB4-0x618D3F: messages 2 to 0xE (0x618BB4, indexes 0x618BC0), 0x147
// to 0x201 (0x618BD0, indexes 0x618BEC) and 0x497 to 0x4F1 (0x618CA8,
// indexes 0x618CE4; the byte 0x90 at 0x618CA7 pads the table). All of it is
// here, converted from the disassembly: the _alloca_probe frame of 0x2B80
// bytes made Ghidra lose the stack. The comments give the frame offsets of
// the locals (esp after the four pushes).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdrawhandlers2.h"
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/dialogcontrol.h"
#include "platform/mouse.h"
#include "platform/postmessage.h"
#include "platform/stricmp.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "text/convert.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"

#include <cstring>
#include <new>

WideChar OwnerDraw::ComboBoxText[0x100 + 2] = {}; // 0xAC18F8

namespace {

using OwnerDraw::DeleteItemStruct;
using ListNode = OwnerDrawDialogElement::ListNode;

// The combo box's words in its element (named by behavior).
int const ComboShowColors = 0xCC; // (?) a byte: the item colours are shown (0x4DD)
int const ComboAltLook = 0xCD;    // (?) a byte: the alternate look (0x4F1)
int const ComboMaxRows = 0xD0;    // (?) the most rows the drop window shows, 0 or less no limit (0x4DE)
int const ComboCurrent = 0xF8;    // (?) the selection, -1 none
int const ComboColors = 0x110;    // (?) the item colours (COLORREFs, -1 none), 0x32 of them
int const ComboColorCount = 0x32;

int const WsDisabled = 0x08000000;

// The frame's two text buffers: a narrow copy of an item's text (0x310,
// 0x80 bytes, then the wide buffer and nothing else up to the return
// address at 0x2B90: the whole stretch here, see FIX
// ComboBoxSelectionTextOverrun) and a narrow text widened for the find
// messages (0x390, 0x1400 characters, its terminator over the return
// address: one more here, see FIX ComboBoxFindTextOverrun).
int const NarrowTextFrame = 0x2B90 - 0x310;
int const WideTextSize = 0x1400;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return Platform::Send_Message(window, message, wParam, lParam); // 0x7E14A4
}

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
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

// The item height the drop window is measured in, as the two idivs use it.
int ItemHeightDivisor(int height)
{
	if constexpr (Fixes::Enabled) {
		// FIX ComboBoxZeroItemHeight: the executable divides by the item
		// height the stock procedure answers (CB_GETITEMHEIGHT) and faults
		// on 0; this counts 0 as 1.
		if (height == 0) {
			height = 1;
		}
	}
	return height;
}

// The selected item's text cut to `room` pixels in `font` (0x617B42): while
// it is wider, its last character goes and "..." (0x8357D8) is put on the
// end, measured again (BitFont::GetTextWidth 0x433ED0 with 0); nothing for
// an empty text, and the cutting stops when no character is left. Quirk:
// a text of 254 or 255 characters gets its "..." and terminator written
// past the 0x100 characters, over AltDisabledTextColor (0xAC1AF8): a low
// half of 0x2E or 0 (see FIX ComboBoxTextOverrun).
void CutText(BitFont * font, int room)
{
	WideChar * const text = OwnerDraw::ComboBoxText;
	// The two characters past the buffer are AltDisabledTextColor's halves.
	unsigned const colour = OwnerDraw::AltDisabledTextColor;
	text[0x100] = static_cast<WideChar>(colour & 0xFFFF);
	text[0x101] = static_cast<WideChar>(colour >> 16);
	int length = WideLength(text); // 0x7CA405
	int width = font->GetTextWidth(text, 0); // 0x433ED0
	if (length != 0) {
		while (width > room) {
			--length;
			text[length] = 0;
			WideAppend(text, u"..."); // 0x7CA45F
			width = font->GetTextWidth(text, 0);
			if (length == 0) {
				break;
			}
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX ComboBoxTextOverrun: the executable's cutting of a text of
		// 254 or 255 characters writes its "..." and terminator past the
		// 0x100 characters of its buffer, over AltDisabledTextColor (the
		// global after it: 0x2E or 0 in its low half); this keeps the
		// colour (the text drawn is the same).
		return;
	}
	OwnerDraw::AltDisabledTextColor = static_cast<unsigned>(text[0x100]) | static_cast<unsigned>(text[0x101]) << 16;
}

} // namespace

// gamemd 0x617250 OwnerDraw::ComboBoxHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::ComboBoxHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::uintptr_t const old = OldProcedure(window); // 0x10
	int wide = 1;             // 0x14: texts given wide
	std::intptr_t result = 0; // edi, 0x18: the answer when the stock procedure is not asked
	LTRBStruct display;       // 0x3C (what the stack held when the calls fail: see FIX ComboBoxRectsUnset)
	LTRBStruct client;        // 0xE0
	LTRBStruct frame;         // 0x100: asked, not read
	if constexpr (Fixes::Enabled) {
		// FIX ComboBoxRectsUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for a rectangle a call fails to fill (the
		// display and client rectangles here, the parent's display
		// rectangle, the drop rectangle and the window rectangles below);
		// this makes them zero.
		display = LTRBStruct{};
		client = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &display); // 0x775690
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	Platform::Get_Window_Rect(window, &frame); // 0x7E13BC

	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18; 0x28
	if (element == nullptr) {
		return Platform::Call_Window_Proc(old, window, message, wParam, lParam); // 0x7E1488
	}

	switch (message) {
	case 0x201:   // WM_LBUTTONDOWN
	case 0x203: { // WM_LBUTTONDBLCLK
		VocClass::PlayGlobal(RulesClass::Instance->GUIComboOpenSound, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x1A4
		// A click on the arrow (right of the client width less 0x14) opens
		// or closes the drop window.
		if (static_cast<int>(lParam & 0xFFFF) > client.Right - 0x14) {
			int const dropped = static_cast<int>(Send(window, 0x157)); // CB_GETDROPPEDSTATE
			Platform::Post_Message(window, 0x14F, dropped != 1 ? 1 : 0, 0); // 0x7E14AC; CB_SHOWDROPDOWN
		}
		return 0;
	}

	case 0x2: // WM_DESTROY: the drop window closed first
		Send(window, 0x14F, 0, 0); // CB_SHOWDROPDOWN
		break;

	case 0x7:     // WM_SETFOCUS
	case 0xC:     // WM_SETTEXT
	case 0xD:     // WM_GETTEXT
	case 0xE:     // WM_GETTEXTLENGTH
	case 0x141:   // CB_LIMITTEXT
	case 0x4B2:   // (?) DefaultHandlerProc's text messages
	case 0x4B3:
	case 0x4B4:
	case 0x4B5: {
		// A drop-down list has no edit: the stock procedure. Otherwise the
		// message goes to each child of the class "listbox" (the stand-in
		// for the edit), CB_LIMITTEXT as EM_LIMITTEXT and WM_SETFOCUS as
		// SetFocus; the last child's answer.
		if ((Platform::Get_Window_Long(window, -16) & 3) == 3) { // 0x7E1474; CBS_DROPDOWNLIST
			break;
		}
		void * child = Platform::Get_Window(window, 5); // 0x7E14C8; GW_CHILD
		if (child == nullptr) {
			return result;
		}
		do {
			char className[0x10]; // 0x6C
			Platform::Get_Class_Name(child, className, 0x10); // 0x7E14DC
			if (Platform_Stricmp(className, "listbox") == 0) { // 0x7C8D20; 0x8359A4
				if (message == 0x7) {
					Platform::Set_Focus(child); // 0x7E13CC
					result = 0;
				} else {
					result = Send(child, message == 0x141 ? 0xC5 : message, wParam, lParam); // EM_LIMITTEXT
				}
			}
			child = Platform::Get_Window(child, 2); // GW_HWNDNEXT
		} while (child != nullptr);
		return result;
	}

	case 0xF: { // WM_PAINT
		BitFont * const font = element->Font; // +0x64; 0x34
		int const dropped = static_cast<int>(Send(window, 0x157)); // CB_GETDROPPEDSTATE; 0x30
		LTRBStruct frame2; // 0xF0: asked, not read
		Platform::Get_Window_Rect(window, &frame2); // 0x7E13BC
		LTRBStruct dropRect; // 0x4C
		if constexpr (Fixes::Enabled) {
			dropRect = LTRBStruct{}; // (see FIX ComboBoxRectsUnset)
		}
		Send(window, 0x152, 0, reinterpret_cast<std::intptr_t>(&dropRect)); // CB_GETDROPPEDCONTROLRECT
		// (The executable then moves the drop rectangle's top down by the
		// box's height and one and its bottom up as far; neither is read.)
		int const width = display.Right - display.Left;
		int const height = display.Bottom - display.Top;
		RectangleStruct place{display.Left, display.Top, width, 0x18}; // 0x5C: the box's top 0x18 rows
		RectangleStruct const whole{0, 0, width, height};               // 0x7C
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC; 0x1C
		OwnerDrawDialogElement * const above = parent != nullptr ? Dialogs.Find(parent) : nullptr; // 0x20
		LTRBStruct parentDisplay; // 0x6C
		if constexpr (Fixes::Enabled) {
			parentDisplay = LTRBStruct{}; // (see FIX ComboBoxRectsUnset)
		}
		UI::GetDisplayRect(parent, &parentDisplay); // 0x775690
		RectangleStruct behind = whole; // 0xBC: the control's place in the parent's picture
		if (above != nullptr && above->CacheSurface != nullptr) {
			behind.X = whole.X - parentDisplay.Left + display.Left;
			behind.Y = whole.Y + (display.Top - parentDisplay.Top);
		}
		if (element->CacheSurface == nullptr) {
			// The control's picture (+0x10): the parent's picture under it,
			// darkened. operator new(0x20) and the BSurface constructor
			// inline; the executable keeps a failed allocation's null and
			// calls through it. Quirk kept: a picture already made is used
			// whatever its size.
			Surface * const picture = new BSurface(width, height);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			if (above != nullptr && above->CacheSurface != nullptr) {
				picture->CopyFromPart(&whole, above->CacheSurface, &behind, false, true); // slot 2
			}
			void * const locked = picture->Lock(0, 0); // slot 23; 0xCC
			int count = width * height;
			auto * pixel = static_cast<unsigned short *>(locked);
			if constexpr (Fixes::Enabled) {
				// FIX ComboBoxPictureNoPixels: the executable darkens
				// through the null a failed Lock answers; this darkens
				// nothing then.
				if (pixel == nullptr) {
					count = 0;
				}
			}
			while (count > 0) {
				// Each channel times 255 less the element's alpha (its low
				// byte, read again for every pixel), over 256; the red and
				// green results masked again, blue not (red with the dword
				// at 0xAC48B8, red and green: the same here).
				unsigned const alpha = static_cast<unsigned char>(element->Alpha()); // +0xC8
				unsigned const inverse = 0xFF - alpha;
				BlendAlpha = static_cast<int>(alpha);     // 0xB78834
				BlendInverse = static_cast<int>(inverse); // 0xB78838
				unsigned const oldPixel = *pixel;
				unsigned const green = (((ColorShiftGreen & oldPixel) * inverse) >> 8) & ColorShiftGreen; // 0xAC48BA
				unsigned const red = (((ColorShiftRed & oldPixel) * inverse) >> 8) & ColorShiftRed;       // 0xAC48B8
				unsigned const blue = ((ColorShiftBlue & oldPixel) * inverse) >> 8;                       // 0xAC48BC
				*pixel++ = static_cast<unsigned short>(green | red | blue);
				--count;
			}
			if (locked != nullptr) {
				picture->Unlock(); // slot 24
			}
		}
		CopyDimmedBackground(&place, window, static_cast<unsigned>(element->Alpha())); // 0x6214B0; +0xC8
		BlendRect(&place, DSurface::Alternate, 0, element->Alpha()); // 0x621B80; 0x887310
		std::intptr_t const style = Platform::Get_Window_Long(window, -16); // 0x7E1474; 0x14
		bool const disabled = (style & WsDisabled) != 0; // 0x20
		// The border's colour, ColorRefToPixel's arithmetic inline.
		unsigned border = 0;
		if (element->Byte(ComboAltLook) != 0) {
			border = ColorRefToPixel(disabled ? AltDisabledBorderColor : AltBorderColor); // 0xAC4620, 0xAC1DD8
		} else {
			border = ColorRefToPixel(disabled ? DisabledBorderColor : DefaultBorderColor); // 0xAC1CA8, 0xAC4624
		}
		DrawBeveledBorder(DSurface::Alternate, &place, 2, static_cast<int>(border)); // 0x6208F0
		RectangleStruct const textBox{place.X, place.Y, place.Width - 0x14, place.Height}; // 0xAC
		bool const altArrow = element->Byte(ComboAltLook) == 1;
		RectangleStruct const arrowBox{display.Right - 0x13, place.Y + 1, place.Width, place.Height}; // 0xD0
		Draw_Scroll_Arrow(DSurface::Alternate, &arrowBox, dropped != 0, dropped != 0, altArrow); // 0x620720
		if (disabled) {
			BlendRect(&place, DSurface::Alternate, 0, element->Alpha()); // 0x621B80; +0xC8
		}
		if ((style & 3) != 3) { // not CBS_DROPDOWNLIST: the edit shows the text
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
			return result;
		}

		// A drop-down list: the selected item's text.
		int const selection = static_cast<int>(Platform::Call_Window_Proc(old, window, 0x147, 0, 0)); // CB_GETCURSEL
		std::uintptr_t const procedure = OldProcedure(window); // inline again
		ComboBoxText[0] = 0;
		std::intptr_t node = Platform::Call_Window_Proc(procedure, window, 0x199, static_cast<std::uintptr_t>(selection), 0); // LB_GETITEMDATA
		if (node == -1 || node == 0) {
			node = Platform::Call_Window_Proc(procedure, window, 0x150, static_cast<std::uintptr_t>(selection), 0); // CB_GETITEMDATA
		}
		if (node != -1 && node != 0) {
			WideCopyN(ComboBoxText, reinterpret_cast<ListNode const *>(node)->Text, 0x100); // 0x7CA422; +0x08
			ComboBoxText[0xFF] = 0; // 0xAC1AF6
			// (wcslen 0x7CA405 follows; its answer is not used.)
		}
		unsigned color = PrimaryTextColor; // 0xAC18A4
		if (element->Byte(ComboAltLook) != 0) {
			color = disabled ? AltDisabledTextColor : AltComboTextColor; // 0xAC1AF8, 0xAC1CB0
		} else if (disabled) {
			color = DisabledTextColor; // 0xAC1CB4
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 [UISettings] Color.Combobox.Text=, .Disabled=, Color.Observer.* (Ares 0.2).
			color = Library::Gamma2::Ui_Color(element->Byte(ComboAltLook) != 0 ? Library::Gamma2::Ui_Observer : Library::Gamma2::Ui_Combobox, color);
		}
		if (element->Byte(ComboShowColors) != 0 && selection >= 0 && selection < ComboColorCount
			&& element->Word(ComboColors + selection * 4) >= 0) {
			// The item's colour filled two pixels inside the text box; the
			// text then takes the same colour (quirk kept: it does not show
			// on its fill).
			RectangleStruct fill = textBox; // 0x8C
			InsetRect(&fill, 2); // 0x72A9E0
			color = static_cast<unsigned>(element->Word(ComboColors + selection * 4));
			DSurface::Alternate->FillRect(fill, ColorRefToPixel(color)); // slot 5; ColorRefToPixel's arithmetic inline
		}
		CutText(font, client.Right - 0x14);
		LTRBStruct area{display.Left + 2, display.Top, display.Right, display.Bottom}; // 0x9C
		DrawWideText(DSurface::Alternate, ComboBoxText, &area, font, color, 4, 0xC, 0, 0, 0); // 0x621040
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}

	case 0x14: // WM_ERASEBKGND
		return 0;

	case 0x2D: { // WM_DELETEITEM: the item's node freed (inline, as RemoveListNode 0x623460)
		auto const * const item = reinterpret_cast<DeleteItemStruct const *>(lParam);
		element->RemoveListNode(reinterpret_cast<ListNode *>(item->ItemData)); // +0x10
		if (element->Word(ComboCurrent) == static_cast<int>(item->ItemID)) { // +0x08
			element->SetWord(ComboCurrent, -1);
		}
		break;
	}

	case 0x111: { // WM_COMMAND
		// The edit's EN_CHANGE (0x300) told to the parent as CBN_EDITCHANGE
		// (5) with the control's ID; for a drop-down list the stock
		// procedure.
		if ((static_cast<unsigned>(wParam) >> 16) != 0x300) {
			break;
		}
		if ((Platform::Get_Window_Long(window, -16) & 3) == 3) {
			break;
		}
		int const id = Platform::Get_Dialog_Control_Id(window); // 0x7E13B4
		void * const owner = Platform::Get_Parent(window);
		Send(owner, 0x111, static_cast<std::uintptr_t>((id & 0xFFFF) | 0x50000), reinterpret_cast<std::intptr_t>(window));
		return result;
	}

	case 0x147: // CB_GETCURSEL
		return element->Word(ComboCurrent);

	case 0x4BD: // (?) the item's text narrow
		wide = 0;
		[[fallthrough]];
	case 0x149:   // CB_GETLBTEXTLEN
	case 0x4C3:   // (?) the item's text wide
	case 0x4D0: { // (?) whether the item's text was given wide
		void * const buffer = reinterpret_cast<void *>(lParam);
		if (buffer != nullptr && message != 0x149 && message != 0x4D0) {
			if (wide != 0) {
				*static_cast<WideChar *>(buffer) = 0;
			} else {
				*static_cast<char *>(buffer) = 0;
			}
		}
		int answer = static_cast<int>(wParam);
		if (answer != -1) {
			std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x150, wParam, 0); // CB_GETITEMDATA
			answer = static_cast<int>(node);
			if (node != -1) {
				if (node == 0) {
					return 0;
				}
				auto const * const item = reinterpret_cast<ListNode const *>(node);
				if (message == 0x4D0) {
					answer = item->Data; // +0x0C
				} else {
					answer = WideLength(item->Text); // +0x08
					if (message == 0x4C3 || message == 0x4BD) {
						bool copy = true;
						if constexpr (Fixes::Enabled) {
							// FIX ComboBoxTextNoBuffer: the executable copies
							// into a null buffer (and faults); this copies
							// nothing.
							copy = buffer != nullptr;
						}
						if (copy) {
							if (wide != 0) {
								WideCopy(static_cast<WideChar *>(buffer), item->Text); // 0x7CA489
							} else {
								WideToCharString(static_cast<char *>(buffer), item->Text, -1); // 0x735090
							}
						}
					}
				}
			}
		}
		return answer >= 0 ? answer : 0;
	}

	case 0x14E: { // CB_SETCURSEL: kept, and the box given the item's text
		int const index = static_cast<int>(wParam);
		element->SetWord(ComboCurrent, index);
		if (index == -1) {
			Send(window, 0x4B4, 0, reinterpret_cast<std::intptr_t>("")); // 0x889F64 (empty)
		} else {
			std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x150, wParam, 0); // CB_GETITEMDATA
			if (node != -1 && node != 0) {
				auto const * const item = reinterpret_cast<ListNode const *>(node);
				if (item->Data != 0) { // +0x0C: given wide
					Send(window, 0x4B2, 0, reinterpret_cast<std::intptr_t>(item->Text)); // +0x08
				} else {
					char narrow[NarrowTextFrame]; // 0x310
					int capacity = -1;
					if constexpr (Fixes::Enabled) {
						// FIX ComboBoxSelectionTextOverrun: the executable
						// narrows the text into 0x80 bytes of its frame
						// without a limit (on over the wide buffer, harmless,
						// and from 0x2880 characters over the return
						// address, which crashes it); this stops at the
						// frame's end.
						capacity = NarrowTextFrame - 1;
					}
					WideToCharString(narrow, item->Text, capacity); // 0x735090
					Send(window, 0x4B4, 0, reinterpret_cast<std::intptr_t>(narrow));
				}
			}
		}
		// The stock procedure gets it too, but for a CBS_DROPDOWN box.
		bool const forward = (Platform::Get_Window_Long(window, -16) & 3) != 2;
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		if (!forward) {
			return result;
		}
		break;
	}

	case 0x14F: { // CB_SHOWDROPDOWN
		result = 1;
		void * const open = element->ComboDropWindow; // +0xF4
		if (wParam == 0) {
			if (open == nullptr) {
				return result;
			}
			Platform::Mouse_ReleaseCapture(); // 0x7E13F8
			void * const closing = element->ComboDropWindow;
			void * const dialog = Platform::Get_Parent(window);
			Send(dialog, 0x4A9, reinterpret_cast<std::uintptr_t>(closing), 0);
			void * const drop = element->ComboDropWindow; // 0x1C
			Platform::Destroy_Window(drop); // 0x7E13F4
			OwnerDrawDialogElement * const dropElement = Dialogs.Find(drop); // inline
			if (dropElement != nullptr && dropElement->CacheSurface != nullptr) {
				delete dropElement->CacheSurface; // slot 0 with 1
				dropElement->CacheSurface = nullptr;
				--CacheSurfaceCount; // 0xAC48B4
			}
			{
				OwnerDrawDialogElement removed; // inline constructor and destructor
				Dialogs.Remove(drop, &removed); // 0x624CA0
			}
			element->ComboDropWindow = nullptr;
			return result;
		}
		if (open != nullptr) {
			return result;
		}
		// The drop window: under the box, as wide as its client area, as
		// high as the items (at least one; at most +0xD0 rows when set,
		// else the drop rectangle while it holds fewer rows than items) and
		// no lower than the parent's bottom, in whole items.
		void * const owner = Platform::Get_Parent(window);
		LTRBStruct ownerRect; // 0x6C
		LTRBStruct dropRect;  // 0x4C
		if constexpr (Fixes::Enabled) {
			ownerRect = LTRBStruct{}; // (see FIX ComboBoxRectsUnset)
			dropRect = LTRBStruct{};
		}
		UI::GetDisplayRect(owner, &ownerRect); // 0x775690
		Send(window, 0x152, 0, reinterpret_cast<std::intptr_t>(&dropRect)); // CB_GETDROPPEDCONTROLRECT
		if (dropRect.Bottom > ownerRect.Bottom) {
			dropRect.Bottom = ownerRect.Bottom;
		}
		int const itemHeight = ItemHeightDivisor(static_cast<int>(Send(window, 0x154))); // CB_GETITEMHEIGHT
		int high = dropRect.Bottom - dropRect.Top;
		int const rows = (high - 1) / itemHeight; // idiv
		int count = static_cast<int>(Send(window, 0x146)); // CB_GETCOUNT
		if (count < 1) {
			count = 1;
		}
		int const most = element->Word(ComboMaxRows);
		if (most > 0) {
			if (count >= most) {
				count = most;
			}
			high = count * itemHeight + 1;
		} else if (rows > count) {
			high = count * itemHeight + 1;
		}
		if (display.Bottom + high > ownerRect.Bottom) {
			high = ownerRect.Bottom - display.Bottom;
		}
		LTRBStruct parentRect; // 0x8C
		LTRBStruct own;        // 0x9C
		if constexpr (Fixes::Enabled) {
			parentRect = LTRBStruct{}; // (see FIX ComboBoxRectsUnset)
			own = LTRBStruct{};
		}
		UI::GetDisplayRect(Platform::Get_Parent(window), &parentRect);
		UI::GetDisplayRect(window, &own);
		int const x = own.Left - parentRect.Left;
		int const y = own.Top - parentRect.Top;
		void * const dialog = Platform::Get_Parent(window);
		void * const drop = Platform::Create_Window_Ex(0, "ComboDropWin", nullptr, 0x40000000, x, y + client.Bottom + 1,
			client.Right, high - high % itemHeight, dialog, nullptr, Game::hInstance, window); // 0x7E14D4; 0x8357A0, WS_CHILD, 0xB732F0
		if (Dialogs.Find(drop) == nullptr) { // inline
			OwnerDrawDialogElement made; // inline constructor, Insert and destructor
			Dialogs.Insert(drop, made);
		}
		SessionIpb::RegisterHwnd(drop); // 0x53E3C0
		SessionIpb::RegisterHwnd(drop); // 0x53E3C0 again (quirk kept: the second finds it there)
		Send(drop, 0x7E8, 0, 0);
		Send(Platform::Get_Parent(window), 0x4A9, reinterpret_cast<std::uintptr_t>(drop), 1); // brought to the top
		Platform::Mouse_SetCapture(drop); // 0x7E13FC
		Platform::Show_Window(drop, 1); // 0x7E1498; SW_SHOWNORMAL
		element->ComboDropWindow = drop;
		return result;
	}

	case 0x150:   // CB_GETITEMDATA
	case 0x151:   // CB_SETITEMDATA
	case 0x199:   // LB_GETITEMDATA
	case 0x19A: { // LB_SETITEMDATA: the node's Value (setting it answers the node)
		std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x150, wParam, 0); // CB_GETITEMDATA
		if (node == -1 || node == 0) {
			return -1;
		}
		auto * const item = reinterpret_cast<ListNode *>(node);
		if (message == 0x150 || message == 0x199) {
			return item->Value; // +0x04
		}
		item->Value = static_cast<int>(lParam);
		return node;
	}

	case 0x497: { // (?) the item heights from the font (+0x64: its LineHeight, +0x1C)
		bool set = true;
		if (element->ComboHeightsSet != 0) { // +0x1C
			int const wanted = element->Font->LineHeight + 6;
			set = static_cast<int>(Send(window, 0x154)) != wanted; // CB_GETITEMHEIGHT
		}
		if (set) {
			Send(window, 0x153, static_cast<std::uintptr_t>(-1), element->Font->LineHeight + 2); // CB_SETITEMHEIGHT: the box
			Send(window, 0x153, 0, element->Font->LineHeight + 6); // the items
			element->ComboHeightsSet = 1;
		}
		element->SetWord(ComboCurrent, -1);
		for (int i = 0; i < ComboColorCount; ++i) { // rep stosd
			element->SetWord(ComboColors + i * 4, -1);
		}
		return result;
	}

	case 0x498: // (?) an item's colour (wParam the item, lParam a COLORREF)
		// Quirk kept: wParam 0x32 is taken too (ja), the word after the
		// colours (+0x1D8), which nothing reads.
		if (static_cast<unsigned>(wParam) <= static_cast<unsigned>(ComboColorCount)) {
			element->SetWord(ComboColors + static_cast<int>(wParam) * 4, static_cast<int>(lParam));
		}
		break;

	case 0x4B8:   // (?) find a narrow prefix
	case 0x4B9:   // (?) find a narrow text
	case 0x4BA:   // (?) find a narrow prefix and select it
	case 0x4BE:   // (?) find a wide prefix
	case 0x4BF:   // (?) find a wide text
	case 0x4C0: { // (?) find a wide prefix and select it
		WideChar wideText[WideTextSize + 1];
		WideChar const * text = reinterpret_cast<WideChar const *>(lParam);
		if (message <= 0x4BA) {
			int capacity = WideTextSize;
			if constexpr (Fixes::Enabled) {
				// FIX ComboBoxFindTextOverrun: the executable widens up to
				// 0x1400 characters into its last buffer of 0x1400 and
				// then its terminator, over the return address (a text of
				// 0x1400 or more crashes it at the return); this keeps the
				// terminator inside.
				capacity = WideTextSize - 1;
			}
			CharToWideString(wideText, reinterpret_cast<char const *>(lParam), capacity); // 0x735060
			text = wideText;
		}
		int const count = static_cast<int>(Platform::Call_Window_Proc(old, window, 0x146, 0, 0)); // CB_GETCOUNT; 0x24
		if (count == -1) {
			return result;
		}
		int index = static_cast<int>(wParam);
		if (index >= count) {
			return -1;
		}
		bool found = false;
		int at = 0; // edi
		for (; !found && index < count; ++index) {
			std::intptr_t const node = Platform::Call_Window_Proc(old, window, 0x150, static_cast<std::uintptr_t>(index), 0); // CB_GETITEMDATA
			at = static_cast<int>(node);
			if (node == -1) {
				continue;
			}
			if constexpr (Fixes::Enabled) {
				// FIX ComboBoxFindNoNode: the executable reads the text of
				// an item without a node (data 0) through null; this
				// passes over it.
				if (node == 0) {
					continue;
				}
			}
			WideChar const * const itemText = reinterpret_cast<ListNode const *>(node)->Text; // +0x08
			int const difference = message == 0x4B9 || message == 0x4BF
				? Platform_Wcsicmp(text, itemText) // 0x7DD0F8
				: WideCompareNoCaseN(text, itemText, WideLength(text)); // 0x7DDE80
			found = difference == 0;
			at = index;
		}
		if (!found) {
			return -1;
		}
		if (message == 0x4BA || message == 0x4C0) {
			// CallWindowProcA (0x7E1488) with this procedure (0x617250).
			return ComboBoxHandlerProc(window, 0x14E, static_cast<std::uintptr_t>(at), 0); // CB_SETCURSEL
		}
		return at;
	}

	case 0x4BB: // (?) a narrow text inserted at wParam
	case 0x4BC: // (?) a narrow text added
		wide = 0;
		[[fallthrough]];
	case 0x4C1:   // (?) a wide text inserted at wParam
	case 0x4C2: { // (?) a wide text added
		bool const add = message == 0x4BC || message == 0x4C2;
		char const * const narrow = wide != 0 ? WideToCharRing(reinterpret_cast<WideChar const *>(lParam))
											  : reinterpret_cast<char const *>(lParam); // 0x7350C0
		std::intptr_t const placed = add
			? Platform::Call_Window_Proc(old, window, 0x143, 0, reinterpret_cast<std::intptr_t>(narrow)) // CB_ADDSTRING
			: Platform::Call_Window_Proc(old, window, 0x14A, wParam, reinterpret_cast<std::intptr_t>(narrow)); // CB_INSERTSTRING
		result = placed;
		if (placed == -1 || placed == -2) { // CB_ERR, CB_ERRSPACE
			return result;
		}
		int const at = static_cast<int>(placed); // 0x1C
		std::size_t const length = wide != 0 ? static_cast<std::size_t>(WideLength(reinterpret_cast<WideChar const *>(lParam)))
											 : std::strlen(reinterpret_cast<char const *>(lParam));
		// One block: the node (0x10 bytes in the executable, its native
		// size here), then the characters (length * 2 + 0x12 bytes there).
		auto * const block = static_cast<unsigned char *>(
			::operator new(sizeof(ListNode) + length * 2 + 2, std::nothrow)); // 0x7C8E17
		auto * const node = reinterpret_cast<ListNode *>(block);
		if (node == nullptr) {
			result = -2;
			Platform::Call_Window_Proc(old, window, 0x144, static_cast<std::uintptr_t>(at), 0); // CB_DELETESTRING
			return result;
		}
		node->Text = reinterpret_cast<WideChar *>(block + sizeof(ListNode));
		node->Next = element->List; // +0x34
		node->Value = 0;
		element->List = node;
		node->Data = wide;
		if (wide != 0) {
			WideCopy(node->Text, reinterpret_cast<WideChar const *>(lParam)); // 0x7CA489
		} else {
			CharToWideString(node->Text, reinterpret_cast<char const *>(lParam), -1); // 0x735060
		}
		std::intptr_t const set = Platform::Call_Window_Proc(old, window, 0x151, static_cast<std::uintptr_t>(at),
			reinterpret_cast<std::intptr_t>(node)); // CB_SETITEMDATA
		if (set != -1 && set != -2) {
			return at;
		}
		result = set;
		Platform::Call_Window_Proc(old, window, 0x144, static_cast<std::uintptr_t>(at), 0); // CB_DELETESTRING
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
		return result;
	}

	case 0x4DA:   // (?) told to the parent too
	case 0x4DB: {
		void * const owner = Platform::Get_Parent(window);
		Send(owner, message, wParam, lParam);
		break;
	}

	case 0x4DD: // (?) the item colours shown (lParam 1)
		element->SetByte(ComboShowColors, static_cast<int>(lParam) == 1 ? 1 : 0);
		break;

	case 0x4DE: // (?) the most rows the drop window shows
		element->SetWord(ComboMaxRows, static_cast<int>(lParam));
		break;

	case 0x4E8: { // (?) the item at a point (lParam, in the box's window), asked of the drop window
		void * const drop = element->ComboDropWindow; // +0xF4
		if (drop == nullptr) {
			return -1;
		}
		LTRBStruct own;       // 0x6C
		LTRBStruct dropFrame; // 0x4C
		if constexpr (Fixes::Enabled) {
			own = LTRBStruct{}; // (see FIX ComboBoxRectsUnset)
			dropFrame = LTRBStruct{};
		}
		Platform::Get_Window_Rect(window, &own); // 0x7E13BC
		Platform::Get_Window_Rect(drop, &dropFrame);
		unsigned const point = static_cast<unsigned>(lParam);
		unsigned const y = ((point >> 16) - static_cast<unsigned>(dropFrame.Top) + static_cast<unsigned>(own.Top)) & 0xFFFF;
		unsigned const x = (static_cast<unsigned>(own.Left - dropFrame.Left) + point) & 0xFFFF;
		return Send(drop, 0x4E8, 0, static_cast<std::intptr_t>(static_cast<int>(y << 16 | x)));
	}

	case 0x4F1: // (?) the alternate look (lParam 1)
		element->SetByte(ComboAltLook, static_cast<int>(lParam) == 1 ? 1 : 0);
		break;

	default:
		break;
	}

	// The stock procedure (0x617EA8; looked up again).
	return Platform::Call_Window_Proc(OldProcedure(window), window, message, wParam, lParam); // 0x7E1488
}
