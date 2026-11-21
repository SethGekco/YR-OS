// The channel's users (wol/channelusers.h), wave 20b (upper range);
// User_Left and its helpers wave 21w.

#include "wol/channelusers.h"

#include "audio/vocclass.h"
#include "game/initialvalues.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"

#include <cstdarg>
#include <cstddef>
#include <cstdlib>
#include <cstring>

WideChar const * WOL::LobbyNames[8] = {};
int WOL::RowPings[8] = {};
int WOL::ChannelJoinPending = 0;
int WOL::JoinLobbyNow = 0;
int WOL::LobbyNumber = 0;          // 0xB77DD4
char WOL::KickedChannelName[64] = {}; // 0xB785C0

namespace {

// The chat colour the online code passes (the word at 0x7EEF28).
int const ChatColor = -1;

void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args); // 0x7CA564
	va_end(args);
}

// The session's string at +0x8AA (0xA8BAE2; inside YRpp's unknown_8AA)
// emptied. MERGE: that member is not declared in session/sessionclass.h
// yet (another agent's header; NEEDS); until it is, nothing is written.
template<class Session>
void Clear_Session_8AA(Session & session)
{
	if constexpr (requires { session.unknown_8AA[0] = 0; }) {
		session.unknown_8AA[0] = 0;
	} else {
		(void)session;
	}
}

// The ping level GDlgSupp::ShowPing draws for `ping`.
int Ping_Level(int ping)
{
	if (ping < 0) {
		return -1;
	}
	if (ping < 300) {
		return 0;
	}
	if (ping < 500) {
		return 1;
	}
	return 2;
}

// The local user's half of User_Left (the executable's code after the
// flags test, inline there).
void Local_User_Left()
{
	using namespace WOL;
	SessionClass & session = SessionClass::Instance;
	Debug::Log("Local user leaving channel\n"); // 0x84B3BC
	if (GamePhase != 0) { // 0xB77E28
		Debug::Log("Local user leaving channel after game start\n"); // 0x84B38C
	}
	WideChar text[64] = {}; // 128 bytes
	CharToWideString(text, Channel.name, -1); // 0x735060; +0x34, 0xB76B44 (17 bytes: fits)
	if (std::strncmp(Channel.name, "Lob_41_", 7) == 0) { // 0x7CA610; 0x84A214
		long const number = std::atol(Channel.name + 7); // 0x7C9B72
		long const lobby = number / 8;  // C division, toward zero
		long const index = number % 8;  // C remainder, negative for a negative number
		// Deliberate guard: a negative number reads the word before
		// LobbyNames in the executable; here the text stays the channel's
		// name.
		if (index >= 0) {
			if (lobby == 0) {
				Format(text, 64, u"%s", LobbyNames[index]); // 0x8240B4; 0xB73E1C
			} else {
				Format(text, 64, u"%s %d", LobbyNames[index], static_cast<int>(lobby + 1)); // 0x84A788
			}
		}
	}
	if (session.unknown_0C != 3 && session.unknown_0C != 1 && session.unknown_0C != 2) { // 0xA8B244
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_YOULEFT", 0x244C), text); // 0x5E2700
	}
	ChannelJoinPending = 0; // 0xB77DD0
	Debug::Log("Channel Leave \n"); // 0x84B370
	std::memset(static_cast<void *>(&Channel), 0, sizeof(Channel)); // 0x43 words at 0xB76B10
	std::memset(static_cast<void *>(GameSeats), 0, sizeof(GameSeats)); // 0x250 words at 0xB76E40
	Users.Count = 0; // 0xB77900: only the count, the block kept
	HostingGame = 0; // 0xB77E4C
	if (void * const dialog = UI::FindDialog(0xC4)) { // 0x775940
		AwaitedAnswers &= ~0x40u; // 0xB77DC8
		if (AwaitedAnswers == 0) {
			UI::CloseDialog(dialog, 0); // 0x7757E0
		}
	}
	if (void * const input = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(input); // 0x7E13CC
	}
	session.Config.MapDescription[0] = 0; // +0xEA, 0xA8B322 (a word)
	++session.Suspended;                  // +0x287C, 0xA8DAB4
	session.unknown_8CC = 0;              // 0xA8BB04
	Clear_Session_8AA(session);           // 0xA8BAE2
	void * const lobby = UI::FindDialog(0x113);
	if (lobby != nullptr && ChatMuted) { // 0xB77DC1
		Platform::Show_Window(lobby, 0); // 0x7E1498
		OwnerDraw::SetNeedsControlImage(lobby, 1); // 0x60F760
	}
	// The guest's setup dialog (0xC9), then the host's (0xC2): the same
	// code twice in the executable, only the mode-5 log line and the flag
	// differ. A missing lobby in the 0xC2 pass of mode 4 jumps straight to
	// the end, which the lobby test below does as well.
	for (int const value : {0xC9, 0xC2}) {
		void * const dialog = UI::FindDialog(value);
		if (dialog == nullptr) {
			continue;
		}
		UI::CloseDialog(dialog, 2);
		OwnerDraw::UnloadCoopGameSetupArt(); // 0x72CF90
		Platform::Show_Window(dialog, 0);
		OwnerDraw::SetNeedsControlImage(dialog, 1);
		if (session.unknown_0C == 4) {
			if (ChatMuted) {
				if (lobby != nullptr) {
					Platform::Show_Window(lobby, 0);
					OwnerDraw::SetNeedsControlImage(lobby, 1);
				}
			} else {
				Join_Best_Lobby(); // 0x788A30 (CL zeroed, not read)
				if (lobby != nullptr) {
					Platform::Post_Message(lobby, 0x593, 0, 0); // 0x7E14AC
				}
			}
		} else if (session.unknown_0C == 5) {
			if (value == 0xC9) {
				Debug::Log("Setting g_JoinLobbyNow, Guest\n"); // 0x84B350
				JoinLobbyNow = 1; // 0xB77DD8
			} else {
				Debug::Log("Setting g_JoinLobbyNow, Host\n"); // 0x84B330
			}
		}
	}
	if (lobby != nullptr) {
		if (!ChatMuted) {
			Platform::Show_Window(lobby, 5);
			OwnerDraw::SetNeedsControlImage(lobby, 0);
		}
		Refresh_Channel_List(); // 0x781480
	}
	--session.Suspended;
}

} // namespace

// gamemd 0x785740 WOL::User_Left(TUser *) (?)
void WOL::User_Left(TUser * user)
{
	SessionClass & session = SessionClass::Instance;
	char const * const name = user->name; // +0x24
	// Dead in the executable: this computer's nick (0xB73E40, 0x7B5400)
	// compared with the name (_stricmp 0x7C8D20), the answer unused.
	(void)Game_stricmp(InitialValues::g_b73e40.PeekBuffer(), name);
	if (Channel.type != 0) { // 0xB76B10
		VocClass::PlayGlobal(RulesClass::Instance->PlayerLeft, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0, +0x6BC
	}
	if ((user->flags & 0x8000) != 0) { // +0x00
		Local_User_Left();
		return;
	}

	if (GamePhase == 2) { // 0xB77E28
		Debug::Log("other player leaving channel after Game Started\n"); // 0x84B2FC
		return;
	}
	// The user's row: its ping shown as none. The names compared byte by
	// byte, case-sensitive (strcmp inlined).
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (node == nullptr) {
			continue;
		}
		if (std::strcmp(WideToCharRing(node->Name), name) == 0) { // 0x7350C0
			if (void * const lobby = NetShare::Lobby_Dialog()) { // 0x5E26C0
				GDlgSupp::ShowPing(lobby, row, -1); // 0x4E34A0
			}
			break;
		}
	}
	int index = 0;
	bool found = false;
	for (; index < Users.Count; ++index) { // 0xB77900
		TUser copy;
		Users.Get(&copy, index); // inline: the 0x1B words copied
		if (Game_stricmp(copy.name, name) == 0) { // 0x7C8D20
			found = true;
			break;
		}
	}
	if (found) {
		Users.Remove(index); // inline there: List<TUser> as 0x7ACD60 (the shrink below a third)
		if (Channel.type != 0) {
			// The seats after the user's moved down one; the last kept.
			// Deliberate guard: an index past the seats gives the
			// executable's memmove a negative length.
			if (index < 15) {
				std::memmove(static_cast<void *>(&GameSeats[index]), static_cast<void const *>(&GameSeats[index + 1]),
					static_cast<std::size_t>(15 - index) * sizeof(GameSeat)); // 0x7CA090; 0x8AC - index * 0x94
			}
			if (GamePhase != 2) {
				for (int seat = 1; seat < 16; ++seat) { // 0xB76EF4 .. 0xB777A0
					GameSeats[seat].Accepted = 0; // +0x20
					Platform::Enable_Window(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), 1); // 0x7E14A8; 0x7E14A0
				}
				if (HostingGame == 0) { // 0xB77E4C
					NetShare::EnableOwnRow(UI::FindDialog(0xC9), true); // 0x5EDDE0
				}
				NetShare::ResetOtherMarks(); // 0x5E9850
			}
		}
		if (index == 0) {
			if (Channel.type == 0) {
				Refresh_Lobby_Lists(0, false); // 0x783C80
				return;
			}
			if (HostingGame == 0) {
				// The host gone: the guest leaves too. Deliberate guard:
				// the executable calls through a null Chat.
				if (Chat != nullptr) {
					Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
				}
			}
		}
	}
	if (Channel.type != 0) {
		NetShare::FreeRowOfName(name); // 0x5E9340
		for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
			if (Game_stricmp(WideToCharRing(NodeNameType::Array.Items[i]->Name), name) != 0) { // 0xA8DA78
				continue;
			}
			NodeNameType * const node = NodeNameType::Array.Items[i];
			NodeNameType::Array.RemoveItem(i); // inline
			session.Remove_Port(i); // 0x69BBF0
			::operator delete(static_cast<void *>(node)); // 0x7C8B3D
			break;
		}
		for (int row = 0; row < 8; ++row) {
			NodeNameType const * const node = session.PlayerRowNodes[row];
			if (node == nullptr || !NetShare::IsPlayerNode(node)) { // 0x5E93F0
				RowPings[row] = -1; // 0xB76440
			}
			// A row without a node hands Got_Ping a null name (0x7350C0
			// answers null for it).
			Got_Ping(node != nullptr ? WideToCharRing(node->Name) : nullptr, RowPings[row]); // 0x7A0EA0
		}
		if (HostingGame != 0) {
			NetShare::ResetOtherMarks();
			Send_Slot_List(); // 0x77DB90
			NetShare::Send_Game_Options(true, true); // 0x5E32D0
			if (UI::GetTopDialogValue() == 0x6B) { // 0x775B20
				void * const dialog = UI::GetTopDialog(); // 0x775B10
				std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x188, 0, 0); // LB_GETCURSEL; 0x7E1490
				if (selected != -1) {
					auto * const mode = reinterpret_cast<MPGameModeClass *>(Platform::Send_Dialog_Item_Message(dialog,
						0x6EB, 0x199, static_cast<std::uintptr_t>(selected), 0)); // LB_GETITEMDATA
					if (mode != nullptr) {
						mode->vt_entry_90(); // slot +0x90
						Refresh_Lobby_Lists(0, false);
						return;
					}
				}
			} else if (session.MPGameMode != nullptr) { // +0x04, 0xA8B23C
				session.MPGameMode->vt_entry_90();
			}
		}
	}
	Refresh_Lobby_Lists(0, false); // 0x783C80 (ECX 0, DL 0)
}

// gamemd 0x77DB90 WOL::Send_Slot_List() (?)
void WOL::Send_Slot_List()
{
	char list[256];
	std::strcpy(list, "L"); // 0x84A480, inline
	for (int row = 0; row < 8; ++row) {
		NodeNameType * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		Wstring text; // 0x7B4620
		if (NetShare::IsPlayerNode(node)) { // 0x5E93F0
			WideWstring const wide(node->Name); // 0x7B66D0
			Wstring narrow;
			narrow.FromWide(wide); // 0x7B7F90
			text = narrow; // 0x7B4940
		} else {
			text = NetShare::PlaceholderCode(node); // 0x5EDEF0
		}
		// strncat (0x7CB550) with 0x100 each, past the buffer in the
		// executable only for a list over 255 characters (eight rows of at
		// most 20 do not make one). Deliberate guard: the list is cut at 255
		// characters.
		std::strncat(list, text.PeekBuffer(), sizeof(list) - 1 - std::strlen(list)); // 0x7B5400
		std::strncat(list, ",", sizeof(list) - 1 - std::strlen(list)); // 0x817F70
	}
	// Deliberate guard: the executable calls through a null Chat.
	if (Chat != nullptr) {
		Chat->RequestPublicGameOptions(list); // 0xAC116C, slot +0x3C
	}
}

// gamemd 0x7A0EA0 WOL::Got_Ping(char const *, int) (?)
void WOL::Got_Ping(char const * name, int ping)
{
	Debug::Log("Got ping from gameoptions.  name = %s, ping = %d\n", name, ping); // 0x84D1F8
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (node == nullptr) {
			continue;
		}
		// Deliberate guard: the executable compares through a null name
		// (User_Left hands one for an empty row); no row matches it here.
		if (name == nullptr || std::strcmp(WideToCharRing(node->Name), name) != 0) { // 0x7350C0; inline
			continue;
		}
		RowPings[row] = ping; // 0xB76440
		if (void * const lobby = NetShare::Lobby_Dialog()) { // 0x5E26C0
			GDlgSupp::ShowPing(lobby, row, Ping_Level(ping)); // 0x4E34A0
		}
	}
}

// gamemd 0x77E820 WOL::Read_Comma_Fields(char *, int &, int &, int &, int &, int &, Wstring &) (?)
void WOL::Read_Comma_Fields(char * text, int & first, int & second, int & third, int & fourth, int & fifth,
	Wstring & last)
{
	auto number = [](char const * token) {
		return token != nullptr ? std::atoi(token) : 0; // 0x7C9B72
	};
	first = number(std::strtok(text, ","));     // 0x7C9CC2; 0x817F70
	second = number(std::strtok(nullptr, ","));
	third = number(std::strtok(nullptr, ","));
	fourth = number(std::strtok(nullptr, ","));
	fifth = number(std::strtok(nullptr, ","));
	last = std::strtok(nullptr, ","); // 0x7B48D0: null gives the empty text
}

// gamemd 0x77EF90 WOL::Request_Channel_List(int, bool) (?)
bool WOL::Request_Channel_List(int type, bool ping)
{
	Debug::Log("Requesting channel list type = %d, ping = %d\n", type, static_cast<int>(ping)); // 0x84A554
	// Deliberate guard: no chat object is a failed request (the executable
	// calls through null).
	if (Chat == nullptr || Chat->RequestChannelList(type, ping) != 0) { // 0xAC116C, slot +0x18
		return false;
	}
	ChannelListRequests.Insert(type, ChannelListRequests.Count); // inline; 0xB76520
	return true;
}

// gamemd 0x7A0E50 WOL::Show_Row_Pings() (?)
void WOL::Show_Row_Pings()
{
	SessionClass const & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (node == nullptr || !NetShare::IsPlayerNode(node)) { // 0x5E93F0
			RowPings[row] = -1; // 0xB76440
		}
		// 0x7350C0 answers null for a row without a node.
		Got_Ping(node != nullptr ? WideToCharRing(node->Name) : nullptr, RowPings[row]); // 0x7A0EA0
	}
}

// gamemd 0x7A28B0 WOL::Kick_User(WideChar const *) (?)
void WOL::Kick_User(WideChar const * name)
{
	if (name == nullptr) {
		return;
	}
	Wstring narrow;
	narrow.FromWide(WideWstring(name)); // 0x7B66D0; 0x7B7F90
	TUser copy; // only its flags zeroed there
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		Users.Get(&copy, i); // inline: the 0x1B words copied
		if (Game_stricmp(narrow.PeekBuffer(), copy.name) == 0) { // 0x7B5440; 0x7C8D20
			// Deliberate guard: the executable calls through a null Chat.
			if (Chat != nullptr) {
				Chat->RequestUserKick(&copy); // 0xAC116C, slot +0x54
			}
			return;
		}
	}
}

// pending 0x783C80 WOL::Refresh_Lobby_Lists(int, bool) (?)
void WOL::Refresh_Lobby_Lists(int keep, bool flag)
{
	Pending::Call<void>(0x783C80, keep, flag);
}

// pending 0x781480 WOL::Refresh_Channel_List() (?)
void WOL::Refresh_Channel_List()
{
	Pending::Call<void>(0x781480);
}

// pending 0x788A30 WOL::Join_Best_Lobby() (?)
int WOL::Join_Best_Lobby()
{
	return Pending::Call<int>(0x788A30);
}
