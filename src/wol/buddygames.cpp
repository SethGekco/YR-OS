// Joining and hosting internet games (wol/buddygames.h), wave 23w (WOL
// pass, fork C2).

#include "platform/systemcall.h"
#include "wol/buddygames.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/fixes.h"
#include "wol/setupprocs.h"
#include "platform/byteorder.h"
#include "platform/com.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/quickmatch.h"
#include "wol/sinkcommon.h"
#include "wol/waitdialog.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <type_traits>

namespace {

// The online text of `label` (StringTable::LoadString with the file name
// 0x84A430 and `line`; 0x734E60).
WideChar const * Text(char const * label, int line)
{
	return WOL::Wonline_Text(label, line);
}

} // namespace

// gamemd 0x789960 WOL::Join_Game(TChannel *, bool) (?)
bool WOL::Join_Game(TChannel * channel, bool observer)
{
	if (!Can_Join_Game(channel, true, observer)) { // 0x79BA60
		return false;
	}
	unsigned const limited800 = channel->reserved & 0x400; // +0x20
	int const limit = limited800 != 0 ? 800 : ((channel->reserved & 0x200) != 0 ? 640 : 1024);
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	if (limit < options.ScreenWidth) { // 0xA8EB84
		WideWstring const question(limited800 != 0 ? Text("WOL:ResolutionLimited800", 0x2CE3)  // 0x84B860
		                                           : Text("WOL:ResolutionLimited640", 0x2CE4)); // 0x84B844; 0x7B66D0
		if (NetShare::Message_Box(question.PeekBuffer(), 4, &Service_Pump, true) == 6) { // 0x7B7100; 0x5E2CD0; 0x77D710
			// Quirk kept: anything but the 800 limit (1,024 too) gives
			// 640 x 480 (the `sbb` masks on the low byte).
			options.ScreenWidth = limit == 800 ? 800 : 640;
			options.ScreenHeight = options.ScreenWidth == 800 ? 600 : 480; // 0xA8EB88
			options.Save_Settings(); // 0x5FAD10
		}
		if (limit < options.ScreenWidth) {
			return false; // ~WideWstring 0x7B6760
		}
	}
	Wstring key; // 0x7B4620
	if ((channel->flags & 0x100) != 0) { // +0x1C
		Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
		WonlineStringDialogControl control; // 0x624110, 0x7B4620; vtables 0x7F7624, 0x7F7874
		if (UI::RunDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xE1)), &Password_Dialog_Proc,
				&control) == 2) { // 0x6241F0; 0x78E030
			return false;
		}
		key = control.Text; // 0x7B4940
		key.ReplaceAll(" ", "_"); // 0x7B57A0; 0x830A14, 0x818D7C
	}
	return Join_Channel(channel, key, WideWstring(Text("TXT_JOINLOB", 0x2D1B))) == 0; // 0x84B5E8; 0x788800
}

// The password dialog's procedure (in the ledger since wave 25b).
// gamemd 0x78E030 WOL::Password_Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Password_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<WonlineStringDialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: { // IDOK
			Wstring text; // 0x7B4620
			OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x72C), &text); // 0x7E14A8; 0x623E40
			control->Text = text; // +0x0C; 0x7B4940
			control->End(dialog, 1); // slot 1
			return 0;
		}
		case 2: // IDCANCEL
			control->End(dialog, 2);
			return 0;
		case 0x72C:
			if (lParam != 0) { // `test ebp, ebp`: the field's handle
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
		return 0;
	}
	case 0x4DA:
		Platform_PostMessage(Platform::Get_Dialog_Item(dialog, 1), 0xF5, 0, 0); // BM_CLICK; 0x7E14AC
		return 0;
	default:
		return 0;
	}
}

// gamemd 0x7A19E0 WOL::Show_Match_Opponent() (?)
void WOL::Show_Match_Opponent()
{
	Wstring & opponent = InitialValues::g_b76ac4; // 0xB76AC4: the opponent's name
	NetShare::Print_To_Chat_Output(0xC0FFFF, Text("WOL:MatchFoundWith", 0x7066), opponent.PeekBuffer()); // 0x84D4F4; 0x5E2700
	{
		Wstring const lower = opponent.LowerCopy(); // 0x7B5B80
		(void)Ladders.Find(lower); // 0xB77D80; quirk kept: the record found is not used
	} // ~Wstring 0x7B46F0
	int index = -1;
	{
		Wstring const name(opponent.PeekBuffer()); // 0x7B5400; 0x7B4630
		for (int i = 0; i < Users.Count; ++i) { // 0xB77900
			if (Game_stricmp(name.PeekBuffer(), Users.Items[i].name) == 0) { // +0x24; 0x7B5440; 0x7C8D20
				index = i;
				break;
			}
		}
	} // 0x7B46F0
	int line = 0x7073; // not listed
	if (index != -1) {
		TUser user = Users.Items[index]; // the 0x1B words copied
		if (user.ipaddr == 0) { // +0x18
			line = 0x707A;
		} else {
			int ping = -1;
			bool ask = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLMatchOpponentNullNetUtil: the executable asks
				// GetAvgPing through NetUtil unchecked (a fault with none);
				// this counts no net-util object as no ping.
				ask = NetUtil != nullptr;
			}
			if (ask) {
				NetUtil->GetAvgPing(user.ipaddr, &ping); // 0xAC1170, slot +0x20
			}
			if (ping != -1) {
				NetShare::Print_To_Chat_Output(0xC0FFFF, Text("WOL:MatchOpponentPing", 0x7080), ping); // 0x84D4DC
				return;
			}
			line = 0x7082;
		}
	}
	NetShare::Print_To_Chat_Output(0xC0FFFF, Text("WOL:MatchOpponentPingUnknown", line)); // 0x84D4BC
}

int WOL::GameMaxPlayers = 0; // 0xB77DC4

namespace {

// MERGE (NEEDS SessionClass +0x308 WOLLimitResolution, +0x164 unknown_164,
// +0x168 unknown_168, YRpp's names, in session/sessionclass.h): read
// through `requires` guards; stand-ins until the header has them.
template <class Session>
bool & Limit_Resolution_Of(Session & session)
{
	if constexpr (requires { session.WOLLimitResolution; }) {
		return session.WOLLimitResolution;
	} else {
		static bool standIn = false;
		return standIn;
	}
}

template <class Session>
int & Word_164_Of(Session & session)
{
	if constexpr (requires { session.unknown_164; }) {
		return session.unknown_164;
	} else {
		static int standIn = 0;
		return standIn;
	}
}

template <class Session>
int & Word_168_Of(Session & session)
{
	if constexpr (requires { session.unknown_168; }) {
		return session.unknown_168;
	} else {
		static int standIn = 0;
		return standIn;
	}
}

// wcscpy (0x7CA489) of `source` into `target`; cut to `count` units here
// (a nick has at most 9 characters, both targets hold 20).
void Copy_Wide(WideChar * target, std::size_t count, WideChar const * source)
{
	std::size_t i = 0;
	for (; i + 1 < count && source[i] != 0; ++i) {
		target[i] = source[i];
	}
	target[i] = 0;
}

// The executable's inline answer of `bit` (written out three times in
// 0x789B60): with the waiting dialog (0xC4) up the bit cleared in
// AwaitedAnswers and that dialog closed (0) when none is left; then the
// focus to the top dialog's input (0x540) when it has one.
void Answer_And_Refocus(unsigned bit)
{
	if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers &= ~bit; // 0xB77DC8
		if (WOL::AwaitedAnswers == 0) {
			UI::CloseDialog(waiting, 0); // 0x7757E0
		}
	}
	if (void * const input = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(input); // 0x7E13CC
	}
}

} // namespace

bool & WOL::Session_Limit_Resolution()
{
	return Limit_Resolution_Of(SessionClass::Instance);
}

int & WOL::Session_Word_164()
{
	return Word_164_Of(SessionClass::Instance);
}

int & WOL::Session_Word_168()
{
	return Word_168_Of(SessionClass::Instance);
}

// gamemd 0x789B60 WOL::Create_Game() (?)
bool WOL::Create_Game()
{
	Wstring key; // 0x7B4620
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	SessionClass & session = SessionClass::Instance;         // 0xA8B238
	bool & limitResolution = Limit_Resolution_Of(session);   // +0x308, 0xA8B540
	if (options.ScreenWidth >= 0x400) { // 0xA8EB84
		limitResolution = false;
	}
	CreateGameDialogControl control; // 0x7AC610; vtable 0x7F788C
	control.unknown_10 = 0;
	control.unknown_11 = 0;
	control.LimitResolution = limitResolution ? 1 : 0;
	control.Observe = Game::ObserverMode == 1 ? 1 : 0; // 0xAC10C8
	GameStartSent = false; // 0xB77DEC
	int const mode = session.unknown_0C; // 0xA8B244
	if (mode == 3 || mode == 1 || mode == 2) {
		GameMaxPlayers = 2;
	} else {
		Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
		if (UI::RunDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC3)), &WOL::Create_Game_Proc,
				&control) == 2) { // 0x6241F0; 0x78DB70
			return false; // ~Wstring 0x7B46F0, 0x77D1F0
		}
		key = control.Text; // 0x7B4940
		key.ReplaceAll(" ", "_"); // 0x7B57A0; 0x830A14, 0x818D7C
	}
	bool const haveChat = [] {
		if constexpr (Fixes::Enabled) {
			// FIX WOLCreateGameNullChat: the executable calls the chat
			// object (0xAC116C) unchecked here, before the leave wait and for
			// the channel's creation (a fault with none); this skips the
			// leave requests and counts the creation as failed (E_FAIL).
			return Chat != nullptr;
		}
		return true;
	}();
	if (haveChat) {
		Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
	}
	TChannel channel; // the 0x43 words zeroed
	// sprintf (0x7C8EF4) with no bound into the 17 bytes (quirk kept; the
	// name fits a nick of 9).
	if constexpr (Fixes::Enabled) {
		// FIX WOLCreateGameNameBound: the executable's sprintf writes a
		// longer nick's name past the channel's 17 bytes; this cuts it.
		std::snprintf(channel.name, sizeof channel.name, "%s's_game", InitialValues::g_b73e40.PeekBuffer()); // 0x84B8E0; 0xB73E40
	} else {
		std::sprintf(channel.name, "%s's_game", InitialValues::g_b73e40.PeekBuffer()); // 0x84B8E0; 0xB73E40
	}
	channel.type = 0x29;
	channel.minUsers = 1;
	if (GameMaxPlayers < 2) {
		GameMaxPlayers = 6;
	}
	// strcpy (in line) into the 9-byte key, unbounded (quirk kept; the
	// creation dialog takes 8 characters).
	if constexpr (Fixes::Enabled) {
		// FIX WOLCreateGameKeyBound: the executable's strcpy writes a longer
		// key past the channel's 9 bytes; this cuts it to 8 characters.
		std::strncpy(channel.key, key.PeekBuffer(), sizeof channel.key - 1); // +0xD7; 0x7B5400
	} else {
		std::strcpy(channel.key, key.PeekBuffer()); // +0xD7; 0x7B5400
	}
	channel.maxUsers = GameMaxPlayers;
	char exInfo[0x50] = {}; // the 0x14 words zeroed
	Build_ExInfo(exInfo); // 0x77E7A0
	exInfo[0x28] = 0;
	std::memcpy(channel.exInfo, exInfo, sizeof channel.exInfo); // +0xE0, strcpy of at most 40 characters

	unsigned flags = 0; // the channel's reserved word, still 0
	int const kind = session.unknown_0C;
	if (session.GameMode == static_cast<int>(GameMode::Internet) && kind == 3) { // 0xA8B238
		channel.tournament = 1;
		flags |= 0x1000;
	} else if (kind == 3 || kind == 1) {
		channel.tournament = 1;
		flags |= 0x800;
	} else if (kind == 2) {
		channel.tournament = 0;
		flags |= 0x800;
	} else {
		channel.tournament = control.unknown_10;
		if (control.unknown_11 != 0) {
			flags |= 0x100;
		}
		limitResolution = control.LimitResolution != 0;
		if (control.LimitResolution != 0) {
			flags |= options.ScreenWidth == 800 ? 0x400 : 0x200;
		}
	}
	channel.reserved = flags + static_cast<unsigned>(LobbyNumber); // 0xB77DD4

	if (ChannelJoinPending != 0) { // 0xB77DD0
		Debug::Log("Leave_Channel, channel %s type %d\n", Channel.name, Channel.type); // 0x84B658; 0xB76B44, 0xB76B10
		if (haveChat) { // see FIX WOLCreateGameNullChat
			Chat->RequestChannelLeave();
		}
		Show_Wait_Message(0xC0, WideWstring(Text("WOL:LeavingChannel", 0x29D0)), false); // 0x84B644; 0x792BE0; 0x7B6760
		for (int i = 0; ChannelJoinPending != 0 && i < 150; ++i) {
			Platform::Sleep_For(100); // Sleep 0x7E11F0
			Pump(); // 0x77F900
		}
		Answer_Arrived(0x40); // 0x792EC0
	}

	MPGameModeClass * const firstMode = MPGameModeClass::FirstMode(); // 0x5D5E10
	session.MPGameMode = firstMode; // 0xA8B23C
	bool useMode = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLCreateGameNoMode: the executable reads the first game
		// mode's index and calls its slots through null when no mode was
		// made (a fault), here and after the setup dialog opens; this skips
		// them.
		useMode = firstMode != nullptr;
	}
	if (useMode) {
		session.Config.MPModeIndex = firstMode->MPModeIndex; // +0x28; 0xA8B250
		firstMode->vt_entry_20();
	}
	NetShare::Choose_Scenario(0); // 0x5E7BF0
	NetShare::DeleteNodes(NodeNameType::Array); // 0x5C6120; 0xA8DA74
	NetShare::ClearOptionTexts(); // 0x5E8B40
	NetShare::ResetRowsAndAI();   // 0x5E8B60
	auto * const node = new NodeNameType{}; // 0x7C8E17 (0x85), the address constructed (0x53ECB0), then all zeroed
	WideWstring name;
	name.FromNarrow(InitialValues::g_b73e40); // 0x7B7ED0
	Copy_Wide(node->Name, sizeof node->Name / sizeof node->Name[0], name.PeekBuffer()); // 0x7B7100; 0x7CA489

	WOLAPIOptions settings; // both words zeroed
	settings.Read(); // 0x5175F0
	RefCountPtr profileHolder; // rc_ptr<PlayerProfile> (vtable 0x7F3F44); 0x65D430
	if (settings.IsBit1Clear()) { // 0x5176B0
		RefCountPtr loaded;
		PlayerProfile::Load(loaded, InitialValues::g_b73e40); // 0x778A20
		profileHolder.Assign(loaded.Pointer); // 0x65D480; ~RefCountPtr 0x65D460
	} else {
		profileHolder.Assign(HeldProfile.Pointer); // 0xB75E4C
	}
	if (auto const * const profile = static_cast<PlayerProfile const *>(profileHolder.Pointer)) {
		session.SetSide(profile->Country, false); // +0x1C; 0x69B760
		session.SetColor(profile->Color, false);  // +0x20; 0x69B7E0
	}
	Word_164_Of(session) = -1; // 0xA8B39C
	Word_168_Of(session) = -2; // 0xA8B3A0
	node->SetCountry(session.GetChosenSide());  // 0x69B700; 0x696F90
	node->SetColor(session.GetChosenColor());   // 0x69B720; 0x696FC0
	node->SetStartPoint(NodeNameType::Random);  // 0x696FF0
	node->SetTeam(NodeNameType::Random);        // 0x697020
	node->unknown_int_77 = 1; // +0x77
	node->SpectatorFlag = 0;  // +0x6B
	NetShare::ObserverRow = 7; // 0x8316A4
	Game::ObserverMode = control.Observe; // 0xAC10C8
	NetShare::ShowObserverChoices(nullptr); // 0x5EE350
	if (Game::ObserverMode != 0) {
		NetShare::ObserverRow = 0;
		node->SpectatorFlag = 0xFFFFFFFFu;
		node->SetCountry(-3);
	}
	NodeNameType::Array.AddItem(node); // in line: grown by its increment when full
	NetShare::SetOwnRow(0); // 0x5E8DA0
	Copy_Wide(Game::NetworkText, sizeof Game::NetworkText / sizeof Game::NetworkText[0], name.PeekBuffer()); // 0xA8D610

	// The answer's 32 bits compared (`long` is wider on the host). No chat
	// object (see FIX WOLCreateGameNullChat) counts as E_FAIL.
	auto const answer = static_cast<std::uint32_t>(haveChat ? Chat->RequestChannelCreate(&channel) : 0x80004005); // slot +0x1C
	if (answer == 0x800401F8u) {
		NetShare::Message_Box(Text("TXT_BAD_CHANKEY", 0x2E0D), 0, &Service_Pump, false); // 0x84B8D0; 0x5E2CD0; 0x77D710
		Answer_And_Refocus(0x80);
		return false;
	}
	if (answer != 0) {
		NetShare::Message_Box(Text("TXT_CANTCREATE_CHAN", 0x2E13), 0, &Service_Pump, false); // 0x84B8BC
		Answer_And_Refocus(0x80);
		return false;
	}
	WideWstring const creating(Text("GUI:CreatingChannel", 0x2E1B)); // 0x84B8A8; 0x7B66D0
	Show_Wait_Message(4, creating, false);
	Answer_And_Refocus(0x80);
	Show_Wait_Message(4, creating, true);
	int index = -1;
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		if (Game_stricmp(InitialValues::g_b73e40.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; +0x24; 0x7C8D20
			index = i;
			break;
		}
	}
	if (index < 0) {
		return false; // ~WideWstring 0x7B6760, ~RefCountPtr 0x65D460 ...
	}
	// The node's address: a zero network and the user's address as host
	// (ntohl's bytes from the top: the address's bytes as stored), port 0.
	unsigned const host = Platform_SwapBytes32(Users.Items[index].ipaddr); // +0x18; ntohl 0x7C896E (WSOCK32 14)
	unsigned char const network[4] = {};
	unsigned char const station[6] = {static_cast<unsigned char>(host >> 24), static_cast<unsigned char>(host >> 16),
		static_cast<unsigned char>(host >> 8), static_cast<unsigned char>(host), 0, 0};
	IPXAddressClass const address(network, station, 0); // 0x53ECE0
	std::memcpy(node->Address, &address, sizeof address); // +0x28, the 3 words

	int const kindNow = session.unknown_0C;
	if (kindNow != 3 && kindNow != 1 && kindNow != 2) {
		void * const lobby = UI::GetTopDialog(); // 0x775B10
		if (lobby != nullptr) {
			OwnerDraw::DrawCampaignMenuTransition(lobby, false); // 0x6071E0
			Draw_Dialog_Frame(nullptr, true);
		}
		Draw_Dialog_Frame(nullptr, true);
		OwnerDraw::LoadCoopGameSetupArt(); // 0x72CF40
		void * const setup = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC2)),
			&WOL::Host_Setup_Proc, 0); // 0x622650; 0x78F7F0
		MPGameModeClass * const gameMode = session.MPGameMode;
		bool callMode = true;
		if constexpr (Fixes::Enabled) {
			callMode = gameMode != nullptr; // FIX WOLCreateGameNoMode (as above)
		}
		if (callMode) {
			gameMode->vt_entry_9C();
			gameMode->vt_entry_20();
			gameMode->vt_entry_18();
			gameMode->UnfixAlliances(); // slot +0x7C
		}
		Platform::Show_Window(setup, 1); // ShowWindow 0x7E1498
		if (lobby != nullptr) {
			Platform::Show_Window(lobby, 0);
		}
	}
	return true;
}

namespace {

// A match state entered: MatchResult cleared, MatchState and MatchTimeout
// set, MatchStateTime stamped (time, 0x7CA67F).
void Enter_Match_State(int state, int timeout)
{
	WOL::MatchResult = 0;   // 0xB77E14
	WOL::MatchState = state;     // 0xB73A20
	WOL::MatchTimeout = timeout; // 0xB77D70
	WOL::MatchStateTime = static_cast<int>(std::time(nullptr)); // 0xB77A88
}

int const MatchErrorColor = 0x20C0FF;

} // namespace

// gamemd 0x7A1BB0 WOL::Start_Match_Game() (?)
bool WOL::Start_Match_Game()
{
	GamePhase = 0; // 0xB77E28
	NetShare::Init_Network(); // 0x52F3F0
	char text[0x100];
	// strncpy of the whole 0x100 bytes: the copy ends, since nothing writes
	// MatchStartText's last byte (quickmatch.cpp copies at most 0xFF).
	std::strncpy(text, MatchStartText, sizeof text); // 0x7C91D0; 0xB73714
	std::strtok(text, ":"); // 0x7C9CC2; 0x8318B8
	char const * const first = std::strtok(nullptr, ","); // 0x817F70
	for (int i = 0; i < 8; ++i) {
		std::strtok(nullptr, ",");
	}
	char const * const second = std::strtok(nullptr, ",");
	char const * const nick = InitialValues::g_b73e40.PeekBuffer(); // 0xB73E40; 0x7B5400
	if (first == nullptr || second == nullptr
		|| (Game_stricmp(first, nick) != 0 && Game_stricmp(second, nick) != 0)) { // 0x7C8D20
		int const line = first == nullptr || second == nullptr ? 0x70AF : 0x70B9;
		NetShare::Print_To_Chat_Output(MatchErrorColor, Text("WOL:MatchBadParameters", line)); // 0x84D508; 0x5E2700
		Enter_Match_State(3, 20);
		return false;
	}
	Wstring & opponent = InitialValues::g_b76ac4; // 0xB76AC4
	if (Game_stricmp(first, nick) == 0) {
		opponent = second; // 0x7B48D0
		Show_Match_Opponent(); // 0x7A19E0
		NetShare::Print_To_Chat_Output(Sink::ChatColor, Text("WOL:MatchCreatingGame", 0x70C3)); // 0x84D5CC; 0x7EEF28
		GameStartSent = false; // 0xB77DEC
		Enter_Match_State(6, 30);
		if (Create_Game()) { // 0x789B60
			NetShare::Print_To_Chat_Output(Sink::ChatColor, Text("WOL:MatchWaitingForJoin", 0x70C7), second); // 0x84D5B4
			return true;
		}
		NetShare::Print_To_Chat_Output(MatchErrorColor, Text("WOL:MatchErrorCreatingGame", 0x70CE)); // 0x84D598
		Enter_Match_State(2, 30);
		return false;
	}
	opponent = first;
	Show_Match_Opponent();
	Wstring const gameName = Wstring(first) + Wstring("'s_game"); // 0x7B4630; 0x84D590; 0x7B4ED0
	NetShare::Print_To_Chat_Output(Sink::ChatColor, Text("WOL:MatchAttemptingToFindGame", 0x70D5), first); // 0x84D570
	Enter_Match_State(7, 30);
	bool listed = true;
	for (int tries = 1;; ++tries) {
		if (ChannelListRequests.Count != 0 && !Get_Channel_List()) { // 0xB76520; 0x77F120
			listed = false;
			break;
		}
		for (void * const event : Events) { // 0xB73684..0xB736CC
			Reset_Event(event); // ResetEvent 0x7E1178
		}
		int const type = 0x29;
		Debug::Log("Requesting channel list type = %d, ping = %d\n", type, 0); // 0x84A554
		bool failed = false;
		if constexpr (Fixes::Enabled) {
			// FIX WOLMatchListNullChat: the executable asks for the channel
			// list through the chat object unchecked (a fault with none);
			// this counts no chat object as a failed ask.
			failed = Chat == nullptr;
		}
		if (failed || Chat->RequestChannelList(type, 0) != 0) { // 0xAC116C, slot +0x18
			Platform::Set_Event(Events[EventAbort]); // SetEvent 0x7E1234
			listed = false;
			break;
		}
		ChannelListRequests.Insert(type, ChannelListRequests.Count); // 0x7ADB00
		if (!Get_Channel_List()) {
			listed = false;
			break;
		}
		TChannel channel; // the 0x43 words zeroed
		for (int i = 0; i < Channels.Count; ++i) { // 0xB76AE0
			channel = Channels.Items[i]; // the 0x43 words copied; 0xB76AE8
			if (Game_stricmp(channel.name, gameName.PeekBuffer()) == 0) { // +0x34
				if (!Join_Game(&channel, false)) { // 0x789960
					NetShare::Print_To_Chat_Output(MatchErrorColor, Text("WOL:MatchErrorJoiningGame", 0x70EB)); // 0x84D520
					return false;
				}
				NetShare::Print_To_Chat_Output(Sink::ChatColor, Text("WOL:MatchJoinedGame", 0x70E3), first); // 0x84D53C
				Enter_Match_State(9, 90);
				return true;
			}
		}
		Pump(); // 0x77F900
		Platform::Sleep_For(100); // Sleep 0x7E11F0
		if (tries >= 30) {
			break;
		}
	}
	NetShare::Print_To_Chat_Output(MatchErrorColor, Text("WOL:MatchGameChannelNotFound", listed ? 0x70F3 : 0x70D9), first); // 0x84D550
	if (listed) {
		Enter_Match_State(2, 30);
	} else {
		Enter_Match_State(3, 20);
	}
	return false;
}
