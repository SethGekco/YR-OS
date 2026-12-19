// The owner-drawn check box's window procedure (wave 26, w26c17;
// ui/ownerdraw.h).
//
// The executable's body runs from 0x6163A0 to 0x616913; the jump table of
// its messages 0x497 to 0x4E7 follows (0x616914, five targets, indexed by
// the byte table at 0x616928: 0x497 the first, 0x4E5 to 0x4E7 the next
// three, every other one the fifth, the control's own procedure), then
// nops up to AutoRadioButtonHandler at 0x616980. The linear disassembly
// of re/text.dis starts it at 0x6163A5 (the tables before it are read as
// code); its first instructions are `sub esp, 0x94` and the window's
// handle stored as the lookup's key.

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "audio/vocclass.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

// The check box's fields in its element (YRpp OwnerDrawDialogElement::
// CheckboxData): the check (BM_SETCHECK's wParam, an int) and two bytes
// that choose the picture.
int const CheckState = 0xE8;     // YRpp CheckState
int const UseExtendedArt = 0xD9; // YRpp CheckboxUseExtendedArt
int const ArtVariant = 0xDA;     // YRpp CheckboxArtVariant

// The box's picture is 18 by 18 at the display rectangle's corner; a click
// counts only inside it.
int const BoxSize = 0x12;

} // namespace

// gamemd 0x6163A0 OwnerDraw::CheckBoxButtonHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::CheckBoxButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	// The window procedure `window` had before the owner-draw code
	// subclassed it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60), looked
	// up again on each path that calls it; 0 without one.
	auto const oldProcedure = [window]() -> std::uintptr_t {
		std::uintptr_t const * const found = DialogProcs.Find(window);
		return found != nullptr ? *found : 0;
	};

	// The element (Dialogs, inline: 0xAC1B00, hash 0xAC1B18): a window not
	// in Dialogs answers 0 to every message.
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return 0;
	}
	// The messages are compared one by one up to 0x203, then through the
	// jump table; lParam is read as the executable's 32 bits.
	auto const low = static_cast<std::uint32_t>(lParam);

	switch (message) {
	case 0x7: // WM_SETFOCUS
	case 0x8: // WM_KILLFOCUS
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		break;
	case 0xF: { // WM_PAINT
		if (element->NeedsControlImage != 0) { // +0x20, YRpp CheckboxData::UseNativePaint
			break; // the control's own procedure paints it
		}
		// The client rectangle is asked for and not read; the display
		// rectangle twice: the text's box (its left moved past the
		// picture) and the picture's corner.
		LTRBStruct client{};
		Platform::Get_Client_Rect(window, &client); // 0x7E14C4
		LTRBStruct textBox; // what the stack held when the call fails (see FIX CheckBoxRectUnset)
		LTRBStruct display;
		if constexpr (Fixes::Enabled) {
			// FIX CheckBoxRectUnset: the executable reads its stack
			// (garbage C++ cannot reproduce) for the two display
			// rectangles when GetDisplayRect fails; this makes them zero.
			textBox = LTRBStruct{};
			display = LTRBStruct{};
		}
		UI::GetDisplayRect(window, &textBox); // 0x775690
		UI::GetDisplayRect(window, &display);
		// The executable stores the rectangle's width and height, then
		// overwrites both with 18 before they are read.
		RectangleStruct const box{display.Left, display.Top, BoxSize, BoxSize};
		auto const style = static_cast<unsigned>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE; 0x7E1474
		bool const checked = element->Word(CheckState) == 1; // only 1 is checked here
		// The picture's name into a stack buffer (0x40 bytes before the
		// client rectangle): with UseExtendedArt one of four names by the
		// check and ArtVariant (strcpy in line), else "c%ce_i.pcx" with
		// 'c' checked or 'u' (sprintf, 0x7C8EF4).
		char name[0x40];
		if (element->Byte(UseExtendedArt) != 0) {
			bool const variant = element->Byte(ArtVariant) != 0;
			char const * art;
			if (checked) {
				art = variant ? "cce_i.pcx" : "cce_il.pcx"; // 0x835998, 0x83598C
			} else {
				art = variant ? "cce_ir.pcx" : "cue_i.pcx"; // 0x835980, 0x835974
			}
			std::strcpy(name, art);
		} else {
			std::snprintf(name, sizeof name, "c%ce_i.pcx", checked ? 'c' : 'u'); // 0x835968
		}
		BSurface * const picture = PCX::Instance.GetSurface(name, nullptr); // 0xAC4848; 0x6BA140
		bool draw = true;
		if constexpr (Fixes::Enabled) {
			// FIX CheckBoxNoPicture: the executable asks a missing picture
			// (PCX::GetSurface's null) its size through its vtable, a
			// fault; this leaves the picture out.
			draw = picture != nullptr;
		}
		if (draw) {
			int const height = picture->GetHeight(); // slot 32
			int const width = picture->GetWidth();   // slot 31
			RectangleStruct const all{0, 0, width, height};
			DSurface::Alternate->CopyFromPart(&box, picture, &all, false, true); // 0x887310, slot 2
		}
		bool const disabled = (style & 0x8000000u) != 0; // WS_DISABLED
		if (disabled) {
			// The picture's 18 by 18 only.
			BlendRect(&box, DSurface::Alternate, 0, DisabledOverlayAlpha); // 0x621B80; 0xAC4898
		}
		textBox.Left += 0x1A;
		if (element->TextBuffer != nullptr) { // +0x28
			unsigned color = disabled ? DisabledTextColor : PrimaryTextColor; // 0xAC1CB4, 0xAC18A4
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 [UISettings] Color.Checkbox.Text=, .Disabled= (Ares 0.2).
				color = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Checkbox, color);
			}
			DrawWideText(DSurface::Alternate, element->TextBuffer, &textBox, element->Font, color, 4, 0xC, 0, 0, 0); // 0x621040; +0x64
		}
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}
	case 0xF0: // BM_GETCHECK
		return element->Word(CheckState);
	case 0xF1: // BM_SETCHECK: kept, invalidated (not erased); the old procedure is not called
		element->SetWord(CheckState, static_cast<int>(wParam));
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		return 0;
	case 0x201:   // WM_LBUTTONDOWN
	case 0x203: { // WM_LBUTTONDBLCLK
		// The point's words (compared signed; both are at most 0xFFFF):
		// outside the 18 by 18 box nothing.
		int const x = static_cast<int>(low & 0xFFFF);
		int const y = static_cast<int>(low >> 16);
		if (x >= BoxSize || y >= BoxSize) {
			return 0;
		}
		// Quirk kept: 1 becomes 0 and anything else 1.
		int const state = element->Word(CheckState) != 1 ? 1 : 0;
		element->SetWord(CheckState, state);
		Platform::Invalidate_Rect(window, nullptr, 0);
		VocClass::PlayGlobal(RulesClass::Instance->GUICheckboxSound, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x1AC
		// WM_COMMAND to the parent: the control's id in the low word and,
		// quirk kept, the new state as the notification code in the high
		// word (BN_CLICKED only when unchecked); the window as lParam.
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC
		auto const id = static_cast<unsigned>(Platform::Get_Window_Long(window, -12)); // GWL_ID; 0x7E1474
		unsigned const command = ((static_cast<unsigned>(state) & 0xFFFF) << 16) | (id & 0xFFFF);
		Platform::Send_Message(parent, 0x111, command, reinterpret_cast<std::intptr_t>(window)); // 0x7E14A4
		return 0;
	}
	case 0x497:
		// The check taken from the control's own procedure (BM_GETCHECK),
		// then the message goes on to it.
		element->SetWord(CheckState, static_cast<int>(Platform::Call_Window_Proc(oldProcedure(), window, 0xF0, 0, 0))); // 0x7E1488
		break;
	case 0x4E5: {
		// UseExtendedArt set from lParam; quirk kept: the window is
		// invalidated (not erased) when the new value differs from
		// ArtVariant, not from the old UseExtendedArt.
		unsigned char const on = low != 0 ? 1 : 0;
		unsigned char const variant = element->Byte(ArtVariant);
		element->SetByte(UseExtendedArt, on);
		if (variant != on) {
			Platform::Invalidate_Rect(window, nullptr, 0);
		}
		break;
	}
	case 0x4E6: {
		// ArtVariant set from lParam, invalidated (not erased) when it
		// changes.
		unsigned char const on = low != 0 ? 1 : 0;
		unsigned char const old = element->Byte(ArtVariant);
		element->SetByte(ArtVariant, on);
		if (old != on) {
			Platform::Invalidate_Rect(window, nullptr, 0);
		}
		break;
	}
	case 0x4E7: // ArtVariant answered
		return element->Byte(ArtVariant);
	default:
		break;
	}
	// The control's own procedure, its answer answered.
	return Platform::Call_Window_Proc(oldProcedure(), window, message, wParam, lParam); // 0x7E1488
}
