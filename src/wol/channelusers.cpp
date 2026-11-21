// The channel's users (wol/channelusers.h), wave 20b (upper range);
// User_Left and its helpers wave 21w.

#include "wol/channelusers.h"

#include "audio/vocclass.h"
#include "game/initialvalues.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/pending.h"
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
#include "wol/lists.h"

#include <cstdarg>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <vector>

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
				Join_Best_Lobby(); // 0x788A30 (CL zeroed: passed on to 0x788180)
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

// A channel's place and ping as Refresh_Channel_List sorts them (8 bytes).
struct ChannelOrder
{
	int Index;   // +0x00
	int Latency; // +0x04
};

// The channel list's comparator (0x781380, not a ledger function): the
// lower ping first, no ping (-1) after every other.
int Ping_Ascending(void const * left, void const * right)
{
	int const a = static_cast<ChannelOrder const *>(left)->Latency;
	int const b = static_cast<ChannelOrder const *>(right)->Latency;
	if (a < b) {
		return a == -1 ? 1 : -1;
	}
	if (a > b) {
		return b == -1 ? -1 : 1;
	}
	return 0;
}

// Mode 15's (0x7813B0, not a ledger function): the higher ping first.
int Ping_Descending(void const * left, void const * right)
{
	int const a = static_cast<ChannelOrder const *>(left)->Latency;
	int const b = static_cast<ChannelOrder const *>(right)->Latency;
	if (a < b) {
		return 1;
	}
	return a == b ? 0 : -1;
}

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
	// Deliberate change: the executable's block (operator new 0x7C8E17)
	// can come back null, which sets ChannelSortMode to 0 and then fills
	// through the null pointer; the vector here does not fail that way.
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
				// Deliberate change: the executable copies 0x80 bytes from the
				// ExInfo (strncpy 0x7C91D0), reading past the copy's end
				// when the field has no NUL; the field alone here.
				char text[0x84] = {};
				std::strncpy(text, channel.exInfo, sizeof channel.exInfo);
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
			// Deliberate change: with an eight-player map in observer
			// mode (max 9) the executable reads the word after the rows
			// (0xA8DAB0) as a ninth; here that row holds no node.
			NodeNameType * const node = i < 8 ? rows[i] : nullptr;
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

// pending 0x788180 WOL::Choose_Best_Lobby(bool) (?)
int WOL::Choose_Best_Lobby(bool full)
{
	return Pending::Call<int>(0x788180, full);
}

// pending 0x792BE0 WOL::Show_Wait_Message(unsigned, WideWstring const &, bool) (?)
void WOL::Show_Wait_Message(unsigned bit, WideWstring const & text, bool wait)
{
	Pending::Call<void>(0x792BE0, bit, &text, wait);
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
		// Deliberate guard: the executable calls through a null Chat.
		if (Chat != nullptr) {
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
	// Deliberate change: the key is strcpy'd into the 9-byte field; cut
	// to it here ("zotclot9" fits).
	std::strncpy(channel->key, key.PeekBuffer(), sizeof channel->key - 1); // +0xD7; 0x7B5440
	channel->key[sizeof channel->key - 1] = 0;
	JoiningChannel = *channel; // 0xB73BE8
	WideWstring const shown(text.PeekBuffer()); // 0x7B7140; 0x7B66D0
	Show_Wait_Message(2, shown, false);
	Debug::Log("Requesting channel join %s\n", channel->name); // 0x84B67C
	// Deliberate guard: the executable calls through a null Chat.
	if (Chat == nullptr) {
		return 0;
	}
	return static_cast<int>(Chat->RequestChannelJoin(channel)); // slot +0x20
}

// gamemd 0x788A30 WOL::Join_Best_Lobby() (?)
int WOL::Join_Best_Lobby()
{
	// The executable passes its own CL on untouched; every caller zeroes it.
	int const place = Choose_Best_Lobby(false); // 0x788180
	if (place != -1) {
		// Deliberate change: the executable's copy is not cleared, so a
		// place outside the list joins whatever the stack held; zeroed here.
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
