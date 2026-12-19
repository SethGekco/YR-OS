// The page reply dialog's procedure (wol/sinkpages.h), wave 25a (WOL pass):
// the executable's 0x79DB50, a dialog procedure outside the ledger, read
// from the disassembly (no marker).

#include "platform/systemcall.h"
#include "wol/sinkpages.h"

#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstring>

namespace {

// The empty wide string the executable hands out (0x887734).
WideChar const Empty[1] = {0};

// The characters a typed line loses at its end (0x831D9C: L"\n\r").
WideChar const * Breaks()
{
	return reinterpret_cast<WideChar const *>(u"\n\r");
}

// The line the player sent, as his chat output shows it (0x84B94C).
WideChar const * Sent_Format()
{
	return reinterpret_cast<WideChar const *>(u"[%hs] %s");
}

// Its colour (0x7EEF2C).
int const SentColor = 0xF0F0;

} // namespace

// The page reply dialog's procedure, read from the disassembly (wave 25a;
// in the ledger since wave 25b).
// gamemd 0x79DB50 WOL::Page_Reply_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Page_Reply_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	switch (message) {
	case 0x2: // WM_DESTROY
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		switch (id) {
		case 0x53F: // the chat output: a line chosen names the pager
			if (code == 1) { // LBN_SELCHANGE
				Wstring pager = Selected_Pager_Name(reinterpret_cast<void *>(lParam)); // 0x79DA90
				void * const reply = Platform::Get_Dialog_Item(dialog, 0x718); // 0x7E14A8
				Platform::Send_Message(reply, 0x4B4, 0, reinterpret_cast<std::intptr_t>(pager.PeekBuffer())); // 0x7B5440; 0x7E14A4
			}
			return 0;

		case 0x540: { // the line typed
			void * const edit = reinterpret_cast<void *>(lParam);
			if (code == 0x300) { // EN_CHANGE: the send button only for a line
				WideWstring text; // 0x7B66C0
				OwnerDraw::Get_Window_Wide_Text(edit, &text); // 0x623EA0
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), text.Length() != 0 ? 1 : 0); // 0x7B71B0; 0x7E14A0
			} else if (code == 0x400) {
				// The line read and its breaks cut, and nothing done with it
				// (quirk kept).
				WideWstring text;
				OwnerDraw::Get_Window_Wide_Text(edit, &text);
				text.TrimTrailingCharacters(WideWstring(Breaks())); // 0x7B66D0; 0x7B6F40
			} else if (code == 0x501) { // the line entered: the send button clicked
				WideWstring text;
				OwnerDraw::Get_Window_Wide_Text(edit, &text);
				text.TrimTrailingCharacters(WideWstring(Breaks()));
				if (text.Length() != 0) {
					Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5C2), 0xF5, 0, 0); // BM_CLICK
				}
			}
			return 0;
		}

		case 0x5C2: { // the send button: the line paged to the pager
			WideWstring text; // 0x7B66C0
			void * const edit = Platform::Get_Dialog_Item(dialog, 0x540);
			OwnerDraw::Get_Window_Wide_Text(edit, &text); // 0x623EA0
			Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
			Wstring pager = Selected_Pager_Name(Platform::Get_Dialog_Item(dialog, 0x53F)); // 0x79DA90
			if (pager.Length() != 0 && text.Length() != 0) { // 0x7B54B0; 0x7B71B0
				text.TrimTrailingCharacters(WideWstring(Breaks())); // 0x7B66D0; 0x7B6F40
				TUser user; // the 0x1B words zeroed
				char const * const name = static_cast<Wstring const &>(pager).PeekBuffer(); // 0x7B5400
				// strcpy (in line) into the user's 10 bytes, unbounded.
				if constexpr (Fixes::Enabled) {
					// FIX PageReplyNameBound: the executable's strcpy writes a
					// pager name longer than 9 characters past the user's 10
					// bytes (into squadname and on); this cuts it.
					std::strncpy(user.name, name, sizeof(user.name) - 1);
				} else {
					std::strcpy(user.name, name);
				}
				Chat->RequestUnicodePage(&user, const_cast<WideChar *>(static_cast<WideWstring const &>(text).PeekBuffer())); // 0xAC116C, slot +0xF8; 0x7B7100
				// The player's own nick goes in as the Wstring's buffer word
				// (null shows as the C library's "(null)").
				NetShare::Print_To_Chat_Output(SentColor, Sent_Format(), InitialValues::g_b73e40.Buffer, // 0x7EEF2C, 0x84B94C, 0xB73E40
					static_cast<WideWstring const &>(text).PeekBuffer()); // 0x5E2700
			}
			Platform::Enable_Window(reinterpret_cast<void *>(lParam), 0); // 0x7E14A0
			Platform::Invalidate_Rect(edit, nullptr, 0); // 0x7E149C
			return 0;
		}

		case 0x686: // close
			UI::CloseDialog(dialog, 0x5C2); // 0x7757E0
			return 0;

		default:
			return 0;
		}
	}

	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
		Platform::Send_Message(edit, 0xC5, 0x78, 0);  // EM_LIMITTEXT; 0x7E14A4
		Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), 0); // 0x7E14A0
		Wstring pager = Selected_Pager_Name(Platform::Get_Dialog_Item(dialog, 0x53F)); // 0x79DA90
		void * const reply = Platform::Get_Dialog_Item(dialog, 0x718);
		Platform::Send_Message(reply, 0x4B4, 0, reinterpret_cast<std::intptr_t>(pager.PeekBuffer())); // 0x7B5440
		if (WWMouseClass::Instance != nullptr) { // 0x887640
			WWMouseClass::Instance->ReleaseMouse(); // slot 5 (+0x14)
		}
		return 0;
	}

	default:
		return 0;
	}
}

// The page dialog for the chosen buddy, read from the disassembly (wave
// 25b): no code refers to it (the buddy list pages through
// Page_Reply_Proc's dialog); converted as written.
// gamemd 0x79D720 WOL::Buddy_Page_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Buddy_Page_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	Wstring & buddy = InitialValues::g_b76e24; // 0xB76E24, the buddy chosen
	switch (message) {
	case 0x2: // WM_DESTROY
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		switch (id) {
		case 0x540: { // the line typed
			void * const edit = reinterpret_cast<void *>(lParam);
			if (code == 0x300) { // EN_CHANGE: the send button only for a line
				WideWstring text; // 0x7B66C0
				OwnerDraw::Get_Window_Wide_Text(edit, &text); // 0x623EA0
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), text.Length() != 0 ? 1 : 0); // 0x7B71B0; 0x7E14A8, 0x7E14A0
			} else if (code == 0x400) {
				// The line read and its breaks cut, and nothing done with it
				// (quirk kept).
				WideWstring text;
				OwnerDraw::Get_Window_Wide_Text(edit, &text);
				text.TrimTrailingCharacters(WideWstring(Breaks())); // 0x7B66D0; 0x7B6F40
			} else if (code == 0x501) {
				// The line entered: the send button clicked, a line or not.
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5C2), 0xF5, 0, 0); // BM_CLICK; 0x7E14A4
			}
			return 0;
		}

		case 0x5C2: { // the send button: the line paged to the buddy
			WideWstring text; // 0x7B66C0
			void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
			OwnerDraw::Get_Window_Wide_Text(edit, &text); // 0x623EA0
			Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734; 0x7E14A4
			if (text.Length() != 0) { // 0x7B71B0
				text.TrimTrailingCharacters(WideWstring(Breaks())); // 0x831D9C; 0x7B66D0, 0x7B6F40
				TUser user; // the 0x1B words zeroed
				char const * const name = buddy.PeekBuffer(); // 0x7B5400
				// strcpy (in line) into the user's 10 bytes, unbounded.
				if constexpr (Fixes::Enabled) {
					// FIX BuddyPageNameBound: the executable's strcpy writes a
					// buddy name longer than 9 characters past the user's 10
					// bytes (into squadname and on); this cuts it.
					std::strncpy(user.name, name, sizeof(user.name) - 1);
				} else {
					std::strcpy(user.name, name);
				}
				Chat->RequestUnicodePage(&user, const_cast<WideChar *>(static_cast<WideWstring const &>(text).PeekBuffer())); // 0xAC116C, slot +0xF8; 0x7B7100
			}
			Platform::Invalidate_Rect(edit, nullptr, 0); // 0x7E149C
			UI::CloseDialog(dialog, 0x5C2); // 0x7757E0
			return 0;
		}

		case 0x686: // close
			UI::CloseDialog(dialog, 0x686); // 0x7757E0
			return 0;

		default:
			return 0;
		}
	}

	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
		Platform::Send_Message(edit, 0xC5, 0x78, 0);  // EM_LIMITTEXT; 0x7E14A4
		Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), 0); // 0x7E14A0
		void * const to = Platform::Get_Dialog_Item(dialog, 0x712);
		Platform::Send_Message(to, 0x4B4, 0, reinterpret_cast<std::intptr_t>(static_cast<Wstring const &>(buddy).PeekBuffer())); // 0x7B5440
		return 0;
	}

	default:
		return 0;
	}
}
