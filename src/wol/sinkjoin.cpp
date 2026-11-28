// The chat sink's channel join and what only it calls (wol/sinkjoin.h),
// wave 23w (WOL pass, fork A).

#include "wol/sinkjoin.h"

#include "audio/vocclass.h"
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "lobby/lobby.h"
#include "lobby/lobbydecode.h"
#include "mapseed/mapseedclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "pending/seams_wol.h"
#include "wol/setupprocs.h"
#include "platform/byteorder.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/pings.h"
#include "wol/playerrows.h"
#include "wol/quickmatch.h"
#include "wol/sinkcommon.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

int WOL::UserSortMode = 0;  // 0xB77E48
int WOL::SquadRequests = 0; // 0xB77DDC

namespace {

using namespace WOL;
using Sink::ChatColor;
using Sink::Quick_Match_Mode;

// strtok's number for a field, atol (0x7C9B72), called with null for a
// missing field as the executable does (see FIX WOLTourMatchMissingField).
long Number(char const * field)
{
	if constexpr (Fixes::Enabled) {
		if (field == nullptr) { // (see FIX WOLTourMatchMissingField)
			return 0;
		}
	}
	return std::atol(field);
}

// Whether `key` is in its bucket of `table` (the bucket walked without a
// look at Count, as the join slot's inline lookups do).
template<class V>
bool Bucket_Has(Dictionary<Wstring, V> const & table, Wstring const & key)
{
	for (auto const * node = table.Table[table.KeyHash(key)]; node != nullptr; node = node->Next) {
		if (node->Key == key) { // 0x7B4780
			return true;
		}
	}
	return false;
}

// Whether `list` holds `name` (each element assigned to a temporary,
// 0x7B4940, and compared, 0x7B4780).
bool Has(List<Wstring> const & list, Wstring const & name)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == name) {
			return true;
		}
	}
	return false;
}

// The text a joined channel is announced by (TXT_JOINED_S): its name
// widened (0x735060, unbounded there; the name fits), a quick lobby's
// ("Lob_41_<n>") the name of lobby n % 8, with n / 8 + 1 behind it past
// the first eight (swprintf, 0x7CA564).
void Shown_Channel_Name(WideChar (&text)[64], char const * name)
{
	CharToWideString(text, name, -1); // 0x735060
	if (std::strncmp(name, "Lob_41_", 7) != 0) { // 0x7CA610; 0x84A214
		return;
	}
	long const number = std::atol(name + 7); // 0x7C9B72
	long const lobby = number / 8;  // C division, toward zero
	long const index = number % 8;  // C remainder, negative for a negative number
	if constexpr (Fixes::Enabled) {
		if (index < 0) { // (see FIX WOLJoinLobbyNegative)
			return;
		}
	}
	if (lobby == 0) {
		Sink::Format(text, 64, Sink::W(u"%s"), LobbyNames[index]); // 0x8240B4; 0xB73E1C
	} else {
		Sink::Format(text, 64, Sink::W(u"%s %d"), LobbyNames[index], static_cast<int>(lobby + 1)); // 0x84A788
	}
}

// The first channel of `list` named as the one asked for (JoiningChannel,
// strcmp inline) taken out (List::Remove inline, its Shrink 0x7AD930).
void Drop_Joining_Channel(List<TChannel> & list)
{
	for (int i = 0; i < list.Count; ++i) {
		if (std::strcmp(JoiningChannel.name, list.Items[i].name) == 0) { // 0xB73C1C; +0x34
			list.Remove(i);
			return;
		}
	}
}

// A failed join's message: to the chat output in a quick match, else in
// NetShare's message box (kind 0, the online pump as its service).
// Answers whether it went to the chat output.
bool Join_Error(char const * label, int quickLine, int boxLine)
{
	if (Quick_Match_Mode()) {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text(label, quickLine)); // 0x5E2700
		return true;
	}
	NetShare::Message_Box(Wonline_Text(label, boxLine), 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
	return false;
}

// The join failed (`res` negative, not 0x8004006C).
void Join_Failed(int res)
{
	bool error = true; // EventError set
	switch (static_cast<unsigned>(res)) {
	case 0x80040070u: // the game closed
		Drop_Joining_Channel(LobbyChannels); // 0xB73E10
		Drop_Joining_Channel(Channels);      // 0xB76AE0
		error = Join_Error("TXT_GAME_CLOSED", 0x1739, 0x173C); // 0x84AD74
		break;
	case 0x80040071u: // a bad password
		error = Join_Error("TXT_BADPASS", 0x1743, 0x1746); // 0x84AC84
		break;
	case 0x8004006Eu: // full
		// Shown in the message box, the event is set only for a chat
		// channel asked for (JoiningChannel's type 0).
		error = Join_Error("TXT_CHANNEL_FULL", 0x174D, 0x1750) || JoiningChannel.type == 0; // 0x84AD60; 0xB73BE8
		break;
	case 0x80040072u: // banned
		NetShare::Message_Box(Wonline_Text("TXT_JOINBAN", 0x1759), 0, &Service_Pump, false); // 0x84AD54; 0x5E2CD0
		Platform::Set_Event(Events[EventError]); // 0xB73698; SetEvent 0x7E1234
		++LobbyNumber; // 0xB77DD4
		error = false;
		break;
	default:
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_CANT_JOINCHAN", 0x1760), res); // 0x84AD40
		break;
	}
	if (error) {
		Platform::Set_Event(Events[EventError]); // 0xB73698
	}
	JoinLobbyNow = JoiningChannel.type != 0 ? 1 : 0; // 0xB77DD8
	std::memset(static_cast<void *>(&JoiningChannel), 0, sizeof(JoiningChannel)); // 0x43 words
	HostingGame = 0;     // 0xB77E4C
	Channel.name[0] = 0; // 0xB76B44
	Sink::Answered(0x2);
	JoiningChannel.name[0] = 0; // 0xB73C1C (already zero)
	Refresh_Channel_List();         // 0x781480
	Refresh_Lobby_Lists(0, false);  // 0x783C80
	Platform::Set_Event(Events[EventChannelJoinFail]); // 0xB736AC
	if (void * const lobby = UI::FindDialog(0x113)) { // 0x775940
		Platform::Show_Window(lobby, 5); // SW_SHOW; 0x7E1498
		OwnerDraw::SetNeedsControlImage(lobby, 0); // 0x60F760
	}
}

// A node for `user` (inline three times): operator new of 0x85 bytes
// (0x7C8E17) and the address's constructor (0x53ECB0) on +0x28, then all
// 0x85 bytes zeroed (the address's too); the name widened (CharToWideRing
// 0x735120, wcscpy 0x7CA489) and the address made from the user's
// (ntohl, ordinal 14 at 0x7C896E: its bytes high first as the node's
// first four, the rest, the network number and the port zero; the
// constructor 0x53ECE0 into a temporary, its 12 bytes copied to +0x28).
// A failed allocation throws here (the executable goes on with null).
NodeNameType * User_Node(TUser const * user)
{
	auto * const node = new NodeNameType();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	WideChar const * const name = CharToWideRing(user->name);
	// wcscpy (0x7CA489), unbounded (see FIX WOLUserNodeNameBound).
	if constexpr (Fixes::Enabled) {
		for (std::size_t i = 0; i + 1 < sizeof(node->Name) / sizeof(node->Name[0]) && name[i] != 0; ++i) {
			node->Name[i] = name[i];
		}
	} else {
		std::char_traits<WideChar>::copy(node->Name, name, std::char_traits<WideChar>::length(name) + 1);
	}
	unsigned const host = Platform_SwapBytes32(user->ipaddr);
	unsigned char const network[4] = {};
	unsigned char const part[6] = {static_cast<unsigned char>(host >> 24), static_cast<unsigned char>(host >> 16),
		static_cast<unsigned char>(host >> 8), static_cast<unsigned char>(host), 0, 0};
	IPXAddressClass const address(network, part, 0);
	static_assert(sizeof(IPXAddressClass) == 12);
	std::memcpy(node->Address, &address, sizeof address);
	return node;
}

// `node` appended to NodeNameType::Array (DynamicVectorClass::AddItem
// inline); a node the vector cannot take is lost (quirk kept).
void Add_Node(NodeNameType * node)
{
	NodeNameType::Array.AddItem(node); // 0xA8DA74
}

// A user's clan record asked for when he has a clan (squadID) without its
// abbreviation (+0x57 empty).
void Ask_Squad(TUser const * user)
{
	if (user->squadID != 0 && user->squadabbrev[0] == 0) { // +0x14, +0x57
		++SquadRequests; // 0xB77DDC
		bool haveChat = true;
		if constexpr (Fixes::Enabled) {
			haveChat = Chat != nullptr; // (see FIX WOLAskSquadNullChat)
		}
		if (haveChat) {
			Chat->RequestSquadInfo(user->squadID); // 0xAC116C, slot +0xB0
		}
	}
}

// The quick lobby dialog's (0x113) controls after this player joined a
// chat channel.
void Enable_Lobby_Controls()
{
	void * const lobby = UI::FindDialog(0x113); // 0x775940
	if (lobby == nullptr) {
		return;
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(lobby, 0x53D), 1); // 0x7E14A8; 0x7E14A0
	bool joinable = false;
	bool watchable = false;
	void * const list = Platform::Get_Dialog_Item(lobby, 0x6EE);
	std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL; 0x7E14A4
	if (selected != -1) {
		std::intptr_t const row = Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(selected), 0); // LB_GETITEMDATA
		if (row >= 0 && row < Channels.Count) {
			TChannel const copy = Channels.Items[row]; // zeroed, then the 0x43 words copied
			joinable = Can_Join_Game(&copy, false, false);  // 0x79BA60
			watchable = Can_Join_Game(&copy, false, true);
		}
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(lobby, 0x6EE), 1);
	Platform::Enable_Window(Platform::Get_Dialog_Item(lobby, 0x62D), joinable || watchable ? 1 : 0);
	for (int const id : {0x62B, 0x689, 0x688, 0x7A3, 0x7A6, 0x61F, 0x5C2, 0x686}) {
		Platform::Enable_Window(Platform::Get_Dialog_Item(lobby, id), 1);
	}
	Platform::Set_Focus(Platform::Get_Dialog_Item(lobby, 0x540)); // 0x7E13CC
}

// This player joined a game channel: the setup begun.
void Self_Joined_Game(TUser const * user)
{
	SessionClass & session = SessionClass::Instance;
	session.MPGameMode = MPGameModeClass::FirstMode(); // 0x5D5E10; 0xA8B23C
	session.ScenarioMaxPlayers = 8; // 0xA8BB0C
	NetShare::ObserverRow = 7;      // 0x8316A4
	if (session.MPGameMode != nullptr) {
		session.MPGameMode->vt_entry_24(); // slot +0x24
	}
	NetShare::DeleteNodes(NodeNameType::Array); // 0x5C6120
	NetShare::ClearOptionTexts();               // 0x5E8B40
	NetShare::ResetRowsAndAI();                 // 0x5E8B60
	NodeNameType * const node = User_Node(user);
	node->SetCountry(-2); // 0x696F90
	node->SetColor(-2);
	node->SetStartPoint(-2);
	node->SetTeam(-2);
	if (!Quick_Match_Mode() && Game::ObserverMode != 0) { // 0xAC10C8
		node->SetCountry(-3);
		node->SpectatorFlag = 0xFFFFFFFFu; // +0x6B
	}
	Add_Node(node);
	Game::NetworkText[0] = 0; // a word store at 0xA8D610
	if (Quick_Match_Mode()) {
		return;
	}
	Draw_Dialog_Frame(nullptr, true);     // 0x52FEC0
	OwnerDraw::LoadCoopGameSetupArt();    // 0x72CF40
	void * const setup = UI::OpenDialog(Game::hInstance, 0xC9, Game::hWnd, &WOL::Guest_Setup_Proc, false); // 0x775700; 0x791B10
	UI::RegisterWindow(setup, 0xC9); // 0x622820
	if (void * const lobby = UI::FindDialog(0x113)) {
		Platform::Show_Window(lobby, 0); // SW_HIDE
		OwnerDraw::SetNeedsControlImage(lobby, 0); // 0x60F760
	}
	Platform::Send_Message(setup, 0x4A9, 0, 1);
	Platform::Show_Window(setup, 1); // SW_SHOWNORMAL
	for (int & ping : RowPings) { // 0xB76440
		ping = -1;
	}
	Ask_Squad(user);
}

// This player joined (flags bit 0x8000): the channel kept.
void Self_Joined(TChannel const * channel, TUser const * user, WideChar const * text)
{
	std::memcpy(static_cast<void *>(&Channel), channel, sizeof(Channel)); // 0x43 words to 0xB76B10
	std::memset(static_cast<void *>(&JoiningChannel), 0, sizeof(JoiningChannel)); // 0xB73BE8
	Sink::Answered(0x2);
	++ChannelJoinPending; // 0xB77DD0
	Debug::Log("Joined Channel\n"); // 0x84AD30
	if (!Quick_Match_Mode()) {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_JOINED_S", 0x1790), text); // 0x84AD20
	}
	if (channel->type == 0) {
		// Any chat channel's name past its seventh character (quirk kept:
		// not only a quick lobby's).
		LobbyNumber = static_cast<int>(std::atol(channel->name + 7)); // 0x7C9B72; 0xB77DD4
		Enable_Lobby_Controls();
	}
	if (channel->type == 0x29) {
		Self_Joined_Game(user);
	}
}

// Another user joined. False when he was kicked (a game channel whose game
// is starting): nothing more is done.
bool Other_Joined(TChannel const * channel, TUser const * user)
{
	if (Channel.type == 0x29) { // 0xB76B10
		VocClass::PlayGlobal(RulesClass::Instance->PlayerJoined, 0x2000, 1.0f, nullptr); // 0x8871E0, +0x6C0; 0x750920
	}
	if (channel->type != 0 && (GameStartSent || GamePhase != 0 || StartRequested)) { // 0xB77DEC, 0xB77E28, 0xB77E27
		bool haveChat = true;
		if constexpr (Fixes::Enabled) {
			haveChat = Chat != nullptr; // (see FIX WOLJoinKickNullChat)
		}
		if (haveChat) {
			Chat->RequestUserKick(const_cast<TUser *>(user)); // 0xAC116C, slot +0x54
		}
		return false;
	}
	Ask_Squad(user);
	Wstring name; // 0x7B4620
	name.Set(user->name); // 0x7B5A40; +0x24
	name.ToLower();       // 0x7B5B30
	SessionClass const & session = SessionClass::Instance;
	if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B238, 0xA8B244
		if (!Has(TeamQueries, name)) { // 0xB777A0
			TeamQueries.Insert(name, 0); // 0x7AE5D0
		}
	}
	if (!Bucket_Has(Locales, name) && !Has(LocaleQueries, name)) { // 0xB76530; 0xB765F8
		LocaleQueries.Insert(name, 0); // inline (0x7AF000 to grow, 0x7B4690)
	}
	bool haveLadders = true;
	bool haveNetUtil = true;
	if constexpr (Fixes::Enabled) {
		haveLadders = ActiveLadders != nullptr; // (see FIX WOLJoinNoLadders)
		haveNetUtil = NetUtil != nullptr;       // (see FIX WOLJoinLadderNullNetUtil)
	}
	bool const ranked = haveLadders && Bucket_Has(*ActiveLadders, name); // 0xB77E0C
	if (!ranked && haveNetUtil) {
		NetUtil->RequestLadderList(LadderHost, LadderPort, name.PeekBuffer(), ProductSKU & 0xFFFF00u, -1, 0,
			0); // 0xAC1170, slot +0x14; 0xB761A8, 0xB77A90, 0x84A234
	}
	if (!Bucket_Has(Highscores, name) && haveNetUtil) { // 0xB76640
		NetUtil->RequestHighscore(LadderHost, LadderPort, const_cast<char *>(name.PeekBuffer()),
			ProductSKU & 0xFFFF00u); // slot +0x38
	}
	if (channel->type != 0) {
		// The seats after the host's no longer accepted; the lobby's
		// control 0x59F enabled once for each (fifteen times).
		for (int seat = 1; seat < 16; ++seat) {
			GameSeats[seat].Accepted = 0; // 0xB76EF4 on
			Platform::Enable_Window(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), 1); // 0x5E26C0
		}
		if (HostingGame == 0) {
			NetShare::EnableOwnRow(UI::FindDialog(0xC9), true); // 0x5EDDE0
		}
		NetShare::ResetOtherMarks(); // 0x5E9850
	}
	return true;
}

// The user's group as Users is sorted by in a game channel: 4 for an
// operator (flags bit 0), 2 more for bit 1.
int Rank(TUser const & user)
{
	int rank = 0;
	if ((user.flags & 1) != 0) {
		rank += 4;
	}
	if ((user.flags & 2) != 0) {
		rank += 2;
	}
	return rank;
}

// The joined user put in Users (a copy without next).
void Add_User(TChannel const * channel, TUser const * user)
{
	TUser copy = *user;  // the 0x1B words
	copy.next = nullptr; // +0x20
	if (channel->type == 0) {
		switch (UserSortMode) { // 0xB77E48
		case 1:
			Add_User_Sorted(&copy, false); // 0x781FB0
			break;
		case 2:
			Add_User_By_Rung(&copy, true); // 0x782320
			break;
		case 3:
			Add_User_By_Rung(&copy, false);
			break;
		case 4:
			Add_User_By_Clan(&copy, true); // 0x782BB0
			break;
		case 5:
			Add_User_By_Clan(&copy, false);
			break;
		default:
			Add_User_Sorted(&copy, true);
			break;
		}
		return;
	}
	// A game channel: before the first user of a lower group, or of his
	// group whose name comes after his (_stricmp); at the end otherwise.
	int index = Users.Count;
	for (int i = 0; i < Users.Count; ++i) {
		TUser const & other = Users.Items[i];
		int const mine = Rank(*user);
		int const theirs = Rank(other);
		if (mine < theirs) {
			continue;
		}
		if (mine > theirs || Game_stricmp(user->name, other.name) < 0) { // 0x7C8D20
			index = i;
			break;
		}
	}
	Users.Insert(copy, index); // inline (0x7AD9D0 to grow)
}

// The colour of seat `index` among the first `count`: the smallest no other
// of them has (counted up past each seat holding the one tried, again
// until a pass finds none).
void Pick_Seat_Color(int index, int count)
{
	int color = 0;
	bool changed = false;
	do {
		changed = false;
		GameSeats[index].Color = color; // +0x14
		for (int i = 0; i < count; ++i) {
			if (i != index && GameSeats[i].Color == color) {
				++color;
				changed = true;
			}
		}
	} while (changed);
}

// The users' pings asked by the host (the users' count read once; a row
// past the live count keeps the last copy).
void Ping_Users()
{
	TUser copy; // zeroed
	int const count = Users.Count;
	for (int i = 0; i < count; ++i) {
		if (i < Users.Count) {
			copy = Users.Items[i];
		}
		Debug::Log("Requesting ping for %s at %s\n", copy.name, Address_Text(copy.ipaddr)); // 0x84ACE0; 0x7C8986
		int handle = 0;
		bool haveNetUtil = true;
		if constexpr (Fixes::Enabled) {
			haveNetUtil = NetUtil != nullptr; // (see FIX WOLPingUsersNullNetUtil)
		}
		if (haveNetUtil) {
			NetUtil->RequestPing(Address_Text(copy.ipaddr), 1000, &handle); // 0xAC1170, slot +0x18
		}
	}
}

// The quick match's game set up by its host from the match server's start
// text, the scenario chosen.
void Setup_Quick_Game()
{
	SessionClass & session = SessionClass::Instance;
	if (session.unknown_0C == 3) {
		char const * const players = std::strchr(MatchStartText, ':'); // 0x7CAF30; 0xB73714
		bool colon = true;
		if constexpr (Fixes::Enabled) {
			colon = players != nullptr; // (see FIX WOLQuickGameNoColon)
		}
		if (colon) {
			Setup_Tour_Match(players); // 0x7A2330
		}
	} else {
		NetShare::Decode_Game_Options(MatchStartText, nullptr); // 0x5E3D10
	}
	int index = 0;
	for (; index < session.MultiMission.Count; ++index) { // 0xA8B8C8
		if (Game_stricmp(session.ScenarioFilename, session.MultiMission.Items[index]->FileName) == 0) { // 0xA8B8E0; +0x58
			NetShare::Choose_Scenario(index); // 0x5E7BF0
			break;
		}
	}
	if (index >= session.MultiMission.Count) {
		NetShare::Choose_Scenario(0);
	}
}

// The host's part of a user joining his game channel. `index` is the
// user's place in Users (and his seat).
void Host_Saw_Join(TUser const * user, int index, int count)
{
	if (!Quick_Match_Mode()) {
		Update_Channel_Limit(); // 0x78F000
	}
	if (NetShare::AreRowsFull() && NetShare::NoOpenObserverRow()) { // 0x5E9510, 0x5E9560
		// No room: the user kicked (the first of his name in Users, a copy).
		Wstring const name(user->name); // 0x7B4630
		for (int i = 0; i < Users.Count; ++i) {
			TUser copy = Users.Items[i];
			if (Game_stricmp(name.PeekBuffer(), copy.name) == 0) {
				bool haveChat = true;
				if constexpr (Fixes::Enabled) {
					haveChat = Chat != nullptr; // (see FIX WOLHostKickNullChat)
				}
				if (haveChat) {
					Chat->RequestUserKick(&copy); // 0xAC116C, slot +0x54
				}
				break;
			}
		}
		return;
	}
	Pick_Seat_Color(index, count);
	SessionClass const & session = SessionClass::Instance;
	NodeNameType * const node = User_Node(user);
	node->SetCountry(session.MPGameMode != nullptr ? session.MPGameMode->vt_entry_28() : -2); // slot +0x28
	node->SetColor(-2);
	node->SetStartPoint(-2);
	node->SetTeam(-2);
	if (!Quick_Match_Mode() && NetShare::AreRowsFull()) {
		node->SetCountry(-3);
		node->SetColor(-2);
		node->SpectatorFlag = 0xFFFFFFFFu; // +0x6B
	}
	if ((user->flags & 0x8000) != 0 && !Quick_Match_Mode() && Game::ObserverMode != 0) {
		node->SetCountry(-3);
		node->SetColor(-2);
		node->SpectatorFlag = 0xFFFFFFFFu;
	}
	Add_Node(node);
	NetShare::PlaceNode(node); // 0x5E9240
	if (Quick_Match_Mode()) {
		Setup_Quick_Game();
	}
	NetShare::ResetOtherMarks();  // 0x5E9850
	NetShare::Run_Mode_Slot_37(); // 0x5E2FA0
	// "O" and the observer row as a character ('0' plus the row, 8 for
	// none; quirk kept: a row from 10 on is no digit).
	int const row = NetShare::ObserverRow < 0 ? 8 : NetShare::ObserverRow; // 0x8316A4
	char slot[3] = {'O', static_cast<char>(static_cast<char>(row) + '0'), 0};
	Debug::Log("Sending observer slot of %c\n", static_cast<int>(slot[1])); // 0x84AD00
	bool haveChat = true;
	if constexpr (Fixes::Enabled) {
		haveChat = Chat != nullptr; // (see FIX WOLObserverSlotNullChat)
	}
	if (haveChat) {
		Chat->RequestPublicGameOptions(slot); // 0xAC116C, slot +0x3C
	}
	Send_Slot_List();                       // 0x77DB90
	NetShare::Send_Game_Options(true, false); // 0x5E32D0
	if (NetShare::IsHandleNetworkName()) {  // 0x5E8760
		Send_User_Pings();                  // 0x7A0F40
		if (GamePhase == 0) {               // 0xB77E28
			Ping_Users();
		}
	}
}

// A guest's part: another user's node added, his own row enabled again.
void Guest_Saw_Join(TUser const * user)
{
	if ((user->flags & 0x8000) != 0) {
		return;
	}
	NodeNameType * const node = User_Node(user);
	node->SetCountry(-2);
	node->SetColor(-2);
	node->SetStartPoint(-2);
	node->SetTeam(-2);
	Add_Node(node);
	NetShare::EnableOwnRow(UI::FindDialog(0xC9), true); // 0x5EDDE0
	NetShare::ResetOtherMarks(); // 0x5E9850
}

// A user (this player or another) joined a game channel: his seat made
// and the host's or guest's part done. `count` is Users' count.
void Game_Channel_Join(TUser const * user, int count)
{
	int index = -1;
	{
		Wstring const name(user->name); // 0x7B4630
		for (int i = 0; i < Users.Count; ++i) {
			if (Game_stricmp(name.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; 0x7C8D20
				index = i;
				break;
			}
		}
	}
	// The user was just added, so he is found and, in a game channel,
	// normally among the sixteen seats; for another place the executable
	// moves and writes outside GameSeats (see FIX WOLJoinSeatBound).
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= 16) { // (see FIX WOLJoinSeatBound)
			return;
		}
	}
	std::memmove(static_cast<void *>(&GameSeats[index + 1]), static_cast<void const *>(&GameSeats[index]),
		static_cast<std::size_t>(15 - index) * sizeof(GameSeat)); // 0x7CA090: 0x8AC - index * 0x94 bytes
	std::memset(static_cast<void *>(&GameSeats[index]), 0, sizeof(GameSeat)); // 0x25 words
	// strcpy (a user's name, 10 bytes, fits the seat's 20).
	std::strcpy(GameSeats[index].Name, user->name);
	// The colour pass reads the first `count` seats, past the sixteen for
	// more users (see FIX WOLSeatColorPassBound).
	int seats = count;
	if constexpr (Fixes::Enabled) {
		seats = count < 16 ? count : 16; // (see FIX WOLSeatColorPassBound)
	}
	if (HostingGame == 1) { // 0xB77E4C
		Host_Saw_Join(user, index, seats);
	} else {
		Guest_Saw_Join(user);
	}
}

} // namespace

// gamemd 0x7A0F40 WOL::Send_User_Pings() (?)
void WOL::Send_User_Pings()
{
	int const count = Users.Count; // 0xB77900, read once
	TUser user; // zeroed (0x1B words)
	// The text built in 256 bytes ("P", the count as a character, then
	// strcat of each part).
	char text[256] = {'P', static_cast<char>(static_cast<char>(count) + '0'), 0};
	std::string grown; // (see FIX WOLUserPingsTextBound)
	if constexpr (Fixes::Enabled) {
		grown = text;
	}
	if (GamePhase != 0) { // 0xB77E28
		return;
	}
	// The executable's local is not set before the first answer.
	int ping;
	if constexpr (Fixes::Enabled) {
		// FIX WOLUserPingsUnset: the executable sends the uninitialized
		// ping word (garbage C++ cannot reproduce) when the first answer
		// sets none; this starts it at 0.
		ping = 0;
	}
	for (int i = 0; i < count; ++i) {
		if (i < Users.Count) {
			user = Users.Items[i];
		}
		bool haveNetUtil = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLUserPingsNullNetUtil: the executable calls through a
			// null utility object (0xAC1170); this leaves the ping as it
			// was.
			haveNetUtil = NetUtil != nullptr;
		}
		if (haveNetUtil) {
			NetUtil->GetAvgPing(user.ipaddr, &ping); // 0xAC1170, slot +0x20; +0x18
		}
		char part[0x80];
		std::sprintf(part, ",%s,%d", user.name, ping); // 0x7C8EF4; 0x84D24C
		if constexpr (Fixes::Enabled) {
			// FIX WOLUserPingsTextBound: the executable's strcat writes past
			// the 256-byte text from about the eleventh user on; this lets
			// the text grow instead.
			grown += part;
		} else {
			std::strcat(text, part);
		}
		Got_Ping(user.name, ping); // 0x7A0EA0
	}
	char const * sent = text;
	if constexpr (Fixes::Enabled) {
		sent = grown.c_str(); // (see FIX WOLUserPingsTextBound)
	}
	Debug::Log("Sending pings for users: %s\n", sent); // 0x84D22C
	NetShare::Send_Public_Game_Options(sent); // 0x5E3720
}

// gamemd 0x7A2230 WOL::Set_Player_Address(char const *, char const *, char const *, char const *) (?)
void WOL::Set_Player_Address(char const * name, char const * address, char const * firewall, char const * port)
{
	if (name == nullptr || address == nullptr || firewall == nullptr || port == nullptr) {
		return;
	}
	unsigned addressValue = 0;
	unsigned firewallValue = 0;
	unsigned portValue = 0;
	std::sscanf(address, "%X", &addressValue);   // 0x7CA530; 0x825BD0
	std::sscanf(firewall, "%X", &firewallValue);
	std::sscanf(port, "%X", &portValue);
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if constexpr (Fixes::Enabled) {
			// FIX WOLPlayerAddressEmptyRow: the executable reads the name of
			// an empty row through its null node; this skips empty rows.
			if (node == nullptr) {
				continue;
			}
		}
		if (Game_stricmp(name, WideToCharRing(node->Name)) == 0) { // 0x7350C0; 0x7C8D20
			unsigned char const network[4] = {};
			unsigned char const part[6] = {static_cast<unsigned char>(addressValue),
				static_cast<unsigned char>(addressValue >> 8), static_cast<unsigned char>(addressValue >> 16),
				static_cast<unsigned char>(addressValue >> 24), 0, 0};
			session.unknown_2994[row].Set(network, part, 0); // 0xA8DBCC + row * 12; 0x53ED20
			session.PlayerFirewall[row] = firewallValue;    // 0xA8DC2C
			session.unknown_2FF8[row] = static_cast<int>(portValue); // 0xA8E230
			return;
		}
	}
}

// gamemd 0x7A2330 WOL::Setup_Tour_Match(char const *) (?)
void WOL::Setup_Tour_Match(char const * text)
{
	// strcpy into 256 bytes, unbounded.
	char local[256];
	std::string copy;
	char * buffer = local;
	if constexpr (Fixes::Enabled) {
		// FIX WOLTourMatchTextBound: the executable's strcpy writes a start
		// text of 256 bytes or more past its 256-byte copy; this copies a
		// text of any length.
		copy = text;
		buffer = copy.data();
	} else {
		std::strcpy(local, text);
	}
	// FIX WOLTourMatchMissingField: the executable calls atol with the
	// null strtok answers for a missing country or colour; this reads 0
	// then (in Number).
	for (int player = 0; player < 2; ++player) {
		char * const name = player == 0 ? std::strtok(buffer, ":,") : std::strtok(nullptr, ","); // 0x7C9CC2; 0x84D68C, 0x817F70
		long const country = Number(std::strtok(nullptr, ","));
		long const color = Number(std::strtok(nullptr, ","));
		char * const address = std::strtok(nullptr, ",");
		char * const firewall = std::strtok(nullptr, ",");
		char * const port = std::strtok(nullptr, ",");
		Set_Player_Address(name, address, firewall, port); // 0x7A2230
		Wstring const shown(name); // 0x7B4630
		Apply_Player_Options(&shown, static_cast<int>(country), static_cast<int>(color), -2, -2); // 0x77ED00
	}
	SessionClass & session = SessionClass::Instance;
	MapSeedClass & seed = MapSeedClass::Instance; // 0xABDFD8
	seed.NumPlayers = 4; // 0xABE028
	std::strcpy(session.ScenarioFilename, "RandMap.Sed"); // 0xA8B8E0; 0x82BC30
	session.Config.ScenarioIndex = -1; // 0xA8B254
	Seam::Generate_Random_Map(UI::FindDialog(0x11F), &Service_Pump); // 0x595FB0; 0x77D710
	seed.Save("RandMap.Sed"); // 0x597730
	int index = 0;
	bool found = false;
	for (; index < session.MultiMission.Count; ++index) {
		if (session.MultiMission.Items[index]->Is_Random_Map()) { // 0x69ADF0
			found = true;
			break;
		}
	}
	char * const hash = NetShare::Settings_Hash_Text(); // 0x5E84D0
	if (found) {
		MultiMission * const mission = session.MultiMission.Items[index];
		mission->Set_Digest(hash);                       // 0x69AD80
		mission->Set_Description(seed.DescriptionBuffer); // 0x69ACD0; 0xABE050
	} else {
		// operator new of 0x1BC bytes and the constructor 0x69A980; a
		// mission the vector cannot take is lost (quirk kept).
		auto * const mission = new MultiMission("RandMap.Sed", seed.DescriptionBuffer, hash, true, nullptr, 2, 4);
		session.MultiMission.AddItem(mission);
	}
	::operator delete(hash); // 0x7C8B3D
	if (NetShare::Choose_Scenario(index)) { // 0x5E7BF0
		session.Config.ScenarioIndex = index;
	}
}

// gamemd 0x7A5890 CChatEventSink::OnChannelJoin(HRESULT, TChannel *, TUser *)
long WOL::CChatEventSink::OnChannelJoin(int res, TChannel * channel, TUser * User)
{
	if (static_cast<unsigned>(res) == 0x8004006Cu) {
		return 0;
	}
	WideChar text[64] = {}; // 128 bytes
	if (channel != nullptr) {
		// FIX WOLJoinLobbyNegative: the executable shows the name at
		// LobbyNames[n % 8] for a quick lobby of any number, the word
		// before the table for a negative one (garbage C++ cannot
		// reproduce); this keeps the channel's own name then (in
		// Shown_Channel_Name).
		Shown_Channel_Name(text, channel->name); // +0x34
	}
	if (res < 0) {
		Join_Failed(res);
		return 0;
	}
	JoiningChannel.name[0] = 0; // 0xB73C1C
	// FIX WOLAskSquadNullChat: the executable asks for a user's clan
	// through a null chat object (0xAC116C); this asks nothing then (in
	// Ask_Squad, for this player and for another).
	// FIX WOLJoinKickNullChat: the executable kicks a user who joins a
	// starting game through a null chat object; this kicks nothing then
	// (in Other_Joined).
	// FIX WOLJoinNoLadders: the executable looks the newcomer up in the
	// active ladder table through ActiveLadders (0xB77E0C), null before a
	// table is chosen; this takes it as no record (in Other_Joined).
	// FIX WOLJoinLadderNullNetUtil: the executable asks for the
	// newcomer's ladder and highscore records through a null utility
	// object (0xAC1170); this asks nothing then (in Other_Joined).
	if ((User->flags & 0x8000) != 0) {
		Self_Joined(channel, User, text);
	} else if (!Other_Joined(channel, User)) {
		return 0;
	}
	Add_User(channel, User);
	if ((User->flags & 0x8000) == 0 && channel->type == 0 && Quick_Match_Mode()) {
		// A quick lobby's newcomer queued for a match ping.
		PingQueue.Insert(Wstring(User->name), PingQueue.Count); // inline; 0xB76AD0
		if (PendingPings.Count == 0) { // 0xB76970
			Request_Match_Pings(); // 0x7A1060
		}
	}
	int const count = Users.Count; // 0xB77900
	if (channel->type != 0) {
		// FIX WOLJoinSeatBound: for a user at no place or from the
		// seventeenth on the executable moves and writes the seats
		// outside GameSeats (0xB76E40); this does nothing then (in
		// Game_Channel_Join).
		// FIX WOLSeatColorPassBound: the executable's colour pass reads
		// the seats of all the users, past the sixteen for more (garbage
		// C++ cannot reproduce); this reads the sixteen at most (in
		// Game_Channel_Join).
		// FIX WOLUserNodeNameBound: the executable's wcscpy copies the
		// widened name into the node's 20 characters unbounded, past them
		// for an unterminated name; this cuts it at 19 (in User_Node).
		// FIX WOLHostKickNullChat: the executable kicks a user the full
		// game has no room for through a null chat object; this kicks
		// nothing then (in Host_Saw_Join).
		// FIX WOLObserverSlotNullChat: the executable sends the observer
		// slot through a null chat object; this sends nothing then (in
		// Host_Saw_Join).
		// FIX WOLPingUsersNullNetUtil: the executable asks for the users'
		// pings through a null utility object; this asks nothing then (in
		// Ping_Users).
		// FIX WOLQuickGameNoColon: the executable copies the players'
		// part of a tour match's start text from null when the text has
		// no ':'; this sets up no tour match then (in Setup_Quick_Game).
		Game_Channel_Join(User, count);
	}
	Platform::Set_Event(Events[4]); // 0xB73694
	Refresh_Lobby_Lists(0, false);  // 0x783C80
	return 0;
}
