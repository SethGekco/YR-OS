// The channel's users (wol/channelusers.h), wave 20b (upper range);
// User_Left and its helpers wave 21w.

#include "wol/channelusers.h"

#include "audio/vocclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "mix/mixfileclass.h"
#include "ini/cciniclass.h"
#include "file/ccfileclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/qsort.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "wol/sinkjoin.h"
#include "wol/lobbylist.h"
#include "wol/waitdialog.h"
#include "wol/wdt.h"

#include <cstdarg>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

WideChar const * WOL::LobbyNames[8] = {};
int WOL::RowPings[8] = {};
int WOL::ChannelJoinPending = 0;
int WOL::unknown_84A210 = 1; // 0x84A210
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
// emptied.
void Clear_Session_8AA(SessionClass & session)
{
	session.unknown_8AA[0] = 0;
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
		// A negative number reads a word before LobbyNames (quirk kept: the
		// remainder is negative there).
		bool named = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLLobbyNameNegative (see User_Left 0x785740): the
			// channel's name kept.
			named = index >= 0;
		}
		if (named) {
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
				Join_Best_Lobby(false); // 0x788A30 (CL zeroed: passed on to 0x788180)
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
		// FIX WOLLobbyNameNegative: the executable formats the word before
		// LobbyNames (0xB73E1C) as the name for a negative lobby number,
		// data C++ cannot reproduce; this keeps the channel's name.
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
			// The seats after the user's moved down one; the last kept
			// (memmove of 0x8AC - index * 0x94 bytes: quirk kept, past the
			// 16th user the length is negative, a count past 2 GB).
			bool shift = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLUserLeftSeatShift: the executable's memmove takes a
				// negative length (a count past 2 GB, a fault) for a user past
				// the 16th; this moves nothing for it.
				shift = index < 15;
			}
			if (shift) {
				std::memmove(static_cast<void *>(&GameSeats[index]), static_cast<void const *>(&GameSeats[index + 1]),
					static_cast<std::size_t>(static_cast<unsigned>((15 - index) * static_cast<int>(sizeof(GameSeat))))); // 0x7CA090; 0x8AC - index * 0x94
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
				// The host gone: the guest leaves too.
				bool leave = true;
				if constexpr (Fixes::Enabled) {
					// FIX WOLUserLeftNullChat: the executable asks the chat
					// object to leave unchecked (a fault with none); this
					// skips it.
					leave = Chat != nullptr;
				}
				if (leave) {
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
		// strncat (0x7CB550) with 0x100 each, past the buffer for a list
		// over 255 characters (quirk kept; eight rows of at most 20 do not
		// make one).
		if constexpr (Fixes::Enabled) {
			// FIX WOLSlotListBound: the executable's strncat counts 0x100 for
			// each part, so a list over 255 characters runs past its 256
			// stack bytes; this cuts the list at 255.
			std::strncat(list, text.PeekBuffer(), sizeof(list) - 1 - std::strlen(list)); // 0x7B5400
			std::strncat(list, ",", sizeof(list) - 1 - std::strlen(list)); // 0x817F70
		} else {
			std::strncat(list, text.PeekBuffer(), 0x100); // 0x7B5400
			std::strncat(list, ",", 0x100); // 0x817F70
		}
	}
	bool send = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLSlotListNullChat: the executable sends the list through
		// the chat object unchecked (a fault with none); this skips it.
		send = Chat != nullptr;
	}
	if (send) {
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
		// strcmp in line: a null name (User_Left and Show_Row_Pings hand
		// one for an empty row) is read through, a fault (quirk kept).
		if constexpr (Fixes::Enabled) {
			// FIX WOLGotPingNullName: the executable compares each row's name
			// with a null name through address 0; this matches no row.
			if (name == nullptr) {
				continue;
			}
		}
		if (std::strcmp(WideToCharRing(node->Name), name) != 0) { // 0x7350C0; inline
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
	bool failed = false;
	if constexpr (Fixes::Enabled) {
		// FIX WOLChannelListNullChat: the executable asks for the list
		// through the chat object unchecked (a fault with none); this counts
		// no chat object as a failed request.
		failed = Chat == nullptr;
	}
	if (failed || Chat->RequestChannelList(type, ping) != 0) { // 0xAC116C, slot +0x18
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
			bool kick = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLKickNullChat: the executable asks for the kick
				// through the chat object unchecked (a fault with none); this
				// skips it.
				kick = Chat != nullptr;
			}
			if (kick) {
				Chat->RequestUserKick(&copy); // 0xAC116C, slot +0x54
			}
			return;
		}
	}
}

// gamemd 0x7A2830 WOL::Kick_User(Wstring &) (?)
void WOL::Kick_User(Wstring & name)
{
	TUser copy; // only its flags zeroed there
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900, read each round
		Users.Get(&copy, i); // inline: the 0x1B words copied
		if (Game_stricmp(name.PeekBuffer(), copy.name) == 0) { // 0x7B5440; 0x7C8D20
			bool kick = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLKickNarrowNullChat: the executable asks for the kick
				// through the chat object unchecked (a fault with none); this
				// skips it.
				kick = Chat != nullptr;
			}
			if (kick) {
				Chat->RequestUserKick(&copy); // 0xAC116C, slot +0x54
			}
			return;
		}
	}
}

// gamemd 0x7A0D10 WOL::Request_User_Pings() (?)
void WOL::Request_User_Pings()
{
	if (GamePhase != 0) { // 0xB77E28
		return;
	}
	TUser copy; // zeroed (0x1B words)
	int handle = 0;
	int const count = Users.Count; // 0xB77900, read once
	for (int i = 0; i < count; ++i) {
		if (i < Users.Count) {
			copy = Users.Items[i]; // 0xB77908
		}
		Debug::Log("Requesting ping for %s at %s\n", copy.name, Address_Text(copy.ipaddr)); // 0x84ACE0; 0x4068E0, 0x7C8986
		bool haveNetUtil = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLRequestUserPingsNullNetUtil: the executable asks for the
			// users' pings through a null utility object; this asks nothing
			// then.
			haveNetUtil = NetUtil != nullptr;
		}
		if (haveNetUtil) {
			NetUtil->RequestPing(Address_Text(copy.ipaddr), 1000, &handle); // 0xAC1170, slot +0x18
		}
	}
}

// gamemd 0x7A0DD0 WOL::Clear_User_Ping(TUser const *) (?)
void WOL::Clear_User_Ping(TUser const * user)
{
	if (user == nullptr) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (node == nullptr) {
			continue;
		}
		if (std::strcmp(WideToCharRing(node->Name), user->name) == 0) { // 0x7350C0; +0x24
			if (void * const lobby = NetShare::Lobby_Dialog()) { // 0x5E26C0
				GDlgSupp::ShowPing(lobby, row, -1); // 0x4E34A0
			}
			return;
		}
	}
}

int WOL::ChannelSortMode = 0;          // 0xB77E44
bool WOL::ChannelListRefreshed = false; // 0xB77E74
int WOL::ChannelNameColumn = 0;        // 0xB77A8C
int WOL::ChannelKindColumn = 0;        // 0xB778D0
int WOL::ChannelPasswordColumn = 0;    // 0xB778CC
int WOL::ChannelLockColumn = 0;        // 0xB76AF4
int WOL::ChannelPingColumn = 0;        // 0xB7643C

// gamemd 0x781130 WOL::Channel_Hidden(TChannel const *, int, int, int) (?)
bool WOL::Channel_Hidden(TChannel const * channel, int group, int observerOpen, int observerTaken)
{
	int const mode = ChannelSortMode; // 0xB77E44
	bool const internet = SessionClass::Instance.GameMode == 4; // 0xA8B238
	bool passes = false;
	switch (mode) {
	case 2:
	case 3:
		passes = (channel->flags & 0x100) != 0; // +0x1C
		break;
	case 4:
	case 5:
		passes = observerOpen != 0 || observerTaken != 0;
		break;
	case 6:
	case 7:
		passes = (channel->reserved & 0x600) != 0; // +0x20
		break;
	case 8:
	case 9:
		passes = channel->tournament != 0; // +0x14
		break;
	case 10:
	case 11:
		passes = internet && (channel->reserved & 0x100) != 0;
		break;
	case 12:
	case 13:
		passes = internet && (channel->tournament != 0 || (channel->reserved & 0x100) != 0);
		break;
	default:
		return false;
	}
	// Quirk kept: 12 and 13 take their groups the other way round from
	// the other pairs.
	bool const passingFirst = ((mode & 1) == 0) != (mode >= 12);
	if (group == 0) {
		return passes != passingFirst;
	}
	if (group == 1) {
		return passes == passingFirst;
	}
	return false;
}

namespace {

using WOL::ChannelOrder;

// A cell sent to `column` of `row` (the owner-draw message 0x4A8).
void Send_Cell(void * list, int column, int row, NetShare::ListCell * cell)
{
	std::uintptr_t const where = (static_cast<std::uintptr_t>(row) & 0xFFFF) << 16
		| (static_cast<std::uintptr_t>(column) & 0xFFFF);
	Platform::Send_Message(list, 0x4A8, where, reinterpret_cast<std::intptr_t>(cell)); // 0x7E14A4
}

// The empty wide string at 0x887734.
WideChar const EmptyText[1] = {0};

} // namespace

// The channel list's comparator: the lower ping first, no ping (-1)
// after every other.
// gamemd 0x781380 WOL::Ping_Ascending(void const *, void const *) (?)
int WOL::Ping_Ascending(void const * left, void const * right)
{
	int const a = static_cast<ChannelOrder const *>(left)->Latency;
	int const b = static_cast<ChannelOrder const *>(right)->Latency;
	if (a < b) {
		return a == -1 ? 1 : -1; // inc, neg, sbb, and 0xFE, inc
	}
	if (a > b) {
		return b == -1 ? -1 : 1; // inc, neg, sbb, and 2, dec
	}
	return 0;
}

// Mode 15's: the higher ping first.
// gamemd 0x7813B0 WOL::Ping_Descending(void const *, void const *) (?)
int WOL::Ping_Descending(void const * left, void const * right)
{
	int const a = static_cast<ChannelOrder const *>(left)->Latency;
	int const b = static_cast<ChannelOrder const *>(right)->Latency;
	if (a < b) {
		return 1;
	}
	return a == b ? 0 : -1; // setle, dec
}

// The executable's out-of-line copy of Refresh_Channel_List's table fill
// and sort (no caller). Channels.Count is read once; each entry's ping
// is the latency (+0x28) of a zeroed record refreshed only while the
// place is in range.
// gamemd 0x7813E0 WOL::Sort_Channel_Order(ChannelOrder *, bool) (?)
void WOL::Sort_Channel_Order(ChannelOrder * order, bool ascending)
{
	int const count = Channels.Count; // 0xB76AE0
	TChannel channel{};               // 0x43 words zeroed
	for (int i = 0; i < count; ++i) {
		if (i >= 0 && i < Channels.Count) {
			channel = Channels.Items[i]; // 0xB76AE8
		}
		order[i].Index = i;
		order[i].Latency = channel.latency; // +0x28
	}
	CRT_qsort(order, static_cast<std::size_t>(count), sizeof(ChannelOrder),
		ascending ? &Ping_Ascending : &Ping_Descending); // 0x7C8B48; 0x781380 / 0x7813B0
}

// The executable's out-of-line copy of the re-add by UserSortMode that
// the chat sink's handlers make in line (no caller): mode 1 by name
// descending, 2 and 3 by rung ascending and descending, 4 and 5 by clan,
// anything else by name ascending (tail jumps, `user` passed on in ECX).
// gamemd 0x783070 WOL::Add_User_By_Sort_Mode(TUser const *) (?)
void WOL::Add_User_By_Sort_Mode(TUser const * user)
{
	switch (UserSortMode) { // 0xB77E48
	case 1:
		Add_User_Sorted(user, false); // 0x781FB0
		return;
	case 2:
		Add_User_By_Rung(user, true); // 0x782320
		return;
	case 3:
		Add_User_By_Rung(user, false);
		return;
	case 4:
		Add_User_By_Clan(user, true); // 0x782BB0
		return;
	case 5:
		Add_User_By_Clan(user, false);
		return;
	default:
		Add_User_Sorted(user, true);
		return;
	}
}

// gamemd 0x781480 WOL::Refresh_Channel_List() (?)
void WOL::Refresh_Channel_List()
{
	void * const dialog = UI::FindDialog(0x113); // 0x775940
	if (dialog == nullptr) {
		return;
	}
	void * const list = Platform::Get_Dialog_Item(dialog, 0x6EE); // 0x7E14A8
	if (list == nullptr) {
		return;
	}
	Wstring selectedText; // 0x7B4620
	std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
	if (selected != -1) {
		OwnerDraw::Get_List_Item_Text(list, static_cast<int>(selected), &selectedText); // 0x623F00
	}
	Wstring topText;
	std::intptr_t const top = Platform::Send_Message(list, 0x18E, 0, 0); // LB_GETTOPINDEX
	if (top != -1) {
		OwnerDraw::Get_List_Item_Text(list, static_cast<int>(top), &topText);
	}
	Platform::Send_Message(list, 0x49D, 0, 1);
	ChannelListRefreshed = true; // 0xB77E74
	Platform::Send_Message(list, 0x184, 0, 0); // LB_RESETCONTENT

	int const count = Channels.Count; // 0xB76AE0
	int const mode = ChannelSortMode; // 0xB77E44
	int const groups = mode >= 2 && mode <= 13 ? 2 : 1;
	// Modelling: the executable's block (operator new 0x7C8E17) can come
	// back null when memory runs out, which sets ChannelSortMode to 0 and
	// then fills through the null pointer; the host's allocation does not
	// answer null (no mod can make memory run out here).
	std::vector<ChannelOrder> order(static_cast<std::size_t>(count > 0 ? count : 0));
	for (int i = 0; i < count; ++i) {
		order[static_cast<std::size_t>(i)] = ChannelOrder{i, Channels.Items[i].latency}; // +0x28
	}
	CRT_qsort(order.data(), order.size(), sizeof(ChannelOrder),
		ChannelSortMode == 0xF ? &Ping_Descending : &Ping_Ascending); // 0x7C8B48; 0x7813B0, 0x781380

	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	for (int round = 0; round < 2; ++round) {
		for (int group = 0; group < groups; ++group) {
			for (int i = 0; i < count; ++i) {
				int place = i;
				if (ChannelSortMode == 1) {
					place = count - 1 - i;
				} else if (ChannelSortMode != 0) {
					int const sorted = order[static_cast<std::size_t>(i)].Index;
					if (sorted >= 0 && sorted < count) {
						place = sorted;
					}
				}
				TChannel channel; // zeroed for each row
				if (place >= 0 && place < Channels.Count) {
					channel = Channels.Items[place];
				}
				if (session.GameMode == 4 && ((channel.reserved >> 11 & 1) != 0 || (channel.reserved >> 12 & 1) != 0)) {
					continue;
				}
				// strncpy (0x7C91D0) of up to 0x80 bytes from the ExInfo:
				// quirk kept, a field with no NUL is read on past its end
				// (past the channel's copy on the stack).
				char text[0x84] = {};
				std::size_t field = 0x80;
				if constexpr (Fixes::Enabled) {
					// FIX WOLChannelExInfoBound: the executable reads an ExInfo
					// with no NUL on past the field and the channel's copy (stack
					// data C++ cannot reproduce); this copies the field alone.
					field = sizeof channel.exInfo;
				}
				std::strncpy(text, channel.exInfo, field);
				int build = 0;
				int checks = 0;
				int computers = 0;
				int observerTaken = 0;
				int observerOpen = 0;
				Wstring scenario; // 0x7B4620; 0x7B46F0
				Read_Comma_Fields(text, build, checks, computers, observerTaken, observerOpen, scenario); // 0x77E820
				int const users = channel.currentUsers - observerTaken + computers; // +0x0C
				int const limit = channel.maxUsers - (observerTaken != 0 || observerOpen != 0 ? 1 : 0); // +0x08
				bool open = users != limit;
				if (Game::ObserverMode != 0) { // 0xAC10C8
					open = observerOpen != 0 && observerTaken == 0;
				}
				if (open != (round == 0)) {
					continue;
				}
				if (Channel_Hidden(&channel, group, observerOpen, observerTaken)) { // 0x781130
					continue;
				}
				WideChar line[0x80];
				Format(line, 0x80, u"%hs %d/%d", channel.name, users, limit); // 0x84A724
				int const row = static_cast<int>(Platform::Send_Message(list, 0x4C7, static_cast<std::uintptr_t>(-1),
					reinterpret_cast<std::intptr_t>(channel.name))); // +0x34
				Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(row), place); // LB_SETITEMDATA

				alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
				NetShare::ListCell * const cell = OwnerDraw::Construct_List_Cell(storage); // 0x600630
				// The name with the counts, grey (the word at 0x7EEF48) when
				// full, else -1 (0x7EEF28).
				cell->Kind = 1;
				cell->Label.Set(line); // 0x7B7600
				cell->Text.Set(EmptyText); // 0x887734
				bool grey = users == limit;
				if (Game::ObserverMode != 0) {
					grey = observerOpen == 0 || observerTaken != 0;
				}
				cell->Color = grey ? 0x808080 : ChatColor;
				Send_Cell(list, ChannelNameColumn, row, cell); // 0xB77A8C
				// The game's kind.
				cell->Kind = 2;
				cell->Text.Set(EmptyText);
				char const * picture = "gt18.pcx"; // 0x836070
				WideChar const * caption = EmptyText;
				if (session.GameMode == 4) {
					if ((channel.reserved & 0x100) != 0) {
						picture = "wolclan.pcx"; // 0x83609C
						caption = StringTable::LoadString("TXT_BATTLECLAN_GAME", nullptr, "D:\\ra2mdpost\\wonline.cpp",
							0xD17); // 0x734E60; 0x84A710, 0x84A430
					} else if (channel.tournament != 0) {
						picture = "woltrny.pcx"; // 0x8360D0
						caption = StringTable::LoadString("TXT_TOURNAMENT_GAME", nullptr, "D:\\ra2mdpost\\wonline.cpp",
							0xD1C); // 0x84A6FC
					}
				}
				cell->Image = PCX::Instance.GetSurface(picture, nullptr); // 0xAC4848; 0x6BA140
				cell->Text.Set(caption);
				Send_Cell(list, ChannelKindColumn, row, cell); // 0xB778D0
				// The password.
				cell->Kind = 2;
				cell->Text.Set(EmptyText);
				if ((channel.flags & 0x100) != 0) {
					cell->Image = PCX::Instance.GetSurface("wolpriv.pcx", nullptr); // 0x8360A8
					cell->Text.Set(StringTable::LoadString("TXT_GAME_PASSWORD", nullptr, "D:\\ra2mdpost\\wonline.cpp",
						0xD2A)); // 0x84A6E8
				} else {
					cell->Kind = 0;
					cell->Text.Set(EmptyText);
				}
				Send_Cell(list, ChannelPasswordColumn, row, cell); // 0xB778CC
				// The resource lock or the observer seat (the picture before
				// stays with kind 0).
				cell->Kind = 0;
				cell->Label.Set(EmptyText);
				cell->Text.Set(EmptyText);
				bool const seatOpen = observerTaken == 0 && observerOpen != 0;
				char const * lock = nullptr;
				if ((channel.reserved & 0x600) != 0) {
					lock = seatOpen ? "wolrslkob.pcx" : "wolreslk.pcx"; // 0x83608C, 0x835D14
				} else if (seatOpen) {
					lock = "wolob.pcx"; // 0x831DDC
				}
				if (lock != nullptr) {
					cell->Kind = 2;
					cell->Image = PCX::Instance.GetSurface(lock, nullptr);
				}
				Send_Cell(list, ChannelLockColumn, row, cell); // 0xB76AF4
				// The ping.
				if (channel.latency == -1) {
					cell->Kind = 1;
					cell->Label.Set(u"???"); // 0x84A6E0
				} else {
					cell->Extra = channel.latency;
					cell->Kind = 3;
				}
				WideChar ping[0x80];
				Format(ping, 0x80, StringTable::LoadString("WOL:GamePing", nullptr, "D:\\ra2mdpost\\wonline.cpp", 0xD52),
					channel.latency); // 0x84A6D0
				cell->Text.Set(ping);
				Send_Cell(list, ChannelPingColumn, row, cell); // 0xB7643C
				cell->~ListCell(); // 0x7B6760 twice
			}
		}
	}

	std::intptr_t const reselected = Platform::Send_Message(list, 0x4C5, 0,
		reinterpret_cast<std::intptr_t>(selectedText.PeekBuffer())); // 0x7B5440
	Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(reselected), 0); // LB_SETCURSEL
	std::intptr_t const retop = Platform::Send_Message(list, 0x4C5, 0, reinterpret_cast<std::intptr_t>(topText.PeekBuffer()));
	if (retop != -1) {
		Platform::Send_Message(list, 0x197, static_cast<std::uintptr_t>(retop), 0); // LB_SETTOPINDEX
	}
	Platform::Send_Message(list, 0x49D, 0, 0);
	Platform::Invalidate_Rect(list, nullptr, 0); // 0x7E149C
	if (UI::GetTopDialog() == dialog) { // 0x775B10
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540)); // 0x7E13CC
	}
}

// gamemd 0x785360 WOL::Refresh_Lobby_Lists_Plain() (?)
void WOL::Refresh_Lobby_Lists_Plain()
{
	Refresh_Lobby_Lists(0, false); // 0x783C80; `xor dl, dl; xor ecx, ecx; jmp`
}

// gamemd 0x78F000 WOL::Update_Channel_Limit() (?)
void WOL::Update_Channel_Limit()
{
	NodeNameType * const * const rows = SessionClass::Instance.PlayerRowNodes; // 0xA8DA90
	int max = NetShare::MapMaxPlayers(SessionClass::Instance.Config.ScenarioIndex); // 0x5E64C0; 0xA8B254
	if (Game::ObserverMode == 1) { // 0xAC10C8
		++max;
	}
	int open = 0;
	int humans = 0;
	int computers = 0;
	int from = 1;
	if (max > 1) {
		for (int i = 1; i < max; ++i) {
			// Quirk kept: with an eight-player map in observer mode (max
			// 9) the word after the rows (0xA8DAB0) is read as a ninth.
			NodeNameType * node = rows[i];
			if constexpr (Fixes::Enabled) {
				// FIX WOLChannelLimitNinthRow: the executable reads the word
				// after the eight rows (0xA8DAB0) as a ninth node, data C++
				// cannot reproduce; this takes no node there.
				node = i < 8 ? rows[i] : nullptr;
			}
			if (node == NetShare::OpenSlot || node == NodeNameType::OpenObserverSlot) { // 0xAC119C; 0xAC11B4
				++open;
			} else if (NetShare::IsPlayerNode(node)) { // 0x5E93F0
				++humans;
			} else if (NetShare::IsAINode(node)) { // 0x5E9440
				++computers;
			}
		}
		from = max;
	}
	// The rows beyond the map's count (none from 8 on).
	for (int i = from; i < 8; ++i) {
		NodeNameType * const node = rows[i];
		if (node == NodeNameType::OpenObserverSlot) {
			++open;
		} else if (NetShare::IsPlayerNode(node)) {
			++humans;
		}
	}
	if (Chat == nullptr) { // 0xAC116C
		return;
	}
	int const limit = open + 1 + humans;
	Wstring number;
	number.FromInteger(limit); // 0x7B6290
	// The operator+ chain (0x7B4ED0) of five strings, the last "\r\n"
	// (0x822050).
	Wstring message = Wstring("mode #") + Wstring(Channel.name) + Wstring(" +l ") + number + Wstring("\r\n"); // 0x84BA40; 0xB76B44; 0x84BA48
	Chat->RequestRawMessage(message.PeekBuffer()); // +0x9C
	char info[0x50] = {}; // rep stos, 20 dwords
	Build_ExInfo(info); // 0x77E7A0
	info[0x28] = 0;
	Chat->SetChannelExInfo(info); // +0xA8
	Chat->RequestChannelPlayerCount(1, limit + computers); // +0xFC
}

WOL::TChannel WOL::JoiningChannel; // 0xB73BE8

namespace {

// The C runtime's wcscmp (0x7CA5D3) on the game's 16-bit characters: only
// equality is asked here.
bool Same_Wide(WideChar const * a, WideChar const * b)
{
	while (*a == *b) {
		if (*a == 0) {
			return true;
		}
		++a;
		++b;
	}
	return false;
}

// wcsncmp (0x7CB4CC) asked for equality of the first `count` characters.
bool Same_Wide_Prefix(WideChar const * a, WideChar const * b, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
		if (a[i] == 0) {
			return true;
		}
	}
	return true;
}

std::size_t Wide_Length(WideChar const * text)
{
	std::size_t length = 0; // wcslen 0x7CA405
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// The name LobbyNames holds for place `index`. The executable reads the
// word at 0xB73E1C + 4 * index for every place of LobbyChannels, also past
// the eight names (whatever globals follow), and hands it to wcscmp, which
// faults on null (quirk kept; see FIX WOLLobbyNamePast in Choose_Best_Lobby).
WideChar const * Lobby_Name(int index)
{
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= 8) {
			return nullptr; // FIX WOLLobbyNamePast
		}
	}
	return WOL::LobbyNames[index]; // 0xB73E1C
}

} // namespace

// gamemd 0x788180 WOL::Choose_Best_Lobby(bool) (?)
// `full` arrives in CL. The quick lobbies are named "Lob_41_<n>"; the
// number of the one tried last is LobbyNumber.
int WOL::Choose_Best_Lobby(bool full)
{
	// The count is read once, before anything else; the loops below run
	// to it even if the list changed meanwhile.
	int const count = LobbyChannels.Count; // 0xB73E10
	// The stack copy of the place being looked at (0x43 words, zeroed).
	// A place outside the list leaves the previous copy, never reached
	// here as the loops stay below the count.
	TChannel lobby;
	SessionClass const & session = SessionClass::Instance;
	// The World Domination Tour's quick lobby (GameMode 4, unknown_0C 3):
	// the lobbies are those named after the territory.
	WideChar territory[32] = {}; // the 64-byte stack buffer, zeroed
	if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B238; 0xA8B244
		char section[32] = {};
		char key[32] = {};
		char defaultKey[32] = {};
		char name[32];
		// 0x28 bytes (0x7C8E17); a failed allocation gives null, deleted
		// below only when not null.
		MixFileClass * const mix = new (std::nothrow) MixFileClass("WDT.MIX", &MixFileClass::ArchiveKey); // 0x84B63C; 0x5B3C20
		CCINIClass ini;
		CCFileClass file("WDTMAPMD.INI"); // 0x848E18; 0x4739F0
		ini.Load(file, false);           // 0x525A10
		std::snprintf(key, sizeof key, "Territory%02d", session.unknown_08); // 0x84B62C; 0xA8B240
		std::strcpy(defaultKey, key);
		// The tour state's +0x14 picks the map half. The executable reads
		// through the state pointer without a test (a fault when no state
		// came); kept.
		WDTState const * const state = static_cast<WDTState const *>(Current_WDT_State()->Pointer); // 0x7B0210
		char const * const half = state->Europe != 0 ? "Europe" : "NorthAmerica"; // +0x14; 0x84B614, 0x84B61C
		ini.ReadString(half, key, defaultKey, section, 0x20);              // 0x528A10
		ini.ReadString(section, "Name", "A territory", name, 0x20);        // 0x817854, 0x84B608
		CharToWideString(territory, name, -1);                             // 0x735060
		// _wcsdup (0x7DDE13): wcslen, malloc, wcscpy; null when malloc
		// fails. The previous copy is not freed (kept).
		std::size_t const length = Wide_Length(territory);
		WideChar * const copy = static_cast<WideChar *>(std::malloc((length + 1) * sizeof(WideChar)));
		if (copy != nullptr) {
			std::memcpy(copy, territory, (length + 1) * sizeof(WideChar));
		}
		WDTTerritoryName = copy; // 0xB75E50
		// The archive goes before the file and the INI (slot 0 with 1).
		delete mix;
	}
	bool const tour = session.GameMode == 4 && session.unknown_0C == 3;

	// "Lob_41_" and the lobby number with at least one digit
	// (0x84A214; 0x7B6320 with LobbyNumber in EDX; 0x7B4ED0).
	Wstring number;
	number.FromInteger(LobbyNumber, 1); // 0xB77DD4
	Wstring const wanted = Wstring("Lob_41_") + number;
	std::size_t const prefix = std::strlen("Lob_41_");

	// First the lobby tried last, when it has room: the territory's lobby
	// in the tour (its name equal to the territory's), otherwise the one
	// named "Lob_41_<LobbyNumber>". A full tour lobby (over 25 users with
	// `full`) is then judged by its channel name like any other.
	for (int place = 0; place < count; ++place) {
		if (place < LobbyChannels.Count) { // the executable also tests place >= 0
			lobby = LobbyChannels.Items[place]; // 0xB73E18, 0x10C bytes each
		}
		if (tour) {
			WideChar const * const named = Lobby_Name(place);
			bool unnamed = false;
			if constexpr (Fixes::Enabled) {
				// FIX WOLLobbyNamePast: the executable reads LobbyNames past
				// its eight names (the globals after it) for every place of
				// LobbyChannels and hands a null name to wcscmp (a fault);
				// this gives no name there, which matches no territory.
				unnamed = named == nullptr;
			}
			if (unnamed || !Same_Wide(named, territory)) { // 0x7CA5D3
				continue;
			}
			if (!full || lobby.currentUsers <= 25) { // +0x0C
				return place;
			}
		}
		Wstring const channel(lobby.name); // +0x34; 0x7B4630
		if (channel == wanted && (!full || lobby.currentUsers < 26)) { // 0x7B4780
			return place;
		}
	}

	// Then any lobby: the first with room, its number taken as
	// LobbyNumber; with `full`, failing that, the one with the fewest
	// users (compared unsigned, from 10000) among those over 25.
	int best = -1;
	unsigned fewest = 10000;
	for (int place = 0; place < count; ++place) {
		if (place < LobbyChannels.Count) {
			lobby = LobbyChannels.Items[place];
		}
		unsigned const users = static_cast<unsigned>(lobby.currentUsers);
		if (tour) {
			WideChar const * const named = Lobby_Name(place);
			bool unnamed = false;
			if constexpr (Fixes::Enabled) {
				unnamed = named == nullptr; // FIX WOLLobbyNamePast (as above)
			}
			bool const territoryLobby = !unnamed
				&& Same_Wide_Prefix(named, territory, Wide_Length(territory)); // 0x7CB4CC
			if (!territoryLobby) {
				continue;
			}
			if (!full || lobby.currentUsers <= 25) {
				LobbyNumber = std::atol(lobby.name + prefix); // 0x7C9B72
				return place;
			}
			// A full territory lobby counts as a candidate, then is
			// judged again by its channel name below (and may count twice;
			// the second test is the same, so it changes nothing).
			if (users < fewest) {
				fewest = users;
				best = place;
			}
		}
		if (std::strncmp(lobby.name, "Lob_41_", prefix) == 0) { // 0x7CA610 (_strncmp)
			if (!full || lobby.currentUsers < 26) {
				LobbyNumber = std::atol(lobby.name + prefix);
				return place;
			}
			if (users < fewest) {
				fewest = users;
				best = place;
			}
		}
	}
	if (best != -1) {
		if (best >= 0 && best < LobbyChannels.Count) {
			lobby = LobbyChannels.Items[best];
		}
		LobbyNumber = std::atol(lobby.name + prefix);
	}
	return best;
}

// gamemd 0x792BE0 WOL::Show_Wait_Message(unsigned, WideWstring const &, bool) (?)
void WOL::Show_Wait_Message(unsigned bit, WideWstring const & text, bool wait)
{
	void * dialog = UI::FindDialog(0xC4); // 0x775940
	if (dialog != nullptr) {
		AwaitedAnswers |= bit; // 0xB77DC8
		if (text.Length() != 0) { // 0x7B71B0, compared unsigned
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B2), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7E14A8; 0x7B7140; 0x7E14A4
		}
	} else if (bit != 0) {
		// The focus field is looked up before the dialog opens, and given
		// the focus back after.
		void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10
		OwnerDraw::Load_Wait_Cyclo(); // 0x72CBA0
		dialog = UI::OpenDialog(Game::hInstance, 0xC4, Game::hWnd, &Wait_Dialog_Proc, false); // 0xB732F0, 0xB73550; 0x775700; 0x792CF0
		UI::RegisterWindow(dialog, 0xC4); // 0x622820
		// Sent whatever its length.
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B2), 0x4B2, 0,
			reinterpret_cast<std::intptr_t>(text.PeekBuffer()));
		AwaitedAnswers = bit;
		if (field != nullptr) {
			Platform::Set_Focus(field); // 0x7E13CC
		}
	}
	// With no dialog up and `bit` 0 the wait still runs on the null
	// window: it is not on the stack, so the loop ends at once (kept).
	if (wait && AwaitedAnswers != 0) {
		Run_Modal_Dialog(dialog, &Service_Pump, 0, true, false); // 0x7759E0; 0x77D710
	}
}

// The executable's out-of-line copy of the channel leave Join_Channel
// and the buddy list make in line (no caller): `waitBits` (ECX) and
// `modal` (DL) go to the waiting message; the bit cleared afterwards is
// 0x40 whatever `waitBits` was.
// gamemd 0x788710 WOL::Leave_Joining_Channel(unsigned, bool) (?)
bool WOL::Leave_Joining_Channel(unsigned waitBits, bool modal)
{
	if (ChannelJoinPending != 0) { // 0xB77DD0
		Debug::Log("Leave_Channel, channel %s type %d\n", Channel.name, Channel.type); // 0x84B658; 0xB76B44, 0xB76B10
		if constexpr (Fixes::Enabled) {
			// FIX LeaveJoiningChannelNullChat: the executable asks the chat
			// object to leave unchecked (a fault with none); this skips the
			// leave.
			if (Chat != nullptr) {
				Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
			}
		} else {
			Chat->RequestChannelLeave();
		}
		{
			WideWstring const leaving(StringTable::LoadString("WOL:LeavingChannel", nullptr,
				"D:\\ra2mdpost\\wonline.cpp", 0x29D0)); // 0x734E60; 0x84B644, 0x84A430; 0x7B66D0
			Show_Wait_Message(waitBits, leaving, modal); // 0x792BE0
		} // 0x7B6760
		for (int i = 0; ChannelJoinPending != 0 && i < 150; ++i) {
			Platform::Sleep_For(100); // Sleep 0x7E11F0
			Pump(); // 0x77F900
		}
		if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
			AwaitedAnswers &= ~0x40u; // 0xB77DC8
			if (AwaitedAnswers == 0) {
				UI::CloseDialog(waiting, 0); // 0x7757E0
			}
		}
		if (void * const input = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
			Platform::Set_Focus(input); // 0x7E13CC
		}
	}
	return ChannelJoinPending == 0;
}

// gamemd 0x788800 WOL::Join_Channel(TChannel *, Wstring const &, WideWstring) (?)
int WOL::Join_Channel(TChannel * channel, Wstring const & key, WideWstring text)
{
	if (std::strcmp(channel->name, Channel.name) == 0) { // +0x34; 0xB76B44 (the compare in line)
		return 0;
	}
	if (std::strcmp(channel->name, JoiningChannel.name) == 0) { // 0xB73C1C
		return 0;
	}
	if (ChannelJoinPending != 0) { // 0xB77DD0
		Debug::Log("Leave_Channel, channel %s type %d\n", Channel.name, Channel.type); // 0x84B658; 0xB76B10
		bool const haveChat = [] {
			if constexpr (Fixes::Enabled) {
				// FIX WOLJoinChannelNullChat: the executable asks the chat
				// object to leave and to join unchecked (a fault with none);
				// this skips the leave and answers 0 for the join.
				return Chat != nullptr;
			}
			return true;
		}();
		if (haveChat) {
			Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
		}
		WideWstring const leaving(StringTable::LoadString("WOL:LeavingChannel", nullptr, "D:\\ra2mdpost\\wonline.cpp",
			0x29D0)); // 0x734E60; 0x84B644, 0x84A430; 0x7B66D0
		Show_Wait_Message(0x40, leaving, true); // 0x792BE0
		for (int i = 0; ChannelJoinPending != 0 && i < 150; ++i) {
			Platform::Sleep_For(100); // Sleep 0x7E11F0
			Pump(); // 0x77F900
		}
		if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
			AwaitedAnswers &= ~0x40u; // 0xB77DC8
			if (AwaitedAnswers == 0) {
				UI::CloseDialog(waiting, 0); // 0x7757E0
			}
		}
		if (void * const input = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
			Platform::Set_Focus(input); // 0x7E13CC
		}
		if (ChannelJoinPending != 0) {
			return 1;
		}
	}
	// The key strcpy'd (in line) into the 9-byte field, unbounded (quirk
	// kept; "zotclot9" fits).
	if constexpr (Fixes::Enabled) {
		// FIX WOLJoinChannelKeyBound: the executable's strcpy writes a key
		// longer than 8 characters past the channel's 9 bytes; this cuts it.
		std::strncpy(channel->key, key.PeekBuffer(), sizeof channel->key - 1); // +0xD7; 0x7B5440
		channel->key[sizeof channel->key - 1] = 0;
	} else {
		std::strcpy(channel->key, key.PeekBuffer()); // +0xD7; 0x7B5440
	}
	JoiningChannel = *channel; // 0xB73BE8
	WideWstring const shown(text.PeekBuffer()); // 0x7B7140; 0x7B66D0
	Show_Wait_Message(2, shown, false);
	Debug::Log("Requesting channel join %s\n", channel->name); // 0x84B67C
	if constexpr (Fixes::Enabled) {
		if (Chat == nullptr) {
			return 0; // FIX WOLJoinChannelNullChat (as above)
		}
	}
	return static_cast<int>(Chat->RequestChannelJoin(channel)); // slot +0x20
}

// gamemd 0x788A30 WOL::Join_Best_Lobby() (?)
int WOL::Join_Best_Lobby(bool full)
{
	// The executable passes its own CL on untouched (`full`, wave 24w).
	int const place = Choose_Best_Lobby(full); // 0x788180
	if (place != -1) {
		// Modelling: the executable's copy is not cleared (a place outside
		// the list would join whatever the stack held); TChannel's members
		// start at zero here. Choose_Best_Lobby answers only places inside
		// the list, so the copy is always made and nothing differs.
		TChannel lobby;
		if (place >= 0 && place < LobbyChannels.Count) { // 0xB73E10
			lobby = LobbyChannels.Items[place]; // 0xB73E18
		}
		Wstring const key("zotclot9"); // 0x84B698; 0x7B4630
		int const joined = Join_Channel(&lobby, key, WideWstring(StringTable::LoadString("TXT_JOINLOB", nullptr,
			"D:\\ra2mdpost\\wonline.cpp", 0x2A01))); // 0x84B5E8, 0x84A430; 0x7B66D0; 0x788800
		if (joined == 0) {
			if (void * const dialog = UI::FindDialog(0x113)) {
				Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540));
			}
			Refresh_Channel_List(); // 0x781480
			return place;
		}
	}
	Refresh_Channel_List();
	return -1;
}

// gamemd 0x799CD0 WOL::Reset_Channel_State() (?)
void WOL::Reset_Channel_State()
{
	Channel = TChannel{}; // 0xB76B10, 0x43 words zeroed (every field defaults to 0)
	unknown_84A210 = 1;
	JoiningChannel = TChannel{}; // 0xB73BE8, 0x43 words zeroed
	LobbyChannels.Count = 0; // 0xB73E10
	Channels.Count = 0;      // 0xB76AE0
	Users.Count = 0;         // 0xB77900
	ChannelJoinPending = 0;  // 0xB77DD0
}

// gamemd 0x799D10 WOL::Close_All_Dialogs() (?)
void WOL::Close_All_Dialogs()
{
	for (void * top = UI::GetTopDialog(); top != nullptr; top = UI::GetTopDialog()) { // 0x775B10
		UI::CloseDialog(top, 0); // 0x7757E0
	}
}

// gamemd 0x781FB0 WOL::Add_User_Sorted(TUser const *, bool) (?)
void WOL::Add_User_Sorted(TUser const * user, bool ascending)
{
	if (Users.Count == 0) {
		Users.Insert(*user, 0); // 0x7ACA00
		return;
	}
	// The first non-operator (Count when all are). The executable walks
	// a copy of each entry (27 words); the loops below read each entry
	// while it is in range, which the bounds keep it.
	int firstUser = 0;
	while (firstUser < Users.Count && (Users.Items[firstUser].flags & 1) != 0) {
		++firstUser;
	}
	int begin = firstUser; // the user's group: the users ...
	int end = Users.Count;
	if ((user->flags & 1) != 0) {
		begin = 0; // ... or the operators
		end = firstUser;
	}
	int at = begin;
	for (; at < end; ++at) {
		int const order = Game_stricmp(Users.Items[at].name, user->name); // 0x7C8D20
		if (ascending ? order >= 0 : order <= 0) {
			break;
		}
	}
	// The executable's insert is inline here, the same as List::Insert
	// (Grow 0x7AD9D0 twice, the memmove 0x7CA090, 27 words copied).
	Users.Insert(*user, at);
}

namespace {

// The ladder rung of the user named `name` in ActiveLadders (0xB77E0C):
// `key` set to the name and lowered (0x7B5A40, 0x7B5B30), the record found
// (the bucket walked, Wstring::operator== 0x7B4780; none while the table's
// Count is 0) and its rung (+0x1C, read as a signed int) answered; -1 for
// no table or no record. The executable reuses one key string for every
// lookup of a sort, each one inline (the first through FindValue 0x7ADC60,
// the others through KeyHash 0x7AE0C0 or the hash function itself).
int Ladder_Rung(Wstring & key, char const * name)
{
	key.Set(name); // 0x7B5A40
	key.ToLower(); // 0x7B5B30
	Dictionary<Wstring, WOL::TLadder> * const table = WOL::ActiveLadders; // 0xB77E0C
	if (table == nullptr) {
		return -1;
	}
	WOL::TLadder const * const ladder = table->Find(key);
	return ladder != nullptr ? static_cast<int>(ladder->rung) : -1;
}

// The first entry of Users that is not an operator (flags bit 0); Count
// when all are. The sorts walk a copy of each entry (27 words), refreshed
// only while the index is in range; the bounds below keep every read in
// range, so the entries are read in place.
int First_Non_Operator()
{
	int first = 0;
	while (first < WOL::Users.Count && (WOL::Users.Items[first].flags & 1) != 0) {
		++first;
	}
	return first;
}

// Whether the clan abbreviation `text` (TUser +0x57) is empty.
bool No_Clan(char const * text)
{
	return text[0] == '\0';
}

} // namespace

// gamemd 0x782320 WOL::Add_User_By_Rung(TUser const *, bool) (?)
void WOL::Add_User_By_Rung(TUser const * user, bool ascending)
{
	Wstring key; // 0x7B4620
	int const userRung = Ladder_Rung(key, user->name);
	if (Users.Count == 0) {
		Users.Insert(*user, 0); // 0x7ACA00
		return; // the key freed (0x7B46F0)
	}
	int const count = Users.Count;
	int const firstUser = First_Non_Operator();
	int begin = firstUser; // the user's group: the users ...
	int end = count;
	if ((user->flags & 1) != 0) {
		begin = 0; // ... or the operators
		end = firstUser;
	}
	int at = begin;
	// The first entry of the group with no rung (below 1) or one at or
	// past the user's in the order: at or below it descending; at or
	// above it ascending. A user with no record (-1) passes every ranked
	// entry. A rung of 0 counts as none for an entry, not for the user.
	// (Each entry's rung is looked up once in the executable; looking it
	// up again changes nothing.)
	for (; at < end; ++at) {
		int const rung = Ladder_Rung(key, Users.Items[at].name);
		bool const reached = ascending ? userRung <= rung : rung <= userRung;
		if ((reached || rung < 1) && (userRung != -1 || rung < 1)) {
			break;
		}
	}
	// Then on past the entries of the user's rung whose names are before
	// his (_strcmpi, ascending in both orders).
	for (; at < end; ++at) {
		int const rung = Ladder_Rung(key, Users.Items[at].name);
		if (userRung != rung || Game_stricmp(Users.Items[at].name, user->name) >= 0) { // 0x7C8D20
			break;
		}
	}
	// The executable's insert is inline here, the same as List::Insert
	// (Grow 0x7AD9D0 twice, the memmove 0x7CA090, 27 words copied).
	Users.Insert(*user, at);
}

// gamemd 0x782BB0 WOL::Add_User_By_Clan(TUser const *, bool) (?)
void WOL::Add_User_By_Clan(TUser const * user, bool ascending)
{
	if (Users.Count == 0) {
		Users.Insert(*user, 0); // 0x7ACA00
		return;
	}
	int const count = Users.Count;
	int const firstUser = First_Non_Operator();
	int begin = firstUser; // the user's group: the users ...
	int end = count;
	if ((user->flags & 1) != 0) {
		begin = 0; // ... or the operators
		end = firstUser;
	}
	char const * const clan = user->squadabbrev;
	int at = begin;
	// The first entry of the group with no clan or whose clan is at or
	// past the user's in the order (_strcmpi: at or after it ascending, at
	// or before it descending); a user with no clan passes every entry
	// with one.
	for (; at < end; ++at) {
		char const * const other = Users.Items[at].squadabbrev;
		if (No_Clan(other)) {
			break;
		}
		if (No_Clan(clan)) {
			continue;
		}
		int const order = ascending ? Game_stricmp(other, clan) : Game_stricmp(clan, other); // 0x7C8D20
		if (order >= 0) {
			break;
		}
	}
	// Then on past the entries of the user's clan (the same without case,
	// or both none) whose names are before his (_strcmpi, ascending in
	// both orders).
	for (; at < end; ++at) {
		TUser const & entry = Users.Items[at];
		if (No_Clan(entry.squadabbrev) != No_Clan(clan)) {
			break;
		}
		if (!No_Clan(clan) && Game_stricmp(clan, entry.squadabbrev) != 0) { // 0x7C8D20
			break;
		}
		if (Game_stricmp(entry.name, user->name) >= 0) {
			break;
		}
	}
	// The executable's insert is inline here, the same as List::Insert.
	Users.Insert(*user, at);
}
