// The network dialogs' chat output (session/netsharechat.h), wave 20a (WOL
// pass).

#include "session/netsharechat.h"

#include "bitfont/bitfont.h"
#include "platform/gdi.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "runtime/wstring.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstring>
#include <vector>

WideChar NetShare::ListLineText[512] = {}; // 0xAC029C

namespace {

// wcslen (0x7CA405) on the game's 16-bit characters.
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcschr (0x7CA8C6): the first `c` in `text`, null when there is none.
WideChar * WideFind(WideChar * text, WideChar c)
{
	for (; *text != 0; ++text) {
		if (*text == c) {
			return text;
		}
	}
	return nullptr;
}

// iswgraph (0x7CB8E6, iswctype(c, 0x117) in the C locale): a character
// that prints and is no blank. Host stand-in: ASCII 0x21 to 0x7E, Latin-1
// 0xA1 to 0xFF, and above 0xFF everything but the Unicode spaces and the
// byte-order mark (the runtime asks GetStringTypeW for those).
bool IsGraph(WideChar c)
{
	if (c < 0x100) {
		return (c > 0x20 && c < 0x7F) || c > 0xA0;
	}
	if (c >= 0x2000 && c <= 0x200B) {
		return false;
	}
	return c != 0x2028 && c != 0x2029 && c != 0x202F && c != 0x205F && c != 0x3000 && c != 0xFEFF;
}

// The control `id` of the top dialog that has one (0x5E2700, 0x5E2790 in
// line): the stack walked down from the top dialog; null for none.
void * ChatControl(int id)
{
	if (UI::GetTopDialog() == nullptr) { // 0x775B10
		return nullptr;
	}
	void * dialog = UI::GetTopDialog();
	void * control = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem 0x7E14A8
	while (control == nullptr) {
		dialog = UI::GetDialogBelow(dialog); // 0x7759B0
		if (dialog == nullptr) {
			return nullptr;
		}
		control = Platform::Get_Dialog_Item(dialog, id);
	}
	return control;
}

// The dot Add_Chat_Dot adds (a wide string in the data, 0x831774).
WideChar const ChatDot[] = u".";

} // namespace

// gamemd 0x5E29A0 NetShare::List_Add_Line(HWND, wchar_t const *, int, int) (?)
void NetShare::List_Add_Line(void * list, WideChar const * text, int count, int color)
{
	std::memset(ListLineText, 0, sizeof(ListLineText));
	// wcsncpy (0x7CA422) of `count` characters (an unsigned size), NULs
	// after the text's end.
	std::size_t copy = static_cast<std::size_t>(static_cast<unsigned>(count));
	if constexpr (Fixes::Enabled) {
		// FIX ChatLineBound: the executable copies `count` characters
		// whatever it is, past the 512 of ListLineText for a longer one;
		// this copies at most 511, the buffer's room with its NUL.
		std::size_t const room = sizeof(ListLineText) / sizeof(ListLineText[0]) - 1;
		copy = count < 0 ? 0 : copy < room ? copy : room;
	}
	bool ended = false;
	for (std::size_t i = 0; i < copy; ++i) {
		if (ended) {
			ListLineText[i] = 0; // wcsncpy pads with NULs
		} else {
			ListLineText[i] = text[i];
			ended = text[i] == 0;
		}
	}
	WideChar * end = WideFind(ListLineText, u'\r');
	if (end == nullptr) {
		end = WideFind(ListLineText, u'\n');
	}
	if (end != nullptr) {
		*end = 0;
	}
	std::intptr_t const redraw = Platform::Send_Message(list, 0x49D, 0, 1); // SendMessageA 0x7E14A4
	int const top = static_cast<int>(Platform::Send_Message(list, 0x18E, 0, 0)); // LB_GETTOPINDEX
	int items = static_cast<int>(Platform::Send_Message(list, 0x18B, 0, 0));      // LB_GETCOUNT
	int const height = static_cast<int>(Platform::Send_Message(list, 0x1A1, static_cast<std::uintptr_t>(top), 0)); // LB_GETITEMHEIGHT
	LTRBStruct rect;
	if constexpr (Fixes::Enabled) {
		// FIX ChatLineRectZeroed: the executable leaves the rectangle as
		// the stack held it when GetWindowRect fails (garbage C++ cannot
		// reproduce); this starts it zeroed.
		rect = LTRBStruct{0, 0, 0, 0};
	}
	Platform::Get_Window_Rect(list, &rect); // 0x7E13BC
	int rows;
	if constexpr (Fixes::Enabled) {
		// FIX ChatLineHeightZero: the executable divides by an item height
		// of 0; this counts no rows in the box.
		rows = height != 0 ? (rect.Bottom - rect.Top) / height : 0;
	} else {
		rows = (rect.Bottom - rect.Top) / height;
	}
	bool const atEnd = items - top <= rows;
	if (items > 500) {
		Platform::Send_Message(list, 0x182, 0, 0); // LB_DELETESTRING
		--items;
	}
	std::intptr_t const index = Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(ListLineText));
	if (color != -1) {
		Platform::Send_Message(list, 0x498, static_cast<std::uintptr_t>(index), color);
	}
	if (atEnd) {
		Platform::Send_Message(list, 0x197, static_cast<std::uintptr_t>(items), 0); // LB_SETTOPINDEX
	}
	Platform::Send_Message(list, 0x49D, 0, redraw);
}

// gamemd 0x5E2820 NetShare::List_Add_Text(int, wchar_t const *, HWND) (?)
void NetShare::List_Add_Text(int color, WideChar const * text, void * list)
{
	if constexpr (Fixes::Enabled) {
		// FIX ChatTextNull: the executable's wcslen reads through a null
		// text; this adds nothing.
		if (text == nullptr) {
			return;
		}
	}
	int count = WideLength(text); // 0x7CA405
	int margin = 0x12;
	LTRBStruct rect;
	if constexpr (Fixes::Enabled) {
		// FIX ChatTextRectZeroed: the executable's rectangle holds the
		// stack's contents when the window has none (garbage C++ cannot
		// reproduce); this starts it zeroed.
		rect = LTRBStruct{0, 0, 0, 0};
	}
	UI::GetDisplayRect(list, &rect); // 0x775690
	if (Platform::Send_Message(list, 0x4A0, 0, 0) != 0) { // SendMessageA 0x7E14A4
		margin = 1;
	}
	void * const context = Platform::Get_DC(list); // 0x7E13A4
	Platform::Send_Message(list, 0x49E, 0, reinterpret_cast<std::intptr_t>(context));
	while (count != 0) {
		if constexpr (Fixes::Enabled) {
			// FIX ChatTextNegativeCount: a count below 0 (reached only by
			// the 10-character steps) goes on in the executable, writing
			// before its copy of the text; this drops the rest of the text.
			if (count < 0) {
				break;
			}
		}
		WideChar const * const feed = WideFind(const_cast<WideChar *>(text), u'\n');
		if (feed != nullptr) {
			int const throughFeed = static_cast<int>(feed - text) + 1;
			if (throughFeed <= count) {
				count = throughFeed;
			}
		}
		// The first `count` characters measured (a _wcsdup, 0x7DDE13, cut
		// at `count`, freed again, 0x7C93E8).
		std::vector<WideChar> line(text, text + WideLength(text) + 1);
		line.data()[count] = 0;
		int width = 0;
		int height = 0;
		bool font = true;
		if constexpr (Fixes::Enabled) {
			// FIX ChatTextFontNull: the executable measures through the
			// null of a missing game font; this counts every line as
			// fitting.
			font = BitFont::Instance != nullptr; // 0x89C4D0
		}
		if (font) {
			BitFont::Instance->GetTextDimension(line.data(), &width, &height, 0); // 0x433CF0
		}
		int const room = rect.Right - rect.Left - margin;
		if (width < room - 4) {
			List_Add_Line(list, text, count, color); // 0x5E29A0
			text += count;
			while (*text == u' ') {
				++text;
			}
			count = WideLength(text);
			continue;
		}
		int step = 1;
		if (width / 2 > room) {
			step = 10;
			count -= 10;
		}
		// Cut at the last blank before `count` (index 0 is not looked at);
		// none: `step` shorter.
		int blank = count - 1;
		bool cut = false;
		if (blank > 0) {
			do {
				if (!IsGraph(text[blank])) { // 0x7CB8E6
					cut = true;
					break;
				}
				--blank;
			} while (blank > 0);
		}
		count = cut ? blank : count - step;
	}
	Platform::Release_DC(list, context); // 0x7E1464
}

// gamemd 0x5E2700 NetShare::Print_To_Chat_Output(int, wchar_t const *, ...) (?)
void NetShare::Print_To_Chat_Output(int color, WideChar const * format, ...)
{
	WideChar text[0x400] = {};
	std::va_list args;
	va_start(args, format);
	// vswprintf (0x7CA858), unbounded there.
	Platform_Vswprintf(text, sizeof(text) / sizeof(text[0]), format, args);
	va_end(args);
	void * const output = ChatControl(0x53F);
	if (output != nullptr) {
		List_Add_Text(color, text, output); // 0x5E2820
	}
}

// gamemd 0x5E2790 NetShare::Print_To_Chat_Output_5B5(int, wchar_t const *, ...) (?)
void NetShare::Print_To_Chat_Output_5B5(int color, WideChar const * format, ...)
{
	WideChar text[0x400] = {};
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(text, sizeof(text) / sizeof(text[0]), format, args);
	va_end(args);
	void * const output = ChatControl(0x5B5);
	if (output != nullptr) {
		List_Add_Text(color, text, output);
	}
}

// gamemd 0x5E2AC0 NetShare::Add_Chat_Dot() (?)
void NetShare::Add_Chat_Dot()
{
	void * const list = ChatControl(0x53F);
	if (list == nullptr) {
		return;
	}
	int const count = static_cast<int>(Platform::Send_Message(list, 0x18B, 0, 0)); // LB_GETCOUNT; SendMessageA 0x7E14A4
	WideWstring line; // 0x7B66C0
	if (count > 0) {
		OwnerDraw::Get_List_Item_Wide_Text(list, count - 1, &line); // 0x623F60
	}
	if (line.Length() < 0x24) { // 0x7B71B0, unsigned
		Platform::Send_Message(list, 0x182, static_cast<std::uintptr_t>(count - 1), 0); // LB_DELETESTRING
		line += ChatDot; // 0x7B6AE0
	} else {
		line = ChatDot; // 0x7B6880
	}
	List_Add_Text(-1, line.PeekBuffer(), list); // 0x5E2820
	Platform::Invalidate_Rect(list, nullptr, 0); // 0x7E149C
} // ~WideWstring 0x7B6760
