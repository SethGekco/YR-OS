// The chat lobby dialog's procedure and the functions only it reaches
// (wol/lobbyproc.h, wol/lobbyscreen.h), wave 25a (WOL pass, fork A). All
// are outside the ledger and read from the disassembly: no markers.

#include "platform/systemcall.h"
#include "wol/lobbyproc.h"

#include "file/rawfileclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "lobby/lobby.h"
#include "map/mapclass.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/specialdialog.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/buddygames.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/dictionaries.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/lobbyscreen.h"
#include "wol/names.h"
#include "wol/setupprocs.h"
#include "wol/sinkjoin.h"
#include "wol/sinkservers.h"
#include "wol/usersort.h"
#include "wol/waitdialog.h"
#include "wol/wolmain.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

int WOL::OptionsAllowPage = 0;      // 0xB76474
int WOL::OptionsAllowFind = 0;      // 0xB766B8
int WOL::OptionsLangFilter = 0;     // 0xB76958
int WOL::OptionsLobbyMusic = 0;     // 0xB76910
int WOL::OptionsShowAll = 0;        // 0xB77798
int WOL::OptionsDisplayAsian = 0;   // 0xB768F8
int WOL::OptionsDisplayLatin = 0;   // 0xB76AC0
int WOL::OptionsDisplayBuddies = 0; // 0xB73680
int WOL::OptionsDisplayClan = 0;    // 0xB77790
void * WOL::OptionsBlock = nullptr; // 0xB77E98
int WOL::JoinButtonGameIndex = -1;  // 0x84A23C
int WOL::GameListIndex = -1;        // 0x84A240
char WOL::SelectedGameName[24] = {}; // 0xB77E78

namespace {

using Traits = std::char_traits<char16_t>;

// The online text of `label` (StringTable::LoadString with the file name
// 0x84A430 and `line`; 0x734E60).
WideChar const * Text(char const * label, int line)
{
	return WOL::Wonline_Text(label, line);
}

// swprintf (0x7CA564) into `capacity` characters (the shim bounds it).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The empty wide string the executable hands out (0x887734).
WideChar const Empty[1] = {0};

// The chat line's sender colours (the words at 0x7EEF30 .. 0x7EEF44).
int const PrivateColor = 0xFF8080;       // 0x7EEF30
int const PrivateActionColor = 0xFF00FF; // 0x7EEF34
int const ActionColor = 0x3050FF;        // 0x7EEF38
int const ChatColor = 0x40FFFF;          // 0x7EEF44

// wcsncmp(p, L" ", 1) == 0 (0x7CB4CC with 0x82083C) for a character that
// is not the end.
bool At_Space(WideChar const * p)
{
	return *p == u' ';
}

// _wcsnicmp (0x7DDE80) of `count` characters: ASCII letters folded.
bool Same_Prefix_No_Case(WideChar const * text, WideChar const * prefix, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		WideChar a = text[i];
		WideChar b = prefix[i];
		if (a >= u'A' && a <= u'Z') {
			a = static_cast<WideChar>(a + 0x20);
		}
		if (b >= u'A' && b <= u'Z') {
			b = static_cast<WideChar>(b + 0x20);
		}
		if (a != b) {
			return false;
		}
		if (a == 0) {
			return true;
		}
	}
	return true;
}

// The length of a record's text field of `size` bytes, its end when the
// server left it unterminated (for the FIX blocks).
std::size_t Field_Length(char const * text, std::size_t size)
{
	std::size_t length = 0;
	while (length < size && text[length] != 0) {
		++length;
	}
	return length;
}

// The dialog's control `id` enabled or disabled (GetDlgItem 0x7E14A8,
// EnableWindow 0x7E14A0).
void Enable(void * dialog, int id, int enable)
{
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, id), enable);
}

// The focus given to the chat box (0x540; GetDlgItem, SetFocus 0x7E13CC).
void Focus_Chat(void * dialog)
{
	Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540));
}

// The seven controls the lobby turns off around a join or a game made
// (0x689, 0x688, 0x7A3, 0x7A6, 0x61F, 0x5C2, 0x686, in that order).
void Enable_Seven(void * dialog, int enable)
{
	static int const Ids[] = {0x689, 0x688, 0x7A3, 0x7A6, 0x61F, 0x5C2, 0x686};
	for (int const id : Ids) {
		Enable(dialog, id, enable);
	}
}

// The lobby given up for a game (inline twice): the dialog's closing
// transition, the frame shown, the dialog hidden and marked for a new
// control image.
void Leave_For_Game(void * dialog)
{
	OwnerDraw::DrawCampaignMenuTransition(dialog, false); // 0x6071E0
	Draw_Dialog_Frame(nullptr, true);                     // 0x52FEC0
	Platform::Show_Window(dialog, 0);                     // 0x7E1498
	OwnerDraw::SetNeedsControlImage(dialog, 1);           // 0x60F760
}

// The lobby ended (inline three times): the dialog marked (0x608440) and
// the exit event set.
void End_Lobby(void * dialog)
{
	OwnerDraw::MarkDialog(dialog);                  // 0x608440
	Platform::Set_Event(WOL::Events[WOL::EventExit]); // 0xB7369C; SetEvent 0x7E1234
}

// A channel list asked for (Request_Channel_List inline: the same steps);
// the error event set when it fails.
void Request_List(int type, bool autoping)
{
	if (!WOL::Request_Channel_List(type, autoping, false)) { // 0x77F320 in line
		Platform::Set_Event(WOL::Events[WOL::EventError]); // 0xB73698
	}
}

// The music box's or the options' lobby music started (inline in 0x78EBC0
// and, as WOL::Apply_Options, in the lobby): a stopped theme, or INTRO
// playing, is stopped and -2 queued.
void Start_Lobby_Music()
{
	ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
	if (theme.IsPlaying()) {                   // 0x720FD0
		int current = theme.LastTheme;         // 0xA83D14
		if (current == -1) {
			current = theme.QueuedTheme;       // 0xA83D18
		}
		if (current != theme.FindIndex("INTRO")) { // 0x721210; 0x8263A8
			return;
		}
	}
	theme.Stop(false); // 0x720EA0
	theme.Queue(-2);   // 0x720B20
}

// The action button (0x3ED): the chat box's line sent as an action.
void Action_Pressed(void * dialog)
{
	void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
	WideWstring text = NetShare::Fit_Chat_Text(edit); // 0x5EDD00
	Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
	Platform::Set_Focus(edit);                   // 0x7E13CC
	Platform::Invalidate_Rect(edit, nullptr, 0); // 0x7E149C
	if (WOL::Channel.name[0] == 0) { // 0xB76B44
		NetShare::Print_To_Chat_Output(-1, Text("TXT_NOT_IN_CHAN", 0x324A)); // 0x84B9F4; 0x5E2700
		return;
	}
	if (text.Length() == 0) { // 0x7B71B0
		NetShare::Print_To_Chat_Output(-1, Text("TXT_ENTER_MESSAGE", 0x3252)); // 0x84B9E0
		return;
	}
	int color = ActionColor;
	if (WOL::Send_Chat_Action(text)) { // 0x77E300
		color = PrivateActionColor;
	}
	NetShare::Print_To_Chat_Output(color, u"%hs %s", InitialValues::g_b73e40.PeekBuffer(), text.PeekBuffer()); // 0x84B224
}

// The lobby list (0x53D) clicked (LBN_SELCHANGE): another quick lobby
// asked for, unless it is the one the player is in or joining.
void Lobby_List_Changed(void * list, unsigned code)
{
	std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
	if (selected == -1) {
		return;
	}
	auto const index = static_cast<int>(Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(selected), 0)); // LB_GETITEMDATA
	if (code != 1 || index == -1 || index < 0 || index >= WOL::LobbyChannels.Count) { // 0xB73E10
		return;
	}
	WOL::TChannel const record = WOL::LobbyChannels.Items[index]; // 0xB73E18, 0x43 words
	if (std::strcmp(record.name, WOL::Channel.name) == 0) { // +0x34; 0xB76B44
		return;
	}
	if (std::strcmp(record.name, WOL::JoiningChannel.name) == 0) { // 0xB73C1C
		return;
	}
	WOL::JoinLobbyNow = 1; // 0xB77DD8
	WOL::LobbyNumber = static_cast<int>(std::atol(record.name + std::strlen("Lob_41_"))); // 0x84A214; atol 0x7C9B72
	Platform::Set_Event(WOL::Events[9]); // 0xB736A8
}

// wcscpy (0x7CA489), unbounded as in the executable (see FIX
// WOLLobbyChatCopyBound); `capacity` characters is the target's size.
void Copy_Wide(WideChar * target, std::size_t capacity, WideChar const * source)
{
	if constexpr (!Fixes::Enabled) {
		Traits::copy(target, source, Traits::length(source) + 1); // 0x7CA489
		return;
	}
	std::size_t i = 0; // (see FIX WOLLobbyChatCopyBound)
	for (; i + 1 < capacity && source[i] != 0; ++i) {
		target[i] = source[i];
	}
	target[i] = 0;
}

// A filter command (TXT_BUDDY_FILTER, TXT_CLAN_FILTER): its text formatted
// (swprintf of the text alone, 0x7CA564) and compared without case
// (_wcsnicmp of its length) with the line's start.
bool Is_Filter(WideChar const * line, char const * label, int textLine)
{
	WideChar filter[0x100]; // the stack's 0xC4 .. 0x2C4
	Format(filter, 0x100, Text(label, textLine));
	return Same_Prefix_No_Case(line, filter, Traits::length(filter));
}

// The chat box's line entered (notification 0x501): the box emptied;
// nothing for an empty line; the page command (Page_Command 1: the page
// echoed "[nick > name] message", or why not), the reply command (the
// reply echoed to the last pager), the buddy and clan filter commands
// (the filter toggled and told), the online command (nothing more); a
// line outside a channel TXT_NOT_IN_CHAN; else the line sent
// (Send_Chat_Message: to the selected users in the private colour, else to
// the channel) and shown as "[nick] line".
void Chat_Line_Entered(void * dialog, unsigned code)
{
	void * const edit = Platform::Get_Dialog_Item(dialog, 0x540); // 0x7E14A8
	WideWstring text = NetShare::Fit_Chat_Text(edit); // 0x5EDD00
	// FIX WOLLobbyChatCopyBound: the executable's wcscpy (0x7CA489) copies
	// the page and reply commands (string table texts) into 64 characters
	// and the narrowed last pager's name (LastPagerName, 64 bytes) into 16
	// unbounded, past those stack buffers for longer texts; this cuts each
	// copy to its buffer (in Copy_Wide).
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
		std::size_t const count = text.Length() + 1;
		WideChar * const copy = static_cast<WideChar *>(::operator new(count * sizeof(WideChar), std::nothrow)); // 0x7C8E17
		WideChar command[64]; // the stack's 0x44
		Copy_Wide(command, 64, Text("TXT_PAGE_COMMAND", 0x31C3)); // 0x82A13C
		if (copy == nullptr) {
			return;
		}
		Traits::copy(copy, text.PeekBuffer(), count); // wcsncpy 0x7CA422 (its answer, the copy, tested)
		// The command, spaces, the name (stopping after 11 characters),
		// spaces, the message.
		WideChar const * p = copy + Traits::length(command);
		while (*p != 0 && At_Space(p)) {
			++p;
		}
		WideChar name[16]; // the stack's 0x24
		int n = 0;
		while (*p != 0 && !At_Space(p) && n <= 10) {
			name[n++] = *p++;
		}
		name[n] = 0;
		while (*p != 0 && At_Space(p)) {
			++p;
		}
		if (n > 10) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_NAME_TOO_LONG", 0x31E1)); // 0x84B9CC
		} else if (n == 0) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_NO_NAME_SPECIFIED", 0x31E3)); // 0x82A124
		} else if (Traits::length(p) == 0) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_CANT_SEND_BLANK_PAGE", 0x31E9)); // 0x82A108
		} else {
			NetShare::Print_To_Chat_Output(PrivateColor, u"[%hs > %s] %s", nick, name, p); // 0x84B9B0
		}
		::operator delete(copy); // 0x7C8B3D
		return;
	}
	if (WOL::Reply_Command(text.PeekBuffer()) != 0) { // 0x78A8F0
		std::size_t const count = text.Length() + 1;
		WideChar * const copy = static_cast<WideChar *>(::operator new(count * sizeof(WideChar), std::nothrow)); // 0x7C8E17
		WideChar longCommand[64]; // the stack's 0x44
		Copy_Wide(longCommand, 64, Text("TXT_REPLY_COMMAND", 0x31FB)); // 0x82A0D4
		WideChar shortCommand[64]; // the stack's 0x2C4
		Copy_Wide(shortCommand, 64, Text("TXT_REPLY_COMMAND_SHORT", 0x31FC)); // 0x82A0BC
		if (copy == nullptr) {
			return;
		}
		Traits::copy(copy, text.PeekBuffer(), count); // wcsncpy 0x7CA422
		std::size_t const longLength = Traits::length(longCommand);
		// wcsncmp (0x7CB4CC) of the long command's length.
		bool const isLong = Traits::compare(copy, longCommand, longLength) == 0;
		WideChar const * p = copy + (isLong ? longLength : Traits::length(shortCommand));
		while (*p != 0 && At_Space(p)) {
			++p;
		}
		WideChar name[16]; // the stack's 0x24
		// wcscpy of the narrowed LastPagerName (64 bytes) into 16
		// characters (see FIX WOLLobbyChatCopyBound).
		Copy_Wide(name, 16, CharToWideRing(WOL::LastPagerName)); // 0xB77E30; 0x735120
		if (Traits::length(name) != 0 && Traits::length(p) != 0) {
			NetShare::Print_To_Chat_Output(PrivateColor, u"[%hs > %s] %s", nick, name, p);
		} else if (Traits::length(name) != 0) {
			NetShare::Print_To_Chat_Output(-1, Text("TXT_CANT_SEND_BLANK_PAGE", 0x3219));
		}
		::operator delete(copy);
		return;
	}
	if (Is_Filter(text.PeekBuffer(), "TXT_BUDDY_FILTER", 0x369)) { // 0x84A41C
		WOL::DisplayBuddies = !WOL::DisplayBuddies; // 0xB76AF0
		WideChar const * const said = WOL::DisplayBuddies ? Text("TXT_BUDDY_FILTER_ON", 0x3223)
														  : Text("TXT_BUDDY_FITER_OFF", 0x3225); // 0x84B99C, 0x84B988 (sic)
		NetShare::Print_To_Chat_Output(ActionColor, u"%s", said); // 0x8240B4
		return;
	}
	if (Is_Filter(text.PeekBuffer(), "TXT_CLAN_FILTER", 0x36F)) { // 0x84A44C
		WOL::DisplayClan = !WOL::DisplayClan; // 0xB73AD0
		WideChar const * const said = WOL::DisplayClan ? Text("TXT_CLAN_FILTER_ON", 0x322A)
													   : Text("TXT_CLAN_FILTER_OFF", 0x322C); // 0x84B974, 0x84B960
		NetShare::Print_To_Chat_Output(ActionColor, u"%s", said);
		return;
	}
	if (WOL::Online_Command(text.PeekBuffer()) != 0) { // 0x78A470
		return;
	}
	if (WOL::Channel.name[0] == 0) { // 0xB76B44
		NetShare::Print_To_Chat_Output(-1, Text("TXT_NOT_IN_CHAN", 0x3230));
		return;
	}
	int color = ChatColor;
	if (WOL::Send_Chat_Message(text)) { // 0x77E1D0 (its answer compared with 1)
		color = PrivateColor;
	}
	NetShare::Print_To_Chat_Output(color, u"[%hs] %s", nick, text.PeekBuffer()); // 0x84B94C
}

// The squad button (0x608): the chat box's line sent privately to the user
// "0" (a zeroed user record named "0", IChat slot +0xEC); without a squad
// TXT_NOSQUAD.
void Squad_Message(void * dialog)
{
	WideWstring text; // 0x7B66C0
	void * const edit = Platform::Get_Dialog_Item(dialog, 0x540);
	OwnerDraw::Get_Window_Wide_Text(edit, &text); // 0x623EA0
	Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Empty)); // 0x887734
	Platform::Set_Focus(edit);
	if (WOL::PlayerSquadID == 0) { // 0xB77DE4
		NetShare::Print_To_Chat_Output(-1, Text("TXT_NOSQUAD", 0x326C)); // 0x84B940
		return;
	}
	WOL::TUser user{}; // the 0x1B words zeroed
	std::strcpy(user.name, "0"); // +0x24; 0x82BFAC
	WOL::Chat->RequestPrivateUnicodeMessage(&user, const_cast<WideChar *>(text.PeekBuffer())); // 0xAC116C, +0xEC
}

// The find page (dialog 0xCF) run modally (button 0x5C2).
void Run_Find_Page()
{
	void * const page = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xCF)),
		&WOL::Find_Page_Proc, 0); // 0x622650; 0x78D120
	Unsorted::UserInputLocked = true; // 0xA8ED9C
	bool haveInput = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLLobbyFindPageNullInput: the executable calls through the input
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
	if (haveInput) { // (see FIX WOLLobbyFindPageNullInput)
		InputManagerClass::Instance->DoSomething();
	}
	Unsorted::UserInputLocked = ScenarioClass::Instance->UserInputLocked; // 0xA8B230, +0x35A2
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
}

// The options button (0x61F): the options dialog (0x2BC) run modally over
// the lobby; on OK (any answer but 2) its copies taken and written; the
// options applied either way (Apply_Options inline: the same steps).
void Run_Options(void * dialog)
{
	OwnerDraw::DrawCampaignMenuTransition(dialog, false); // 0x6071E0
	Draw_Dialog_Frame(nullptr, true);                     // 0x52FEC0
	OwnerDraw::LoadWOLOptionsArt();                       // 0x72BAC0
	void * const options = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x2BC)),
		&WOL::Online_Options_Proc, 0); // 0x622650; 0x78EBC0
	Platform::Show_Window(options, 1);
	int const answer = WOL::Run_Modal_Dialog(options, &WOL::Service_Pump, 0, true, true); // 0x7759E0; 0x77D710
	Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
	Platform::Show_Window(dialog, 5);
	OwnerDraw::SetNeedsControlImage(dialog, 0); // 0x60F760
	OwnerDraw::UnloadWOLOptionsArt();           // 0x72BB10
	if (answer != 2) {
		WOL::LangFilter = WOL::OptionsLangFilter;     // 0xB779BC <- 0xB76958
		WOL::AllowFind = WOL::OptionsAllowFind;       // 0xB779F0 <- 0xB766B8
		WOL::DisplayAsian = WOL::OptionsDisplayAsian; // 0xB779DC <- 0xB768F8
		WOL::AllowPage = WOL::OptionsAllowPage;       // 0xB76234 <- 0xB76474
		WOL::ShowAll = WOL::OptionsShowAll;           // 0xB77784 <- 0xB77798
		WOL::LobbyMusic = WOL::OptionsLobbyMusic;     // 0xB7690C <- 0xB76910
		WOL::DisplayLatin = WOL::OptionsDisplayLatin; // 0xB779C0 <- 0xB76AC0
		WOL::DisplayBuddies = WOL::OptionsDisplayBuddies != 0; // 0xB76AF0 <- 0xB73680
		WOL::DisplayClan = WOL::OptionsDisplayClan != 0;       // 0xB73AD0 <- 0xB77790
		WOL::Save_Options(); // 0x77DFD0
	}
	WOL::Apply_Options(); // 0x77E110 in line
	Focus_Chat(dialog);
}

// The create button (0x62B): every control but the lists off around
// Create_Game; the chat box focused unless a game was made.
void Create_Pressed(void * dialog, void * button)
{
	Platform::Enable_Window(button, 0);
	Enable(dialog, 0x62D, 0);
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6EE), 0x186, static_cast<std::uintptr_t>(-1), 0); // LB_SETCURSEL
	Enable_Seven(dialog, 0);
	bool const made = WOL::Create_Game(); // 0x789B60
	Platform::Enable_Window(button, 1);
	Enable_Seven(dialog, 1);
	if (!made) {
		Focus_Chat(dialog);
	}
}

// A game of Channels joined (the join button or a double click, inline
// twice): the controls off around Join_Game (the join button stays off:
// the caller enables it as Can_Join_Game answered), the lobby left for
// the game when it joined. Quirk kept: the join button's copy gives the
// controls back before it leaves for the game (`leaveFirst` false), the
// game list's leaves first.
void Join_Selected(void * dialog, WOL::TChannel * record, bool leaveFirst)
{
	Enable(dialog, 0x62B, 0);
	Enable(dialog, 0x62D, 0);
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6EE), 0x186, static_cast<std::uintptr_t>(-1), 0); // LB_SETCURSEL
	Enable_Seven(dialog, 0);
	bool const joined = WOL::Join_Game(record, Game::ObserverMode == 1); // 0x789960; 0xAC10C8
	if (joined && leaveFirst) {
		Leave_For_Game(dialog);
	}
	Enable(dialog, 0x62B, 1);
	Enable_Seven(dialog, 1);
	if (joined && !leaveFirst) {
		Leave_For_Game(dialog);
	}
}

// The join button (0x62D): the selected game joined when it may be; the
// button enabled as Can_Join_Game answered (off without a game).
void Join_Pressed(void * dialog, void * button)
{
	void * const list = Platform::Get_Dialog_Item(dialog, 0x6EE);
	std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
	bool canJoin = false;
	int index = -1;
	if (selected != -1) {
		index = static_cast<int>(Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(selected), 0)); // LB_GETITEMDATA
		if (index >= 0 && index < WOL::Channels.Count) { // 0xB76AE0
			WOL::TChannel record = WOL::Channels.Items[index]; // 0xB76AE8 (zeroed, then copied)
			canJoin = WOL::Can_Join_Game(&record, index != WOL::JoinButtonGameIndex, Game::ObserverMode != 0); // 0x79BA60; 0x84A23C
			if (canJoin) {
				Join_Selected(dialog, &record, false);
			}
		}
	}
	Platform::Enable_Window(button, canJoin ? 1 : 0);
	WOL::JoinButtonGameIndex = index; // 0x84A23C
	Focus_Chat(dialog);
}

// The game list (0x6EE) clicked (LBN_SELCHANGE 1) or double-clicked
// (LBN_DBLCLK 2): Can_Join_Game asked (with a report on a double click or a
// game other than the one selected before), the name kept, a double click
// joining when it may; GameListIndex kept unless the list was refreshed
// and has no selection (ChannelListRefreshed then cleared); the join
// button enabled as Can_Join_Game answered.
void Game_List_Changed(void * dialog, void * list, unsigned code)
{
	bool doubleClick = false;
	if (code == 1) {
		doubleClick = false;
	} else if (code == 2) {
		doubleClick = true;
	} else {
		return;
	}
	std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
	int index = -1;
	bool canJoin = false;
	if (selected != -1) {
		index = static_cast<int>(Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(selected), 0)); // LB_GETITEMDATA
		if (index < 0 || index >= WOL::Channels.Count) {
			WOL::SelectedGameName[0] = 0; // 0xB77E78
		} else {
			WOL::TChannel record = WOL::Channels.Items[index]; // 0xB76AE8 (zeroed, then copied)
			if (WOL::GameListIndex == -1) { // 0x84A240
				WOL::SelectedGameName[0] = 0;
			}
			bool const differs = std::strcmp(WOL::SelectedGameName, record.name) != 0; // +0x34
			canJoin = WOL::Can_Join_Game(&record, doubleClick || differs, Game::ObserverMode != 0); // 0x79BA60
			if constexpr (!Fixes::Enabled) {
				std::strcpy(WOL::SelectedGameName, record.name); // in line
			} else {
				// FIX WOLLobbyGameNameBound: the executable copies the channel's
				// name (17 bytes, from the server) unbounded into the 24
				// bytes at 0xB77E78; an unterminated name runs on through
				// the topic past them. This copies at most 23 characters.
				std::size_t const length = Field_Length(record.name, sizeof record.name);
				std::size_t const kept = length < sizeof WOL::SelectedGameName - 1 ? length : sizeof WOL::SelectedGameName - 1;
				std::memcpy(WOL::SelectedGameName, record.name, kept);
				WOL::SelectedGameName[kept] = 0;
			}
			if (canJoin && doubleClick) {
				Join_Selected(dialog, &record, true);
			}
		}
	}
	std::intptr_t const now = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
	bool const refreshed = WOL::ChannelListRefreshed; // 0xB77E74
	if (!refreshed || now != -1) {
		WOL::GameListIndex = index; // 0x84A240
	}
	if (refreshed && now == -1) {
		WOL::ChannelListRefreshed = false;
	}
	Enable(dialog, 0x62D, canJoin ? 1 : 0);
}

// The column headers of the game list (0x765..0x769) and the user list
// (0x76A..0x76C): the sort mode stepped, the list shown again.
void Sort_Games(int next)
{
	WOL::ChannelSortMode = next; // 0xB77E44
	WOL::Refresh_Channel_List(); // 0x781480
}

void Sort_Users(int sortOf, bool ascending, int mode)
{
	WOL::UserSortMode = mode; // 0xB77E48
	switch (sortOf) {
	case 0:
		WOL::Sort_Users_By_Name(ascending); // 0x781D20
		break;
	case 1:
		WOL::Sort_Users_By_Rung(ascending); // 0x783270
		break;
	default:
		WOL::Sort_Users_By_Clan(ascending); // 0x783800
		break;
	}
	WOL::Refresh_Lobby_Lists(0, true); // 0x783C80
}

// The lobby's start message (0x497): the observer choices shown, the
// buttons' pictures, the column stops of the game list (0x6EE), the quick
// lobby list (0x53D) and the user list (0x53E), the three lists filled,
// the chat box focused and the timers 0 (30 s) and 1 (53 s) started.
void Start_Lobby(void * dialog)
{
	NetShare::ShowObserverChoices(dialog); // 0x5EE350
	auto const picture = [](char const * name) {
		return reinterpret_cast<std::intptr_t>(PCX::Instance.GetSurface(name, nullptr)); // 0xAC4848; 0x6BA140
	};
	auto const item = [dialog](int id, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		Platform::Send_Dialog_Item_Message(dialog, id, message, wParam, lParam); // 0x7E1490
	};
	item(0x3ED, 0x49C, 0, picture("wodact.pcx")); // 0x83614C
	item(0x3ED, 0x4AA, 0, picture("wouact.pcx")); // 0x836158
	item(0x55D, 0x49C, 0, picture("wouref.pcx")); // 0x836140
	item(0x55D, 0x4AA, 0, picture("wodref.pcx")); // 0x836134
	item(0x769, 0x49C, 0, picture("woluclan.pcx")); // 0x835D04
	item(0x769, 0x4AA, 0, picture("woldclan.pcx")); // 0x835CF4
	item(0x768, 0x49C, 0, picture("wolupriv.pcx")); // 0x835CE4
	item(0x768, 0x4AA, 0, picture("woldpriv.pcx")); // 0x835CD4
	item(0x767, 0x49C, 0, picture("wolurslkob.pcx")); // 0x835CC4
	item(0x767, 0x4AA, 0, picture("woldrslkob.pcx")); // 0x835CB4
	WOL::ChannelKindColumn = 2;        // 0xB778D0
	WOL::ChannelPasswordColumn = 0x13; // 0xB778CC
	WOL::ChannelLockColumn = 0x24;     // 0xB76AF4
	WOL::ChannelNameColumn = 0x35;     // 0xB77A8C
	WOL::ChannelPingColumn = 0xC8;     // 0xB7643C
	item(0x6EE, 0x4A6, 0x93, 0x35);
	item(0x6EE, 0x4A6, 0, WOL::ChannelKindColumn);
	item(0x6EE, 0x4A6, 0, WOL::ChannelPasswordColumn);
	item(0x6EE, 0x4A6, 0, WOL::ChannelPingColumn);
	item(0x6EE, 0x4A6, 0, WOL::ChannelLockColumn);
	WOL::QuickLobbyColumn = 2; // 0xB76C1C
	item(0x53D, 0x4A6, 0, 2);
	WOL::UserStatusColumn = 2;      // 0xB73704
	WOL::UserHundredsColumn = 0x12; // 0xB7619C
	WOL::UserTensColumn = 0x1A;     // 0xB76194
	WOL::UserOnesColumn = 0x22;     // 0xB76198
	WOL::UserCoopColumn = 0x2C;     // 0xB76AC8
	WOL::UserInsigniaColumn = 0x3D; // 0xB766BC
	WOL::UserNameColumn = 0x4E;     // 0xB779F4
	WOL::UserLadderColumn = 0xF0;   // 0xB76438
	WOL::UserClanColumn = 0xAA;     // 0xB76604
	item(0x53E, 0x4A6, 0xA2, 0x4E);
	item(0x53E, 0x4A6, 0, WOL::UserStatusColumn);
	item(0x53E, 0x4A6, 0, WOL::UserLadderColumn);
	item(0x53E, 0x4A6, 0, WOL::UserHundredsColumn);
	item(0x53E, 0x4A6, 0, WOL::UserTensColumn);
	item(0x53E, 0x4A6, 0, WOL::UserOnesColumn);
	item(0x53E, 0x4A6, 0, WOL::UserCoopColumn);
	item(0x53E, 0x4A6, 0, WOL::UserInsigniaColumn);
	item(0x53E, 0x4A6, static_cast<std::uintptr_t>(WOL::UserLadderColumn - WOL::UserClanColumn), WOL::UserClanColumn);
	WOL::Refresh_Quick_Lobbies();       // 0x7806C0
	WOL::Refresh_Channel_List();        // 0x781480
	WOL::Refresh_Lobby_Lists(0, false); // 0x783C80
	Focus_Chat(dialog);
	Platform::Timer_Set(dialog, 0, 30000); // SetTimer 0x7E1494
	Platform::Timer_Set(dialog, 1, 0xCF08);
}

} // namespace

// The lobby dialog's procedure, read from the disassembly (wave 25a; in
// the ledger since wave 25b).
// gamemd 0x78AC10 WOL::Lobby_Proc(HWND, UINT, WPARAM, LPARAM) (?)
// gamemd 0x78CA00 WOL::Lobby_Proc(HWND, UINT, WPARAM, LPARAM) (?) (no function starts there: part of 0x78AC10)
std::intptr_t OPENYR_CALLBACK WOL::Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	switch (message) {
	case 0x2: // WM_DESTROY: the timers 0 and 0x55D stopped, the observer mode kept
		Platform::Timer_Kill(dialog, 0); // KillTimer 0x7E148C
		Platform::Timer_Kill(dialog, 0x55D);
		NetShare::SaveObserverMode(); // 0x5EE1B0
		return 0;

	case 0x7: // WM_SETFOCUS
		Focus_Chat(dialog);
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		auto const code = static_cast<unsigned>(wParam >> 16);
		void * const control = reinterpret_cast<void *>(lParam);
		switch (id) {
		case 0x3ED: // the action button
			Action_Pressed(dialog);
			return 0;
		case 0x53D: // the quick lobby list
			Lobby_List_Changed(control, code);
			return 0;
		case 0x540: // the chat box
			Chat_Line_Entered(dialog, code);
			return 0;
		case 0x547: // the lobby left (three buttons end it alike)
		case 0x5C0:
		case 0x686:
			End_Lobby(dialog);
			return 0;
		case 0x55D: // the refresh button: off for 3 s, a game list asked for
			Platform::Enable_Window(control, 0); // 0x7E14A0
			Platform::Timer_Set(dialog, 0x55D, 3000);
			Request_List(0x29, true);
			return 0;
		case 0x5C2: // the find page
			Run_Find_Page();
			return 0;
		case 0x608: // the squad message
			Squad_Message(dialog);
			return 0;
		case 0x61F: // the options
			Run_Options(dialog);
			return 0;
		case 0x62B: // a game made
			Create_Pressed(dialog, control);
			return 0;
		case 0x62D: // the selected game joined
			Join_Pressed(dialog, control);
			return 0;
		case 0x688: // the clans' page
			Open_Browser_Dialog("Battleclans"); // 0x84A45C; 0x773E90
			Focus_Chat(dialog);
			return 0;
		case 0x689: // back to the online menu: game kind 5, screen 4
			SessionClass::Instance.unknown_0C = 5; // 0xA8B244
			SessionClass::Instance.unknown_10 = 4; // 0xA8B248
			End_Lobby(dialog);
			return 0;
		case 0x6EE: // the game list
			Game_List_Changed(dialog, control, code);
			return 0;
		case 0x75F: // the observer choices: 0x760 checked is the mode, 0x75F
		case 0x760: // the opposite of it
		{
			int state = 0;
			if (void * const box = Platform::Get_Dialog_Item(dialog, 0x760)) {
				state = static_cast<int>(Platform::Send_Message(box, 0xF0, 0, 0)); // BM_GETCHECK
			}
			if (id == 0x75F) {
				state = state == 0 ? 1 : 0;
			}
			Game::ObserverMode = state; // 0xAC10C8
			NetShare::ShowObserverChoices(nullptr);
			return 0;
		}
		case 0x765: // the games by kind: 0 <-> 1
			Sort_Games(ChannelSortMode == 0 ? 1 : 0);
			return 0;
		case 0x766: // 14 -> 15, else 14
			Sort_Games(ChannelSortMode == 0xE ? 0xF : 0xE);
			return 0;
		case 0x767: // 6 -> 7 -> 4 -> 5, else 6
			if (ChannelSortMode == 6) {
				Sort_Games(7);
			} else if (ChannelSortMode == 7) {
				Sort_Games(4);
			} else {
				Sort_Games(ChannelSortMode != 4 ? 6 : 5);
			}
			return 0;
		case 0x768: // 2 -> 3, else 2
			Sort_Games(ChannelSortMode == 2 ? 3 : 2);
			return 0;
		case 0x769: // 12 and 13 -> 8, 8 and 9 -> 10, else 12
			if (ChannelSortMode == 0xC || ChannelSortMode == 0xD) {
				Sort_Games(8);
			} else if (ChannelSortMode == 8 || ChannelSortMode == 9) {
				Sort_Games(0xA);
			} else {
				Sort_Games(0xC);
			}
			return 0;
		case 0x76A: // the users by name: 0 -> 1 descending, else 0
			if (UserSortMode == 0) {
				Sort_Users(0, false, 1);
			} else {
				Sort_Users(0, true, 0);
			}
			return 0;
		case 0x76B: // by rung: 2 -> 3 descending, else 2
			if (UserSortMode == 2) {
				Sort_Users(1, false, 3);
			} else {
				Sort_Users(1, true, 2);
			}
			return 0;
		case 0x76C: // by clan: 4 -> 5 descending, else 4
			if (UserSortMode == 4) {
				Sort_Users(2, false, 5);
			} else {
				Sort_Users(2, true, 4);
			}
			return 0;
		case 0x7A3: // the ladder's page
			Open_Browser_Dialog("Ladder"); // 0x84A468
			Focus_Chat(dialog);
			return 0;
		case 0x7A6: // the news page
			Open_Browser_Dialog("News"); // 0x84A470
			Focus_Chat(dialog);
			return 0;
		default:
			return 0;
		}
	}

	case 0x113: // WM_TIMER
		switch (wParam) {
		case 0: // every 30 s, the lobby on top: the games asked for
			if (UI::GetTopDialog() == dialog) { // 0x775B10
				Request_List(0x29, true);
			}
			return 0;
		case 1: // every 53 s, the lobby on top: the lobbies asked for
			if (UI::GetTopDialog() == dialog) {
				Request_List(0, false);
			}
			return 0;
		case 0x55D: // the refresh button back
			Platform::Timer_Kill(dialog, 0x55D);
			Enable(dialog, 0x55D, 1);
			return 0;
		default:
			return 0;
		}

	case 0x497: // the dialog's start message (WM_USER + 0x97)
		Start_Lobby(dialog);
		return 0;

	case 0x4E9: { // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		if (request == nullptr) {
			return 0;
		}
		int const id = Platform::Get_Dialog_Control_Id(request->Control); // 0x7E13B4
		if (id == 0x53E) {
			request->Text = User_List_Tooltip(request->Control, request->Value); // 0x781090; 0x7B68E0
		} else if (id == 0x6EE) {
			request->Text = Game_List_Tooltip(request->Control, request->Value); // 0x780E30
		}
		return 0;
	}

	case 0x4ED: // the dialog hidden (the closing transition)
		Platform::Show_Window(dialog, 0);
		OwnerDraw::SetNeedsControlImage(dialog, 1);
		return 0;

	case 0x593: // another lobby's lists: the quick lobby list off while the
				// lobbies (waited for) and then the games are asked for
		Enable(dialog, 0x53D, 0);
		if (!Request_Channel_List(0, false, true) || !Request_Channel_List(0x29, true, false)) { // 0x77F320 in line
			Platform::Set_Event(Events[EventError]); // 0xB73698
		}
		Enable(dialog, 0x53D, 1);
		return 0;

	default:
		// WM_SHOWWINDOW (0x18) and everything else.
		return 0;
	}
}

// The online options dialog's procedure, read from the disassembly (in
// the ledger since wave 25b).
// gamemd 0x78EBC0 WOL::Online_Options_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Online_Options_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	// A box's BM_GETCHECK answer into `option`, when the box is there.
	auto const read = [dialog](int id, int & option) {
		if (void * const box = Platform::Get_Dialog_Item(dialog, id)) { // 0x7E14A8
			option = static_cast<int>(Platform::Send_Message(box, 0xF0, 0, 0)); // BM_GETCHECK
		}
	};
	auto const check = [dialog](int id, bool set) {
		if (set) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0xF1, 1, 0); // BM_SETCHECK; 0x7E1490
		}
	};
	switch (message) {
	case 0x2: // WM_DESTROY (quirk kept: Game::IsActive set)
		Game::IsActive = true; // 0xA8E9A0
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);
		OwnerDraw::RunPendingFadeOut(dialog);
		Platform::Validate_Rect(dialog, nullptr);
		return 0;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam));
		return 1;

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		switch (id) {
		case 1: // OK: the boxes read (each copy cleared first but ShowAll's)
			OptionsAllowPage = 0;
			read(0x5F5, OptionsAllowPage);
			OptionsAllowFind = 0;
			read(0x5F7, OptionsAllowFind);
			OptionsLangFilter = 0;
			read(0x5F6, OptionsLangFilter);
			OptionsLobbyMusic = 0;
			read(0x5F8, OptionsLobbyMusic);
			read(0x5F9, OptionsShowAll); // quirk kept: not cleared
			OptionsDisplayAsian = 0;
			read(0x5FA, OptionsDisplayAsian);
			OptionsDisplayLatin = 0;
			read(0x5FB, OptionsDisplayLatin);
			OptionsDisplayBuddies = 0;
			read(0x774, OptionsDisplayBuddies);
			OptionsDisplayClan = 0;
			read(0x775, OptionsDisplayClan);
			::operator delete(OptionsBlock); // 0x7C8B3D
			OptionsBlock = nullptr;
			UI::CloseDialog(dialog, 1); // 0x7757E0
			return 0;
		case 2: // Cancel
			::operator delete(OptionsBlock);
			OptionsBlock = nullptr;
			UI::CloseDialog(dialog, 2);
			return 0;
		case 0x5F8: { // the lobby music box clicked (notification 0 or 1)
			auto const code = static_cast<unsigned short>(wParam >> 16);
			if (code != 1 && code != 0) {
				return 0;
			}
			bool const on = Platform::Send_Message(reinterpret_cast<void *>(lParam), 0xF0, 0, 0) == 1; // BM_GETCHECK
			if (on) {
				Start_Lobby_Music();
			} else {
				ThemeClass::Instance.Queue(-3); // 0x720B20
			}
			return 0;
		}
		case 0x63A: // the sound controls
			OwnerDraw::DrawCampaignMenuTransition(dialog, false); // 0x6071E0
			Draw_Dialog_Frame(nullptr, true);                     // 0x52FEC0
			Game::IsActive = false;                               // 0xA8E9A0
			OwnerDraw::LoadWOLSoundOptionsArt();                  // 0x72B8E0
			SoundControlsDialog::Run(); // 0x6B6230 (a __thiscall on the lParam word, never read)
			Platform::Show_Window(dialog, 5);
			OwnerDraw::SetNeedsControlImage(dialog, 0);
			OwnerDraw::UnloadWOLSoundOptionsArt(); // 0x72B930
			return 0;
		default:
			return 0;
		}
	}

	case 0x497: // the dialog's start message: the boxes of the options set
		check(0x5F5, AllowPage != 0);    // 0xB76234
		check(0x5F7, AllowFind != 0);    // 0xB779F0
		check(0x5F6, LangFilter != 0);   // 0xB779BC
		check(0x5F8, LobbyMusic != 0);   // 0xB7690C
		check(0x5F9, ShowAll != 0);      // 0xB77784
		check(0x5FA, DisplayAsian != 0); // 0xB779DC
		check(0x5FB, DisplayLatin != 0); // 0xB779C0
		check(0x774, DisplayBuddies);    // 0xB76AF0
		check(0x775, DisplayClan);       // 0xB73AD0
		return 0;

	case 0x4ED: // the dialog hidden
		Platform::Show_Window(dialog, 0);
		OwnerDraw::SetNeedsControlImage(dialog, 1);
		return 0;

	default:
		return 0;
	}
}

// gamemd 0x77DFD0 WOL::Save_Options() (?)
void WOL::Save_Options()
{
	RawFileClass file("RA2MD.INI"); // 0x826444; 0x65CA80
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	ini.WriteInteger("WOnline", "AllowPage", AllowPage, 0);       // 0x84A52C, 0x84A534; 0x5275C0
	ini.WriteInteger("WOnline", "AllowFind", AllowFind, 0);       // 0x84A520
	ini.WriteInteger("WOnline", "LangFilter", LangFilter, 0);     // 0x84A514
	ini.WriteInteger("WOnline", "LobMusic", LobbyMusic, 0);       // 0x84A508
	ini.WriteInteger("WOnline", "ShowAll", ShowAll, 0);           // 0x84A500
	ini.WriteInteger("WOnline", "DisplayAsian", DisplayAsian, 0); // 0x84A4F0
	ini.WriteInteger("WOnline", "DisplayLatin", DisplayLatin, 0); // 0x84A4E0
	ini.WriteBool("WOnline", "DisplayBuddies", DisplayBuddies);   // 0x84A4D0; 0x529560
	ini.WriteBool("WOnline", "DisplayClan", DisplayClan);         // 0x84A4C4
	ini.WriteCCFile(&file, false); // 0x474430
	NetShare::SaveObserverMode(); // 0x5EE1B0
}

// A user's tooltip text, read from the disassembly (in the ledger since
// wave 25b).
// gamemd 0x780A90 WOL::User_Tooltip_Text(TUser const *) (?)
WideWstring WOL::User_Tooltip_Text(TUser const * user)
{
	Wstring key(user->name); // +0x24; 0x7B4630
	WideWstring narrow;      // the name widened (0x7B7ED0)
	narrow.FromNarrow(key);
	WideWstring text = narrow + u" : "; // 0x84A6A4; 0x7B6BE0
	key.ToLower(); // 0x7B5B30
	TLadder ladder{}; // the 0x1B words zeroed
	TLadder const * found = nullptr;
	if (ActiveLadders != nullptr && ActiveLadders->Count != 0) { // 0xB77E0C, +0x04
		found = ActiveLadders->Find(key); // in line: the bucket walked, 0x7B4780
	}
	if (found != nullptr) {
		ladder = *found;
		WideWstring rung; // 0x7B7DD0
		rung.FromInteger(static_cast<int>(ladder.rung)); // +0x1C
		text += WideWstring(Text("TXT_RANK", 0xB79)) + WideWstring(u" ") + rung; // 0x84A690, 0x82083C; 0x7B6CB0 twice, 0x7B6B60
	} else {
		text += Text("TXT_UNRANKED", 0xB7B); // 0x83FB1C; 0x7B6AE0
	}
	Wstring clan(user->squadname); // +0x2E
	if (clan.Length() == 0) {      // 0x7B54B0
		clan = user->squadabbrev;  // +0x57; 0x7B48D0
	}
	if (clan.Length() != 0) {
		WideWstring wide;
		wide.FromNarrow(clan);
		text += u": " + wide; // 0x84A69C; 0x7B8090
	}
	// The locale: the bucket walked once without looking at Count (the same
	// with no nodes), then, with the chat object up and locales known, the
	// value found again (Find) and named unless it is 0.
	if (Locales.Find(key) != nullptr && Chat != nullptr && Locales.Count != 0) { // 0xB76530, 0xB76548; 0xAC116C, 0xB76534
		int const * const locale = Locales.Find(key);
		if (locale != nullptr && *locale != 0) {
			text += u" : " + Locale_Name(*locale); // 0x780A00
		}
	}
	return text;
}

// The user list's tooltip (in the ledger since wave 25b).
// gamemd 0x781090 WOL::User_List_Tooltip(HWND, int) (?)
WideWstring WOL::User_List_Tooltip(void * list, int item)
{
	if (item == -1) {
		return WideWstring(Text("STT:LobbyListUsers", 0xBEA)); // 0x8353B8
	}
	auto const index = static_cast<int>(Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(item), 0)); // LB_GETITEMDATA
	if (index < 0 || index >= Users.Count) { // 0xB77900
		return WideWstring(Text("STT:LobbyListUsers", 0xBEF));
	}
	TUser const user = Users.Items[index]; // 0xB77908, 0x1B words (zeroed, then copied)
	return User_Tooltip_Text(&user);
}

// The game list's tooltip (in the ledger since wave 25b).
// gamemd 0x780E30 WOL::Game_List_Tooltip(HWND, int) (?)
WideWstring WOL::Game_List_Tooltip(void * list, int item)
{
	if (item == -1) {
		return WideWstring(Text("STT:LobbyListGames", 0xBAB)); // 0x8353A4
	}
	TChannel record{}; // the 0x43 words zeroed
	auto const index = static_cast<int>(Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(item), 0)); // LB_GETITEMDATA
	if (index < 0 || index >= Channels.Count) { // 0xB76AE0
		return WideWstring(Text("STT:LobbyListGames", 0xBB2));
	}
	record = Channels.Items[index]; // 0xB76AE8
	// The host: the channel's name up to its first apostrophe, as a user
	// record's name (strncpy of 10).
	Wstring host(record.name); // +0x34; 0x7B4630
	host.ResizeToChar('\'');   // 0x7B5E30
	TUser user{};              // the 0x1B words zeroed
	std::strncpy(user.name, host.PeekBuffer(), 10); // 0x7C91D0
	WideWstring text = User_Tooltip_Text(&user); // 0x780A90
	text += WideWstring(u", "); // 0x8423D8; 0x7B66D0, 0x7B6B60
	if (record.latency != -1) { // +0x28
		WideChar ping[0x80]; // the stack's 0x230
		Format(ping, 0x80, Text("MSG:PingInfo", 0xBCD), record.latency); // 0x84A6C0
		text += ping; // 0x7B6AE0
	} else {
		text += Text("TXT_UNKNOWN_PING", 0xBD0); // 0x84A6AC
	}
	char info[0x80]; // the stack's 0x1AC
	if constexpr (!Fixes::Enabled) {
		std::strncpy(info, record.exInfo, 0x80); // +0xE0; 0x7C91D0
	} else {
		// FIX WOLLobbyGameTipExInfoBound: the executable's strncpy (0x7C91D0)
		// reads the channel's exInfo (41 bytes, from the server) for up
		// to 128 bytes, past the record when it is unterminated; this
		// stops at its end.
		std::size_t const length = Field_Length(record.exInfo, sizeof record.exInfo);
		std::memcpy(info, record.exInfo, length);
		std::memset(info + length, 0, sizeof info - length);
	}
	int first = 0;
	int second = 0;
	int third = 0;
	int fourth = 0;
	int fifth = 0;
	Wstring map; // 0x7B4620
	Read_Comma_Fields(info, first, second, third, fourth, fifth, map); // 0x77E820
	if (map.Length() != 0) { // 0x7B54B0
		WideWstring description = Map_Description(map); // 0x780D90
		if (description.Length() != 0) { // 0x7B71B0
			text += u", ";        // 0x7B6AE0
			text += description;  // 0x7B6B60
		}
	}
	return text;
}
