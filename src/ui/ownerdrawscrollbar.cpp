// The owner-drawn scroll bar's window procedure (wave 25b; ui/ownerdraw.h).
//
// The executable's body runs from 0x61C690 to 0x61D5D0: Ghidra cut its
// last part (the loop of WM_LBUTTONDOWN and WM_LBUTTONDBLCLK, from
// 0x61D450, and the end every message shares, from 0x61D513) into
// FUN_0061D450 and FUN_0061D513, and made FUN_0061D4F0 at a byte inside an
// instruction there; its jump table (0x61D5D4) and index table (0x61D5F0)
// follow the body. All of it is here.

#include "platform/systemcall.h"
#include "ui/ownerdraw.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/mouse.h"
#include "platform/window.h"
#include "platform/windowtree.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cmath>

namespace {

// The scroll bar's fields in its element (named by behavior).
int const ScrollHeld = 0xE8;          // (?) the mouse button held on it
int const ScrollDragging = 0xEC;      // (?) the thumb dragged
int const ScrollRange = 0xF0;         // (?) the range's top (0 counts as 100)
int const ScrollPosition = 0xF4;      // (?) the position
int const ScrollUpPressed = 0xF8;     // (?) the up arrow drawn pressed
int const ScrollDownPressed = 0xFC;   // (?) the down arrow drawn pressed
int const ScrollReturnCapture = 0x100; // (?) the capture goes back to ScrollOwner
int const ScrollAltLook = 0xCD;       // (?) one byte: the "g" pictures and AltBorderColor
int const ScrollAlpha = 0xC8;         // the low byte of Alpha: the picture's dimming

int const ArrowHeight = 0x16;

// A COLORREF as a pixel, as the body inlines it: -1 stays -1; red, green and
// blue each shifted right and then left by the Drawing shifts.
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

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
}

} // namespace

// gamemd 0x61C690 OwnerDraw::ScrollBarHandler(HWND, UINT, WPARAM, LPARAM)
// gamemd 0x61D513 OwnerDraw::ScrollBarHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x61C690)
// gamemd 0x61D4F0 OwnerDraw::ScrollBarHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x61C690)
// gamemd 0x61D450 OwnerDraw::ScrollBarHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x61C690)
std::intptr_t OPENYR_CALLBACK OwnerDraw::ScrollBarHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	LTRBStruct client;  // what the stack held when the calls fail (see FIX ScrollBarRectsUnset)
	LTRBStruct display;
	if constexpr (Fixes::Enabled) {
		// FIX ScrollBarRectsUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for the client and display rectangles when
		// GetClientRect or GetDisplayRect fails; this makes them zero.
		client = LTRBStruct{};
		display = LTRBStruct{};
	}
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	UI::GetDisplayRect(window, &display); // 0x775690
	int const inset = ControlInsetPx; // 0xAC1DF0
	client.Bottom -= 2 * inset;
	client.Right -= 2 * inset;
	display.Right -= inset;
	display.Top += inset;
	display.Left += inset;
	display.Bottom -= inset;

	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return 0;
	}
	bool const returnCapture = element->Word(ScrollReturnCapture) != 0;
	int held = element->Word(ScrollHeld);
	int dragging = element->Word(ScrollDragging);
	int range = element->Word(ScrollRange);
	int position = element->Word(ScrollPosition);
	int upPressed = element->Word(ScrollUpPressed);
	int downPressed = element->Word(ScrollDownPressed);
	if (range == 0) {
		range = 100;
	}
	int const width = client.Right - client.Left;
	int thumbTop = 0;
	int thumbBottom = 0;
	int code = 0; // SB_LINEUP
	int track = client.Bottom - client.Top - 0x2C;
	// fild, fldln2 and fyl2x give ln(range + 1) (the C library's log stands
	// in), then the chopped products and difference, _ftol.
	double const logarithm = std::log(static_cast<double>(range + 1));
	int thumb = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(track),
		FPU::Chop_Multiply(FPU::Chop_Multiply(logarithm, static_cast<double>(track)), 0.2))); // 0x7C5F00; 0x7E3548
	if (thumb <= 0xE) {
		thumb = 0xE;
	}
	track -= thumb;
	if (track <= 1) {
		track = 1;
	}

	if (message < 0x400 || message == 0x4A5) {
		if (dragging == 0) {
			thumbTop = track * position / range + ArrowHeight + client.Top;
			thumbBottom = thumb + thumbTop;
		} else {
			Point2D cursor;
			Platform::Get_Cursor_Pos(&cursor); // 0x7E13C0
			Platform::Screen_To_Client(window, &cursor); // 0x7E1458
			thumbTop = cursor.Y - thumb / 2;
			if (thumbTop < ArrowHeight) {
				thumbTop = ArrowHeight;
			}
			if (client.Bottom - thumb - ArrowHeight < thumbTop) {
				thumbTop = client.Bottom - thumb - ArrowHeight;
			}
			thumbBottom = thumb + thumbTop;
			position = (thumbTop - ArrowHeight) * range / track;
			code = 5; // SB_THUMBTRACK
		}
	}

	switch (message) {
	case 0xF: { // WM_PAINT
		if (element->SkipDraw()) { // +0xBC
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
			break;
		}
		if (element->NeedsControlImage != 0) { // +0x20
			return 0;
		}
		RectangleStruct const whole{0, 0, client.Right, client.Bottom};
		RectangleStruct const place{display.Left, display.Top, client.Right, client.Bottom};
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC
		OwnerDrawDialogElement * const above = parent != nullptr ? Dialogs.Find(parent) : nullptr;
		LTRBStruct parentDisplay; // (see FIX ScrollBarRectsUnset)
		if constexpr (Fixes::Enabled) {
			parentDisplay = LTRBStruct{};
		}
		UI::GetDisplayRect(parent, &parentDisplay); // 0x775690
		RectangleStruct behind = whole;
		if (above != nullptr && above->CacheSurface != nullptr) {
			behind.X = 0 - parentDisplay.Left + display.Left;
			behind.Y = 0 + (display.Top - parentDisplay.Top);
		}
		Surface * picture = element->CacheSurface; // +0x10
		if (picture != nullptr
			&& (picture->GetWidth() != client.Right || picture->GetHeight() != client.Bottom)) { // slots 31, 32
			delete picture; // slot 0 with 1; quirk kept: CacheSurfaceCount is not counted off
			element->CacheSurface = nullptr;
		}
		if (element->CacheSurface == nullptr) {
			// operator new(0x20) and the BSurface constructor inline; the
			// executable keeps a failed allocation's null and calls through
			// it.
			picture = new BSurface(client.Right, client.Bottom);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			if (above != nullptr && above->CacheSurface != nullptr) {
				picture->CopyFromPart(&whole, above->CacheSurface, &behind, false, true); // slot 2
			}
			int count = client.Right * client.Bottom;
			void * const locked = picture->Lock(0, 0); // slot 23
			auto * pixel = static_cast<unsigned short *>(locked);
			if constexpr (Fixes::Enabled) {
				// FIX ScrollBarPictureNoPixels: the executable dims through
				// the null a failed Lock answers; this dims nothing then.
				if (pixel == nullptr) {
					count = 0;
				}
			}
			while (count > 0) {
				// Each channel towards its mask by the element's alpha (read
				// again for every pixel), the red and green results masked
				// again; blue is not (quirk kept, as CopyDimmedBackground's).
				unsigned const alpha = element->Byte(ScrollAlpha);
				unsigned const inverse = 0xFF - alpha;
				unsigned const red = ColorShiftRed;     // 0xAC48B8
				unsigned const green = ColorShiftGreen; // 0xAC48BA
				unsigned const blue = ColorShiftBlue;   // 0xAC48BC
				unsigned const old = *pixel;
				// (red is masked with the dword at 0xAC48B8, red and green;
				// only the low half is stored)
				unsigned const r = (((red & old) * inverse + red * alpha) >> 8) & red;
				unsigned const g = (((green & old) * inverse + green * alpha) >> 8) & green;
				unsigned const b = ((blue & old) * inverse + blue * alpha) >> 8;
				BlendAlpha = static_cast<int>(alpha);     // 0xB78834
				BlendInverse = static_cast<int>(inverse); // 0xB78838
				*pixel++ = static_cast<unsigned short>(r | g | b);
				--count;
			}
			if (locked != nullptr) {
				picture->Unlock(); // slot 24
			}
		}
		if (above != nullptr && above->CacheSurface != nullptr) {
			DSurface::Alternate->CopyFromPart(&place, above->CacheSurface, &behind, false, true); // 0x887310, slot 2
		}
		unsigned border = PixelOf(DefaultBorderColor); // 0xAC4624
		if (element->Byte(ScrollAltLook) != 0) {
			border = PixelOf(AltBorderColor); // 0xAC1DD8
		}
		RectangleStruct frame = place;
		DrawBeveledBorder(DSurface::Alternate, &frame, 2, static_cast<int>(border)); // 0x6208F0

		// The thumb: the middle picture tiled down it (its own width wide),
		// the top picture at its top and the bottom one at its bottom. (The
		// executable also fills in the thumb's place in the picture, {0,
		// top, width, height}, and reads it nowhere.)
		bool const alt = element->Byte(ScrollAltLook) != 0;
		int const thumbHeight = thumbBottom - thumbTop;
		RectangleStruct grip{display.Left, thumbTop + display.Top, client.Right, thumbHeight};
		RectangleStruct tile = grip;
		Surface * const middle = PCX::Instance.GetSurface(alt ? "gsbgripm.pcx" : "sbgripm.pcx", nullptr); // 0x8359F0, 0x8359E4; 0x6BA140
		bool skipMissing = false;
		if constexpr (Fixes::Enabled) {
			// FIX ScrollBarNoGripPicture: the executable tiles from, asks
			// the size of and copies from a grip picture GetSurface did not
			// find, through null; this leaves out what it is missing (with
			// no middle picture, the top and bottom ones copy nothing).
			skipMissing = true;
		}
		RectangleStruct pictureRect{0, 0, 0, 0};
		if (middle != nullptr || !skipMissing) {
			if (middle != nullptr) {
				tile.Width = middle->GetWidth(); // slot 31
			}
			PCX::Instance.TileToSurface(&tile, DSurface::Alternate, middle, 0, 0); // 0x6BA3E0
			// Quirk kept: the top and bottom pictures' rectangle takes the
			// middle one's height as its width and its width as its height.
			int const middleWidth = middle->GetWidth();   // slot 31
			int const middleHeight = middle->GetHeight(); // slot 32
			pictureRect = RectangleStruct{0, 0, middleHeight, middleWidth};
		}
		Surface * const upper = PCX::Instance.GetSurface(alt ? "gsbgript.pcx" : "sbgript.pcx", nullptr); // 0x8359D4, 0x8359C8
		if (upper != nullptr) {
			grip.Height = upper->GetHeight(); // slot 32
		}
		if (upper != nullptr || !skipMissing) {
			DSurface::Alternate->CopyFromPart(&grip, upper, &pictureRect, false, true); // slot 2
		}
		Surface * const lower = PCX::Instance.GetSurface(alt ? "gsbgripb.pcx" : "sbgripb.pcx", nullptr); // 0x8359B8, 0x8359AC
		if (lower != nullptr) {
			grip.Y = thumbBottom + display.Top - lower->GetHeight(); // slot 32
		}
		if (lower != nullptr || !skipMissing) {
			DSurface::Alternate->CopyFromPart(&grip, lower, &pictureRect, false, true); // slot 2
		}

		// The up arrow: the top 0x16 rows of the picture, its bevel (raised
		// unless pressed) and arrow.
		RectangleStruct const upSource{0, 0, client.Right, ArrowHeight};
		RectangleStruct const upPlace{display.Left, display.Top, client.Right, ArrowHeight};
		DSurface::Alternate->CopyFromPart(&upPlace, element->CacheSurface, &upSource, false, true); // slot 2
		int const bevel = ScrollButtonBevelAlpha; // 0xAC1890
		DrawBlendedBevel(DSurface::Alternate, &upPlace, upPressed == 0, 2, bevel, bevel, bevel, bevel); // 0x6205D0
		Draw_Scroll_Arrow(DSurface::Alternate, &upPlace, true, upPressed != 0, alt); // 0x620720
		// The down arrow: the bottom 0x16 rows, at the display rectangle's
		// bottom.
		RectangleStruct const downSource{0, client.Bottom - ArrowHeight, client.Right, ArrowHeight};
		RectangleStruct const downPlace{display.Left, display.Bottom - ArrowHeight, client.Right, ArrowHeight};
		DSurface::Alternate->CopyFromPart(&downPlace, element->CacheSurface, &downSource, false, true); // slot 2
		DrawBlendedBevel(DSurface::Alternate, &downPlace, downPressed == 0, 2, bevel, bevel, bevel, bevel); // 0x6205D0
		Draw_Scroll_Arrow(DSurface::Alternate, &downPlace, false, downPressed != 0, alt); // 0x620720
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		break;
	}
	case 0x14: // WM_ERASEBKGND
		return 0;
	case 0x84: // WM_NCHITTEST
	case 0x87: // WM_GETDLGCODE
		return Platform::Call_Window_Proc(OldProcedure(window), window, message, wParam, lParam); // 0x7E1488
	case 0xE0: // SBM_SETPOS (quirk kept: a position of 0 is not taken)
		if (static_cast<int>(wParam) <= range && static_cast<int>(wParam) > 0) {
			position = static_cast<int>(wParam);
		}
		break;
	case 0xE1: // SBM_GETPOS: the position as placed above (the cursor's while dragged)
		return position;
	case 0xE2: // SBM_SETRANGE: only the top (lParam)
		range = static_cast<int>(lParam);
		if (position > range) {
			position = range;
		}
		break;
	case 0xE9: { // SBM_SETSCROLLINFO: nMax (+0x0C) and nPos (+0x14) only
		auto const * const info = reinterpret_cast<int const *>(lParam);
		range = info[3];
		position = info[5];
		break;
	}
	case 0x200: // WM_MOUSEMOVE
		if (dragging != 0) {
			LTRBStruct const bar{client.Right - width, client.Top, client.Right, client.Bottom};
			Platform::Invalidate_Rect(window, &bar, 0); // 0x7E149C
		}
		if ((wParam & 1) != 0) { // MK_LBUTTON
			break;
		}
		[[fallthrough]];
	case 0x202: // WM_LBUTTONUP
		held = 0;
		dragging = 0;
		if (upPressed != 0 || downPressed != 0) {
			Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		}
		upPressed = 0;
		downPressed = 0;
		Platform::Timer_Kill(window, 0); // 0x7E148C
		Platform::Mouse_ReleaseCapture(); // 0x7E13F8
		if (returnCapture) {
			Platform::Mouse_SetCapture(element->ScrollOwner); // 0x7E13FC; +0x08
		}
		code = 8; // SB_ENDSCROLL
		break;
	case 0x113: { // WM_TIMER
		Point2D cursor;
		Platform::Get_Cursor_Pos(&cursor); // 0x7E13C0
		Platform::Screen_To_Client(window, &cursor); // 0x7E1458
		upPressed = 0;
		downPressed = 0;
		if (held != 0 && cursor.X > client.Right - width) {
			if (cursor.Y < ArrowHeight) {
				if (dragging == 0) {
					upPressed = 1;
				}
				if (position != 0) {
					code = 0; // SB_LINEUP
					--position;
					Platform::Timer_Set(window, 0, 0x19); // 0x7E1494
					break;
				}
			} else if (cursor.Y > client.Bottom - ArrowHeight) {
				if (dragging == 0) {
					downPressed = 1;
				}
				if (position + 1 <= range) {
					code = 1; // SB_LINEDOWN
					++position;
				}
			}
		}
		Platform::Timer_Set(window, 0, 0x19); // 0x7E1494
		break;
	}
	case 0x201: // WM_LBUTTONDOWN
	case 0x203: { // WM_LBUTTONDBLCLK
		if (message == 0x201) {
			held = 1;
			Platform::Mouse_SetCapture(window); // 0x7E13FC
			Platform::Timer_Set(window, 0, 500); // 0x7E1494
		} else {
			held = 0;
			dragging = 0;
			Platform::Timer_Kill(window, 0); // 0x7E148C
			Platform::Mouse_ReleaseCapture(); // 0x7E13F8
			if (returnCapture) {
				Platform::Mouse_SetCapture(element->ScrollOwner); // 0x7E13FC; +0x08
			}
		}
		int const x = static_cast<int>(static_cast<unsigned>(lParam) & 0xFFFF);
		int const y = static_cast<int>(static_cast<unsigned>(lParam) >> 16);
		int const clicks = message == 0x203 ? 2 : 1;
		downPressed = 0;
		upPressed = 0;
		int const left = client.Right - width;
		int const bottom = client.Bottom;
		// The loop Ghidra cut off (0x61D450, its latch 0x61D513): a double
		// click is two clicks.
		for (int i = clicks; i != 0; --i) {
			if (x <= left) {
				continue;
			}
			if (y < ArrowHeight && position != 0) {
				upPressed = 1;
				code = 0; // SB_LINEUP
				--position;
			} else if (y > bottom - ArrowHeight && position + 1 <= range) {
				++position;
				downPressed = 1;
				code = 1; // SB_LINEDOWN
			} else if (y >= thumbTop && y < thumbBottom) {
				if (message == 0x201) {
					dragging = 1;
				}
			} else {
				thumbTop = y - thumb / 2;
				if (thumbTop < ArrowHeight) {
					thumbTop = ArrowHeight;
				}
				if (bottom - thumb - ArrowHeight < thumbTop) {
					thumbTop = bottom - thumb - ArrowHeight;
				}
				thumbBottom = thumb + thumbTop;
				position = (thumbTop - ArrowHeight) * range / track;
				code = 5; // SB_THUMBTRACK
			}
		}
		break;
	}
	case 0x4D2:
		element->SetWord(ScrollReturnCapture, lParam != 0 ? 1 : 0);
		break;
	case 0x4F1:
		element->SetByte(ScrollAltLook, lParam == 1 ? 1 : 0);
		break;
	default:
		break;
	}

	// The end every message but WM_ERASEBKGND, the old procedure's, a
	// position asked for and a picture skipped share (0x61D522).
	bool const notify = (position != element->Word(ScrollPosition) || range != element->Word(ScrollRange))
		&& element->ScrollOwner != nullptr; // +0x08
	element->SetWord(ScrollHeld, held);
	element->SetWord(ScrollDragging, dragging);
	element->SetWord(ScrollRange, range);
	element->SetWord(ScrollPosition, position);
	element->SetWord(ScrollUpPressed, upPressed);
	element->SetWord(ScrollDownPressed, downPressed);
	if (notify) {
		std::uintptr_t const scroll = ((static_cast<unsigned>(position) & 0xFFFF) << 16) | (static_cast<unsigned>(code) & 0xFFFF);
		Platform::Send_Message(element->ScrollOwner, 0x115, scroll, reinterpret_cast<std::intptr_t>(window)); // 0x7E14A4; WM_VSCROLL
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
	}
	return 0;
}
