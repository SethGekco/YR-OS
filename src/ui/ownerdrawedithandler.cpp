// The Edit control's window procedure (wave 26, w26c13; ui/ownerdraw.h).
//
// The executable's body runs from 0x614190 (a 0x186C-byte frame through
// the stack probe 0x7CA650) to its last `ret` at 0x6149A8, then `nop`s to
// Edit_Text at 0x6149B0.

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/postmessage.h"
#include "platform/storage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "text/convert.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstring>

// (?) The text an Edit is painted with (Edit_Text's answer, 0x1400
// units); only EditHandlerProc's paint uses it. Named by behavior.
WideChar OwnerDraw::EditPaintText[0x1400] = {}; // 0xAC1E04

namespace {

// The words of the element an Edit keeps (in Unknown_094, by offset; all
// named by behavior):
// (?) Set when the edit had the focus and it was handed to the game's
// window; message 0x4AF gives it back and clears this.
constexpr int FocusParked = 0xF0;
// (?) Set by message 0x4AF: from then on the edit may keep the focus and
// WM_SETFOCUS posts no 0x4B0.
constexpr int Activated = 0xF4;
// (?) Set when message 0x497 took WS_TABSTOP off; message 0x4AF puts it
// back.
constexpr int TabStopTaken = 0xF8;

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

// gamemd 0x614190 OwnerDraw::EditHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::EditHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::uintptr_t const procedure = OldProcedure(window); // [esp+0x10]
	auto own = [&]() {
		return Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
	};
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return own();
	}
	// Until message 0x4AF came, the edit does not keep the focus: the
	// game's window takes it (and it is remembered).
	if (Platform::Get_Focus() == window && element->Word(Activated) == 0) { // 0x7E13A0
		element->SetWord(FocusParked, 1);
		Platform::Set_Focus(Game::hWnd); // 0x7E13CC; 0xB73550
	}
	auto style = static_cast<std::uint32_t>(Platform::Get_Window_Long(window, -16)); // 0x7E1474; GWL_STYLE
	// The executable's WPARAM: 32 bits.
	auto const key = static_cast<std::uint32_t>(wParam);

	if ((message == 0x101 || message == 0x100) && key == 9) { // WM_KEYUP, WM_KEYDOWN; VK_TAB
		return 0;
	}

	if (message == 0x497) {
		// One pixel in from where it is in its parent, its client size less
		// 2, not repainted. The rectangles are the stack's words when the
		// calls fail (zero here).
		LTRBStruct place{};
		LTRBStruct client{};
		LTRBStruct around{};
		Platform::Get_Window_Rect(window, &place);  // 0x7E13BC
		Platform::Get_Client_Rect(window, &client); // 0x7E14C4
		Platform::Get_Window_Rect(Platform::Get_Parent(window), &around); // 0x7E14EC
		Platform::Move_Window(window, place.Left - around.Left + 1, place.Top - around.Top + 1, client.Right - 2,
			client.Bottom - 2, 0); // 0x7E1398
		// The focus handed on again, whether or not 0x4AF came.
		if (Platform::Get_Focus() == window) {
			element->SetWord(FocusParked, 1);
			Platform::Set_Focus(Game::hWnd);
		}
		// WS_TABSTOP taken off until 0x4AF.
		if ((style & 0x10000) == 0) {
			return 0;
		}
		element->SetWord(TabStopTaken, 1);
		style &= ~0x10000u;
		Platform::Set_Window_Long(window, -16, static_cast<std::intptr_t>(style)); // 0x7E1470
		return 0;
	}

	// The messages after which the window (and a ComboBox parent) is
	// invalidated before going on to the control's own procedure
	// (0x6147EE).
	bool invalidate = false;
	if (message == 7) { // WM_SETFOCUS
		Platform::Send_Message(window, 0xB1, 0xFFFFFFFFu, -1); // 0x7E14A4; EM_SETSEL, all
		if (element->Word(Activated) == 0) {
			Platform::Post_Message(window, 0x4B0, 0, 0); // 0x7E14AC
		}
		invalidate = true;
	} else if (message == 0x4B5 || message == 0x4B3 || message == 0xE) {
		// The text as the edit shows it (Edit_Text, 0x800 units, no caret).
		WideChar text[0x800];
		text[0] = 0;
		Edit_Text(window, text, 0x800, nullptr); // 0x6149B0
		if (message == 0xE) { // WM_GETTEXTLENGTH
			return WideLength(text);
		}
		if (message == 0x4B3) { // WW_GETTEXTW
			// At most wParam units (the rest zero), the last of them
			// cleared (before the buffer for 0: quirk kept); the length.
			auto * const out = reinterpret_cast<WideChar *>(lParam);
			CopyWide(out, text, key);
			out[static_cast<std::int32_t>(key) - 1] = 0;
			return WideLength(out);
		}
		// WW_GETTEXTA: made narrow into wParam bytes, the last cleared
		// (quirk kept as above); its length (strlen in line).
		auto * const out = reinterpret_cast<char *>(lParam);
		WideToCharString(out, text, static_cast<int>(key)); // 0x735090
		out[static_cast<std::int32_t>(key) - 1] = 0;
		return static_cast<std::intptr_t>(std::strlen(out));
	} else if (message == 0x4B4 || message == 0x4B2) { // WW_SETTEXTA, WW_SETTEXTW
		// The element's text (TextBuffer) made narrow and set through the
		// control's own procedure (WM_SETTEXT); empty without one.
		// Modelling: the executable's buffer is 0x800 bytes; a text that
		// does not fit leaves it unterminated and the procedure reads on
		// into the stack's words. Here one more zero byte ends it.
		char narrow[0x800 + 1];
		narrow[0] = 0;
		narrow[0x800] = 0;
		if (element->TextBuffer != nullptr) { // +0x28
			Platform::Wide_To_Multi_Byte(element->TextBuffer, -1, narrow, 0x800); // 0x7E124C
		}
		return Platform::Call_Window_Proc(procedure, window, 0xC, 0, reinterpret_cast<std::intptr_t>(narrow)); // WM_SETTEXT
	} else if (message == 0x102) { // WM_CHAR
		if (key == 0xD) { // Enter
			if ((style & 4) == 0) { // ES_MULTILINE
				return own();
			}
			// The control's text with CR LF appended (strcat in line,
			// 0x822050) set again; the parent told (WM_COMMAND 0x501).
			std::intptr_t const length = Platform::Call_Window_Proc(procedure, window, 0xE, 0, 0); // WM_GETTEXTLENGTH
			auto const size = static_cast<std::uint32_t>(length + 3);
			auto * const text = static_cast<char *>(::operator new(size)); // 0x7C8E17 (not checked)
			// Modelling: the block is as the heap gave it in the
			// executable; the control's own procedure always writes the
			// text and its terminator.
			text[0] = 0;
			Platform::Call_Window_Proc(procedure, window, 0xD, size, reinterpret_cast<std::intptr_t>(text)); // WM_GETTEXT
			std::strcat(text, "\r\n");
			Platform::Call_Window_Proc(procedure, window, 0xC, 0, reinterpret_cast<std::intptr_t>(text)); // WM_SETTEXT
			::operator delete(text); // 0x7C8B3D
			auto const id = static_cast<std::uint32_t>(Platform::Get_Window_Long(window, -12)) & 0xFFFF; // GWL_ID
			Platform::Send_Message(Platform::Get_Parent(window), 0x111, id | 0x5010000, reinterpret_cast<std::intptr_t>(window)); // WM_COMMAND
			return 0;
		}
		if (key == 9) { // Tab: the focus to the next control of the parent (the edit itself without one)
			void * const next = Platform::Get_Next_Dialog_Tab_Item(Platform::Get_Parent(window), window, 0); // 0x7E14F0
			Platform::Set_Focus(next != nullptr ? next : window);
			return 0;
		}
		return own();
	} else if (message == 0x4AF) {
		// The edit may keep the focus from now on: given back when it was
		// handed on, WS_TABSTOP put back when 0x497 took it.
		int const parked = element->Word(FocusParked);
		element->SetWord(Activated, 1);
		if (parked != 0) {
			Platform::Set_Focus(window);
			element->SetWord(FocusParked, 0);
		}
		if (element->Word(TabStopTaken) == 0) {
			return 0;
		}
		style |= 0x10000;
		Platform::Set_Window_Long(window, -16, static_cast<std::intptr_t>(style));
		return 0;
	} else {
		if (message == 0xF || message == 0x14) { // WM_PAINT, WM_ERASEBKGND
			LTRBStruct display{}; // (the stack's words when the window is gone: zero here)
			UI::GetDisplayRect(window, &display); // 0x775690
			bool const inComboBox = InComboBox<0x10>(Platform::Get_Parent(window));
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
			// The control's own text and caret (Edit_Text), drawn over the
			// same rectangle (not 2 in, unlike the NewEdit's).
			int caret = 0;
			Edit_Text(window, EditPaintText, 0x1400, &caret);
			RectangleStruct area{display.Left, display.Top, display.Right - display.Left + 1, display.Bottom - display.Top + 1};
			auto const drawStyle = static_cast<std::uint32_t>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE again
			unsigned ink = PrimaryTextColor; // 0xAC18A4
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 [UISettings] Color.Edit.Text= (Ares 0.2).
				ink = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Edit, ink);
			}
			DrawEditText(DSurface::Alternate, &area, EditPaintText, caret, element->Font, ink,
				&element->EditTextScrollStart, element->HasFocus != 0, ((drawStyle >> 5) & 1) != 0, false,
				0); // 0x623880; +0x64, 0xAC18A4, +0x44, +0x38; ES_PASSWORD
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
		}
		if (message == 0x7B) { // WM_CONTEXTMENU
			return 1;
		}
		if (message == 0x200) { // WM_MOUSEMOVE
			return 1;
		}
		if (message == 0x100 || message == 0x101 || message == 0x104 || message == 0x105 || message == 0x106
			|| message == 0x107 || message == 8 || message == 0x201) {
			invalidate = true;
		}
	}
	if (invalidate) {
		if (InComboBox<0x20>(Platform::Get_Parent(window))) {
			Platform::Invalidate_Rect(Platform::Get_Parent(window), nullptr, 0); // 0x7E149C
		}
		Platform::Invalidate_Rect(window, nullptr, 0);
	}
	return own();
}
