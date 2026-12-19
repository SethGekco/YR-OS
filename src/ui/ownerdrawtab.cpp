// The owner-drawn tab control's window procedure (wave 26, w26c10;
// ui/ownerdraw.h).
//
// The executable's body runs from 0x6137D0 to its last `ret` at 0x61418C,
// then a `nop` to 0x614190. The ledger's 0x613A90 starts inside a call of
// its WM_PAINT (the panel's right side, `call [edx+0x80]`): a part of it,
// marked with it. The strings it loads are its pieces' names (0x8358AC to
// 0x835944) and "Title" (0x8358DC).

#include "platform/systemcall.h"
#include "ui/ownerdraw.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

char OwnerDraw::SysTabItemText[0x100];         // 0xAC1BA0
WideChar OwnerDraw::SysTabItemWideText[0x100]; // 0xAC462C

namespace {

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs: 0xAC1B48, its hash 0x624C80); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
}

// A piece's name (sprintf 0x7C8EF4 into the 0x50-byte stack buffer):
// `format` with the letter (movsx).
void PieceName(char (&name)[0x50], char const * format, char letter)
{
	std::snprintf(name, sizeof name, format, static_cast<int>(static_cast<signed char>(letter)));
}

// Magenta as a display pixel, the key of the tabs' end pieces (inline:
// 0xFF shr, 0 shr and 0xFF sar by the shifts at 0x8A0DD0 to 0x8A0DE4).
unsigned short Magenta()
{
	unsigned const blue = (0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
	unsigned const green = (0u >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31);
	unsigned const red = static_cast<unsigned>(0xFF >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
	return static_cast<unsigned short>(blue | green | red);
}

// swprintf (0x7CA564) into SysTabItemWideText (unbounded in the
// executable; the narrow text it widens has at most 0xFF characters).
void Widen(WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(OwnerDraw::SysTabItemWideText, sizeof OwnerDraw::SysTabItemWideText / sizeof(WideChar), format,
		args);
	va_end(args);
}

} // namespace

// gamemd 0x6137D0 OwnerDraw::SysTabHandler(HWND, UINT, WPARAM, LPARAM)
// gamemd 0x613A90 OwnerDraw::SysTabHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x6137D0)
std::intptr_t OPENYR_CALLBACK OwnerDraw::SysTabHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t result = 0; // [esp+0x58]
	// The element (Dialogs, inline: 0xAC1B00, hash 0xAC1B18) and the old
	// procedure, both looked up whatever the message.
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	std::uintptr_t const procedure = OldProcedure(window);

	if (message == 0x14) { // WM_ERASEBKGND
		return 1;
	}
	if (message == 0x85) { // WM_NCPAINT
		return 0;
	}
	if (message == 0x497) {
		// The display rectangle is asked for and not read.
		LTRBStruct unused{};
		UI::GetDisplayRect(window, &unused); // 0x775690
		BSurface * const corner = PCX::Instance.GetSurface("tab_tlu.pcx", nullptr); // 0xAC4848; 0x6BA140; 0x835944
		bool send = true;
		if constexpr (Fixes::Enabled) {
			// FIX SysTabNoCorner: the executable asks a missing tab_tlu
			// (PCX::GetSurface's null) its height and width, a fault; this
			// sends no size at 0x497 and takes the corner as 0 wide when
			// a tab is drawn.
			send = corner != nullptr;
		}
		if (send) {
			// TCM_SETITEMSIZE: 0x59 wide, the corner's height less 1 high.
			unsigned const height = static_cast<unsigned>(corner->GetHeight()); // slot 32
			std::uint32_t const size = ((height - 1) & 0xFFFF) << 16 | 0x59;
			Platform::Send_Message(window, 0x1329, 0, static_cast<std::intptr_t>(static_cast<std::int32_t>(size))); // 0x7E14A4
		}
	} else if (message == 0xF) { // WM_PAINT
		// The display rectangle (the stack's words when the window is gone:
		// zero here).
		LTRBStruct display{};
		UI::GetDisplayRect(window, &display); // 0x775690
		Platform::Send_Message(window, 0x1304, 0, 0); // TCM_GETITEMCOUNT, its answer not read
		// Tab 0's rectangle, asked twice; the stack's words when there is
		// no tab 0 (zero here; such a control never leaves this WM_PAINT,
		// see FIX SysTabPaintLoop).
		LTRBStruct first{};
		Platform::Send_Message(window, 0x130A, 0, reinterpret_cast<std::intptr_t>(&first)); // TCM_GETITEMRECT
		Platform::Send_Message(window, 0x130A, 0, reinterpret_cast<std::intptr_t>(&first));

		// The panel: from tab 0's height and 3 below the display
		// rectangle's top to its bottom, dimmed (alpha 0); the window
		// validated.
		display.Top = display.Top + (first.Bottom - first.Top) + 3;
		RectangleStruct const panel{display.Left, display.Top, display.Right - display.Left, display.Bottom - display.Top};
		CopyDimmedBackground(&panel, window, 0); // 0x6214B0
		Platform::Validate_Rect(window, nullptr); // 0x7E1478

		// The panel's frame, each piece that loads: its sides and its top
		// and bottom tiled (0x6BA3E0), its corners copied (slot 2). Each
		// piece's height and width are asked; the ones a piece does not
		// use are not read.
		int const height = display.Bottom - display.Top;
		int const width = display.Right - display.Left;
		if (BSurface * const piece = PCX::Instance.GetSurface("tab_fml.pcx", nullptr)) { // 0x835938
			piece->GetHeight(); // slot 32
			int const w = piece->GetWidth(); // slot 31
			RectangleStruct const tile{display.Left, display.Top, w, height};
			PCX::Instance.TileToSurface(&tile, DSurface::Alternate, piece, 0, 0); // 0x887310
		}
		if (BSurface * const piece = PCX::Instance.GetSurface("tab_fmr.pcx", nullptr)) { // 0x83592C
			piece->GetHeight();
			int const w = piece->GetWidth();
			RectangleStruct const tile{display.Right - w, display.Top, w, height};
			PCX::Instance.TileToSurface(&tile, DSurface::Alternate, piece, 0, 0);
		}
		if (BSurface * const piece = PCX::Instance.GetSurface("tab_ftm.pcx", nullptr)) { // 0x835920
			int const h = piece->GetHeight();
			piece->GetWidth();
			RectangleStruct const tile{display.Left, display.Top, width, h};
			PCX::Instance.TileToSurface(&tile, DSurface::Alternate, piece, 0, 0);
		}
		if (BSurface * const piece = PCX::Instance.GetSurface("tab_fbm.pcx", nullptr)) { // 0x835914
			int const h = piece->GetHeight();
			piece->GetWidth();
			RectangleStruct const tile{display.Left, display.Bottom - h, width, h};
			PCX::Instance.TileToSurface(&tile, DSurface::Alternate, piece, 0, 0);
		}
		// The corners: the whole piece copied onto the screen.
		auto corner = [&](char const * name, bool right, bool bottom) {
			BSurface * const piece = PCX::Instance.GetSurface(name, nullptr);
			if (piece == nullptr) {
				return;
			}
			int const h = piece->GetHeight();
			int const w = piece->GetWidth();
			RectangleStruct const place{right ? display.Right - w : display.Left, bottom ? display.Bottom - h : display.Top,
				w, h};
			RectangleStruct const all{0, 0, w, h};
			DSurface::Alternate->CopyFromPart(&place, piece, &all, false, true); // slot 2
		};
		corner("tab_ftl.pcx", false, false); // 0x835908
		corner("tab_ftr.pcx", true, false);  // 0x8358FC
		corner("tab_fbl.pcx", false, true);  // 0x8358F0
		corner("tab_fbr.pcx", true, true);   // 0x8358E4

		// The tabs, from the one after the selected on (the selected one
		// last, over its neighbours); the display rectangle asked again
		// (its top back where it was).
		int const selected = static_cast<int>(Platform::Send_Message(window, 0x130B, 0, 0)); // TCM_GETCURSEL
		UI::GetDisplayRect(window, &display); // 0x775690
		int index = selected + 1;
		bool wrapped = false; // (FIX SysTabPaintLoop)
		LTRBStruct item{};    // [esp+0x68]
		for (;;) {
			if (Platform::Send_Message(window, 0x130A, static_cast<std::uint32_t>(index),
					reinterpret_cast<std::intptr_t>(&item))
				== 0) {
				if constexpr (Fixes::Enabled) {
					// FIX SysTabPaintLoop: the executable goes on from tab 0
					// at each tab without a rectangle and stops only after
					// the selected tab, so with no tabs (tab 0 has none) or
					// no selection (-1, no index meets it) it never leaves
					// the paint; this ends the paint (the window validated)
					// when tab 0 has no rectangle or after one wrap.
					if (index == 0 || wrapped) {
						Platform::Validate_Rect(window, nullptr);
						return result;
					}
					wrapped = true;
				}
				index = 0;
				continue;
			}

			// The tab's text: TCITEMA zeroed, "Title" in the buffer first,
			// at most 0x40 characters asked for.
			TabItemA request{};
			std::strcpy(SysTabItemText, "Title"); // 0x8358DC
			request.Text = SysTabItemText;
			request.TextMax = 0x40;
			request.Mask = 1; // TCIF_TEXT
			Platform::Send_Message(window, 0x1305, static_cast<std::uint32_t>(index),
				reinterpret_cast<std::intptr_t>(&request)); // TCM_GETITEMA
			char const letter = index == selected ? 'u' : 'd';

			// The tab's box: its rectangle in the display rectangle, moved
			// left by its left end up to 6 and that much wider (a signed
			// test).
			int const reach = item.Left < 6 ? item.Left : 6;
			RectangleStruct const tab{item.Left - reach + display.Left, display.Top + item.Top,
				reach - item.Left + item.Right, item.Bottom - item.Top};

			// tab_tlu (the width of the tab's ends), then the middle tiled
			// between them (tab_tlu not checked: see FIX SysTabNoCorner).
			BSurface * const ends = PCX::Instance.GetSurface("tab_tlu.pcx", nullptr); // 0x835944
			char name[0x50];
			PieceName(name, "tab_tm%c.pcx", letter); // 0x8358CC
			if (BSurface * const piece = PCX::Instance.GetSurface(name, nullptr)) {
				int const h = piece->GetHeight(); // slot 32
				piece->GetWidth();                // slot 31, not read
				int endWidth = 0;
				int endWidthAgain = 0;
				if (!Fixes::Enabled || ends != nullptr) { // (see FIX SysTabNoCorner)
					endWidth = ends->GetWidth();
					endWidthAgain = ends->GetWidth(); // asked again
				}
				RectangleStruct const tile{endWidthAgain + tab.X, tab.Y, tab.Width - endWidth * 2, h};
				PCX::Instance.TileToSurface(&tile, DSurface::Alternate, piece, 0, 0); // 0x6BA3E0
			}
			// The left and right ends, keyed magenta (0x6BA580).
			PieceName(name, "tab_tl%c.pcx", letter); // 0x8358BC
			if (BSurface * const piece = PCX::Instance.GetSurface(name, nullptr)) {
				int const h = piece->GetHeight();
				int const w = piece->GetWidth();
				RectangleStruct const place{tab.X, tab.Y, w, h};
				PCX::Instance.BlitToSurface(&place, DSurface::Alternate, piece, Magenta());
			}
			PieceName(name, "tab_tr%c.pcx", letter); // 0x8358AC
			if (BSurface * const piece = PCX::Instance.GetSurface(name, nullptr)) {
				int const h = piece->GetHeight();
				int const w = piece->GetWidth();
				RectangleStruct const place{tab.Width - w + tab.X, tab.Y, w, h};
				PCX::Instance.BlitToSurface(&place, DSurface::Alternate, piece, Magenta());
			}

			// The text the control gave (strcpy into SysTabItemText, itself
			// unless the control moved the pointer; unbounded as in the
			// executable), widened, drawn 6 below the box's top.
			if (request.Text != nullptr) {
				std::memmove(SysTabItemText, request.Text, std::strlen(request.Text) + 1);
			}
			LTRBStruct area{tab.X, tab.Y + 6, tab.Width + tab.X, tab.Height + tab.Y};
			// Quirk of the names: YRpp's SelectedTabTextColor is the colour
			// of the tabs not selected.
			unsigned const color = index == selected ? PrimaryTextColor : SelectedTabTextColor; // 0xAC18A4, 0xAC4608
			Widen(u"%hs", SysTabItemText); // 0x835874
			DrawWideText(DSurface::Alternate, SysTabItemWideText, &area, element->Font, color, 5, 0xC, 0, 0, 0); // 0x621040; +0x64
			Platform::Validate_Rect(window, &item); // 0x7E1478
			if (index == selected) {
				Platform::Validate_Rect(window, nullptr);
				return result;
			}
			++index;
		}
	}
	if (procedure != 0) {
		result = Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
	}
	return result;
}
