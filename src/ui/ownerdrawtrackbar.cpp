// The owner-drawn track bar's window procedure (wave 25b; ui/ownerdraw.h).
//
// The executable's body runs from 0x61D950 to 0x61E6F0 in one piece (no
// jump table); the strings it loads are its pictures' names (0x835A00 to
// 0x835A2C) and swprintf's "%d" (0x81B3D0).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "audio/vocclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/mouse.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wintimer.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstdint>

namespace {

// The track bar's fields in its element (named by behavior).
int const TrackHeld = 0xE8;       // (?) the mouse button held on it
int const TrackDragging = 0xEC;   // (?) the thumb dragged
int const TrackRange = 0xF0;      // (?) the range's width, top less bottom (0: asked of the control)
int const TrackPosition = 0xF4;   // (?) the position, counted from the range's bottom
int const TrackMinimum = 0xF8;    // (?) the range's bottom
int const TrackThumb = 0xFC;      // (?) the thumb's place along the track
int const TrackStep = 0x100;      // (?) the step the value is shown and set in (0: 1, the value shown)
int const TrackShowValue = 0x104; // (?) the value box shown
int const TrackSilent = 0x108;    // (?) no click for a change (0x4AE)

int const ValueBoxWidth = 0x32;
int const ThumbWidth = 0xC;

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

// swprintf (0x7CA564), unbounded in the executable; the buffer is 0x20
// characters, which an int's digits cannot fill.
void Format(WideChar * out, std::size_t units, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, units, format, args);
	va_end(args);
}

// The position under `x` along the track (the cursor's while the thumb is
// dragged, a click's beside it), as the body works it out twice: x less 6
// held to 1 and to `right` less the value box and the thumb, its share
// (from 1) of range + 1 over the track (at most the range), from the
// range's bottom rounded down to the step.
int PositionAt(int x, int right, int valueWidth, int range, int track, int minimum, int step)
{
	int place = x - 6;
	if (place < 1) {
		place = 1;
	}
	int const limit = right - valueWidth - ThumbWidth;
	if (limit < place) {
		place = limit;
	}
	int share = (place - 1) * (range + 1) / track;
	if (share >= range) {
		share = range;
	}
	return (share + minimum) / step * step - minimum;
}

// The thumb's place for `position`: its share of the track. The executable
// divides by the range (idiv); see FIX TrackBarZeroRange in the handler.
int ThumbFor(int track, int position, int range)
{
	if constexpr (Fixes::Enabled) {
		if (range == 0) {
			return 0;
		}
	}
	return track * position / range;
}

} // namespace

// gamemd 0x61D950 OwnerDraw::TrackBarHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::TrackBarHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	LTRBStruct client;  // what the stack held when the calls fail (see FIX TrackBarRectsUnset)
	LTRBStruct unused;
	if constexpr (Fixes::Enabled) {
		// FIX TrackBarRectsUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for the client and display rectangles when
		// GetClientRect or GetDisplayRect fails; this makes them zero.
		client = LTRBStruct{};
		unused = LTRBStruct{};
	}
	bool sound = true; // a change clicks; the range and position messages clear it
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	UI::GetDisplayRect(window, &unused); // 0x775690; the rectangle is not read
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return 0;
	}
	int thumb = element->Word(TrackThumb);
	int held = element->Word(TrackHeld);
	int dragging = element->Word(TrackDragging);
	int range = element->Word(TrackRange);
	int minimum = element->Word(TrackMinimum);
	int position = element->Word(TrackPosition);
	int step = element->Word(TrackStep);
	int show = element->Word(TrackShowValue);
	int valueWidth = show != 0 ? ValueBoxWidth : 0;
	int track = client.Right - client.Left - valueWidth - 0xD;
	if (track <= 1) {
		track = 1;
	}

	if (range == 0) {
		// Not set up: the range and position asked of the control's own
		// procedure (TBM_GETRANGEMAX, TBM_GETRANGEMIN, TBM_GETPOS), 100 for
		// an empty range, and written to the element at once.
		std::uintptr_t const procedure = OldProcedure(window);
		int const top = static_cast<int>(Platform::Call_Window_Proc(procedure, window, 0x402, 0, 0)); // 0x7E1488
		minimum = static_cast<int>(Platform::Call_Window_Proc(procedure, window, 0x401, 0, 0));
		range = top - minimum;
		position = static_cast<int>(Platform::Call_Window_Proc(procedure, window, 0x400, 0, 0)) - minimum;
		// FIX TrackBarZeroRange: the executable divides by the range (idiv)
		// here and in TBM_SETRANGE, a fault for an empty one; this puts
		// the thumb at the start then (ThumbFor).
		thumb = ThumbFor(track, position, range);
		if (range == 0) {
			range = 100;
		}
		element->SetWord(TrackThumb, thumb);
		element->SetWord(TrackRange, range);
		element->SetWord(TrackPosition, position);
		element->SetWord(TrackMinimum, minimum);
		element->SetWord(TrackStep, step);
		element->SetWord(TrackShowValue, show);
	}
	if (step == 0) {
		// Quirk kept: the track keeps the width worked out without the
		// value box for this message.
		step = 1;
		valueWidth = ValueBoxWidth;
		show = 1;
	}
	int thumbLeft;
	int thumbRight;
	if (dragging == 0) {
		thumbLeft = client.Left + thumb + 1;
		thumbRight = thumbLeft + ThumbWidth;
	} else {
		Point2D cursor;
		Platform::Get_Cursor_Pos(&cursor); // 0x7E13C0
		Platform::Screen_To_Client(window, &cursor); // 0x7E1458
		position = PositionAt(cursor.X, client.Right, valueWidth, range, track, minimum, step);
		thumb = track * position / range;
		thumbLeft = thumb + 1; // quirk kept: the client's left is not added while dragged
		thumbRight = thumb + 1 + ThumbWidth;
	}

	switch (message) {
	case 0x14: // WM_ERASEBKGND
		return 0;
	case 0xA: // WM_ENABLE
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		break;
	case 0xF: { // WM_PAINT
		LTRBStruct display; // (see FIX TrackBarRectsUnset)
		if constexpr (Fixes::Enabled) {
			display = LTRBStruct{};
		}
		UI::GetDisplayRect(window, &display); // 0x775690
		RectangleStruct const box{display.Left, display.Top, display.Right - display.Left, display.Bottom - display.Top};
		auto const style = static_cast<unsigned>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE; 0x7E1474
		if (element->CacheSurface == nullptr) { // +0x10
			LTRBStruct place;
			LTRBStruct size;
			if constexpr (Fixes::Enabled) {
				place = LTRBStruct{};
				size = LTRBStruct{};
			}
			UI::GetDisplayRect(window, &place);
			Platform::Get_Client_Rect(window, &size);
			// operator new(0x20) and the BSurface constructor inline; the
			// executable keeps a failed allocation's null and calls
			// through it.
			Surface * const picture = new BSurface(size.Right + 1, size.Bottom + 1);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			RectangleStruct const whole{0, 0, size.Right + 1, size.Bottom + 1};
			RectangleStruct const under{place.Left, place.Top, size.Right + 1, size.Bottom + 1};
			picture->CopyFromPart(&whole, DSurface::Alternate, &under, false, true); // slot 2; 0x887310
			BlendRect(&whole, picture, 0, element->Alpha()); // 0x621B80; +0xC8
		}
		if (element->CacheSurface != nullptr) {
			LTRBStruct place;
			LTRBStruct size;
			if constexpr (Fixes::Enabled) {
				place = LTRBStruct{};
				size = LTRBStruct{};
			}
			UI::GetDisplayRect(window, &place);
			Platform::Get_Client_Rect(window, &size);
			RectangleStruct const onScreen{place.Left, place.Top, size.Right + 1, size.Bottom + 1};
			RectangleStruct const whole{0, 0, size.Right + 1, size.Bottom + 1};
			DSurface::Alternate->CopyFromPart(&onScreen, element->CacheSurface, &whole, false, true);
		}
		bool skipMissing = false;
		if constexpr (Fixes::Enabled) {
			// FIX TrackBarNoPicture: the executable asks a missing picture
			// (PCX::GetSurface's null) its size, a fault; this leaves that
			// piece out.
			skipMissing = true;
		}
		if (show != 0) {
			// The value box's middle tiled one row above the box's top,
			// its two ends copied over it.
			int const left = box.Width - valueWidth + box.X + 1;
			int const top = box.Y - 1;
			BSurface * const middle = PCX::Instance.GetSurface("trofm.pcx", nullptr); // 0x835A28; 0x6BA140
			if (middle != nullptr || !skipMissing) {
				RectangleStruct const tile{left, top, valueWidth, middle->GetHeight()}; // slot 32
				PCX::Instance.TileToSurface(&tile, DSurface::Alternate, middle, 0, 0); // 0x6BA3E0
			}
			BSurface * const leftEnd = PCX::Instance.GetSurface("trofl.pcx", nullptr); // 0x835A1C
			if (leftEnd != nullptr || !skipMissing) {
				int const height = leftEnd->GetHeight();
				int const width = leftEnd->GetWidth(); // slot 31
				RectangleStruct const place{left, top, width, height};
				RectangleStruct const whole{0, 0, width, height};
				DSurface::Alternate->CopyFromPart(&place, leftEnd, &whole, false, true);
			}
			BSurface * const rightEnd = PCX::Instance.GetSurface("trofr.pcx", nullptr); // 0x835A10
			if (rightEnd != nullptr || !skipMissing) {
				int const height = rightEnd->GetHeight();
				int const width = rightEnd->GetWidth();
				int const across = rightEnd->GetWidth(); // asked twice
				RectangleStruct const place{box.X + box.Width - across + 1, top, width, height};
				RectangleStruct const whole{0, 0, width, height};
				DSurface::Alternate->CopyFromPart(&place, rightEnd, &whole, false, true);
			}
		}
		// The grip: the whole picture into the thumb's 12 columns at the
		// display rectangle's height.
		RectangleStruct const grip{display.Left + thumbLeft, display.Top, thumbRight - thumbLeft, display.Bottom - display.Top};
		BSurface * const gripPicture = PCX::Instance.GetSurface("trakgrip.pcx", nullptr); // 0x835A00
		if (gripPicture != nullptr || !skipMissing) {
			int const width = gripPicture->GetWidth();
			RectangleStruct const whole{0, 0, width, gripPicture->GetHeight()};
			DSurface::Alternate->CopyFromPart(&grip, gripPicture, &whole, false, true);
		}
		bool const disabled = (style & 0x8000000u) != 0; // WS_DISABLED
		if (disabled) {
			BlendRect(&grip, DSurface::Alternate, 0, DisabledOverlayAlpha); // 0xAC4898
		}
		unsigned color = PixelOf(DefaultBorderColor); // 0xAC4624
		if (disabled) {
			color = PixelOf(DisabledBorderColor); // 0xAC1CA8
		}
		// The two frames: the track's (the width less the value box's), and
		// the value box's, its left 2 in and its width 2 less (quirk kept:
		// drawn without the box too, one column past the right edge and
		// -1 wide).
		RectangleStruct frame{box.X, box.Y, box.Width - valueWidth, box.Height};
		DrawBeveledBorder(DSurface::Alternate, &frame, 2, static_cast<int>(color)); // 0x6208F0
		int const inset = (show != 0 ? 1 : 0) + 1;
		RectangleStruct valueFrame{inset - valueWidth + box.Width + box.X, box.Y, valueWidth - inset, box.Height};
		DrawBeveledBorder(DSurface::Alternate, &valueFrame, 2, static_cast<int>(color));
		if (show != 0) {
			WideChar text[0x20];
			Format(text, 0x20, u"%d", (minimum + position) / step * step); // 0x81B3D0
			unsigned textColor = PrimaryTextColor; // 0xAC18A4
			if (disabled) {
				textColor = DisabledTextColor; // 0xAC1CB4
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 [UISettings] Color.Slider.Text=, .Disabled= (Ares 0.2).
				textColor = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Slider, textColor);
			}
			LTRBStruct area{display.Right - 0x31, display.Top, display.Right, display.Bottom};
			DrawWideText(DSurface::Alternate, text, &area, element->Font, textColor, 5, 0xC, 0, 0, 0); // 0x621040; +0x64
		}
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		break;
	}
	case 0x84:  // WM_NCHITTEST
	case 0x87:  // WM_GETDLGCODE
		return Platform::Call_Window_Proc(OldProcedure(window), window, message, wParam, lParam); // 0x7E1488
	case 0x200: // WM_MOUSEMOVE
		if (dragging != 0) {
			LTRBStruct area = client;
			Platform::Invalidate_Rect(window, &area, 0); // 0x7E149C
		}
		if ((wParam & 1) != 0) { // MK_LBUTTON
			break;
		}
		held = 0;
		dragging = 0;
		Platform::Mouse_ReleaseCapture(); // 0x7E13F8
		break;
	case 0x202: // WM_LBUTTONUP
		held = 0;
		dragging = 0;
		Platform::Mouse_ReleaseCapture(); // 0x7E13F8
		break;
	case 0x201:   // WM_LBUTTONDOWN
	case 0x203: { // WM_LBUTTONDBLCLK
		if (message == 0x201) {
			held = 1;
			Platform::Mouse_SetCapture(window); // 0x7E13FC
		} else {
			held = 0;
			Platform::Mouse_ReleaseCapture(); // 0x7E13F8
		}
		auto const bits = static_cast<std::uint32_t>(lParam);
		int const x = static_cast<int>(bits & 0xFFFF);
		int const y = static_cast<int>(bits >> 16);
		if (y <= client.Bottom - 0x12) {
			break; // above the bottom 18 rows: nothing more
		}
		if (x >= thumbLeft && x < thumbRight) {
			if (message == 0x201) {
				dragging = 1;
			}
			break;
		}
		position = PositionAt(x, client.Right, valueWidth, range, track, minimum, step);
		thumb = track * position / range;
		break;
	}
	case 0x400: // TBM_GETPOS: the value rounded down to the step
		return (minimum + position) / step * step;
	case 0x405: { // TBM_SETPOS: lParam, when within the range
		int const wanted = static_cast<int>(lParam) - minimum;
		if (wanted <= range && wanted >= 0) {
			position = wanted;
		}
		thumb = track * position / range;
		sound = false;
		break;
	}
	case 0x406: { // TBM_SETRANGE: the low word the bottom, the high the top
		auto const bits = static_cast<std::uint32_t>(lParam);
		minimum = static_cast<int>(bits & 0xFFFF);
		range = static_cast<int>(bits >> 16) - minimum;
		if (position > range) {
			position = range;
		}
		if (position < minimum) {
			position = minimum; // quirk kept: held to the range's bottom, not to 0
		}
		thumb = ThumbFor(track, position, range); // (see FIX TrackBarZeroRange)
		sound = false;
		break;
	}
	case 0x4AB: // (?) the step
		step = static_cast<int>(lParam);
		break;
	case 0x4AC: // (?) the value box shown
		show = static_cast<int>(lParam);
		break;
	case 0x4AE: // (?) clicks on a change for a non-zero wParam
		element->SetWord(TrackSilent, static_cast<std::uint32_t>(wParam) == 0 ? 1 : 0);
		break;
	default:
		break;
	}

	// The state written back; a change of position or range redraws the
	// control, tells its parent (WM_HSCROLL, the value in the high word,
	// TB_THUMBTRACK) and clicks, unless set by message or silenced.
	bool const changed = position != element->Word(TrackPosition) || range != element->Word(TrackRange)
		|| minimum != element->Word(TrackMinimum);
	element->SetWord(TrackHeld, held);
	element->SetWord(TrackDragging, dragging);
	element->SetWord(TrackThumb, thumb);
	element->SetWord(TrackRange, range);
	element->SetWord(TrackPosition, position);
	element->SetWord(TrackMinimum, minimum);
	element->SetWord(TrackStep, step);
	element->SetWord(TrackShowValue, show);
	if (changed) {
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC
		std::uintptr_t const code = ((static_cast<unsigned>(minimum + position) & 0xFFFFu) << 16) | 5u;
		Platform::Send_Message(parent, 0x114, code, reinterpret_cast<std::intptr_t>(window)); // 0x7E14A4
		if (sound && element->Word(TrackSilent) == 0) {
			VocClass::PlayGlobal(RulesClass::Instance->GenericClick, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0, +0x70C
		}
	}
	return 0;
}
