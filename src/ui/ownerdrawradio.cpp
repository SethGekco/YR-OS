// The owner-drawn auto radio button's window procedure (wave 26, w26c15;
// ui/ownerdraw.h).
//
// The executable's body runs from 0x616980 to 0x61724B (two nops follow,
// then ComboBoxHandler at 0x617250); it compares the messages one by one
// (no jump table). The strings it loads are the push button's piece names
// (0x83587C, 0x83588C, 0x83589C): a radio button is drawn as a push
// button that stays down.

#include "platform/systemcall.h"
#include "ui/ownerdraw.h"
#include "audio/vocclass.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>

// gamemd 0x616980 OwnerDraw::AutoRadioButtonHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::AutoRadioButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	// The PCX pieces by the art's height (the three arrays the body fills
	// on its stack): 24 or 30 rows, the left piece 7 columns and the right
	// 10.
	static int const PieceHeights[2] = {0x18, 0x1E};
	static int const LeftWidths[2] = {7, 7};
	static int const RightWidths[2] = {10, 10};

	// The window procedure `window` had before the owner-draw code
	// subclassed it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60), looked
	// up again on each path that calls it; 0 without one.
	auto const oldProcedure = [window]() -> std::uintptr_t {
		std::uintptr_t const * const found = DialogProcs.Find(window);
		return found != nullptr ? *found : 0;
	};

	// The element first (Dialogs, inline: 0xAC1B00, hash 0xAC1B18), then
	// the display rectangle (as a box: corner, width, height) and the
	// client rectangle, each zeroed before it is asked for.
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	LTRBStruct display{};
	UI::GetDisplayRect(window, &display); // 0x775690
	RectangleStruct const box{display.Left, display.Top, display.Right - display.Left, display.Bottom - display.Top};
	LTRBStruct client{};
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	if constexpr (Fixes::Enabled) {
		// FIX AutoRadioButtonNoElement: the executable reads the element's
		// state (+0xE8) for every message without a check, a fault for a
		// window not in Dialogs; this sends such a window's messages to
		// the control's own procedure.
		if (element == nullptr) {
			return Platform::Call_Window_Proc(oldProcedure(), window, message, wParam, lParam); // 0x7E1488
		}
	}
	int const state = element->DrawItemState(); // +0xE8: the check (BM_SETCHECK's wParam)
	auto const style = static_cast<unsigned>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE; 0x7E1474

	switch (message) {
	case 0xF: { // WM_PAINT
		unsigned const color = PrimaryTextColor; // 0xAC18A4
		bool const pressed = (state & 1) != 0;          // checked
		bool const disabled = (style & 0x8000000u) != 0; // WS_DISABLED
		if (element->CacheSurface == nullptr) { // +0x10
			// operator new(0x20) and the BSurface constructor inline; the
			// executable keeps a failed allocation's null and calls
			// through it.
			Surface * const picture = new BSurface(client.Right + 1, client.Bottom + 1);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			RectangleStruct const all{0, 0, client.Right + 1, client.Bottom + 1};
			RectangleStruct const under{display.Left, display.Top, client.Right + 1, client.Bottom + 1};
			picture->CopyFromPart(&all, DSurface::Alternate, &under, false, true); // slot 2; 0x887310
		}
		// The text's row and the left piece's height (EDI and ESI): the
		// pieces set both; the image path leaves the box's top and height,
		// which nothing reads there (no text with an image).
		int y = box.Y;
		int leftHeight = box.Height;
		if (element->ControlImage != nullptr) { // +0x14
			// The control's image over the box (the checked image, +0x18,
			// when checked and set).
			Surface * image = element->ControlImage;
			if (pressed && element->Value018 != 0) {
				image = reinterpret_cast<Surface *>(element->Value018); // +0x18, YRpp StateImageSurface
			}
			RectangleStruct const all{0, 0, box.Width, box.Height};
			DSurface::Alternate->CopyFromPart(&box, image, &all, false, true); // slot 2
		} else {
			// Three PCX pieces, 'd' checked and 'u' not; a disabled button
			// is drawn up (no click here, unlike the push button).
			char letter = pressed ? 'd' : 'u';
			if (disabled) {
				letter = 'u';
			}
			// The art's height: the first of 24 and 30, the second when the
			// box is at least 30 high.
			int index = 0;
			for (int i = 0; i < 2; ++i) {
				if (PieceHeights[i] > box.Height && i != 0) {
					break;
				}
				index = i;
			}
			int const height = PieceHeights[index];
			int const leftWidth = LeftWidths[index];
			int const rightWidth = RightWidths[index];
			if (element->CacheSurface != nullptr) {
				// The picture of the screen under the button put back.
				RectangleStruct const onScreen{display.Left, display.Top, client.Right + 1, client.Bottom + 1};
				RectangleStruct const all{0, 0, client.Right + 1, client.Bottom + 1};
				DSurface::Alternate->CopyFromPart(&onScreen, element->CacheSurface, &all, false, true); // slot 2
				Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
			}
			// Centred (the half rounded toward zero), 2 lower checked; the
			// box itself is not moved.
			y = box.Y + (box.Height - height) / 2;
			if (pressed) {
				y += 2;
			}
			bool skipMissing = false;
			if constexpr (Fixes::Enabled) {
				// FIX AutoRadioButtonNoPicture: the executable asks a missing
				// piece (PCX::GetSurface's null) its height, a fault; this
				// leaves that piece out (the text takes the art's height
				// for a missing left piece).
				skipMissing = true;
			}
			// sprintf (0x7C8EF4) into a 0x28-byte buffer on the stack: "b",
			// the letter, 'e', the piece, the height and ".pcx".
			char name[0x28];
			std::snprintf(name, sizeof name, "b%c%c_li%d.pcx", static_cast<int>(static_cast<signed char>(letter)), 0x65,
				height); // 0x83589C
			BSurface * const left = PCX::Instance.GetSurface(name, nullptr); // 0xAC4848; 0x6BA140
			if (left != nullptr || !skipMissing) {
				// The left piece's height kept for the text's box; the piece
				// is copied at the art's height.
				leftHeight = left->GetHeight(); // slot 32
				RectangleStruct const place{box.X, y, leftWidth, height};
				RectangleStruct const all{0, 0, leftWidth, height};
				DSurface::Alternate->CopyFromPart(&place, left, &all, false, true); // slot 2
			} else {
				leftHeight = height;
			}
			std::snprintf(name, sizeof name, "b%c%c_mi%d.pcx", static_cast<int>(static_cast<signed char>(letter)), 0x65,
				height); // 0x83588C
			BSurface * const middle = PCX::Instance.GetSurface(name, nullptr);
			if (middle != nullptr || !skipMissing) {
				// Quirk kept: tiled from the left piece's end over the width
				// less the right piece's only (3 columns under the right
				// piece).
				RectangleStruct const tile{box.X + leftWidth, y, box.Width - rightWidth, middle->GetHeight()};
				PCX::Instance.TileToSurface(&tile, DSurface::Alternate, middle, 0, 0); // 0x6BA3E0
			}
			std::snprintf(name, sizeof name, "b%c%c_ri%d.pcx", static_cast<int>(static_cast<signed char>(letter)), 0x65,
				height); // 0x83587C
			BSurface * const right = PCX::Instance.GetSurface(name, nullptr);
			if (right != nullptr || !skipMissing) {
				int const rightHeight = right->GetHeight();
				RectangleStruct const place{box.X + box.Width - rightWidth, y, rightWidth, rightHeight};
				RectangleStruct const all{0, 0, rightWidth, rightHeight};
				DSurface::Alternate->CopyFromPart(&place, right, &all, false, true); // slot 2
			}
		}
		if (element->ControlImage == nullptr && element->TextBuffer != nullptr) { // +0x14, +0x28
			// The client rectangle is asked again and not read. The text's
			// box: from the box's left, one below the pieces' top, to 2
			// short of the box's right end and of the pieces' top plus the
			// left piece's height; 2 right and 4 down checked.
			LTRBStruct unused{};
			Platform::Get_Client_Rect(window, &unused); // 0x7E14C4
			LTRBStruct area{box.X, y + 1, box.Width + box.X - 2, leftHeight + y - 2};
			if (pressed) {
				area.Left += 2;
				area.Top += 4;
			}
			DrawWideText(DSurface::Alternate, element->TextBuffer, &area, element->Font, color, 5, 0xC, 0, 0, 0); // 0x621040; +0x64
		}
		if (disabled) {
			// Every look, the image's too.
			BlendRect(&box, DSurface::Alternate, 0, 0x80); // 0x621B80
		}
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}
	case 0xF0: // BM_GETCHECK: the state, read again
		return element->DrawItemState();
	case 0xF1: // BM_SETCHECK: kept, the window invalidated (erased)
		element->SetDrawItemState(static_cast<int>(wParam));
		Platform::Invalidate_Rect(window, nullptr, 1); // 0x7E149C
		break;
	case 0x201: // WM_LBUTTONDOWN
	case 0x203: // WM_LBUTTONDBLCLK
		// A checked button answers 0; an unchecked one is checked,
		// invalidated (erased) and clicks (GenericClick).
		if (element->DrawItemState() != 0) {
			return 0;
		}
		element->SetDrawItemState(1);
		Platform::Invalidate_Rect(window, nullptr, 1); // 0x7E149C
		VocClass::PlayGlobal(RulesClass::Instance->GenericClick, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x70C
		break;
	case 0x202: { // WM_LBUTTONUP: the control's own procedure with the parent's drawing locked
		Platform::Lock_Window_Update(Platform::Get_Parent(window)); // 0x7E14EC, 0x7E145C
		std::intptr_t const result = Platform::Call_Window_Proc(oldProcedure(), window, 0x202, wParam, lParam); // 0x7E1488
		Platform::Lock_Window_Update(nullptr);
		return result;
	}
	case 0x497:
		// The check taken from the control's own procedure (BM_GETCHECK),
		// then the message goes on to it.
		element->SetDrawItemState(static_cast<int>(Platform::Call_Window_Proc(oldProcedure(), window, 0xF0, 0, 0))); // 0x7E1488
		break;
	default:
		break;
	}
	return Platform::Call_Window_Proc(oldProcedure(), window, message, wParam, lParam); // 0x7E1488
}
