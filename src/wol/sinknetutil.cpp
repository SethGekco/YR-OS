// The net-util sink's ladder and nick answers (wave 24w, fork S): slot 4
// OnLadderList and slot 6 OnNewNick (wol/sinknetutil.h).

#include "wol/sinknetutil.h"

#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "sidebar/sidebarclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/flowinit.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/newnick.h"
#include "wol/profile.h"
#include "wol/sinkcommon.h"
#include "wol/sinkjoin.h"

#include <cstdint>
#include <new>

int WOL::LadderRungColumn = 0;        // 0xB779D8
int WOL::LadderNameColumn = 0;        // 0xB73E08
int WOL::LadderPointsColumn = 0;      // 0xB76904
int WOL::LadderWinsColumn = 0;        // 0xB77CE4
int WOL::LadderLossesColumn = 0;      // 0xB73AB4
int WOL::LadderDisconnectsColumn = 0; // 0xB76AEC

namespace {

using WOL::TLadder;
using LadderTable = Dictionary<Wstring, TLadder>;

// The ladder table of a record's SKU: TournamentLadders for 0x802100,
// QuickLadders for 0x2300, else Ladders (each test inline at its use).
LadderTable & Table_Of(unsigned sku)
{
	if (sku == 0x802100) {
		return WOL::TournamentLadders; // 0xB768C0
	}
	if (sku == 0x2300) {
		return WOL::QuickLadders; // 0xB73AF8
	}
	return WOL::Ladders; // 0xB77D80
}

// The table emptied once it holds more than 2,000 records (unsigned,
// inline): every bucket's nodes freed (the key's destructor 0x7B46F0, then
// operator delete 0x7C8B3D; the table's size read each round) and the
// bucket emptied, Count 0; then the table halved (Shrink_Table, 0x7ADF70)
// while TableSize is above MinTableSize, unless KeepSize is set (looked at
// before each halving).
void Clear_If_Full(LadderTable & table)
{
	if (static_cast<unsigned>(table.Count) <= 2000) {
		return;
	}
	for (unsigned i = 0; i < table.TableSize; ++i) {
		LadderTable::Node * node = table.Table[i];
		while (node != nullptr) {
			LadderTable::Node * const next = node->Next; // +0x70
			delete node;
			node = next;
		}
		table.Table[i] = nullptr;
	}
	table.Count = 0;
	while (static_cast<unsigned>(table.MinTableSize) < table.TableSize) {
		if (table.KeepSize) {
			return;
		}
		WOL::Shrink_Table(table);
	}
}

// A ladder list cell set (message 0x4A8) in `column` of `row`: wParam the
// column's low word and the row's in the high word.
void Set_Cell(void * list, int column, int row, NetShare::ListCell & cell)
{
	std::uintptr_t const at = (static_cast<std::uintptr_t>(row & 0xFFFF) << 16) | (static_cast<unsigned>(column) & 0xFFFF);
	Platform::Send_Message(list, 0x4A8, at, reinterpret_cast<std::intptr_t>(&cell)); // SendMessageA 0x7E14A4
}

// "%d" (0x81B3D0) of `value` into `text`.
void Number_Text(WideChar * text, std::size_t capacity, unsigned value)
{
	WOL::Sink::Format(text, capacity, WOL::Sink::W(u"%d"), value);
}

// The user named `name` in Users (0xB77900) taken out and put back as
// UserSortMode (2 or 3 here) sorts it, in a chat channel (the channel's
// type, 0xB76B10, 0) only: the list walked up to its count at the start
// (each entry read while in range), the first whose name equals `name`
// (_stricmp 0x7C8D20) removed (List::Remove inline) and a copy of it
// listed again (1 Add_User_Sorted descending, 2 and 3 Add_User_By_Rung, 4
// and 5 Add_User_By_Clan, ascending for the even sorts, else
// Add_User_Sorted ascending); its next field is copied as it was.
void Relist_Ranked(char const * name)
{
	if (WOL::Channel.type != 0) { // 0xB76B10
		return;
	}
	int const sort = WOL::UserSortMode; // 0xB77E48
	if (sort != 2 && sort != 3) {
		return;
	}
	int const count = WOL::Users.Count;
	WOL::TUser user;
	for (int i = 0; i < count; ++i) {
		if (i >= 0 && i < WOL::Users.Count) {
			user = WOL::Users.Items[i]; // the 0x1B words
		}
		if (Game_stricmp(name, user.name) != 0) { // +0x24
			continue;
		}
		WOL::Users.Remove(i); // inline: nothing while empty
		switch (WOL::UserSortMode) {
		case 1:
			WOL::Add_User_Sorted(&user, false); // 0x781FB0
			break;
		case 2:
			WOL::Add_User_By_Rung(&user, true); // 0x782320
			break;
		case 3:
			WOL::Add_User_By_Rung(&user, false);
			break;
		case 4:
			WOL::Add_User_By_Clan(&user, true); // 0x782BB0
			break;
		case 5:
			WOL::Add_User_By_Clan(&user, false);
			break;
		default:
			WOL::Add_User_Sorted(&user, true);
			break;
		}
		return;
	}
}

} // namespace

// gamemd 0x7A3100 CNetUtilEventSink::OnLadderList(HRESULT, Ladder *, int, int, int)
long WOL::CNetUtilEventSink::OnLadderList(int res, TLadder * list, int totalCount, int timeStamp, int keyRung)
{
	(void)totalCount;
	(void)timeStamp;
	if (res != 0) {
		list = nullptr;
	}
	if (ChatMuted) { // 0xB77DC1
		TabClass::Instance.unknown_550C = 1; // 0x884CF4
		return 0;
	}
	// The ladder dialog's list (0xC1, control 0x57F) is filled only for an
	// answer about a rung (`keyRung` not -1) or a failure.
	void * box = Platform::Get_Dialog_Item(UI::FindDialog(0xC1), 0x57F); // 0x775940; GetDlgItem 0x7E14A8
	if (box != nullptr) {
		if (keyRung == -1 && res == 0) {
			box = nullptr;
		} else {
			Platform::Send_Message(box, 0x184, 0, 0); // LB_RESETCONTENT
			if (list == nullptr) {
				Platform::Send_Message(box, 0x4CC, static_cast<std::uintptr_t>(-1),
					reinterpret_cast<std::intptr_t>(Wonline_Text("TXT_NOT_IN_LADDER", 0x12B1))); // 0x84A9F4; 0x734E60
				Platform::Invalidate_Rect(box, nullptr, 0); // InvalidateRect 0x7E149C
				return 0;
			}
		}
	}
	if (list == nullptr) {
		return 0;
	}
	unsigned const firstRung = list->rung; // +0x1C
	alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
	NetShare::ListCell & cell = *OwnerDraw::Construct_List_Cell(storage); // 0x600630
	// The table is the first record's SKU's throughout.
	LadderTable & table = Table_Of(list->SKU);
	Clear_If_Full(table);
	if (box != nullptr) {
		ResetWordB76E38 = static_cast<int>(list->rung); // 0xB76E38
	}
	Wstring const handle = InitialValues::g_b73e40.LowerCopy(); // 0xB73E40; 0x7B5B80
	int row = 0;
	for (TLadder * record = list; record != nullptr; record = record->next) { // +0x3C
		if (record->points == 0xFFFFFFFFu) { // +0x10
			continue;
		}
		if (box != nullptr) {
			// One row: its text the rung, then the cells; the cell keeps
			// what the last record's left in it (both texts kept between
			// rows).
			WideChar number[64];
			cell.Kind = 4;
			Number_Text(number, 64, record->rung); // 0x7CA564
			Platform::Send_Message(box, 0x4CC, static_cast<std::uintptr_t>(-1), reinterpret_cast<std::intptr_t>(number));
			Set_Cell(box, LadderRungColumn, row, cell); // 0xB779D8
			WideChar name[0x13F8]; // the stack's room there
			CharToWideString(name, record->login_name, -1); // +0x40; 0x735060
			cell.Kind = 1;
			cell.Label.Set(name); // +0x04; 0x7B7600
			Set_Cell(box, LadderNameColumn, row, cell); // 0xB73E08
			Number_Text(number, 64, record->points); // +0x10
			cell.Label.Set(number);
			Set_Cell(box, LadderPointsColumn, row, cell); // 0xB76904
			Number_Text(number, 64, record->wins); // +0x08
			cell.Label.Set(number);
			Set_Cell(box, LadderWinsColumn, row, cell); // 0xB77CE4
			Number_Text(number, 64, record->losses); // +0x0C
			cell.Label.Set(number);
			Set_Cell(box, LadderLossesColumn, row, cell); // 0xB73AB4
			Number_Text(number, 64, record->disconnects); // +0x20
			cell.Label.Set(number);
			Set_Cell(box, LadderDisconnectsColumn, row, cell); // 0xB76AEC
			++row;
		}
		Wstring key(record->login_name); // 0x7B4630
		key.ToLower(); // 0x7B5B30
		// The record kept under its lowered name: the old one removed
		// (0x7ADCD0), a new node (0x74 bytes: the key, the 0x6C bytes,
		// next) at the head of its bucket, the table grown (0x7AE020) once
		// Count / TableSize reaches ExpandThreshold.
		TLadder removed;
		table.Remove(key, &removed);
		table.Insert(key, *record);
		Relist_Ranked(record->login_name);
		if (handle == key) { // 0x7B4780
			// The player's own record: the profile (wolinfoMD.ini, under
			// the nick as typed) stamped and saved when it differs, and
			// shown in the profile dialog (0x10E, else 0x114) if one is up.
			RefCountPtr loaded; // rc_ptr<PlayerProfile> (vtable 0x7F3F44)
			PlayerProfile::Load(loaded, InitialValues::g_b73e40); // 0x778A20
			auto * const profile = static_cast<PlayerProfile *>(loaded.Pointer);
			if (profile != nullptr && Profile_Ladder_Differs(*profile, *record)) { // 0x77A840
				Set_Profile_Ladder(*profile, *record); // 0x77A7C0
				profile->Save(key); // 0x77A080
				void * dialog = UI::FindDialog(0x10E);
				if (dialog == nullptr) {
					dialog = UI::FindDialog(0x114);
				}
				if (dialog != nullptr) {
					Show_Profile(*profile, dialog, InitialValues::g_b73e40, false); // 0x77A9F0
				}
			}
		} // ~RefCountPtr 0x65D460
	}
	if (box != nullptr) {
		Platform::Send_Message(box, 0x186, keyRung - static_cast<int>(firstRung), 0); // LB_SETCURSEL
		Platform::Invalidate_Rect(box, nullptr, 0);
	} else {
		Refresh_Lobby_Lists(0, false); // 0x783C80
	}
	Send_Ladder_Queries(); // 0x79D110
	if (void * const buddies = UI::FindDialog(0x116)) {
		Show_Buddy_Ladder(buddies); // 0x79C040
	}
	cell.Text.~WideWstring();  // 0x7B6760
	cell.Label.~WideWstring();
	return 0;
}

// gamemd 0x7A3D90 CNetUtilEventSink::OnNewNick(HRESULT, LPSTR, LPSTR, LPSTR)
long WOL::CNetUtilEventSink::OnNewNick(int res, char * message, char * nick, char * pass)
{
	Debug::Log("OnNewNick\n"); // 0x84AAC0
	NewNickResult = res; // 0xB77DF0
	if (res == 0) {
		RefCountPtr loaded; // rc_ptr<PlayerProfile> (vtable 0x7F3F44)
		PlayerProfile::Load(loaded, Wstring(nick)); // 0x7B4630; 0x778A20
		auto const * const profile = static_cast<PlayerProfile const *>(loaded.Pointer); // never null: Load gives the defaults
		int slot = 0;
		{
			WOLAPIOptions options; // both words zeroed
			options.Read(); // 0x5175F0
			if (options.IsBit1Clear()) { // 0x5176B0
				slot = Store_Nick(nick, pass, true, profile->Locale); // +0x10; 0x789500
				SessionClass::Instance.Write_Settings(); // 0x6990A0
			}
		}
		// The nick dialog (0x10F), the other nick dialog (0x11D) or the
		// profile dialog (0x114), the first found.
		bool nickDialog = true;
		bool otherNick = false;
		void * dialog = UI::FindDialog(0x10F); // 0x775940
		if (dialog == nullptr) {
			dialog = UI::FindDialog(0x11D);
			otherNick = dialog != nullptr;
			if (dialog == nullptr) {
				nickDialog = false;
				dialog = UI::FindDialog(0x114);
			}
		}
		if (dialog != nullptr) {
			void * const nicks = Platform::Get_Dialog_Item(dialog, 0x628); // GetDlgItem 0x7E14A8
			int const index = static_cast<int>(Platform::Send_Message(nicks, otherNick ? 0x4B4 : 0x4BC, 0,
				reinterpret_cast<std::intptr_t>(nick))); // SendMessageA 0x7E14A4
			Platform::Send_Message(nicks, 0x151, static_cast<std::uintptr_t>(index), slot); // CB_SETITEMDATA
			Platform::Send_Message(nicks, 0x14E, static_cast<std::uintptr_t>(index), 0); // CB_SETCURSEL
			if (nickDialog) {
				InitialValues::g_b73e40 = nick; // 0xB73E40; 0x7B48D0
				InitialValues::g_b7778c = pass; // 0xB7778C
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x72C), 0x4B4, 0,
					reinterpret_cast<std::intptr_t>(InitialValues::g_b7778c.PeekBuffer())); // 0x7B5440
				MangleNick = 1; // 0x84A238
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x539), 1); // EnableWindow 0x7E14A0
				if (!otherNick) {
					Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x72D), 0);
					Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x72D), 0xF1, 1, 0); // BM_SETCHECK
				}
			} else {
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6FF), 0xF1, 0, 0); // BM_SETCHECK
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6FF), 1);
			}
			if (!otherNick) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), 1);
				Show_Profile(*profile, dialog, Wstring(nick), true); // 0x7B4630; 0x77A9F0
			}
		}
	} // ~RefCountPtr 0x65D460
	if (message != nullptr) {
		WideChar text[0x1400];
		int capacity = -1;
		if constexpr (Fixes::Enabled) {
			// FIX NewNickMessageBound: the server's message is widened
			// without a limit there (0x735060 with -1); a longer one ran
			// past the 5,120 characters of the buffer.
			capacity = 0x1400 - 1;
		}
		CharToWideString(text, message, capacity); // 0x735060
		NetShare::Message_Box(text, 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
	} else {
		NetShare::Message_Box(Sink::W(u"Unknown Status"), 0, &Service_Pump, false); // 0x84AAA0
	}
	Sink::Answered(0x100);
	return 0;
}
