// The NewEdit control's window procedure (wave 26, w26c10; ui/ownerdraw.h).
//
// The executable's body runs from 0x614B30 to its last `ret` at 0x615391;
// after it come the jump table of WM_KEYDOWN's keys 8 to 0x2E (0x615394:
// seven cases, 0x61515F Backspace, 0x6151C6 End, 0x6151E0 Home, 0x615182
// Left, 0x6151A0 Right, 0x61513C Delete, 0x614D20 the control's own
// procedure) and its byte index (0x6153B0: 0 for 8, 1 to 3 for 0x23 to
// 0x25, 4 for 0x27, 5 for 0x2E, 6 for the rest), then `nop`s to 0x6153E0.
// The ledger's 0x615390 is the last byte of its `add esp, 0xB0` before
// that `ret`: a part of it, marked with it.

#include "platform/systemcall.h"
#include "library/delta2.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "graphics/surface.h"
#include "platform/keyboard.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wintimer.h"
#include "runtime/wstring.h"
#include "text/convert.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstring>

namespace {

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
}

// wcslen (0x7CA405).
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcsncpy (0x7CA422): at most `count` units of `from` into `to`, the rest
// of the `count` filled with zeros.
void CopyWide(WideChar * to, WideChar const * from, std::uint32_t count)
{
	std::uint32_t i = 0;
	for (; i < count && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	for (; i < count; ++i) {
		to[i] = 0;
	}
}

// wcschr (0x7CA8C6): the first `unit` in `text`, its terminator included;
// null without one.
WideChar const * FindWide(WideChar const * text, WideChar unit)
{
	while (*text != 0 && *text != unit) {
		++text;
	}
	return *text == unit ? text : nullptr;
}

// Whether the class of `window` is "ComboBox" (GetClassNameA into a stack
// buffer of `size` bytes, then strcmp in line, 0x83370C). The buffer is
// the stack's words when the call fails (zero here).
template <int Size>
bool InComboBox(void * window)
{
	char name[Size] = {};
	Platform::Get_Class_Name(window, name, Size); // 0x7E14DC
	return std::strcmp(name, "ComboBox") == 0;
}

} // namespace

// gamemd 0x614B30 OwnerDraw::NewEditHandler(HWND, UINT, WPARAM, LPARAM)
// gamemd 0x615390 OwnerDraw::NewEditHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x614B30)
std::intptr_t OPENYR_CALLBACK OwnerDraw::NewEditHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x87) { // WM_GETDLGCODE
		return 4; // DLGC_WANTALLKEYS
	}
	// The executable's WPARAM: 32 bits.
	auto const key = static_cast<std::uint32_t>(wParam);
	std::uintptr_t const procedure = OldProcedure(window); // [esp+0x18]
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18
	void * const parent = Platform::Get_Parent(window); // 0x7E14EC
	bool changed = false;   // [esp+0x14] the text changed
	bool character = false; // [esp+0x1C] WM_IME_CHAR or 0x4D9
	auto own = [&]() {
		return Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
	};

	if ((message == 0x101 || message == 0x100) && key == 9) { // WM_KEYUP, WM_KEYDOWN; VK_TAB
		if (message == 0x100) {
			// WW_EDIT_TABNAV: wParam whether Shift is held (bit 15).
			auto const state = static_cast<unsigned short>(Platform::Keyboard_GetAsyncKeyState(0x10)); // 0x7E13E0; VK_SHIFT
			Platform::Send_Message(parent, 0x4DB, (state >> 15) & 1u, reinterpret_cast<std::intptr_t>(window)); // 0x7E14A4
		}
		return 0;
	}
	if (message == 0x497) {
		// One pixel in from where it is in its parent, its client size less
		// 2, shown (SWP_SHOWWINDOW). The rectangles are the stack's words
		// when the calls fail (zero here).
		LTRBStruct place{};
		LTRBStruct client{};
		LTRBStruct around{};
		Platform::Get_Window_Rect(window, &place);  // 0x7E13BC
		Platform::Get_Client_Rect(window, &client); // 0x7E14C4
		Platform::Get_Window_Rect(parent, &around);
		Platform::Set_Window_Pos(window, nullptr, place.Left - around.Left + 1, place.Top - around.Top + 1, client.Right - 2,
			client.Bottom - 2, 0x40); // 0x7E13F0
		return 0;
	}
	if (message == 0xC5) { // EM_LIMITTEXT
		element->NewEditTextLimit = static_cast<int>(key); // +0x48
		if (key != 0) {
			element->NewEditText->Resize(key); // +0x3C; 0x7B78D0
		}
		return own();
	}
	if (message == 0x4B5 || message == 0x4B3) {
		if (message == 0x4B3) { // WW_GETTEXTW
			// At most wParam units (the rest zero), the last of them
			// cleared (before the buffer for 0: quirk kept); the length.
			auto * const out = reinterpret_cast<WideChar *>(lParam);
			CopyWide(out, element->NewEditText->PeekBuffer(), key); // 0x7B7100
			out[static_cast<std::int32_t>(key) - 1] = 0;
			return WideLength(out);
		}
		// WW_GETTEXTA: made narrow into wParam bytes, the last cleared
		// (quirk kept as above); its length (strlen in line).
		auto * const out = reinterpret_cast<char *>(lParam);
		WideToCharString(out, element->NewEditText->PeekBuffer(), static_cast<int>(key)); // 0x735090
		out[static_cast<std::int32_t>(key) - 1] = 0;
		return static_cast<std::intptr_t>(std::strlen(out));
	}
	if (message == 0xE) { // WM_GETTEXTLENGTH
		return static_cast<std::intptr_t>(element->NewEditText->Length()); // 0x7B71B0
	}
	if (message == 0x4B4 || message == 0x4B2) { // WW_SETTEXTA, WW_SETTEXTW
		// The text again from the element's (TextBuffer), cut to the
		// limit, the caret at its end; then on (to the control's own
		// procedure, as no test below meets these messages).
		element->NewEditText->ReleaseBuffer(); // 0x7B7040
		element->NewEditCaretIndex = 0;   // +0x40
		element->EditTextScrollStart = 0; // +0x44
		if (element->TextBuffer != nullptr) { // +0x28
			element->NewEditText->Set(element->TextBuffer); // 0x7B7600
		}
		if (element->NewEditTextLimit != 0) {
			element->NewEditText->Resize(static_cast<unsigned>(element->NewEditTextLimit)); // 0x7B78D0
		}
		element->NewEditCaretIndex = static_cast<int>(element->NewEditText->Length()); // 0x7B71B0
	}

	// The messages after which the window (and a ComboBox parent) is
	// invalidated (0x615096).
	bool invalidate = false;
	if (message == 0x100) { // WM_KEYDOWN
		if (key == 0xD) { // VK_RETURN
			Platform::Send_Message(parent, 0x4DA, 0, reinterpret_cast<std::intptr_t>(window)); // WW_EDIT_ENTERPRESSED
			if ((element->NewEditStyleFlags & 4) != 0) { // +0x54; ES_MULTILINE
				*element->NewEditText += u"\r\n"; // 0x7B6AE0; 0x835950
				auto const id = static_cast<std::uint32_t>(Platform::Get_Window_Long(window, -12)); // 0x7E1474; GWL_ID
				Platform::Send_Message(parent, 0x111, (id & 0xFFFF) | 0x5010000, reinterpret_cast<std::intptr_t>(window)); // WM_COMMAND
			}
			return 0;
		}
		invalidate = true;
	} else if (message == 7) { // WM_SETFOCUS
		element->NewEditCaretBlinkState = 0; // +0x4C
		Platform::Timer_Set(window, 0, 1000); // SetTimer 0x7E1494
		invalidate = true;
	} else if (message == 8) { // WM_KILLFOCUS
		Platform::Timer_Kill(window, 0); // KillTimer 0x7E148C
		invalidate = true;
	} else if (message == 0x113) { // WM_TIMER: the caret's blink
		element->NewEditCaretBlinkState ^= 1;
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		return own();
	} else {
		if (message == 0xF || message == 0x14) { // WM_PAINT, WM_ERASEBKGND
			LTRBStruct display{}; // (the stack's words when the window is gone: zero here)
			UI::GetDisplayRect(window, &display); // 0x775690
			bool const inComboBox = InComboBox<0x50>(parent);
			if (message == 0xF) {
				// The update rectangle made relative to the screen and not
				// read (quirk kept).
				LTRBStruct update{};
				if (Platform::Get_Update_Rect(window, &update, 0) != 0) { // 0x7E139C
					update.Left += display.Left;
					update.Right += display.Left;
					update.Top += display.Top;
					update.Bottom += display.Top;
				}
			}
			// The display rectangle one more each way, dimmed by the
			// element's alpha; its border bevelled 2 wide but in a combo
			// box (whose own border it is).
			RectangleStruct box{display.Left, display.Top, display.Right - display.Left + 1, display.Bottom - display.Top + 1};
			CopyDimmedBackground(&box, window, static_cast<unsigned>(element->Alpha())); // 0x6214B0; +0xC8
			if (!inComboBox) {
				DrawBeveledBorder(DSurface::Alternate, &box, 2, -1); // 0x6208F0; 0x887310
			}
			// The text 2 in, the caret hidden by the blink.
			display.Left += 2;
			RectangleStruct area{display.Left, display.Top, display.Right - display.Left + 1, display.Bottom - display.Top + 1};
			CaretHidden = element->NewEditCaretBlinkState; // 0xAC48C8; +0x4C
			unsigned ink = PrimaryTextColor; // 0xAC18A4
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 [UISettings] Color.Edit.Text= (Ares 0.2).
				ink = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Edit, ink);
			}
			DrawEditText(DSurface::Alternate, &area, element->NewEditText->PeekBuffer(), element->NewEditCaretIndex,
				element->Font, ink, &element->EditTextScrollStart, element->HasFocus != 0,
				((element->NewEditStyleFlags >> 5) & 1) != 0, false, 0); // 0x623880; +0x64, 0xAC18A4, +0x44, +0x38; ES_PASSWORD
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
		}
		if (message == 0x7B) { // WM_CONTEXTMENU
			return 1;
		}
		if (message == 0x200) { // WM_MOUSEMOVE
			return 1;
		}
		if (message == 0x101 || message == 0x104 || message == 0x105 || message == 0x106 || message == 0x107
			|| message == 0x201) {
			invalidate = true;
		}
	}
	if (invalidate) {
		if (InComboBox<0x20>(parent)) {
			Platform::Invalidate_Rect(parent, nullptr, 0); // 0x7E149C
		}
		Platform::Invalidate_Rect(window, nullptr, 0);
	}

	// The character to put in (its low word counts).
	std::uint32_t code = 0;
	if (message == 0x102) { // WM_CHAR
		if (key <= 0x1F) {
			return own();
		}
		// LIBRARY Delta2 (Phobos 0.2): the keyboard layout's character.
		code = Library::Points ? Library::Delta2::Typed_Char(key) : key;
	} else if (message == 0x100) { // WM_KEYDOWN: the jump table at 0x615394
		WideWstring * const text = element->NewEditText;
		switch (key) {
		case 8: // VK_BACK: the character before the caret
			if (element->NewEditCaretIndex > 0) {
				int const at = --element->NewEditCaretIndex;
				text->TrimRange(at, 1); // 0x7B6D90
				changed = true;
			}
			break;
		case 0x2E: { // VK_DELETE: the character at the caret
			int const at = element->NewEditCaretIndex;
			if (at < static_cast<int>(text->Length())) {
				text->TrimRange(at, 1);
				changed = true;
			}
			break;
		}
		case 0x23: // VK_END
			element->NewEditCaretIndex = static_cast<int>(text->Length());
			return 0;
		case 0x24: // VK_HOME
			element->NewEditCaretIndex = 0;
			return 0;
		case 0x25: // VK_LEFT
			if (element->NewEditCaretIndex > 0) {
				--element->NewEditCaretIndex;
			}
			return 0;
		case 0x27: // VK_RIGHT
			if (element->NewEditCaretIndex < static_cast<int>(text->Length())) {
				++element->NewEditCaretIndex;
			}
			return 0;
		default: // the rest of 8 to 0x2E, and every key outside
			return own();
		}
	} else if (message == 0x286) { // WM_IME_CHAR
		code = ConvertIMECharToWide(key, static_cast<long>(lParam)); // 0x7781B0
		character = true;
	} else if (message == 0x4D9) { // WW_EDIT_INPUTCHARW
		code = key;
		character = true;
	} else {
		return own();
	}

	if (message != 0x100) {
		auto const unit = static_cast<WideChar>(code);
		if (unit == 0) {
			if (!character) {
				return own();
			}
			return 0;
		}
		// Refused: in the reject list, the text at its limit (signed), a
		// control character, or 0x100 and up in an ASCII-only control.
		auto const * const reject = reinterpret_cast<WideChar const *>(element->Value050); // +0x50
		bool refused = reject != nullptr && FindWide(reject, unit) != nullptr; // wcschr 0x7CA8C6
		if (!refused && element->NewEditTextLimit != 0) {
			refused = static_cast<int>(element->NewEditText->Length()) >= element->NewEditTextLimit;
		}
		if (!refused) {
			refused = unit <= 0x1F || (element->NewEditAsciiOnly != 0 && unit >= 0x100); // +0x30
		}
		if (!refused) {
			int const at = element->NewEditCaretIndex;
			element->NewEditCaretIndex = at + 1;
			element->NewEditText->InsertChar(unit, static_cast<unsigned>(at)); // 0x7B72F0
			changed = true;
		}
	}
	if (!changed) {
		return 0;
	}
	// The parent told: EN_CHANGE, then EN_UPDATE.
	auto const id = static_cast<std::uint32_t>(Platform::Get_Window_Long(window, -12)) & 0xFFFF; // GWL_ID
	Platform::Send_Message(parent, 0x111, id | 0x3000000, reinterpret_cast<std::intptr_t>(window)); // WM_COMMAND
	Platform::Send_Message(parent, 0x111, id | 0x4000000, reinterpret_cast<std::intptr_t>(window));
	return 0;
}
