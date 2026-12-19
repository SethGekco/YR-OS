// The buddy list dialog's procedure and its add-a-buddy dialog's
// (wol/buddylistscreen.h), wave 25a (WOL pass): the executable's 0x79E520
// and 0x79DFE0, dialog procedures outside the ledger, read from the
// disassembly (no markers).

#include "platform/systemcall.h"
#include "wol/buddylistscreen.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogcontrolclass.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/dialogcontrols.h"
#include "wol/dictionaries.h"
#include "wol/flowcommon.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/names.h"
#include "wol/sinkpages.h"
#include "wol/waitdialog.h"

#include <cstdint>
#include <cstring>
#include <ctime>

namespace {

// The C runtime's time() in seconds (0x7CA67F).
int Clock()
{
	return static_cast<int>(std::time(nullptr));
}

char const * Dialog(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// The narrow empty string the executable hands out (0x889F64).
char const EmptyNarrow[1] = {0};

// The dialog's value (DWL_USER): the dialog control UI::BeginDialog gave
// it (GetWindowLongA 0x7E1474 with 8).
OwnerDraw::DialogControl * Control_Of(void * dialog)
{
	return reinterpret_cast<OwnerDraw::DialogControl *>(Platform::Get_Window_Long(dialog, 8));
}

// WM_INITDIALOG with init data: its +4 (the control) kept as the dialog's
// value (SetWindowLongA 0x7E1470 with DWL_USER).
void Keep_Control(void * dialog, unsigned message, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control);
	}
}

// The state the chat server last reported for the selected buddy
// (InitialValues::g_b76e24) in BuddyStates (the lookup inline: the
// table's hash function, the bucket's chain walked with Wstring's ==),
// null without one.
int const * Selected_State()
{
	Wstring const & selected = InitialValues::g_b76e24; // 0xB76E24
	return WOL::BuddyStates.Find(selected); // 0xB76990 inline; 0xB769A8, 0x7B4780
}

} // namespace

// The add-a-buddy dialog's procedure, read from the disassembly (wave
// 25a; in the ledger since the gap seeding of wave 25b).
// gamemd 0x79DFE0 WOL::Add_Buddy_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Add_Buddy_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Keep_Control(dialog, message, lParam);
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	OwnerDraw::DialogControl * const control = Control_Of(dialog);
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		switch (id) {
		case 0x540: { // the name box: the add button only for a name a buddy may have
			if ((wParam >> 16) == 0) {
				return 0;
			}
			Wstring text; // 0x7B4620
			OwnerDraw::Get_Window_Text(reinterpret_cast<void *>(lParam), &text); // 0x623E40
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x702), Can_Add_Buddy(text) ? 1 : 0); // 0x79C520; 0x7E14A0
			return 0;
		}

		case 0x686: // cancel
			control->End(dialog, 0x686); // slot 1
			return 0;

		case 0x702: { // add: the name taken from the box (emptied)
			Wstring text; // 0x7B4620
			void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
			OwnerDraw::Get_Window_Text(edit, &text); // 0x623E40
			Platform::Send_Message(edit, 0x4B4, 0, reinterpret_cast<std::intptr_t>(EmptyNarrow)); // 0x889F64; 0x7E14A4
			// Asked twice before the server is told (quirk kept), and a
			// third time before the lists take the name.
			if (Can_Add_Buddy(text) && Can_Add_Buddy(text)) { // 0x79C520
				TUser user; // the 0x1B words zeroed
				std::strncpy(user.name, text.PeekBuffer(), 9); // 0x7B5440; 0x7C91D0
				Chat->RequestBuddyAdd(&user); // 0xAC116C, slot +0xE0
				if (Can_Add_Buddy(text)) {
					Wstring const name(text); // 0x7B4690
					// Each an inline append (the grow as 0x7AF000's).
					Buddies.Insert(name, Buddies.Count);             // 0xB73AA8
					BuddyFinds.Insert(name, BuddyFinds.Count);       // 0xB76980
					LadderQueries.Insert(name, LadderQueries.Count); // 0xB779B0
					// The buddy search's next ask (Find_Next_Buddy's tail,
					// in line).
					bool ask = true;
					if (BuddyFindName.Length() != 0) { // 0xB73ACC; 0x7B54B0
						if (static_cast<unsigned>(Clock() - LastFindTime) < 5) { // 0xB779D0, `jb`
							ask = false;
						} else {
							BuddyFindName.ReleaseBuffer(); // 0x7B5340
						}
					}
					if (ask && BuddyFinds.Count != 0) {
						if (BuddyFinds.Get(&BuddyFindName, 0)) { // 0x7ACE30
							BuddyFinds.Remove(0);                // 0x7ACD60
						}
						LastFindTime = Clock();
						TUser find; // the 0x1B words zeroed
						char const * const findName = static_cast<Wstring const &>(BuddyFindName).PeekBuffer(); // 0x7B5400
						// strcpy (in line) into the user's 10 bytes, unbounded.
						if constexpr (Fixes::Enabled) {
							// FIX AddBuddyFindNameBound: the executable's strcpy
							// writes a name longer than 9 characters past the
							// user's 10 bytes (into squadname); this cuts it.
							std::strncpy(find.name, findName, sizeof(find.name) - 1);
						} else {
							std::strcpy(find.name, findName);
						}
						Chat->RequestFind(&find); // slot +0x60
					}
				}
				Send_Ladder_Queries(); // 0x79D110
			}
			Platform::Invalidate_Rect(edit, nullptr, 0); // 0x7E149C
			control->End(dialog, 0x702); // slot 1
			return 0;
		}

		default:
			return 0;
		}
	}

	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
		Platform::Send_Message(edit, 0xC5, 9, 0);  // EM_LIMITTEXT; 0x7E14A4
		Platform::Send_Message(edit, 0x4D1, 1, 0);
		Platform::Send_Message(edit, 0x4B4, 0, reinterpret_cast<std::intptr_t>(EmptyNarrow)); // 0x889F64
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x702), 0); // 0x7E14A0
		return 0;
	}

	case 0x4DA: // the add button clicked (BM_CLICK posted)
		Platform::Post_Message(Platform::Get_Dialog_Item(dialog, 0x702), 0xF5, 0, 0); // 0x7E14AC
		return 0;

	default:
		return 0;
	}
}

// The buddy list dialog's procedure, read from the disassembly (wave
// 25a; in the ledger since wave 25b).
// gamemd 0x79E520 WOL::Buddy_List_Proc(HWND, UINT, WPARAM, LPARAM) (?)
// gamemd 0x79ED90 WOL::Buddy_List_Proc(HWND, UINT, WPARAM, LPARAM) (?) (no function starts there: part of 0x79E520)
std::intptr_t OPENYR_CALLBACK WOL::Buddy_List_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Keep_Control(dialog, message, lParam);
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	OwnerDraw::DialogControl * const control = Control_Of(dialog);

	// The buddies looked for again: BuddyFinds emptied (each name's
	// destructor, 0x7B46F0, Count 0) and refilled with a copy of each of
	// Buddies (Count read each pass; the get inline, 0x7B4940, the append
	// 0x7AE5D0); then, unless BuddyFindName is not empty and asked for
	// less than 5 seconds ago (unsigned; it is emptied otherwise), the
	// first of BuddyFinds taken into BuddyFindName (0x7ACE30, 0x7ACD60),
	// LastFindTime the clock and the chat object asked where he is
	// (RequestFind with a zeroed user of that name). False when nothing
	// was asked (too soon, or BuddyFinds empty). Inline twice in the
	// executable (the timer and the refresh button).
	auto const findAgain = []() -> bool {
		for (int i = 0; i < BuddyFinds.Count; ++i) { // 0xB76980
			BuddyFinds.Items[i].~Wstring(); // 0x7B46F0
		}
		BuddyFinds.Count = 0;
		for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8
			Wstring name; // 0x7B4620
			Buddies.Get(&name, i); // inline (0x7B4940)
			BuddyFinds.Insert(name, BuddyFinds.Count); // 0x7AE5D0
		} // 0x7B46F0
		if (BuddyFindName.Length() != 0) { // 0xB73ACC; 0x7B54B0
			if (static_cast<unsigned>(Clock() - LastFindTime) < 5) { // 0xB779D0, `jb`
				return false;
			}
			BuddyFindName.ReleaseBuffer(); // 0x7B5340
		}
		if (BuddyFinds.Count == 0) {
			return false;
		}
		if (BuddyFinds.Get(&BuddyFindName, 0)) { // 0x7ACE30
			BuddyFinds.Remove(0);                // 0x7ACD60
		}
		LastFindTime = Clock();
		TUser user; // the 0x1B words zeroed
		char const * const name = static_cast<Wstring const &>(BuddyFindName).PeekBuffer(); // 0x7B5400
		// strcpy (in line) into the user's 10 bytes, unbounded.
		if constexpr (Fixes::Enabled) {
			// FIX BuddyListFindNameBound: the executable's strcpy (in both
			// copies) writes a name longer than 9 characters past the
			// user's 10 bytes (into squadname); this cuts it.
			std::strncpy(user.name, name, sizeof(user.name) - 1);
		} else {
			std::strcpy(user.name, name);
		}
		Chat->RequestFind(&user); // 0xAC116C, slot +0x60
		return true;
	};

	switch (message) {
	case 0x2: // WM_DESTROY
		Platform::Timer_Kill(dialog, 0);     // KillTimer 0x7E148C
		Platform::Timer_Kill(dialog, 0x704);
		NetShare::SaveObserverMode(); // 0x5EE1B0
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND
		if (control->IsDone()) { // slot 2
			return 0;
		}
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		switch (id) {
		case 0x540: // the line box: the add button only for a line
			if (code == 0x300) { // EN_CHANGE
				Wstring text; // 0x7B4620
				OwnerDraw::Get_Window_Text(reinterpret_cast<void *>(lParam), &text); // 0x623E40
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x702), text.Length() != 0 ? 1 : 0); // 0x7B54B0; 0x7E14A0
			}
			return 0;

		case 0x5C2: { // page: the page reply dialog run modally
			void * const page = UI::OpenDialog(Game::hInstance, 0x11E, Game::hWnd, &Page_Reply_Proc, false); // 0xB732F0, 0xB73550; 0x775700; 0x79DB50
			UI::RegisterWindow(page, 0x11E); // 0x622820
			Platform::Send_Message(page, 0x4A9, 0, 1); // 0x7E14A4
			Platform::Show_Window(page, 1);            // 0x7E1498
			Run_Modal_Dialog(page, &Pump, 0, true, true); // 0x7759E0; 0x77F900
			return 0;
		}

		case 0x62B: // host a game
		case 0x62D: // join the buddy
		case 0x686: // back
			control->End(dialog, id); // slot 1
			return 0;

		case 0x689: { // the buddy list box
			if (code == 1) { // LBN_SELCHANGE: the buddy chosen
				void * const list = reinterpret_cast<void *>(lParam);
				Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
				int const index = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
				if (index == -1) {
					selected.ReleaseBuffer(); // 0x7B5340
				} else {
					OwnerDraw::Get_List_Item_Text(list, index, &selected); // 0x623F00
				}
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x703), selected.Length() != 0 ? 1 : 0); // 0x7E14A0
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x62D), Can_Join_Selected_Buddy() ? 1 : 0); // 0x79BC80
				// Page only for a buddy whose state is outside 0 to 2.
				bool page = false;
				if (selected.Length() != 0) {
					if (int const * const state = Selected_State()) {
						page = *state < 0 || *state > 2;
					}
				}
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), page ? 1 : 0);
				Show_Buddy_Ladder(dialog); // 0x79C040
				return 0;
			}
			if (code == 2) { // LBN_DBLCLK: join him, else page him
				if (Can_Join_Selected_Buddy()) { // 0x79BC80
					Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x62D), 0xF5, 0, 0); // BM_CLICK
					return 0;
				}
				if (InitialValues::g_b76e24.Length() == 0) {
					return 0;
				}
				int const * const state = Selected_State();
				if (state == nullptr || (*state >= 0 && *state <= 2)) {
					return 0;
				}
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5C2), 0xF5, 0, 0);
				return 0;
			}
			return 0;
		}

		case 0x702: { // add a buddy: dialog 0x115 run
			SimpleWonlineDialogControl add; // 0x624110; vtable 0x7F7624
			UI::RunDialog(Dialog(0x115), &Add_Buddy_Proc, &add); // 0x6241F0; 0x79DFE0
			Refresh_Buddy_List(dialog); // 0x79AF10
			return 0;
		} // ~SimpleDialogControl 0x624130

		case 0x703: { // remove the buddy chosen
			void * const list = Platform::Get_Dialog_Item(dialog, 0x689); // 0x7E14A8
			int const index = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
			if (index == -1) {
				return 0;
			}
			Wstring name; // 0x7B4620
			OwnerDraw::Get_List_Item_Text(list, index, &name); // 0x623F00
			Remove_Buddy(name); // 0x79CBA0
			Platform::Send_Message(list, 0x182, static_cast<std::uintptr_t>(index), 0); // LB_DELETESTRING
			InitialValues::g_b76e24.ReleaseBuffer(); // 0xB76E24; 0x7B5340
			Refresh_Buddy_List(dialog); // 0x79AF10
			return 0;
		}

		case 0x704: // refresh: the button disabled for three seconds
			Platform::Enable_Window(reinterpret_cast<void *>(lParam), 0); // 0x7E14A0
			FindStepTime = Clock(); // 0xB778C8
			if (!Request_Channel_List(0x29, true, false)) { // 0x77F320
				Platform::Set_Event(Events[EventError]); // 0xB73698; 0x7E1234
			} else {
				findAgain();
			}
			Platform::Timer_Set(dialog, 0x704, 3000); // SetTimer 0x7E1494
			return 0;

		case 0x75F: // the observer choices
		case 0x760: {
			int checked = 0;
			void * const button = Platform::Get_Dialog_Item(dialog, 0x760);
			if (button != nullptr) {
				checked = static_cast<int>(Platform::Send_Message(button, 0xF0, 0, 0)); // BM_GETCHECK
			}
			if (id == 0x75F) {
				checked = checked == 0 ? 1 : 0;
			}
			Game::ObserverMode = checked; // 0xAC10C8
			NetShare::ShowObserverChoices(nullptr); // 0x5EE350
			return 0;
		}

		default:
			return 0;
		}
	}

	case 0x113: // WM_TIMER
		if (wParam == 0) { // every second: the buddies looked for, at most every 30 seconds
			if (static_cast<unsigned>(Clock() - FindStepTime) <= 30) { // 0xB778C8, `jbe`
				return 0;
			}
			FindStepTime = Clock();
			if (!Request_Channel_List(0x29, true, false)) { // 0x77F320
				Platform::Set_Event(Events[EventError]); // 0xB73698; 0x7E1234
				return 0;
			}
			findAgain();
			return 0;
		}
		if (wParam == 0x704) { // the refresh button back
			Platform::Timer_Kill(dialog, 0x704); // KillTimer 0x7E148C
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x704), 1); // 0x7E14A0
		}
		return 0;

	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		NetShare::ShowObserverChoices(dialog); // 0x5EE350
		void * const list = Platform::Get_Dialog_Item(dialog, 0x689); // 0x7E14A8
		// The list's six columns (message 0x4A6 with the column word).
		Platform::Send_Message(list, 0x4A6, static_cast<std::uintptr_t>(InitialValues::g_b765f0), BuddyColumns[0]); // 0xB765F0; 0x84A1C4
		Platform::Send_Message(list, 0x4A6, 0, BuddyColumns[1]);
		Platform::Send_Message(list, 0x4A6, 0, BuddyColumns[2]);
		Platform::Send_Message(list, 0x4A6, 0, BuddyColumns[3]);
		Platform::Send_Message(list, 0x4A6, static_cast<std::uintptr_t>(InitialValues::g_b73e3c), BuddyColumns[4]); // 0xB73E3C
		Platform::Send_Message(list, 0x4A6, 0, BuddyColumns[5]);
		void * const refresh = Platform::Get_Dialog_Item(dialog, 0x704);
		Platform::Send_Message(refresh, 0x49C, 0,
			reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface("wouref.pcx", nullptr))); // 0x836140; 0xAC4848, 0x6BA140
		Platform::Send_Message(refresh, 0x4AA, 0,
			reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface("wodref.pcx", nullptr))); // 0x836134
		// The lists and tables emptied (inline; the names' destructor
		// 0x7AD330 with 0; the tables' out-of-line clears).
		Buddies.Clear();    // 0xB73AA8
		BuddyFinds.Clear(); // 0xB76980
		Clear_Table(BuddyStates);   // 0xB76990; 0x7ACE60
		Clear_Table(BuddyChannels); // 0xB76608; 0x7ACF70
		Chat->RequestBuddyList(); // 0xAC116C, slot +0xDC
		int const kind = SessionClass::Instance.unknown_0C; // 0xA8B244
		if (kind != 3 && kind != 1 && kind != 2) {
			Find_Next_Buddy(); // 0x79CE70
		}
		LadderQueries.Clear(); // 0xB779B0; 0x7ACD30
		for (int i = 0; i < Buddies.Count; ++i) { // Count read each pass
			Wstring name; // 0x7B4620
			Buddies.Get(&name, i); // 0x7ACE30
			LadderQueries.Insert(name, LadderQueries.Count); // 0x7AE5D0
		} // 0x7B46F0
		Send_Ladder_Queries(); // 0x79D110
		Platform::Timer_Set(dialog, 0, 1000); // SetTimer 0x7E1494
		return 0;
	}

	default:
		return 0;
	}
}
