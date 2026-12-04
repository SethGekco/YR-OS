// The buddy list's out-of-line pieces (wol/buddylistscreen.h), wave 25b:
// functions the gap seeding of the ledger found between the buddy list's
// code that no caller reaches (Buddy_List_Proc, Add_Buddy_Proc and
// Chat_Lobby_Screen make the same steps in line), each converted as
// written.

#include "wol/buddylistscreen.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/dictionaries.h"
#include "wol/flowcommon.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/names.h"
#include "wol/sinkpages.h"
#include "wol/waitdialog.h"
#include "text/stricmp.h"

#include <cstring>
#include <ctime>

namespace {

int Clock()
{
	return static_cast<int>(std::time(nullptr)); // 0x7CA67F
}

} // namespace

// gamemd 0x79BE70 WOL::Run_Page_Reply_Dialog() (?)
void WOL::Run_Page_Reply_Dialog()
{
	void * const page = UI::OpenDialog(Game::hInstance, 0x11E, Game::hWnd, &Page_Reply_Proc, false); // 0xB732F0, 0xB73550; 0x775700; 0x79DB50
	UI::RegisterWindow(page, 0x11E); // 0x622820
	Platform::Send_Message(page, 0x4A9, 0, 1); // 0x7E14A4
	Platform::Show_Window(page, 1);            // 0x7E1498
	Run_Modal_Dialog(page, &Pump, 0, true, true); // 0x7759E0; 0x77F900
}

// gamemd 0x79BED0 WOL::Can_Page_Selected_Buddy() (?)
bool WOL::Can_Page_Selected_Buddy()
{
	Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
	if (selected.Length() == 0) { // 0x7B54B0
		return false;
	}
	// The lookup in line, Count tested first (0xB76994), the hash through
	// the table's function (0xB769A8), the keys compared with 0x7B4780.
	int const * const state = BuddyStates.Find(selected); // 0xB76990
	return state != nullptr && (*state < 0 || *state > 2);
}

// gamemd 0x79BF50 WOL::Enable_Buddy_Buttons(HWND) (?)
void WOL::Enable_Buddy_Buttons(void * dialog)
{
	Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x703), selected.Length() != 0 ? 1 : 0); // 0x7E14A8; 0x7E14A0
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x62D), Can_Join_Selected_Buddy() ? 1 : 0); // 0x79BC80
	int page = 0; // Can_Page_Selected_Buddy in line
	if (selected.Length() != 0) {
		if (int const * const state = BuddyStates.Find(selected)) {
			page = *state < 0 || *state > 2 ? 1 : 0;
		}
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), page);
}

// gamemd 0x79C3A0 WOL::Ask_Next_Buddy_Find() (?)
void WOL::Ask_Next_Buddy_Find()
{
	if (BuddyFindName.Length() != 0) { // 0xB73ACC; 0x7B54B0
		if (static_cast<unsigned>(Clock() - LastFindTime) < 5) { // 0xB779D0, `jb`
			return;
		}
		BuddyFindName.ReleaseBuffer(); // 0x7B5340
	}
	if (BuddyFinds.Count == 0) { // 0xB76980
		return;
	}
	if (BuddyFinds.Count > 0) {
		BuddyFindName = BuddyFinds.Items[0]; // 0xB76988; 0x7B4940
		// The removal of the first in line (~Wstring 0x7B46F0, memmove,
		// the shrink below a third to half the capacity, at least 10).
		BuddyFinds.Remove(0);
	}
	LastFindTime = Clock();
	TUser find; // the 0x1B words zeroed
	char const * const name = static_cast<Wstring const &>(BuddyFindName).PeekBuffer(); // 0x7B5400
	// strcpy (in line) into the user's 10 bytes, unbounded.
	if constexpr (Fixes::Enabled) {
		// FIX NextBuddyFindNameBound: the executable's strcpy writes a name
		// longer than 9 characters past the user's 10 bytes (into
		// squadname); this cuts it.
		std::strncpy(find.name, name, sizeof(find.name) - 1);
	} else {
		std::strcpy(find.name, name);
	}
	if constexpr (Fixes::Enabled) {
		// FIX NextBuddyFindNullChat: the executable asks the chat object
		// unchecked (a fault with none); this asks nothing.
		if (Chat == nullptr) {
			return;
		}
	}
	Chat->RequestFind(&find); // 0xAC116C, slot +0x60
}

namespace {

// 0x79C650's and 0x79C8D0's shared steps: the name appended to Buddies,
// BuddyFinds and LadderQueries (each an inline append, the grow as
// 0x7AF000's), then the next find asked for (0x79C3A0's body in line,
// the first find taken with List::Get 0x7ACE30 and removed with
// List::Remove 0x7ACD60).
void Append_Buddy(Wstring const & text)
{
	Wstring const name(text); // 0x7B4690
	WOL::Buddies.Insert(name, WOL::Buddies.Count);             // 0xB73AA8
	WOL::BuddyFinds.Insert(name, WOL::BuddyFinds.Count);       // 0xB76980
	WOL::LadderQueries.Insert(name, WOL::LadderQueries.Count); // 0xB779B0
	if (WOL::BuddyFindName.Length() != 0) { // 0xB73ACC
		if (static_cast<unsigned>(Clock() - WOL::LastFindTime) < 5) {
			return;
		}
		WOL::BuddyFindName.ReleaseBuffer(); // 0x7B5340
	}
	if (WOL::BuddyFinds.Count == 0) {
		return;
	}
	if (WOL::BuddyFinds.Count > 0) {
		WOL::BuddyFindName = WOL::BuddyFinds.Items[0]; // 0x7B4940
		WOL::BuddyFinds.Remove(0);                     // 0x7ACD60
	}
	WOL::LastFindTime = Clock();
	WOL::TUser find; // the 0x1B words zeroed
	char const * const findName = static_cast<Wstring const &>(WOL::BuddyFindName).PeekBuffer(); // 0x7B5400
	if constexpr (Fixes::Enabled) {
		// (FIX NextBuddyFindNameBound, see Ask_Next_Buddy_Find)
		std::strncpy(find.name, findName, sizeof(find.name) - 1);
	} else {
		std::strcpy(find.name, findName);
	}
	if constexpr (Fixes::Enabled) {
		// (FIX NextBuddyFindNullChat, see Ask_Next_Buddy_Find)
		if (WOL::Chat == nullptr) {
			return;
		}
	}
	WOL::Chat->RequestFind(&find); // slot +0x60
}

} // namespace

// gamemd 0x79C650 WOL::Add_Buddy_Name(Wstring const &) (?)
void WOL::Add_Buddy_Name(Wstring const & name)
{
	if (!Can_Add_Buddy(name)) { // 0x79C520
		return;
	}
	Append_Buddy(name);
}

// gamemd 0x79C8D0 WOL::Add_Buddy(Wstring const &) (?)
void WOL::Add_Buddy(Wstring const & name)
{
	if (!Can_Add_Buddy(name)) { // 0x79C520
		return;
	}
	TUser user; // the 0x1B words zeroed
	std::strncpy(user.name, name.PeekBuffer(), 9); // 0x7B5440; 0x7C91D0
	if constexpr (Fixes::Enabled) {
		// FIX AddBuddyNullChat: the executable tells the chat object
		// unchecked (a fault with none); this adds nothing.
		if (Chat == nullptr) {
			return;
		}
	}
	Chat->RequestBuddyAdd(&user); // 0xAC116C, slot +0xE0
	if (Can_Add_Buddy(name)) {
		Append_Buddy(name);
	}
	Send_Ladder_Queries(); // 0x79D110
}

// gamemd 0x79D4E0 WOL::Restart_Buddy_Search() (?)
void WOL::Restart_Buddy_Search()
{
	// Each list emptied in line: every name destroyed (~Wstring 0x7B46F0),
	// Count 0.
	for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8, read each pass
		Buddies.Items[i].~Wstring();
	}
	Buddies.Count = 0;
	for (int i = 0; i < BuddyFinds.Count; ++i) { // 0xB76980
		BuddyFinds.Items[i].~Wstring();
	}
	BuddyFinds.Count = 0;
	Clear_Table(BuddyStates);   // in line (0x7ACE60's body; the shrink 0x7AE830); 0xB76990
	Clear_Table(BuddyChannels); // in line (0x7ACF70's body; the shrink 0x7AEC00); 0xB76608
	if constexpr (Fixes::Enabled) {
		// FIX RestartBuddySearchNullChat: the executable asks the chat
		// object unchecked (a fault with none); this asks nothing and
		// stops.
		if (Chat == nullptr) {
			return;
		}
	}
	Chat->RequestBuddyList(); // 0xAC116C, slot +0xDC
	int const kind = SessionClass::Instance.unknown_0C; // 0xA8B244
	if (kind != 3 && kind != 1 && kind != 2) {
		FindStepTime = Clock(); // 0xB778C8
		if (!Request_Channel_List(0x29, true, false)) { // 0x77F320
			Platform::Set_Event(Events[EventError]); // 0xB73698; 0x7E1234
			Queue_Buddy_Ladders(); // 0x79D2F0
			return;
		}
		BuddyFinds.Clear(); // in line: Destroy_Name 0x7AD330 with 0 each, Count 0
		for (int i = 0; i < Buddies.Count; ++i) {
			Wstring name;          // 0x7B4620
			Buddies.Get(&name, i); // 0x7ACE30
			BuddyFinds.Insert(name, BuddyFinds.Count); // 0x7AE5D0
		} // 0x7B46F0
		Ask_Next_Buddy_Find(); // 0x79C3A0
	}
	Queue_Buddy_Ladders(); // 0x79D2F0
}

// gamemd 0x79F0A0 WOL::Find_Channel_Named(Wstring const &, List<TChannel> const &, TChannel *) (?)
bool WOL::Find_Channel_Named(Wstring const & name, List<TChannel> const & list, TChannel * out)
{
	std::memset(static_cast<void *>(out), 0, 0x10C); // rep stosd, 0x43 words
	for (int i = 0; i < list.Count; ++i) { // Count read each pass
		list.Get(out, i); // in line (0 to Count - 1, rep movsd 0x43 words)
		if (Game_stricmp(out->name, name.PeekBuffer()) == 0) { // +0x34; 0x7B5440; 0x7C8D20
			return true;
		}
	}
	std::memset(static_cast<void *>(out), 0, 0x10C);
	return false;
}
