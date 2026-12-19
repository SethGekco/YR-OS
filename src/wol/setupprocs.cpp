// The internet game's setup dialogs (wol/setupprocs.h), wave 23b (upper
// range, fork W2).

#include "platform/systemcall.h"
#include "wol/setupprocs.h"

#include "ui/specialdialog.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/versionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/com.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "winsock/firewallhelperclass.h"
#include "wol/buddygames.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/sinkjoin.h"
#include "wol/sinkoptions.h"
#include "wol/sinkusers.h"
#include "wol/waitdialog.h"

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

using Traits = std::char_traits<char16_t>;

// The online text of `label` (StringTable::LoadString with the file name
// 0x84A430 and `line`; 0x734E60).
WideChar const * Text(char const * label, int line)
{
	return WOL::Wonline_Text(label, line);
}

// swprintf (0x7CA564) into `capacity` characters (unbounded in the
// executable; cut here).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The empty wide string the executable hands out (0x887734).
WideChar const Empty[1] = {0};

// wcsncmp(p, L" ", 1) == 0 (0x7CB4CC with 0x82083C) for a character that
// is not the end.
bool At_Space(WideChar const * p)
{
	return *p == u' ';
}

// The chat line's sender colours (the words at 0x7EEF2C .. 0x7EEF44).
int const PrivateColor = 0xFF8080; // 0x7EEF30
int const ActionColor = 0x3050FF;  // 0x7EEF38
int const PrivateActionColor = 0xFF00FF; // 0x7EEF34
int const ChatColor = 0x40FFFF;    // 0x7EEF44

} // namespace

unsigned WOL::Is_Dlg_Button_Checked(void * dialog, int id)
{
	return static_cast<unsigned>(Platform::Send_Dialog_Item_Message(dialog, id, 0xF0, 0, 0)); // BM_GETCHECK
}

int WOL::Check_Dlg_Button(void * dialog, int id, unsigned check)
{
	Platform::Send_Dialog_Item_Message(dialog, id, 0xF1, check, 0); // BM_SETCHECK
	return 1;
}

// gamemd 0x78DB70 Create_Game_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Create_Game_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<CreateGameDialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: { // IDOK
			GameMaxPlayers = 7; // 0xB77DC4
			Wstring text; // 0x7B4620
			OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x72C), &text); // 0x7E14A8; 0x623E40
			control->Text = text; // +0x0C; 0x7B4940
			control->End(dialog, 1); // slot 1
			return 0;
		}
		case 2: // IDCANCEL
			control->End(dialog, 2);
			return 0;
		case 0x629: // the tournament box
			if (Platform::Send_Dialog_Item_Message(dialog, 0x629, 0xF0, 0, 0) == 1) { // BM_GETCHECK; 0x7E1490
				Platform::Send_Dialog_Item_Message(dialog, 0x66C, 0xF1, 0, 0); // BM_SETCHECK
				control->unknown_11 = 0; // +0x11
				control->unknown_10 = 1; // +0x10
				return 0;
			}
			control->unknown_10 = 0;
			return 0;
		case 0x66C: // the squad box
			if (Platform::Send_Dialog_Item_Message(dialog, 0x66C, 0xF0, 0, 0) == 1) {
				Platform::Send_Dialog_Item_Message(dialog, 0x629, 0xF1, 0, 0);
				control->unknown_11 = 1;
				control->unknown_10 = 0;
				return 0;
			}
			control->unknown_11 = 0;
			return 0;
		case 0x6DF: // the pair 0x6DF / 0x6E0: one checked unchecks the other
			if (Is_Dlg_Button_Checked(dialog, 0x6E0) != 0) { // IsDlgButtonChecked 0x7E1410
				Check_Dlg_Button(dialog, 0x6E0, 0); // CheckDlgButton 0x7E1414
				return 0;
			}
			Check_Dlg_Button(dialog, 0x6DF, 1);
			return 0;
		case 0x6E0:
			if (Is_Dlg_Button_Checked(dialog, 0x6DF) != 0) {
				Check_Dlg_Button(dialog, 0x6DF, 0);
				return 0;
			}
			Check_Dlg_Button(dialog, 0x6E0, 1);
			return 0;
		case 0x71E: // the resolution limit
			control->LimitResolution
				= Platform::Send_Message(reinterpret_cast<void *>(lParam), 0xF0, 0, 0) == 1 ? 1 : 0; // +0x12; 0x7E14A4
			return 0;
		case 0x71F: // the host observes
			control->Observe = Platform::Send_Message(reinterpret_cast<void *>(lParam), 0xF0, 0, 0) == 1 ? 1 : 0; // +0x13
			return 0;
		case 0x72C: // the password field
			if (lParam != 0) {
				Wstring text;
				OwnerDraw::Get_Window_Text(reinterpret_cast<void *>(lParam), &text);
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 1), text.Contains(" ,;") ? 0 : 1); // 0x84BA18; 0x7B6630; 0x7E14A0
			}
			return 0;
		default:
			return 0;
		}
	case 0x497: {
		void * const field = Platform::Get_Dialog_Item(dialog, 0x72C);
		Platform::Send_Message(field, 0x4D1, 1, 0); // 0x7E14A4
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x72C), 0x4B4, 0, reinterpret_cast<std::intptr_t>("")); // 0x889F64
		Platform::Send_Dialog_Item_Message(dialog, 0x72C, 0xC5, 8, 0); // EM_LIMITTEXT; 0x7E1490
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x72C)); // 0x7E13CC
		Check_Dlg_Button(dialog, 0x629, control->unknown_10 != 0 ? 1 : 0);
		Check_Dlg_Button(dialog, 0x66C, control->unknown_11 != 0 ? 1 : 0);
		SessionClass const & session = SessionClass::Instance; // 0xA8B238
		if ((session.GameMode != 4 || session.unknown_0C != 3) && PlayerSquadID < 1) { // 0xA8B244; 0xB77DE4
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x66C), 0);
		}
		void * const limit = Platform::Get_Dialog_Item(dialog, 0x71E);
		bool const wide = GameOptionsClass::Instance.ScreenWidth >= 0x400; // 0xA8EB84
		Platform::Enable_Window(limit, wide ? 0 : 1);
		Platform::Send_Message(limit, 0xF1, control->LimitResolution != 0 && !wide ? 1 : 0, 0); // BM_SETCHECK
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x71F), 0xF1, control->Observe != 0 ? 1 : 0, 0);
		return 0;
	}
	case 0x4DA:
		Platform_PostMessage(Platform::Get_Dialog_Item(dialog, 1), 0xF5, 0, 0); // BM_CLICK; 0x7E14AC
		return 0;
	default:
		return 0;
	}
}

namespace {

// The executable's 0x77E1D0 and 0x77E300 share this body (the slots and
// the selection buffer differ).
bool Send_Selected(WideWstring & text, int * selected, bool action)
{
	void * const list = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x53E); // 0x775B10; 0x7E14A8
	int const count = static_cast<int>(
		Platform::Send_Message(list, 0x191, 0x20, reinterpret_cast<std::intptr_t>(selected))); // LB_GETSELITEMS; 0x7E14A4
	WOL::IChat * const chat = WOL::Chat; // 0xAC116C
	// The executable calls through a null chat object at both sends (see
	// FIX WOLSendChatNullChat).
	bool haveChat = true;
	if constexpr (Fixes::Enabled) {
		haveChat = chat != nullptr; // (see FIX WOLSendChatNullChat)
	}
	if (count == 0) {
		if (haveChat) {
			if (action) {
				chat->RequestPublicUnicodeAction(text.PeekBuffer()); // slot +0xF0
			} else {
				chat->RequestPublicUnicodeMessage(text.PeekBuffer()); // slot +0xE8
			}
		}
		return false;
	}
	// The records chained in new blocks (0x6C bytes, operator new 0x7C8E17).
	// Quirk kept: an index outside Users leaves the record of the one
	// before (zero for the first).
	WOL::TUser record{}; // the 0x1B words zeroed
	WOL::TUser * first = nullptr;
	WOL::TUser * last = nullptr;
	for (int i = 0; i < count; ++i) {
		int const index = selected[i];
		if (index >= 0 && index < WOL::Users.Count) { // 0xB77900
			record = WOL::Users.Items[index]; // 0xB77908
		}
		auto * const copy = new WOL::TUser(record);
		copy->next = nullptr; // +0x20
		if (i == 0) {
			first = copy;
		}
		if (last != nullptr) {
			last->next = copy;
		}
		last = copy;
	}
	if (first != nullptr) {
		if (haveChat) { // (see FIX WOLSendChatNullChat)
			if (action) {
				chat->RequestPrivateUnicodeAction(first, text.PeekBuffer()); // slot +0xF4
			} else {
				chat->RequestPrivateUnicodeMessage(first, text.PeekBuffer()); // slot +0xEC
			}
		}
		while (first != nullptr) {
			WOL::TUser * const next = first->next;
			delete first; // 0x7C8B3D
			first = next;
		}
	}
	// Quirk kept: LB_ERR (a negative count) answers true with nothing sent.
	return true;
}

} // namespace

int WOL::SelectedUsers[0x20] = {};       // 0xB766C0
int WOL::SelectedActionUsers[0x20] = {}; // 0xB7381C

// gamemd 0x77E1D0 WOL::Send_Chat_Message(WideWstring &) (?)
bool WOL::Send_Chat_Message(WideWstring & text)
{
	// FIX WOLSendChatNullChat: the executable calls through a null chat
	// object (0xAC116C) for a public or a private message or action; this
	// sends nothing then (in Send_Selected, shared with 0x77E300).
	return Send_Selected(text, SelectedUsers, false);
}

// gamemd 0x77E300 WOL::Send_Chat_Action(WideWstring &) (?)
bool WOL::Send_Chat_Action(WideWstring & text)
{
	return Send_Selected(text, SelectedActionUsers, true);
}

WideChar WOL::PlayerTooltipText[0x80] = {}; // 0xB76238

// gamemd 0x78F200 WOL::Player_Tooltip(WideChar const *) (?)
WideChar const * WOL::Player_Tooltip(WideChar const * name)
{
	// The player's ladder record (ActiveLadders; the name narrowed and
	// lower-cased).
	Wstring key; // 0x7B4620
	key.Set(WideToCharRing(name)); // 0x7350C0; 0x7B5A40
	key.ToLower();                 // 0x7B5B30
	TLadder ladder{};              // the 0x1B words zeroed
	bool ranked = false;
	if (ActiveLadders != nullptr && ActiveLadders->Count != 0) { // 0xB77E0C, +0x04
		if (TLadder const * const found = ActiveLadders->Find(key)) { // 0x7AE0C0, 0x7B4780
			ladder = *found;
			ranked = true;
		}
	}
	// The user of that name: quirk kept, the record is copied before the
	// names are compared, so with no match it is the last user's (zero
	// without users).
	TUser user{};
	Wstring clanKey; // 0x7B4620
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900, read each round
		user = Users.Items[i]; // 0xB77908
		if (std::strcmp(user.name, WideToCharRing(name)) == 0) { // +0x24; inline strcmp
			break;
		}
	}
	bool const squad = user.squadname[0] != 0; // +0x2E
	TLadder clan{};
	bool clanRanked = false;
	if (squad) {
		clanKey.Set(user.squadabbrev); // +0x57
		clanKey.ToLower();
		if (TLadder const * const found = TournamentLadders.Find(clanKey)) { // 0xB768C0, inline
			clan = *found;
			clanRanked = true;
		}
	}
	int const capacity = sizeof PlayerTooltipText / sizeof PlayerTooltipText[0];
	if (ranked) {
		if (!squad) {
			Format(PlayerTooltipText, capacity, Text("TXT_PLAYER_TOOLTIP_R_NOC", 0x3D64), Text("TXT_RANK", 0x3D64),
				ladder.rung); // 0x84BAA8, 0x84A690; +0x1C
		} else if (clanRanked) {
			Format(PlayerTooltipText, capacity, Text("TXT_PLAYER_TOOLTIP_R_C_CR", 0x3D5C), Text("TXT_RANK", 0x3D5C),
				ladder.rung, CharToWideRing(user.squadname), clan.rung); // 0x84BAE0; 0x735120
		} else {
			Format(PlayerTooltipText, capacity, Text("TXT_PLAYER_TOOLTIP_R_C_CUNR", 0x3D60), Text("TXT_RANK", 0x3D60),
				ladder.rung, CharToWideRing(user.squadname)); // 0x84BAC4
		}
	} else if (!squad) {
		Format(PlayerTooltipText, capacity, Text("TXT_PLAYER_TOOLTIP_UNR_NOC", 0x3D72),
			Text("TXT_UNRANKED", 0x3D72)); // 0x84BA50, 0x83FB1C
	} else if (clanRanked) {
		Format(PlayerTooltipText, capacity, Text("TXT_PLAYER_TOOLTIP_UNR_C_CR", 0x3D6A), Text("TXT_UNRANKED", 0x3D6A),
			CharToWideRing(user.squadname), clan.rung); // 0x84BA8C
	} else {
		Format(PlayerTooltipText, capacity, Text("TXT_PLAYER_TOOLTIP_UNR_C_CUNR", 0x3D6E), Text("TXT_UNRANKED", 0x3D6E),
			CharToWideRing(user.squadname)); // 0x84BA6C
	}
	return PlayerTooltipText;
}

WideChar WOL::LatencyTooltipText[0x108] = {}; // 0xB75F6C

// gamemd 0x78F5C0 WOL::Latency_Tooltip(WideChar const *) (?)
WideChar const * WOL::Latency_Tooltip(WideChar const * name)
{
	int const row = NetShare::RowOfName(name); // 0x5E8D00
	// Quirk kept: a name in no row (-1) reads the word before RowPings in
	// the executable (0xB7643C, ChannelPingColumn); that word here.
	int const ping = row >= 0 ? RowPings[row] : ChannelPingColumn; // 0xB76440
	int const capacity = sizeof LatencyTooltipText / sizeof LatencyTooltipText[0];
	if (ping < 0) {
		WideChar const * const unknownPing = Text("TXT_UNKNOWN_PING", 0x3D7D); // 0x84A6AC
		WideChar const * const unknown = Text("TXT_UNKNOWN", 0x3D7D);          // 0x84BB60
		Format(LatencyTooltipText, capacity, Text("TXT_LATENCY_ICON_TOOLTIP_NOPING", 0x3D7D), name, unknown,
			unknownPing); // 0x84BB40
	} else {
		WideChar const * quality;
		int line;
		if (ping < 300) {
			quality = Text("TXT_GOOD", 0x3D7F); // 0x84BB34
			line = 0x3D7F;
		} else if (ping < 500) {
			quality = Text("TXT_FAIR", 0x3D81); // 0x84BB28
			line = 0x3D81;
		} else {
			quality = Text("TXT_POOR", 0x3D83); // 0x84BB1C
			line = 0x3D83;
		}
		Format(LatencyTooltipText, capacity, Text("TXT_LATENCY_ICON_TOOLTIP_PING", line), name, quality,
			ping); // 0x84BAFC
	}
	return LatencyTooltipText;
}

// gamemd 0x7A2730 WOL::Request_Accept() (?)
void WOL::Request_Accept()
{
	if (Chat != nullptr) { // 0xAC116C
		char options[] = "G"; // 0x84D690
		Chat->RequestPublicGameOptions(options); // slot +0x3C
	}
}

// gamemd 0x7A2800 WOL::Rows_In_Use(int, bool, bool) (?)
bool WOL::Rows_In_Use(int start, bool ignoreComputers, bool ignoreObservers)
{
	return NetShare::RowsInUse(UI::FindDialog(0xC2), start, ignoreComputers, ignoreObservers); // 0x775940; 0x5EC880
}

int WOL::FindPageField = 0; // 0xB77E8C

namespace {

// A user record on the find page's stack (0x6C bytes there): its bytes as
// the executable leaves them, unset, unless Zero clears them (rep stos of
// the 0x1B words).
struct StackUser
{
	alignas(WOL::TUser) unsigned char Bytes[sizeof(WOL::TUser)];

	void Zero()
	{
		std::memset(Bytes, 0, sizeof Bytes);
	}

	WOL::TUser * Get()
	{
		return std::launder(reinterpret_cast<WOL::TUser *>(Bytes));
	}

	char * Name()
	{
		return reinterpret_cast<char *>(Bytes) + offsetof(WOL::TUser, name); // +0x24
	}
};

// strcpy (inline) of `source` into the record's name (+0x24), through the
// record's bytes; unbounded as in the executable (see FIX
// WOLFindPageNameBound).
void Copy_Name(StackUser & record, char const * source)
{
	std::size_t length = std::strlen(source);
	if constexpr (Fixes::Enabled) {
		std::size_t const most = sizeof(WOL::TUser::name) - 1; // (see FIX WOLFindPageNameBound)
		length = length < most ? length : most;
	}
	char * const name = record.Name();
	std::memcpy(name, source, length);
	name[length] = 0;
}

// The name box's (`box`) text asked for (0x4B5 with 10 into the stack's
// 0x18 bytes, uninitialized before; its tenth byte then cleared) and looked
// up: a zeroed record of that name given to the chat object's RequestFind
// (inline twice in 0x78D120).
void Find_Box_Name(void * box)
{
	char typed[0x18];
	Platform::Send_Message(box, 0x4B5, 10, reinterpret_cast<std::intptr_t>(typed)); // 0x7E14A4
	StackUser record;
	record.Zero();
	typed[9] = 0;
	Copy_Name(record, typed);
	WOL::Chat->RequestFind(record.Get()); // 0xAC116C, slot +0x60
}

// The find page's line 0x5C8 (the find's answer (?)), when it is there,
// emptied (0x4B2 with u"").
void Clear_Find_Line(void * dialog)
{
	if (void * const line = Platform::Get_Dialog_Item(dialog, 0x5C8)) { // 0x7E14A8
		Platform::Send_Message(line, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
	}
}

} // namespace

// The executable's out-of-line copy of the latency icons' row (no
// caller; Tooltip_Text subtracts in line): 0x754 to 0x75B are the rows 0
// to 7, any other control -1.
// gamemd 0x78F6B0 WOL::Latency_Icon_Row(int) (?)
int WOL::Latency_Icon_Row(int id)
{
	switch (id) {
	case 0x754: return 0;
	case 0x755: return 1;
	case 0x756: return 2;
	case 0x757: return 3;
	case 0x758: return 4;
	case 0x759: return 5;
	case 0x75A: return 6;
	default:
		return id == 0x75B ? 7 : -1; // neg, sbb, and -8, add 7
	}
}

// The find page dialog's procedure, read from the disassembly (wave 25a;
// in the ledger since wave 25b).
// gamemd 0x78D120 WOL::Find_Page_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Find_Page_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	// FIX WOLFindPageNameBound: the executable copies the name box's whole
	// text (strcpy) into a record's 10-byte name when the message box is
	// used after the name box, past the name (and the record) for a longer
	// text; this cuts it to 9 characters (in Copy_Name).
	// FIX WOLFindPageRecordUnset: the executable pages a name or the squad,
	// or finds a name typed, with a stack record whose words other than the
	// name are left unset (garbage C++ cannot reproduce); this zeroes those
	// records first.
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND (any notification)
		switch (wParam & 0xFFFF) {
		case 2: // IDCANCEL
			UI::CloseDialog(dialog, 2); // 0x7757E0
			return 0;

		case 0x5C1: { // the name box: the page button enabled while both boxes hold text
			Wstring name; // 0x7B4620
			OwnerDraw::Get_Window_Text(reinterpret_cast<void *>(lParam), &name); // 0x623E40
			WideWstring text; // 0x7B66C0
			OwnerDraw::Get_Window_Wide_Text(Platform::Get_Dialog_Item(dialog, 0x540), &text); // 0x7E14A8; 0x623EA0
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2),
				name.Length() > 0 && text.Length() > 0 ? 1 : 0); // 0x7B54B0, 0x7B71B0; 0x7E14A0
			FindPageField = 0x5C1; // 0xB77E8C
			Clear_Find_Line(dialog);
			return 0;
		}

		case 0x540: { // the message box: the same; leaving the name box finds the name
			WideWstring text = NetShare::Fit_Chat_Text(reinterpret_cast<void *>(lParam)); // 0x5EDD00
			Wstring name;
			OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x5C1), &name);
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2),
				text.Length() > 0 && name.Length() > 0 ? 1 : 0);
			if (FindPageField == 0x5C1) {
				if (Chat != nullptr) { // 0xAC116C
					StackUser record;
					record.Zero(); // the 0x1B words zeroed
					Copy_Name(record, name.PeekBuffer()); // 0x7B5400; unbounded (see FIX WOLFindPageNameBound)
					Chat->RequestFind(record.Get()); // slot +0x60
				}
				Clear_Find_Line(dialog);
			}
			FindPageField = 0x540;
			return 0;
		}

		case 0x5C2: { // the page button: the message box's line paged to the name
			if (FindPageField == 0x5C1) {
				if (Chat != nullptr) {
					if (void * const box = Platform::Get_Dialog_Item(dialog, 0x5C1)) {
						Find_Box_Name(box);
					}
				}
				Clear_Find_Line(dialog);
			}
			FindPageField = 0x5C2;
			void * const edit = Platform::Get_Dialog_Item(dialog, 0x540);
			WideWstring text = NetShare::Fit_Chat_Text(edit);
			Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x7E14A4; 0x887734
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), 0);
			Platform::Set_Focus(edit); // 0x7E13CC
			if (Chat == nullptr) {
				return 0;
			}
			Wstring name;
			OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x5C1), &name);
			name.Resize(9); // 0x7B5D70
			StackUser record; // only the name set (see FIX WOLFindPageRecordUnset)
			if constexpr (Fixes::Enabled) {
				record.Zero();
			}
			Copy_Name(record, name.PeekBuffer());
			char const * const typed = record.Name();
			if (text.Length() > 0 && std::strlen(typed) != 0) {
				// An observer (the session's MultiplayerObserver) pages no
				// player of the game (a node of that name, case ignored).
				bool player = false;
				if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
					for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each round
						if (Game_stricmp(WideToCharRing(NodeNameType::Array.Items[i]->Name), typed) == 0) { // 0xA8DA78; 0x7350C0; 0x7C8D20
							player = true;
							break;
						}
					}
				}
				if (player) {
					NetShare::Print_To_Chat_Output_5B5(-1, Text("TXT_OBSERVER_CANT_PAGE", 0x3746)); // 0x84B90C; 0x5E2790
					return 0;
				}
				Chat->RequestUnicodePage(record.Get(), text.PeekBuffer()); // slot +0xF8; 0x7B7100
				NetShare::Print_To_Chat_Output_5B5(ChatColor, u"[%hs] %s", InitialValues::g_b73e40.PeekBuffer(),
					text.PeekBuffer()); // 0x7EEF44; 0x84B94C; 0xB73E40
				return 0;
			}
			if (std::strlen(typed) == 0) {
				NetShare::Print_To_Chat_Output_5B5(-1, Text("TXT_NAME_ERROR", 0x3752)); // 0x8315B0
			} else {
				NetShare::Print_To_Chat_Output_5B5(-1, Text("TXT_ENTER_MESSAGE", 0x3754)); // 0x84B9E0
			}
			return 0;
		}

		case 0x5C3: { // the find button: the name box's name looked up
			if (Chat == nullptr) {
				return 0;
			}
			char typed[0x40] = {}; // the 0x10 words zeroed
			Platform::Send_Dialog_Item_Message(dialog, 0x5C1, 0x4B5, 0x3C, reinterpret_cast<std::intptr_t>(typed)); // 0x7E1490
			typed[9] = 0;
			StackUser record; // only the name set (see FIX WOLFindPageRecordUnset)
			if constexpr (Fixes::Enabled) {
				record.Zero();
			}
			Copy_Name(record, typed);
			if (std::strlen(record.Name()) != 0) {
				Chat->RequestFind(record.Get()); // slot +0x60
				return 0;
			}
			NetShare::Print_To_Chat_Output_5B5(-1, Text("TXT_NAME_ERROR", 0x3700));
			return 0;
		}

		case 0x607: { // the squad page: the message box's line paged to "0" (the squad)
			if (Chat == nullptr) {
				return 0;
			}
			if (PlayerSquadID == 0) { // 0xB77DE4
				NetShare::Print_To_Chat_Output_5B5(-1, Text("TXT_NOSQUAD", 0x3760)); // 0x84B940
				return 0;
			}
			WideWstring text;
			void * const edit = Platform::Get_Dialog_Item(dialog, 0x540);
			OwnerDraw::Get_Window_Wide_Text(edit, &text);
			Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty));
			Platform::Set_Focus(edit);
			StackUser record; // only the name set (see FIX WOLFindPageRecordUnset)
			if constexpr (Fixes::Enabled) {
				record.Zero();
			}
			Copy_Name(record, "0"); // 0x82BFAC
			if (text.Length() > 0) {
				Chat->RequestUnicodePage(record.Get(), text.PeekBuffer()); // slot +0xF8
				return 0;
			}
			NetShare::Print_To_Chat_Output_5B5(-1, Text("TXT_ENTER_MESSAGE", 0x3773));
			return 0;
		}

		default:
			return 0;
		}
	}

	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		Platform::Send_Dialog_Item_Message(dialog, 0x5C1, 0xC5, 9, 0); // EM_LIMITTEXT; 0x7E1490
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5C1), 0x4D1, 1, 0);
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5C1), 0x4B4, 0, reinterpret_cast<std::intptr_t>("")); // 0x889F64
		// A page answered in the last 300 ticks: the pager's name in the
		// name box, the message box focused, the timer spent (its
		// arithmetic inlined: GetSystemTimeLeft's).
		if (PagedTimer.GetSystemTimeLeft() <= 0) { // 0xB76478; 0x6C8C40 on +0x04
			return 0;
		}
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5C1), 0x4B4, 0,
			reinterpret_cast<std::intptr_t>(LastPagerName)); // 0xB77E30
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540)); // 0x7E13CC
		// Modelling: the executable copies a stack temporary's unset word
		// into the timer's clock word; it is left alone here.
		PagedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		PagedTimer.TimeLeft = 0;                                         // 0xB76480
		return 0;
	}

	case 0x4DA: // the page button clicked (BM_CLICK posted)
		Platform_PostMessage(Platform::Get_Dialog_Item(dialog, 0x5C2), 0xF5, 0, 0); // 0x7E14AC
		return 0;

	case 0x4DB: { // the focus moved on from `lParam` (wParam: backwards); from the name box the name is found
		void * const control = reinterpret_cast<void *>(lParam);
		OwnerDraw::Focus_Next_Tab_Item(control, wParam != 0); // 0x600C70
		if (control != Platform::Get_Dialog_Item(dialog, 0x5C1)) {
			return 0;
		}
		if (Chat != nullptr) {
			Find_Box_Name(control);
		}
		Clear_Find_Line(dialog);
		FindPageField = 0x540;
		return 0;
	}

	default:
		// Quirk kept: WM_ERASEBKGND (0x14) answers 0 here.
		return 0;
	}
}

// The executable's 0x77D820, ChatDialog::Service (marked there): one
// function under two names.
bool WOL::Find_Page_Service()
{
	return ChatDialog::Service();
}

namespace {

// The find page (dialog 0xCF) run modally from a setup dialog (button
// 0x5C2; inline in 0x791B10 and 0x78F7F0).
void Run_Find_Page()
{
	void * const page = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xCF)),
		&WOL::Find_Page_Proc, 0); // 0x622650; 0x78D120
	Unsorted::UserInputLocked = true; // 0xA8ED9C
	bool haveInput = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLFindPageNullInput: the executable calls through the input
		// manager (0x87F770) without a test, before and after the page;
		// this skips both calls when there is none.
		haveInput = InputManagerClass::Instance != nullptr;
	}
	if (haveInput) {
		InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	}
	Platform::Show_Window(page, 1); // 0x7E1498
	bool (*const service)() = NetShare::Lobby_Dialog() != nullptr ? &WOL::Find_Page_Service : &UI::Updated; // 0x5E26C0; 0x77D820, 0x623120
	WOL::Run_Modal_Dialog(page, service, 0, true, true); // 0x7759E0
	if (haveInput) { // (see FIX WOLFindPageNullInput)
		InputManagerClass::Instance->DoSomething();
	}
	Unsorted::UserInputLocked = ScenarioClass::Instance->UserInputLocked; // 0xA8B230, +0x35A2
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
}

// The tooltip text of the control under the mouse given to the tooltip
// control 0x695 (WM_NCHITTEST; inline in 0x791B10 and 0x78F7F0).
void Hit_Test_Tooltip(void * dialog, std::intptr_t lParam)
{
	void * const tooltip = Platform::Get_Dialog_Item(dialog, 0x695); // 0x7E14A8
	if (tooltip == nullptr) {
		return;
	}
	// The coordinates unsigned (LOWORD, HIWORD) taken from the window's
	// corner.
	auto const packed = static_cast<std::uint32_t>(lParam);
	LTRBStruct rect;
	if constexpr (Fixes::Enabled) {
		// FIX WOLSetupTooltipRect: when GetWindowRect fails the executable
		// reads the rectangle's uninitialized stack words (garbage C++
		// cannot reproduce); this reads zeros then.
		rect = LTRBStruct{};
	}
	Platform::Get_Window_Rect(dialog, &rect); // 0x7E13BC
	Point2D const point{static_cast<int>(packed & 0xFFFF) - rect.Left, static_cast<int>(packed >> 16) - rect.Top};
	WideWstring text; // 0x7B66C0
	void * const control = Platform::Child_Window_From_Point(dialog, point, 1); // 0x7E13B8; CWP_SKIPINVISIBLE
	if (control != nullptr) {
		text = OwnerDraw::GetDialogTooltip(dialog, control); // 0x603F60; 0x7B68E0
		if (Traits::compare(text.PeekBuffer(), Empty, 1) == 0) { // wcscmp 0x7CA5D3 with 0x887734
			text = OwnerDraw::GetTooltipString(dialog, control); // 0x604060
		}
	}
	Platform::Send_Message(tooltip, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7B7140; 0x7E14A4
}

// A player row's combo changed (CBN_SELCHANGE): the row (the greatest of
// its four columns' answers, a later column on a tie), that column's
// change handled; the row's choices and this computer's address sent to
// the host privately.
void Row_Combo_Changed(void * dialog, int id)
{
	int const rowA = GDlgSupp::RowOfControlA(id); // 0x4E3830
	int const rowB = GDlgSupp::RowOfControlB(id); // 0x4E4230
	int const rowC = GDlgSupp::RowOfControlC(id); // 0x4E4EC0
	int const rowD = GDlgSupp::RowOfControlD(id); // 0x4E59A0
	int row = rowA > rowB ? rowA : rowB;
	if (row <= rowC) {
		row = rowC;
	}
	if (row <= rowD) {
		row = rowD;
	}
	int const sideId = GDlgSupp::ControlAId(row);  // 0x4E37D0
	int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
	int const startId = GDlgSupp::ControlCId(row); // 0x4E4E60
	int const teamId = GDlgSupp::ControlDId(row);  // 0x4E5940
	if (row == rowA) {
		NetShare::SideComboChanged(dialog, sideId); // 0x5E9B60
	} else if (row == rowB) {
		NetShare::ColorComboChanged(dialog, colorId); // 0x5E9C00
	} else if (row == rowC) {
		NetShare::StartComboChanged(dialog, startId); // 0x5E9CE0
	} else {
		NetShare::TeamComboChanged(dialog, teamId); // 0x5E9DB0
	}
	int const side = GDlgSupp::SelectedSide(dialog, sideId, -1);    // 0x4E4170
	int const color = GDlgSupp::SelectedColor(dialog, colorId, -1); // 0x4E4E20
	int const start = GDlgSupp::SelectedStart(dialog, startId, -1); // 0x4E5900
	int const team = GDlgSupp::SelectedTeam(dialog, teamId, -1);    // 0x4E6030
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	unsigned char network[4] = {};
	unsigned char node[6] = {};
	unsigned short port = 0;
	session.unknown_2988.Get(network, node, &port); // 0xA8DBC0; 0x53ED60
	unsigned const local = static_cast<unsigned>(node[0]) | static_cast<unsigned>(node[1]) << 8
		| static_cast<unsigned>(node[2]) << 16 | static_cast<unsigned>(node[3]) << 24;
	char options[0x80] = {}; // sprintf 0x7C8EF4 into 128 bytes (the stack's 0x64 .. 0xE4)
	std::snprintf(options, sizeof options, "R%d,%d,%d,%d,%X,%x,%x", side, color, start, team, local,
		FirewallHelperClass::Instance.Behavior & 0xFFFFu, static_cast<unsigned>(session.unknown_2FF0)); // 0x84BBE0; 0xABFEC8, 0xA8E228
	Debug::Log("Sending private game options (%s)\n", options); // 0x84ADA0
	Wstring host;
	host.FromWide(WideWstring(Game::NetworkText)); // 0xA8D610; 0x7B66D0, 0x7B7F90
	NetShare::Send_Private_Game_Options(host.PeekBuffer(), options); // 0x7B5400; 0x5E3850
}

// The player row combos of the setup dialogs (CBN_SELCHANGE handled): the
// name rows 0x510, 0x513, 0x514, 0x51E..0x528, 0x6A1..0x6A8, 0x6AA, 0x6AB
// and 0x76D..0x774.
bool Is_Row_Combo(int id)
{
	return id == 0x510 || id == 0x513 || id == 0x514 || (id >= 0x51E && id <= 0x528) || (id >= 0x6A1 && id <= 0x6A8)
		|| id == 0x6AA || id == 0x6AB || (id >= 0x76D && id <= 0x774);
}

// The tooltip text asked for with message 0x4E9 (inline in 0x791B10 and
// 0x78F7F0, the string table's `line` differing: 0x43D4 and 0x3E6B): for
// a combo item (Value not -1) a row's player, a side's or a colour's name;
// for the control itself a row's player's ladder text (when his tooltip is
// the guest's or host's combo text) and the latency icons' texts
// (0x754..0x75B, rows 0..7). True.
void Tooltip_Text(void * dialog, OwnerDraw::TooltipTextRequest * request, int line)
{
	request->Text = static_cast<WideChar const *>(nullptr); // 0x7B6880: emptied
	if (request->Control == nullptr) {
		return;
	}
	int const id = Platform::Get_Dialog_Control_Id(request->Control); // 0x7E13B4
	if (request->Value != -1) {
		if (NetShare::ControlRow(id) != -1) { // 0x5E9950: a name combo, the item's text
			std::intptr_t const data = NetShare::ComboItemData(dialog, id, request->Value); // 0x5E9B20
			request->Text = NetShare::RowText(reinterpret_cast<NodeNameType const *>(data)); // 0x5E99C0
			return;
		}
		if (GDlgSupp::RowOfControlA(id) != -1) { // 0x4E3830: a side combo
			int const side = GDlgSupp::SelectedSide(dialog, id, request->Value); // 0x4E4170
			if (side != -1) {
				request->Text = GDlgSupp::SideName(side); // 0x4E38A0
			}
			return;
		}
		if (GDlgSupp::RowOfControlB(id) != -1) { // 0x4E4230: a colour combo
			int const color = GDlgSupp::SelectedColor(dialog, id, request->Value); // 0x4E4E20
			request->Text = GDlgSupp::ColorName(color); // 0x4E42A0
		}
		return;
	}
	if (NetShare::ControlRow(id) != -1) {
		auto const * const node = reinterpret_cast<NodeNameType const *>(NetShare::ComboItemData(dialog, id, -1));
		if (node != nullptr) {
			WideWstring tip = OwnerDraw::GetTooltipString(dialog, request->Control); // 0x604060
			bool const player = Traits::compare(tip.PeekBuffer(),
									StringTable::LoadString("STT:GuestComboPlayer", nullptr,
										"D:\\ra2mdpost\\wonline.cpp", line),
									Traits::length(tip.PeekBuffer()) + 1)
					== 0 // 0x8338D4; wcscmp 0x7CA5D3
				|| Traits::compare(tip.PeekBuffer(),
					   StringTable::LoadString("STT:HostComboPlayer", nullptr, "D:\\ra2mdpost\\wonline.cpp", line),
					   Traits::length(tip.PeekBuffer()) + 1)
					== 0; // 0x833768
			if (player && NetShare::IsPlayerNode(node)) { // 0x5E93F0
				tip = WOL::Player_Tooltip(node->Name); // 0x78F200 (the node's name at +0)
			}
			request->Text = tip.PeekBuffer(); // 0x7B6880
		}
	}
	if (id >= 0x754 && id <= 0x75B) { // the latency icons
		WideWstring tip; // 0x7B66C0
		int const control = NetShare::RowControlId(id - 0x754); // 0x5E98F0
		if (control != -1) {
			auto const * const node = reinterpret_cast<NodeNameType const *>(NetShare::ComboItemData(dialog, control, -1));
			if (node != nullptr && NetShare::IsPlayerNode(node)) {
				tip = WOL::Latency_Tooltip(node->Name); // 0x78F5C0
				request->Text = tip; // 0x7B68E0
			}
		}
	}
}

// wcscpy (0x7CA489), unbounded as in the executable (see FIX
// WOLChatLineCopyBound); `capacity` characters is the target's size.
void Copy_Wide(WideChar * target, std::size_t capacity, WideChar const * source)
{
	if constexpr (!Fixes::Enabled) {
		Traits::copy(target, source, Traits::length(source) + 1); // 0x7CA489
		return;
	}
	std::size_t i = 0; // (see FIX WOLChatLineCopyBound)
	for (; i + 1 < capacity && source[i] != 0; ++i) {
		target[i] = source[i];
	}
	target[i] = 0;
}

// The chat box's line entered (notification 0x501; inline in 0x791B10 with
// the string table lines of the guest's dialog): the box emptied; nothing
// for an empty line; the page command (Page_Command 1: the page shown as
// "[nick > name] message", or why not), the reply command (any answer: the
// reply shown to the last pager), the online command (nothing more); else
// the line sent (Send_Chat_Message: to the selected users in the private
// colour, else to the channel) and shown as "[nick] line".
struct ChatLines
{
	int Page;       // TXT_PAGE_COMMAND
	int TooLong;    // TXT_NAME_TOO_LONG
	int NoName;     // TXT_NO_NAME_SPECIFIED
	int BlankPage;  // TXT_CANT_SEND_BLANK_PAGE (the page)
	int Reply;      // TXT_REPLY_COMMAND (the short one on the next line)
	int BlankReply; // TXT_CANT_SEND_BLANK_PAGE (the reply)
};

void Chat_Line_Entered(void * edit, unsigned code, ChatLines const & lines)
{
	WideWstring text = NetShare::Fit_Chat_Text(edit); // 0x5EDD00
	// FIX WOLChatLineCopyBound: the executable's wcscpy (0x7CA489) copies
	// the page and reply commands (string table texts) into 64 characters
	// and the narrowed last pager's name (LastPagerName, 64 bytes) into
	// 18 unbounded, past those stack buffers for longer texts; this cuts
	// each copy to its buffer (in Copy_Wide).
	if (code != 0x501) {
		return;
	}
	Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
	if (text.Length() == 0) { // 0x7B71B0
		return;
	}
	char const * const nick = InitialValues::g_b73e40.PeekBuffer(); // 0xB73E40, its buffer
	int const page = WOL::Page_Command(text.PeekBuffer()); // 0x78A6B0
	if (page != 0) {
		if (page != 1) {
			return;
		}
		// The command, spaces, the name (stopping after 11 characters),
		// spaces, the message; on a copy (operator new 0x7C8E17, wcsncpy).
		std::size_t const count = text.Length() + 1;
		WideChar * const copy = new WideChar[count];
		WideChar command[64];
		Copy_Wide(command, 64, Text("TXT_PAGE_COMMAND", lines.Page)); // 0x82A13C
		Traits::copy(copy, text.PeekBuffer(), count);
		WideChar const * p = copy + Traits::length(command);
		while (*p != 0 && At_Space(p)) {
			++p;
		}
		WideChar name[18];
		int n = 0;
		while (*p != 0 && !At_Space(p) && n <= 10) {
			name[n++] = *p++;
		}
		name[n] = 0;
		while (*p != 0 && At_Space(p)) {
			++p;
		}
		if (n > 10) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_NAME_TOO_LONG", lines.TooLong)); // 0x84B9CC; 0x5E2700
		} else if (n == 0) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_NO_NAME_SPECIFIED", lines.NoName)); // 0x82A124
		} else if (Traits::length(p) == 0) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_CANT_SEND_BLANK_PAGE", lines.BlankPage)); // 0x82A108
		} else {
			NetShare::Print_To_Chat_Output(PrivateColor, u"[%hs > %s] %s", nick, name, p); // 0x84B9B0
		}
		delete[] copy; // 0x7C8B3D
		return;
	}
	if (WOL::Reply_Command(text.PeekBuffer()) != 0) { // 0x78A8F0; quirk kept: 2 too
		std::size_t const count = text.Length() + 1;
		WideChar * const copy = new WideChar[count];
		WideChar longCommand[64];
		Copy_Wide(longCommand, 64, Text("TXT_REPLY_COMMAND", lines.Reply)); // 0x82A0D4
		WideChar shortCommand[64];
		Copy_Wide(shortCommand, 64, Text("TXT_REPLY_COMMAND_SHORT", lines.Reply + 1)); // 0x82A0BC
		Traits::copy(copy, text.PeekBuffer(), count);
		std::size_t const longLength = Traits::length(longCommand);
		// wcsncmp (0x7CB4CC) of the long command's length.
		bool const isLong = Traits::compare(copy, longCommand, longLength) == 0;
		WideChar const * p = copy + (isLong ? longLength : Traits::length(shortCommand));
		while (*p != 0 && At_Space(p)) {
			++p;
		}
		WideChar name[18];
		// wcscpy of the narrowed LastPagerName (64 bytes) into 18
		// characters (see FIX WOLChatLineCopyBound).
		Copy_Wide(name, 18, CharToWideRing(WOL::LastPagerName)); // 0xB77E30; 0x735120
		if (Traits::length(name) != 0 && Traits::length(p) != 0) {
			NetShare::Print_To_Chat_Output(PrivateColor, u"[%hs > %s] %s", nick, name, p);
		} else if (Traits::length(name) != 0) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_CANT_SEND_BLANK_PAGE", lines.BlankReply));
		}
		delete[] copy;
		return;
	}
	if (WOL::Online_Command(text.PeekBuffer()) != 0) { // 0x78A470
		return;
	}
	int color = ChatColor;
	if (WOL::Send_Chat_Message(text)) { // 0x77E1D0
		color = PrivateColor;
	}
	NetShare::Print_To_Chat_Output(color, u"[%hs] %s", nick, text.PeekBuffer()); // 0x84B94C
}

// The action button (0x3ED; inline in 0x791B10): the chat box's line sent
// as an action.
void Action_Pressed(void * dialog, int notInChannel, int enterMessage)
{
	void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
	WideWstring text = NetShare::Fit_Chat_Text(edit); // 0x5EDD00
	Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
	Platform::Set_Focus(edit);                       // 0x7E13CC
	Platform::Invalidate_Rect(edit, nullptr, 0);     // 0x7E149C
	if (WOL::Channel.name[0] == 0) { // 0xB76B44
		NetShare::Print_To_Chat_Output(-1, Text("TXT_NOT_IN_CHAN", notInChannel)); // 0x84B9F4
		return;
	}
	if (text.Length() == 0) {
		NetShare::Print_To_Chat_Output(-1, Text("TXT_ENTER_MESSAGE", enterMessage)); // 0x84B9E0
		return;
	}
	int color = ActionColor;
	if (WOL::Send_Chat_Action(text)) { // 0x77E300
		color = PrivateActionColor;
	}
	NetShare::Print_To_Chat_Output(color, u"%hs %s", InitialValues::g_b73e40.PeekBuffer(), text.PeekBuffer()); // 0x84B224
}

} // namespace

// The guest's game setup dialog's procedure, read from the disassembly
// (wave 23b; in the ledger since wave 25b).
// gamemd 0x791B10 WOL::Guest_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?)
// gamemd 0x7920B5 WOL::Guest_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?) (no function starts there: part of 0x791B10)
// gamemd 0x792060 WOL::Guest_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?) (no function starts there: part of 0x791B10)
std::intptr_t OPENYR_CALLBACK WOL::Guest_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
	SessionClass & session = SessionClass::Instance;               // 0xA8B238
	switch (message) {
	case 0x2: // WM_DESTROY: the progress window and the map's preview gone
		if (progress.HasWindow()) { // 0x643E60
			progress.ClearWindow();  // 0x643E70
		}
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		if (ModemLobby::Preview != nullptr) {
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		if (progress.HasWindow()) {
			progress.Draw(-1, -1); // 0x643AE0
		}
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x84: // WM_NCHITTEST
		Hit_Test_Tooltip(dialog, lParam);
		return 0;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		switch (id) {
		case 2: // IDCANCEL: the channel left unless the game is starting
			if (GamePhase != 0) { // 0xB77E28
				return 0;
			}
			if (Chat->RequestChannelLeave() < 0) { // 0xAC116C, slot +0x24
				UI::CloseDialog(dialog, 2);              // 0x7757E0
				OwnerDraw::UnloadCoopGameSetupArt();     // 0x72CF90
			}
			return 0;

		case 0x3ED: // the action button
			Action_Pressed(dialog, 0x451C, 0x4524);
			return 0;

		case 0x540: // the chat box
			Chat_Line_Entered(reinterpret_cast<void *>(lParam), code,
				ChatLines{0x44A9, 0x44C7, 0x44C9, 0x44CF, 0x44E1, 0x44FF});
			return 0;

		case 0x59F: { // the accept button
			bool haveNode = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLAcceptNoNodes: the executable marks the first node
				// without looking at the count, writing through the empty
				// vector's first word (garbage C++ cannot reproduce); this
				// marks none then.
				haveNode = NodeNameType::Array.Count != 0; // 0xA8DA84
			}
			if (haveNode) {
				NodeNameType::Array.Items[0]->unknown_int_77 = 1; // 0xA8DA78; +0x77
			}
			char options[0x80];
			std::snprintf(options, sizeof options, "A1"); // 0x831688; sprintf 0x7C8EF4
			NetShare::Send_Public_Game_Options(options); // 0x5E3720
			NetShare::EnableOwnRow(dialog, false);       // 0x5EDDE0
			void * const button = Platform::Get_Dialog_Item(dialog, 0x59F);
			Platform::Enable_Window(button, 0);            // 0x7E14A0
			Platform::Invalidate_Rect(button, nullptr, 0); // 0x7E149C
			Platform::Send_Message(button, 0x4DC, 0, 0);
			Refresh_Lobby_Lists(0, false); // 0x783C80
			Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540)); // 0x7E13CC
			return 0;
		}

		case 0x5C2: // the find page
			Run_Find_Page();
			return 0;

		default:
			if (Is_Row_Combo(id) && code == 1) { // CBN_SELCHANGE
				Row_Combo_Changed(dialog, id);
			}
			return 0;
		}
	}

	case 0x497: { // the dialog's start message (WM_USER + 0x97)
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540));
		Platform::Send_Dialog_Item_Message(dialog, 0x3ED, 0x49C, 0,
			reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface("wodact.pcx", nullptr))); // 0x83614C; 0xAC4848, 0x6BA140
		Platform::Send_Dialog_Item_Message(dialog, 0x3ED, 0x4AA, 0,
			reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface("wouact.pcx", nullptr))); // 0x836158
		MPGameModeClass * const mode = MPGameModeClass::FirstMode(); // 0x5D5E10
		session.Config.MPModeIndex = mode->MPModeIndex; // 0xA8B250; +0x28
		NetShare::Show_Mode_Name(dialog, mode);          // 0x5E2EF0
		int const index = mode->FirstValidMapIndex();    // slot 17 (+0x44)
		session.Config.ScenarioIndex = index;            // 0xA8B254
		NetShare::Choose_Scenario(index);                // 0x5E7BF0
		GDlgSupp::FillSideCombos(dialog);  // 0x4E3B90
		GDlgSupp::InitColorChoices();      // 0x4E43C0
		GDlgSupp::FillColorCombos(dialog); // 0x4E4820
		GDlgSupp::InitStartChoices();      // 0x4E4F50
		GDlgSupp::InitTeamChoices();       // 0x4E5AC0
		GDlgSupp::FillTeamCombos(dialog);  // 0x4E5D60
		NetShare::ResetRowTeams(-1);       // 0x5EE510
		NetShare::Choose_Scenario(-1);
		NetShare::HaveScenario = false;    // 0xAC11C2
		session.ScenarioMaxPlayers = 8;    // 0xA8BB0C
		NetShare::Show_Map_Description(dialog); // 0x5E2F60
		NetShare::Fetch_Preview(dialog);        // 0x5E74E0
		// The start choices: a cooperative mode's human start spots when
		// the map has as many players (MapPlayerCount asked again when not).
		int open;
		MPGameModeClass * const current = session.MPGameMode; // 0xA8B23C
		if (current != nullptr && current->vt_entry_04()) {   // slot 1
			int const spots = ScenarioClass::Instance->NumCoopHumanStartSpots; // 0xA8B230, +0x11E4
			open = spots > NetShare::MapPlayerCount(index) ? NetShare::MapPlayerCount(index) : spots; // 0x5E6520
		} else {
			open = NetShare::MapPlayerCount(index);
		}
		GDlgSupp::ResetStartChoices(open); // 0x4E4FC0
		GDlgSupp::FillStartCombos(dialog); // 0x4E5310
		GDlgSupp::FillTeamCombos(dialog);
		NetShare::ResetRowTeams(-1);
		NetShare::Show_Game_Options(dialog, true); // 0x5E3010
		Refresh_Lobby_Lists(0, false);             // 0x783C80
		return 0;
	}

	case 0x4E9: // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		Tooltip_Text(dialog, reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam), 0x43D4);
		return 1;

	case 0x4ED: // the dialog hidden (the closing transition)
		Platform::Show_Window(dialog, 0);           // 0x7E1498
		OwnerDraw::SetNeedsControlImage(dialog, 1); // 0x60F760
		return 0;

	default:
		// Quirk kept: WM_ERASEBKGND (0x14) answers 0 here.
		return 0;
	}
}

namespace {

// The other seats' acceptance withdrawn (GameSeats 1 .. 7, their Accepted
// words cleared; inline in 0x78F7F0).
void Clear_Accepted()
{
	for (int seat = 1; seat < 8; ++seat) {
		WOL::GameSeats[seat].Accepted = 0; // 0xB76EF4 .. below 0xB77300
	}
}

// An option changed by the host (inline in 0x78F7F0): the other seats'
// acceptance withdrawn, their marks cleared and the lobby's lists
// refreshed.
void Withdraw_Acceptance()
{
	Clear_Accepted();
	NetShare::ResetOtherMarks();        // 0x5E9850
	WOL::Refresh_Lobby_Lists(0, false); // 0x783C80
}

// The options a tournament or clan game fixes (GameMode 4 with
// GameTournament or GameFlags 0x100; inline twice in 0x78F7F0): the
// computer players' slider (0x552), 0x553 and the alliances box (0x597)
// disabled, no computer players and no alliances; the short game (0x54E)
// and bases (0x54B) boxes checked and disabled, both options on. The
// executable also keeps an out-of-line copy (a __fastcall, the dialog in
// ECX) that no one calls.
// gamemd 0x78F720 WOL::Fix_Tournament_Options(HWND) (?)
void Fix_Tournament_Options(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4 || (WOL::GameTournament == 0 && (WOL::GameFlags & 0x100) == 0)) { // 0xB76B24, 0xB76B30
		return;
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x552), 0); // 0x7E14A8; 0x7E14A0
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x553), 0);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x597), 0);
	session.Config.AIPlayers = 0;         // 0xA8B274
	session.Config.AlliesAllowed = false; // 0xA8B31C
	void * const shortGame = Platform::Get_Dialog_Item(dialog, 0x54E);
	Platform::Send_Message(shortGame, 0xF1, 1, 0); // BM_SETCHECK; 0x7E14A4
	Platform::Enable_Window(shortGame, 0);
	void * const bases = Platform::Get_Dialog_Item(dialog, 0x54B);
	Platform::Send_Message(bases, 0xF1, 1, 0);
	Platform::Enable_Window(bases, 0);
	session.Config.ShortGame = true; // 0xA8B262
	session.Config.Bases = true;     // 0xA8B258
}

// A game option's check box clicked while no game is starting (WM_COMMAND,
// before the commands; inline in 0x78F7F0): its option cleared, then set
// when the box answers BM_GETCHECK with 1. Bases off clears the short game
// (its box unchecked); the short game on sets bases (its box checked).
// Every box but the superweapons (0x69A) and building off allies (0x69D)
// withdraws the other seats' acceptance.
void Option_Box_Clicked(void * dialog, int id)
{
	GameOptionsType & config = SessionClass::Instance.Config; // 0xA8B250
	auto const read = [dialog, id](bool & option) {
		option = false;
		if (Platform::Send_Dialog_Item_Message(dialog, id, 0xF0, 0, 0) == 1) { // BM_GETCHECK; 0x7E1490
			option = true;
		}
	};
	switch (id) {
	case 0x54B: // bases
		config.Bases = false;
		if (Platform::Send_Dialog_Item_Message(dialog, 0x54B, 0xF0, 0, 0) == 1) {
			config.Bases = true;
		} else if (!config.Bases) { // quirk kept: read again, always clear
			config.ShortGame = false;
			Platform::Send_Dialog_Item_Message(dialog, 0x54E, 0xF1, 0, 0); // BM_SETCHECK
		}
		break;
	case 0x3E8: // the construction yard redeploys
		read(config.MCVRedeploy); // 0xA8B320
		break;
	case 0x54D:
		read(config.Crates); // 0xA8B261
		break;
	case 0x54E: // the short game
		read(config.ShortGame);
		if (config.ShortGame && !config.Bases) {
			config.Bases = true;
			Platform::Send_Dialog_Item_Message(dialog, 0x54B, 0xF1, 1, 0);
		}
		break;
	case 0x551:
		read(config.MultiEngineer); // 0xA8B26C
		break;
	case 0x596:
		read(config.HarvesterTruce); // 0xA8B31D
		break;
	case 0x597:
		read(config.AlliesAllowed); // 0xA8B31C
		break;
	case 0x599:
		read(config.FogOfWar); // 0xA8B31F
		break;
	case 0x624:
		read(config.BridgeDestruction); // 0xA8B260
		break;
	case 0x69A:
		read(config.SWAllowed); // 0xA8B263
		return;
	case 0x69D:
		read(config.BuildOffAlly); // 0xA8B264
		return;
	default:
		return;
	}
	Withdraw_Acceptance();
}

// The sliders' positions (0x400) read into the units' count (0x54F),
// the money (0x402) and the game speed (6 less 0x529's); with `whenThere`
// only those whose control GetDlgItem finds.
void Read_Sliders(void * dialog, bool whenThere)
{
	GameOptionsType & config = SessionClass::Instance.Config;
	if (!whenThere || Platform::Get_Dialog_Item(dialog, 0x54F) != nullptr) {
		config.UnitCount = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x54F, 0x400, 0, 0)); // 0xA8B270
	}
	if (!whenThere || Platform::Get_Dialog_Item(dialog, 0x402) != nullptr) {
		config.Money = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x402, 0x400, 0, 0)); // 0xA8B25C
	}
	if (!whenThere || Platform::Get_Dialog_Item(dialog, 0x529) != nullptr) {
		config.GameSpeed = 6 - static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x529, 0x400, 0, 0)); // 0xA8B268
	}
}

// The start choices a map leaves open: a cooperative mode's (slot 1) human
// start spots when the map has as many players, else the map's players
// (MapPlayerCount asked once).
int Open_Starts()
{
	SessionClass & session = SessionClass::Instance;
	int const players = NetShare::MapPlayerCount(session.Config.ScenarioIndex); // 0x5E6520
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
	if (mode != nullptr && mode->vt_entry_04()) { // slot 1
		int const spots = ScenarioClass::Instance->NumCoopHumanStartSpots; // 0xA8B230, +0x11E4
		if (spots <= players) {
			return spots;
		}
	}
	return players;
}

// The users' pings asked for (inline twice in 0x78F7F0; the users' count
// read once, a copy of each user in a zeroed record, one handle word for
// all).
void Ping_Users_Here()
{
	WOL::TUser copy{}; // the 0x1B words zeroed
	int handle = 0;
	int const count = WOL::Users.Count; // 0xB77900
	for (int i = 0; i < count; ++i) {
		if (i < WOL::Users.Count) {
			copy = WOL::Users.Items[i]; // 0xB77908
		}
		Debug::Log("Requesting ping for %s at %s\n", copy.name, WOL::Address_Text(copy.ipaddr)); // 0x84ACE0; 0x4068E0, 0x7C8986
		bool haveNetUtil = true;
		if constexpr (Fixes::Enabled) {
			haveNetUtil = WOL::NetUtil != nullptr; // (see FIX WOLHostPingNullNetUtil)
		}
		if (haveNetUtil) {
			WOL::NetUtil->RequestPing(WOL::Address_Text(copy.ipaddr), 1000, &handle); // 0xAC1170, slot +0x18
		}
	}
}

// The dialog set up (0x497, after the tournament options in the
// pre-game phase; inline in 0x78F7F0): the action button's pictures, the
// first game mode and its first map, the rows' combos, no computer starts
// or allies, this player's choices and the saved internet options; in a
// mode without observers no observer row and this player no observer, his
// row reset to the mode's country and team; the rows fitted to the map,
// the channel's limit, the marks, names and preview shown, the start
// choices, the version, the ping timer (0x14AF8, 5 s), the options and
// rows shown, the chat box focused; the users' pings asked for.
void Set_Up_Host(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	Platform::Send_Dialog_Item_Message(dialog, 0x3ED, 0x49C, 0,
		reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface("wodact.pcx", nullptr))); // 0x83614C; 0xAC4848, 0x6BA140
	Platform::Send_Dialog_Item_Message(dialog, 0x3ED, 0x4AA, 0,
		reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface("wouact.pcx", nullptr))); // 0x836158
	MPGameModeClass * const first = MPGameModeClass::FirstMode(); // 0x5D5E10
	session.MPGameMode = first;                     // 0xA8B23C
	session.Config.MPModeIndex = first->MPModeIndex; // 0xA8B250; +0x28
	first->vt_entry_20();                            // slot 8
	NetShare::Show_Mode_Name(dialog, first);         // 0x5E2EF0
	int const index = first->FirstValidMapIndex();   // slot 17 (+0x44)
	session.Config.ScenarioIndex = index;            // 0xA8B254
	NetShare::Choose_Scenario(index);                // 0x5E7BF0
	GDlgSupp::FillSideCombos(dialog);  // 0x4E3B90
	GDlgSupp::InitColorChoices();      // 0x4E43C0
	GDlgSupp::FillColorCombos(dialog); // 0x4E4820
	GDlgSupp::InitStartChoices();      // 0x4E4F50
	GDlgSupp::InitTeamChoices();       // 0x4E5AC0
	GDlgSupp::FillTeamCombos(dialog);  // 0x4E5D60
	NetShare::ResetRowTeams(-1);       // 0x5EE510
	for (int slot = 0; slot < 8; ++slot) {
		session.Config.AISlots.Starts[slot] = -2; // 0xA8B2DC
		session.Config.AISlots.Allies[slot] = -2; // 0xA8B2FC
	}
	GDlgSupp::SelectPlayerSide(dialog, session.OwnRow);  // 0x4E3CE0; 0xA8DA8C
	GDlgSupp::SelectPlayerColor(dialog, session.OwnRow); // 0x4E48E0
	GDlgSupp::SelectPlayerStart(dialog, session.OwnRow); // 0x4E53D0
	NetShare::Apply_Session_Options(dialog, &session.WOL); // 0x5ED5A0; 0xA8B4BC
	Fix_Tournament_Options(dialog);
	if (session.MPGameMode != nullptr && !session.MPGameMode->vt_entry_BC()) { // slot 47
		NetShare::ObserverRow = -1;           // 0x8316A4
		Game::ObserverMode = 0;               // 0xAC10C8
		NetShare::ShowObserverChoices(nullptr); // 0x5EE350
		bool haveNode = true;
		if constexpr (Fixes::Enabled) {
			haveNode = NodeNameType::Array.Count != 0; // (see FIX WOLHostObserverNoNodes)
		}
		if (haveNode) {
			NodeNameType::Array.Items[0]->SpectatorFlag = 0; // 0xA8DA78; +0x6B
		}
		int const country = session.MPGameMode->vt_entry_28(); // slot 10
		session.PlayerRowNodes[0]->SetCountry(country);         // 0xA8DA90; 0x696F90
		session.PlayerRowNodes[0]->SetColor(-2);                // 0x696FC0
		session.PlayerRowNodes[0]->SetStartPoint(-2);           // 0x696FF0
		int const team = session.MPGameMode->vt_entry_2C();     // slot 11
		session.PlayerRowNodes[0]->SetTeam(team);               // 0x697020
		GDlgSupp::FillColorCombos(dialog);
	}
	NetShare::EnableRow(dialog, 0, true);                             // 0x5E9E70
	NetShare::Fit_Rows_To_Map(dialog, -1, session.Config.ScenarioIndex); // 0x5EC3A0
	WOL::Update_Channel_Limit();                                      // 0x78F000
	NetShare::ShowAcceptMarks(dialog);                                // 0x5EA2A0
	NetShare::Show_Mode_Name(dialog, session.MPGameMode);
	NetShare::Show_Map_Description(dialog); // 0x5E2F60
	NetShare::Show_Map_Preview(dialog);     // 0x5ED370
	GDlgSupp::ResetStartChoices(Open_Starts()); // 0x4E4FC0
	GDlgSupp::FillStartCombos(dialog);          // 0x4E5310
	GDlgSupp::FillTeamCombos(dialog);
	NetShare::ResetRowTeams(-1);
	session.GameVersion = static_cast<int>(VersionClass::Instance.Version_Number()); // 0xA8B8C4; 0xA8ECE0, 0x74F760
	Platform::Timer_Set(dialog, 0x14AF8, 5000);  // SetTimer 0x7E1494
	NetShare::Show_Game_Options(dialog, true);   // 0x5E3010
	NetShare::RefreshRows(dialog, true);         // 0x5EA3E0
	Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540)); // 0x7E13CC
	if (WOL::GamePhase == 0) { // 0xB77E28
		Ping_Users_Here();
	}
}

// The map button (0x5AA; inline in 0x78F7F0): the map dialog run over the
// game's window (the setup dialog's picture faded out, PreviewReady clear
// meanwhile). Cancelled (2): the map before chosen again, its preview
// fetched and shown, the options sent. Else the map chosen (the one before
// kept when it cannot be): a mode that took observers or computers and no
// longer does settles the observer rows or takes the computers off (none
// left: the slots sent; else the lists refreshed), the rows fitted to the
// new map; then the channel's limit, the description, the other seats'
// acceptance withdrawn when the map's file name or description changed,
// the marks cleared, the preview, the start choices (the selected ones
// kept), the rows refreshed and the options sent.
void Map_Pressed(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const previous = session.Config.ScenarioIndex; // 0xA8B254
	auto const takesComputers = [&session] {
		return session.MPGameMode == nullptr || session.MPGameMode->vt_entry_40(); // 0xA8B23C; slot 16
	};
	auto const takesObservers = [&session] {
		return session.MPGameMode == nullptr || session.MPGameMode->vt_entry_BC(); // slot 47
	};
	bool const hadComputers = takesComputers();
	bool const hadObservers = takesObservers();
	char name[0x84]; // strcpy (inline) of ScenarioFilename, 0x202 bytes (see FIX WOLHostMapNameBound)
	std::size_t length = std::strlen(session.ScenarioFilename); // 0xA8B8E0
	if constexpr (Fixes::Enabled) {
		length = length < sizeof name - 1 ? length : sizeof name - 1; // (see FIX WOLHostMapNameBound)
	}
	std::memcpy(name, session.ScenarioFilename, length);
	name[length] = 0;
	auto const * const description = reinterpret_cast<WideChar const *>(session.Config.MapDescription); // 0xA8B322
	WideChar before[122];
	Traits::copy(before, description, Traits::length(description) + 1); // wcscpy 0x7CA489
	WOL::PreviewReady = false; // 0x8316D4
	OwnerDraw::DrawCampaignMenuTransition(dialog, false); // 0x6071E0
	Draw_Dialog_Frame(nullptr, true);                     // 0x52FEC0
	int const answer = NetShare::Map_Dialog(Game::hWnd); // 0xB73550; 0x5E68A0
	Platform::Show_Window(dialog, 5);           // SW_SHOW; 0x7E1498
	OwnerDraw::SetNeedsControlImage(dialog, 0); // 0x60F760
	Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540));
	if (answer == 2) {
		session.Config.ScenarioIndex = previous;
		NetShare::Choose_Scenario(previous); // 0x5E7BF0
		NetShare::Fetch_Preview(dialog);     // 0x5E74E0
		WOL::PreviewReady = true;
		Platform::Show_Window(dialog, 5);
		OwnerDraw::SetNeedsControlImage(dialog, 0);
		NetShare::Show_Map_Preview(dialog);          // 0x5ED370
		NetShare::Send_Game_Options(true, false);    // 0x5E32D0
		Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
		return;
	}
	if (!NetShare::Choose_Scenario(session.Config.ScenarioIndex)) {
		session.Config.ScenarioIndex = previous;
	} else {
		bool const nowComputers = takesComputers();
		bool const nowObservers = takesObservers();
		if (hadObservers && !nowObservers) {
			NetShare::Settle_Observer_Rows(dialog); // 0x5EC030
		}
		if (hadComputers && !nowComputers) {
			if (NetShare::Remove_AI_Rows(dialog)) { // 0x5EB660
				session.Config.AIPlayers = 0; // 0xA8B274
				WOL::Send_Slot_List();        // 0x77DB90
				WOL::Refresh_Lobby_Lists(0, false); // 0x783C80
				NetShare::Send_Game_Options(true, false);
			} else {
				WOL::Refresh_Lobby_Lists(0, true);
			}
		}
		NetShare::EnableTeamCombos(); // 0x5EE3A0
		NetShare::Fit_Rows_To_Map(dialog, previous, session.Config.ScenarioIndex); // 0x5EC3A0
	}
	WOL::Update_Channel_Limit(); // 0x78F000
	WOL::PreviewReady = true;
	Platform::Show_Window(dialog, 5);
	OwnerDraw::SetNeedsControlImage(dialog, 0);
	NetShare::Show_Map_Description(dialog); // 0x5E2F60
	if (std::strcmp(name, session.ScenarioFilename) != 0 // inline strcmp
		|| Traits::compare(before, description, Traits::length(before) + 1) != 0) { // wcscmp 0x7CA5D3
		Clear_Accepted();
	}
	NetShare::ResetOtherMarks(); // 0x5E9850
	NetShare::Show_Map_Preview(dialog);
	GDlgSupp::ResetStartChoices(Open_Starts()); // 0x4E4FC0
	GDlgSupp::FillStartCombos(dialog);          // 0x4E5310
	NetShare::TakeSelectedStarts(dialog);       // 0x5EE6A0
	GDlgSupp::FillTeamCombos(dialog);           // 0x4E5D60
	NetShare::ResetRowTeams(-1);                // 0x5EE510
	NetShare::RefreshRows(dialog, true);        // 0x5EA3E0
	NetShare::Send_Game_Options(true, false);
	Platform::Invalidate_Rect(dialog, nullptr, 0);
}

// The start button (0x588; inline in 0x78F7F0): the chat box focused;
// nothing once the start is sent. The options collected and saved, the
// rows refreshed; then each refusal printed (-1) and the start left: one
// player apart from the observers (TXT_ONLY_ONE); observers with computer
// players (TXT_NO_AI_OBSERVATION); a player without the map (GUI:HostNoMap
// with his name and the map's description, for each); everyone allied in
// a mode that does not ally them itself (TXT_CANNOT_ALLY); a user who has
// not accepted (the acceptance asked for, GUI:HostGameStartHost); in a
// tournament game (GameMode 4, unknown_0C 3) fewer users than the channel
// takes (TXT_NEED_MORE_PLAYERS) or uneven sides (TXT_NEED_EQUAL_TEAMS);
// too many players and computers for the map (TXT_SCENARIO_TOO_SMALL);
// more than 6 users (TXT_TOO_MANY_PLAYERS); the mode's own refusal (slot
// 5's text, the start button enabled again); in a clan game (GameFlags
// 0x100) a user without a squad, a third squad or two squads of unequal
// count, the observer aside (TXT_CLAN_NOSTART). Else the mode readied, the
// random choices made, the slots and options sent, the users chained (the
// last one first) for the chat object's RequestGameStart, GamePhase 1 and
// GameStartSent set.
void Start_Pressed(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540)); // 0x7E14A8; 0x7E13CC
	if (WOL::GameStartSent) { // 0xB77DEC
		return;
	}
	NetShare::Collect_Session_Options(dialog, &session.WOL); // 0x5ED400; 0xA8B4BC
	session.Write_Settings();                                // 0x6990A0
	NetShare::RefreshRows(dialog, true);                     // 0x5EA3E0
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array; // 0xA8DA74
	int observers = 0;
	int const count = nodes.Count; // 0xA8DA84, read once
	for (int i = 0; i < count; ++i) {
		if (nodes.Items[i]->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
			++observers;
		}
	}
	if (WOL::Users.Count - observers < 2) { // 0xB77900
		NetShare::Print_To_Chat_Output(-1, Text("TXT_ONLY_ONE", 0x406C)); // 0x831470; 0x5E2700
		return;
	}
	if (observers != 0 && session.Config.AIPlayers != 0) { // 0xA8B274
		NetShare::Print_To_Chat_Output(-1, Text("TXT_NO_AI_OBSERVATION", 0x4078)); // 0x84BBC8
		return;
	}
	bool missing = false;
	for (int i = 1; i < nodes.Count; ++i) {
		NodeNameType * const node = nodes.Items[i];
		if (node->unknown_int_7F == 0) { // +0x7F
			NetShare::Print_To_Chat_Output(-1, Text("GUI:HostNoMap", 0x4084), node->Name,
				session.Config.MapDescription); // 0x831460; 0xA8B322
			missing = true;
		}
	}
	if (missing) {
		return;
	}
	NetShare::TeamCombosChanged(dialog); // 0x5E9E00
	// Everyone on one team: the players' rows' team, the computers' allies.
	int team = -1;
	bool apart = false;
	for (int row = 0; row < 8 && !apart; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (!NetShare::IsTakenNode(node)) { // 0x5E9470
			continue;
		}
		if (NetShare::IsPlayerNode(node) && node->SpectatorFlag != 0xFFFFFFFFu) { // 0x5E93F0
			if (row == 0) {
				team = node->Team; // +0x63
			} else {
				apart = node->Team != team;
			}
		} else if (NetShare::IsAINode(node) && node->SpectatorFlag != 0xFFFFFFFFu) { // 0x5E9440
			apart = session.Config.AISlots.Allies[row] != team; // 0xA8B2FC
		}
	}
	if (!apart && team >= 0 && !session.MPGameMode->vt_entry_04()) { // 0xA8B23C; slot 1
		NetShare::Print_To_Chat_Output(-1, Text("TXT_CANNOT_ALLY", 0x40AF)); // 0x831450
		return;
	}
	int const users = WOL::Users.Count; // read once for the next checks
	for (int i = 0; i < users; ++i) {
		if (WOL::GameSeats[i].Accepted == 0) { // 0xB76E60
			NetShare::Ask_For_Accept(); // 0x5E3630
			NetShare::Print_To_Chat_Output(-1, Text("GUI:HostGameStartHost", 0x40BF)); // 0x831438
			return;
		}
	}
	if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B244
		int const most = WOL::Channel.maxUsers; // 0xB76B18
		if (users < most) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_NEED_MORE_PLAYERS", 0x40C9), most); // 0x84BBB0
			return;
		}
		int sideZero = 0;
		int sideOther = 0;
		for (int i = 0; i < users; ++i) {
			if (WOL::GameSeats[i].Side == 0) { // 0xB76E58
				++sideZero;
			} else {
				++sideOther;
			}
		}
		if (sideOther != sideZero) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_NEED_EQUAL_TEAMS", 0x40D8)); // 0x84BB98
			return;
		}
	}
	int const places = NetShare::MapMaxPlayers(session.Config.ScenarioIndex); // 0x5E64C0
	int const computers = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x552, 0x400, 0, 0)); // 0x7E1490
	int const now = WOL::Users.Count;
	if (places < now - observers + computers) {
		NetShare::Print_To_Chat_Output(-1, Text("TXT_SCENARIO_TOO_SMALL", 0x40E3), places); // 0x82C9FC
		return;
	}
	if (now > 6) {
		NetShare::Print_To_Chat_Output(-1, Text("TXT_TOO_MANY_PLAYERS", 0x40EB)); // 0x84BB80
		return;
	}
	MPGameModeClass * const mode = session.MPGameMode;
	WideWstring message; // 0x7B66C0
	if (!mode->vt_entry_14(&message)) { // slot 5
		NetShare::Print_To_Chat_Output(-1, message.PeekBuffer()); // 0x7B7100
		Platform::Enable_Window(Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x588), 1); // 0x775B10
		return;
	}
	if (session.GameMode == 4 && (WOL::GameFlags & 0x100) != 0) { // 0xB76B30
		// The observer's name (the observer row's node, when taken by an
		// observer; 9 characters), whose user is left out.
		char observer[10] = {}; // 0x889F64's byte and the rest zeroed
		int const row = NetShare::ObserverRow; // 0x8316A4
		if (row >= 0) {
			NodeNameType const * const node = session.PlayerRowNodes[row];
			if (NetShare::IsTakenNode(node) && node->SpectatorFlag == 0xFFFFFFFFu) {
				std::strncpy(observer, WideToCharRing(node->Name), 10); // 0x7350C0; 0x7C91D0
				observer[9] = 0;
			}
		}
		unsigned first = 0;
		unsigned second = 0;
		int firstCount = 0;
		int secondCount = 0;
		for (int i = 0; i < WOL::Users.Count; ++i) {
			WOL::TUser const & user = WOL::Users.Items[i]; // 0xB77908
			if (Game_stricmp(observer, user.name) == 0) { // +0x24; 0x7C8D20
				continue;
			}
			unsigned const squad = user.squadID; // +0x14
			if (squad == 0) {
				NetShare::Print_To_Chat_Output(-1, Text("TXT_CLAN_NOSTART", 0x4115)); // 0x84BB6C
				return;
			}
			if (first == 0 || squad == first) {
				first = squad;
				++firstCount;
			} else if (second != 0 && squad != second) {
				NetShare::Print_To_Chat_Output(-1, Text("TXT_CLAN_NOSTART", 0x4124));
				return;
			} else {
				second = squad;
				++secondCount;
			}
		}
		if (firstCount != secondCount) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_CLAN_NOSTART", 0x412A));
			return;
		}
	}
	mode->vt_entry_68();                      // slot 26
	session.Process_Random_Assignments();     // 0x69B8C0
	WOL::Send_Slot_List();                    // 0x77DB90
	NetShare::Send_Game_Options(true, true);  // 0x5E32D0
	mode->vt_entry_64();                      // slot 25
	mode->vt_entry_24();                      // slot 9
	// The users chained in new blocks (0x6C bytes, operator new 0x7C8E17),
	// each before the one made before it.
	WOL::TUser record{}; // the 0x1B words zeroed
	WOL::TUser * head = nullptr;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		record = WOL::Users.Items[i];
		auto * const copy = new WOL::TUser(record);
		copy->next = head; // +0x20
		head = copy;
	}
	WOL::Chat->RequestGameStart(head); // 0xAC116C, slot +0x48
	WOL::GamePhase = 1;                // 0xB77E28
	WOL::GameStartSent = true;         // 0xB77DEC
	while (head != nullptr) {
		WOL::TUser * const next = head->next;
		delete head; // 0x7C8B3D
		head = next;
	}
}

} // namespace

// The host's game setup dialog's procedure, read from the disassembly
// (wave 25a; in the ledger since wave 25b).
// gamemd 0x78F7F0 WOL::Host_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Host_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	// FIX WOLHostMapNameBound: the executable copies the map's file name
	// (ScenarioFilename, 0x202 bytes) into 0x84 bytes of its stack (strcpy)
	// before the map dialog, past that buffer for a longer name; this cuts
	// the copy to the buffer (in Map_Pressed).
	// FIX WOLHostObserverNoNodes: the executable clears the first node's
	// observer word in a mode without observers without looking at the
	// count, writing through the empty vector's first word (garbage C++
	// cannot reproduce); this clears none then (in Set_Up_Host).
	// FIX WOLHostPingNullNetUtil: the executable asks for the users' pings
	// through a null utility object; this asks nothing then (in
	// Ping_Users_Here).
	ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
	SessionClass & session = SessionClass::Instance;               // 0xA8B238
	if (GamePhase == 0) { // 0xB77E28: before the game starts
		switch (message) {
		case 0x111: // WM_COMMAND: a game option's check box first
			Option_Box_Clicked(dialog, static_cast<int>(wParam & 0xFFFF));
			break;
		case 0x114: // WM_HSCROLL: a slider let go (SB_ENDSCROLL) read whole
			if ((wParam & 0xFFFF) == 8) {
				Read_Sliders(dialog, true);
				Withdraw_Acceptance();
			}
			break;
		case 0x497:
			Fix_Tournament_Options(dialog);
			NetShare::Show_Game_Options(dialog, true); // 0x5E3010
			break;
		default:
			break;
		}
	}
	switch (message) {
	case 0x2: // WM_DESTROY: the map's preview and the progress window gone
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
		if (progress.HasWindow()) { // 0x643E60
			progress.ClearWindow();  // 0x643E70
		}
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		// The map's start points: the fetched preview's, else (no map
		// chosen) the random map's.
		if (ModemLobby::Preview != nullptr) {
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		} else if (session.Config.ScenarioIndex == -1 && MapSeedClass::Instance.Preview != nullptr) { // 0xA8B254; 0xABE154
			MapSeedClass::Instance.Preview->DrawStartPoints(dialog);
		}
		if (progress.HasWindow()) {
			progress.Draw(-1, -1); // 0x643AE0
		}
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x84: // WM_NCHITTEST
		Hit_Test_Tooltip(dialog, lParam);
		return 0;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		int const phase = GamePhase; // read again after the check boxes
		switch (id) {
		case 2: // IDCANCEL: the options saved, the dialog closed, the channel left
			if (phase != 0) {
				return 0;
			}
			NetShare::Collect_Session_Options(dialog, &session.WOL); // 0x5ED400; 0xA8B4BC
			session.Write_Settings();                                // 0x6990A0
			if (ModemLobby::Preview != nullptr) {
				delete ModemLobby::Preview;
				ModemLobby::Preview = nullptr;
			}
			UI::CloseDialog(dialog, 2);             // 0x7757E0
			OwnerDraw::UnloadCoopGameSetupArt();    // 0x72CF90
			Platform::Show_Window(dialog, 0);       // 0x7E1498
			OwnerDraw::SetNeedsControlImage(dialog, 1); // 0x60F760
			Chat->RequestChannelLeave();            // 0xAC116C, slot +0x24
			JoinLobbyNow = 1;                       // 0xB77DD8
			return 0;

		case 0x3ED: // the action button
			Action_Pressed(dialog, 0x41FE, 0x4205);
			return 0;

		case 0x540: // the chat box
			Chat_Line_Entered(reinterpret_cast<void *>(lParam), code,
				ChatLines{0x418A, 0x41A8, 0x41AA, 0x41B0, 0x41C2, 0x41E0});
			return 0;

		case 0x588: // the start button
			Start_Pressed(dialog);
			return 0;

		case 0x5AA: // the map button
			if (phase == 0) {
				Map_Pressed(dialog);
			}
			return 0;

		case 0x5C2: // the find page
			Run_Find_Page();
			return 0;

		default:
			break;
		}
		if (code != 1 || phase != 0) { // CBN_SELCHANGE before the game starts
			return 0;
		}
		if (id >= 0x411 && id <= 0x418) { // a row's name combo: its node's row changed (mode 2)
			if (NetShare::IsHandleNetworkName()) { // 0x5E8760
				NetShare::Row_Node_Changed(dialog, id,
					reinterpret_cast<NodeNameType *>(NetShare::ComboItemData(dialog, id, -1)), 2); // 0x5E9B20; 0x5EC9F0
			}
			return 0;
		}
		if (id == 0x510 || id == 0x513 || id == 0x514 || (id >= 0x51E && id <= 0x521) || id == 0x6A1) {
			NetShare::SideComboChanged(dialog, id); // 0x5E9B60
		} else if ((id >= 0x522 && id <= 0x528) || id == 0x6A2) {
			NetShare::ColorComboChanged(dialog, id); // 0x5E9C00
		} else if ((id >= 0x6A3 && id <= 0x6A8) || id == 0x6AA || id == 0x6AB) {
			NetShare::StartComboChanged(dialog, id); // 0x5E9CE0
		} else if (id >= 0x76D && id <= 0x774) {
			NetShare::TeamComboChanged(dialog, id); // 0x5E9DB0
		} else {
			return 0;
		}
		NetShare::Send_Game_Options(true, false); // 0x5E32D0
		NetShare::RefreshRows(dialog, true);      // 0x5EA3E0
		return 0;
	}

	case 0x113: // WM_TIMER: the ping timer (0x14AF8) on this player's own name
		if (wParam == 0x14AF8 && NetShare::IsHandleNetworkName()) {
			Send_User_Pings(); // 0x7A0F40
			if (GamePhase == 0) {
				Ping_Users_Here();
			}
		}
		return 0;

	case 0x114: // WM_HSCROLL
	case 0x115: // WM_VSCROLL: the campaign difficulty slider (0x732), else the three sliders
		if (reinterpret_cast<void *>(lParam) == Platform::Get_Dialog_Item(dialog, 0x732)) {
			if (GamePhase == 0) {
				GameOptionsClass::Instance.CampDifficulty
					= static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x732, 0x400, 0, 0)); // 0xA8EB68
			}
		} else if (GamePhase == 0) {
			Read_Sliders(dialog, false);
		}
		return 0;

	case 0x497: // the dialog's start message (WM_USER + 0x97)
		Set_Up_Host(dialog);
		return 0;

	case 0x49B: // control wParam's wide text read into lParam (0x4B3, at most 0x7F characters)
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, static_cast<int>(wParam)), 0x4B3, 0x7F, lParam);
		return 0;

	case 0x4E9: // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		Tooltip_Text(dialog, reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam), 0x3E6B);
		return 1;

	case 0x4ED: // the dialog hidden (the closing transition)
		Platform::Show_Window(dialog, 0);           // 0x7E1498
		OwnerDraw::SetNeedsControlImage(dialog, 1); // 0x60F760
		return 0;

	default:
		return 0;
	}
}
