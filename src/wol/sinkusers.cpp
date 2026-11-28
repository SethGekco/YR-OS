// The chat sink's user, squad and buddy answers (wave 24w): slots 23
// (OnGameStart), 30 (OnUserFlags), 32 (OnSquadInfo), 33 (OnUserLocale),
// 34 (OnUserTeam) and 37 (OnBuddyList) of CChatEventSink.
#include "wol/sinkusers.h"

#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/refcountptr.h"
#include "runtime/systemtimer.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/names.h"
#include "wol/sinkcommon.h"
#include "wol/sinkjoin.h"

#include <cstddef>
#include <cstring>
#include <ctime>

// gamemd 0x77D160 WOL::PagedTimer initializer (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine (0x77D190) only returns.
CDTimerClass WOL::PagedTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xB76478; 0x6C8C40

namespace {

using namespace WOL;

// Modelling: the executable's strcpy runs on past the record's end for a
// text longer than the record has room for; here the copy stops there.
void Copy_Text(char * field, std::size_t room, char const * text)
{
	std::size_t length = std::strlen(text) + 1;
	if (length > room) {
		length = room;
	}
	std::memcpy(field, text, length);
}

// The room from `field` of `user` to the end of the record.
std::size_t Room(TUser const & user, char const * field)
{
	return sizeof(TUser) - static_cast<std::size_t>(field - reinterpret_cast<char const *>(&user));
}

// The user put back in Users as UserSortMode (0xB77E48) sorts it: a copy
// of `user` without next (+0x20).
void Relist_User(TUser const & user)
{
	TUser copy = user;   // the 0x1B words
	copy.next = nullptr; // +0x20
	switch (UserSortMode) {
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
}

} // namespace

// gamemd 0x7A7B60 CChatEventSink::OnGameStart(HRESULT, Channel *, User *, int)
long WOL::CChatEventSink::OnGameStart(int /*res*/, TChannel * chan, TUser * users, int gameid)
{
	int const count = Users.Count; // 0xB77900, read once
	bool allListed = true;
	int listed = 0;
	// Modelling: the executable copies a stack temporary's unset word into
	// the timer's clock word; it is left alone here.
	PagedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0xB76478; 0x6C8C40
	PagedTimer.TimeLeft = 0;                                         // 0xB76480
	if (StartRequested) { // 0xB77E27
		return 0;
	}
	ChatHeld = 1; // 0xB77DCC
	for (TUser * user = users; user != nullptr; user = user->next) { // +0x20
		++listed;
		Wstring name(user->name); // 0x7B4630
		name.ToLower();           // 0x7B5B30
		int i = 0;
		for (; i < count; ++i) {
			Wstring other(Users.Items[i].name); // a copy of the entry's 0x1B words read in range
			other.ToLower();
			if (other == name) { // 0x7B4780
				break;
			}
		}
		if (i >= count) {
			allListed = false;
			break;
		}
	}
	if (listed != count || !allListed) {
		GameStartSent = false; // 0xB77DEC
		GamePhase = 0;         // 0xB77E28
		return 0;
	}

	if (Sink::Quick_Match_Mode()) {
		UI::CloseDialog(UI::FindDialog(0x117), 0); // 0x775940, 0x7757E0 (none: the top dialog)
	}
	UI::CloseDialog(UI::FindDialog(0xCF), 0);
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	WOLGameID = static_cast<unsigned>(gameid);          // 0xB779D4
	ResultsSKU = static_cast<int>(ProductSKU);          // 0xB77D6C <- 0x84A234
	GameStockKeepingUnit = 0x2300;                      // 0xB73814
	Tournament = Channel.tournament;               // 0xB779C4 <- 0xB76B24
	if (session.GameMode == 4 && (Channel.reserved >> 8 & 1) != 0) { // 0xB76B30
		Tournament = 2;
	}
	std::strcpy(PlayerName, InitialValues::g_b73e40.PeekBuffer()); // 0xB77830; 0xB73E40, 0x7B5400
	if (Users.Count > 0 && Users.Items != nullptr) {
		std::strcpy(HostName, Users.Items[0].name); // 0xB779E0
	}
	PlanetWestwoodStartTime = static_cast<int>(std::time(nullptr)); // 0xB77788; 0x7CA67F
	Debug::Log("OnGameStart\n"); // 0x84ADF8
	if (chan != nullptr) {
		LobbyNumber = static_cast<int>(chan->reserved & 0xFF); // 0xB77DD4; +0x20
	}
	StartingGame = false;  // 0xB77E26
	StartRequested = true; // 0xB77E27
	User_List_To_Session_Players(); // 0x792F10
	GamePhase = 2;
	Debug::Log("Starting a %d player game.\n", session.MPlayerCount); // 0x84ADDC; 0xA8B54C
	int const entries = Users.Count;
	for (int i = 0; i < entries; ++i) {
		FlaggedUser = Users.Items[i]; // 0xB777B0, the 0x1B words
		if ((FlaggedUser.flags & 1) != 0) {
			CharToWideString(session.MasterPlayerName, FlaggedUser.name, -1); // 0x735060; 0xA8E258, 0xB777D4
			break;
		}
	}
	session.MasterPlayerID = -1;                                       // 0xA8E2AC
	session.unknown_2E14 = Build_Connection_Pairs(session.unknown_2A14); // 0x7937B0; 0xA8E04C, 0xA8DC4C
	return 0;
}

// gamemd 0x7AB440 CChatEventSink::OnUserFlags(HRESULT, LPCSTR, unsigned int, unsigned int)
long WOL::CChatEventSink::OnUserFlags(int res, char * name, unsigned flags, unsigned mask)
{
	if (res != 0) {
		return 0;
	}
	// Quirk kept: the walk goes on after a user is taken out and put back,
	// one entry further on.
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		TUser copy = Users.Items[i];         // read in range
		if (Game_stricmp(copy.name, name) != 0) { // 0x7C8D20
			continue;
		}
		copy.flags = (copy.flags & mask) | flags;
		Users.Remove(i); // inline
		Relist_User(copy);
	}
	Refresh_Lobby_Lists(0, false); // 0x783C80
	return 0;
}

// gamemd 0x7A4EC0 CChatEventSink::OnSquadInfo(HRESULT, unsigned long, Squad *)
long WOL::CChatEventSink::OnSquadInfo(int res, unsigned id, TSquad * Squad)
{
	--SquadRequests; // 0xB77DDC
	if (ResetWordB77DE0 != 0) { // 0xB77DE0: this player's squad asked for
		ResetWordB77DE0 = 0;
		PlayerSquadID = static_cast<int>(id); // 0xB77DE4
		if (res != 0) {
			return 0;
		}
		std::strcpy(ResetBytes, Squad->abbreviation); // 0xB77A94; +0x191
	} else if (res != 0) {
		return 0;
	}
	// Quirk kept: as in OnUserFlags, the walk goes on one entry further on
	// after a user is taken out and put back.
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		TUser & user = Users.Items[i];
		if (user.squadID != id) { // +0x14
			continue;
		}
		Copy_Text(user.squadabbrev, Room(user, user.squadabbrev), Squad->abbreviation); // +0x57
		Copy_Text(user.squadname, Room(user, user.squadname), Squad->name);             // +0x2E; +0x168
		TUser const copy = user;
		Users.Remove(i); // inline
		Relist_User(copy);
	}
	Wstring key(Squad->abbreviation); // 0x7B4630
	key.ToLower();                    // 0x7B5B30
	bool ranked = false;
	for (auto const * node = TournamentLadders.Table[TournamentLadders.KeyHash(key)]; node != nullptr;
		 node = node->Next) { // 0xB768C0, its hash 0xB768D8; +0x70
		if (node->Key == key) {
			ranked = true;
			break;
		}
	}
	if (!ranked) {
		NetUtil->RequestLadderList(LadderHost, LadderPort, Squad->abbreviation, 0x802100u, -1, 0, 0); // 0xAC1170, slot +0x14
	}
	if (SquadRequests == 0) {
		Refresh_Lobby_Lists(0, false); // 0x783C80
	}
	return 0;
}

// gamemd 0x7AB8E0 CChatEventSink::OnUserLocale(HRESULT, User *)
long WOL::CChatEventSink::OnUserLocale(int res, TUser * users)
{
	bool own = false;
	if (res < 0) {
		Debug::Log("OnUserLocale callback failed!\n"); // 0x84B2B0
		return 0;
	}
	for (TUser * user = users; user != nullptr; user = user->next) { // +0x20
		Wstring key;          // 0x7B4620
		key.Set(user->name);  // 0x7B5A40
		key.ToLower();        // 0x7B5B30
		int removed = 0;
		Locales.Remove(key, &removed);   // 0xB76530; 0x7AE1F0
		Locales.Insert(key, user->Locale); // inline; +0x64
		// Quirk kept: the list's first user is the one compared, each time.
		if (Game_stricmp(users->name, InitialValues::g_b73e40.PeekBuffer()) != 0) { // 0x7C8D20; 0xB73E40
			continue;
		}
		WOLAPIOptions options; // both words zeroed
		options.Read();        // 0x5175F0
		RefCountPtr holder;    // rc_ptr<PlayerProfile> (vtable 0x7F3F44); 0x65D430
		if (options.IsBit1Clear()) { // 0x5176B0
			RefCountPtr loaded;
			PlayerProfile::Load(loaded, InitialValues::g_b73e40); // 0x778A20
			holder.Assign(loaded.Pointer);                        // 0x65D480
		} else {
			holder.Assign(HeldProfile.Pointer); // 0xB75E4C
		}
		auto * profile = static_cast<PlayerProfile *>(holder.Pointer);
		PlayerProfile fallback;
		if constexpr (Fixes::Enabled) {
			// FIX UserLocaleNullProfile: with bit 1 of the online options
			// set and no profile held the executable writes the locale
			// through null (a fault); this takes an empty profile instead.
			if (profile == nullptr) {
				profile = &fallback;
			}
		}
		Set_Profile_Locale(*profile, users->Locale, 2); // 0x77A700
		if (options.IsBit1Clear()) {
			profile->Save(InitialValues::g_b73e40); // 0x77A080
		}
		Debug::Log("OnUserLocale callback - Locale is %d\n", users->Locale); // 0x84B288
		own = true;
	}
	if (own) {
		Platform::Set_Event(Events[14]); // 0xB736BC; SetEvent 0x7E1234
	}
	return 0;
}

// gamemd 0x7ABD40 CChatEventSink::OnUserTeam(HRESULT, User *)
long WOL::CChatEventSink::OnUserTeam(int res, TUser * users)
{
	if (res < 0) {
		Debug::Log("OnUserTeam FAILED!\n"); // 0x84B2D0
		return 0;
	}
	Wstring key; // 0x7B4620
	for (TUser * user = users; user != nullptr; user = user->next) { // +0x20
		key.Set(user->name); // 0x7B5A40, not lowered
		// The bucket walked first (no Count test), then Remove inline.
		for (auto const * node = Teams.Table[Teams.KeyHash(key)]; node != nullptr; node = node->Next) { // 0xB76680, its hash 0xB76698
			if (node->Key == key) {
				int removed = 0;
				Teams.Remove(key, &removed); // inline; Shrink_Table 0x7AE460
				break;
			}
		}
		Teams.Insert(key, user->team); // inline; +0x68
	}
	Refresh_Lobby_Lists(0, false); // 0x783C80
	return 0;
}

// gamemd 0x7AC220 CChatEventSink::OnBuddyList(HRESULT, User *)
long WOL::CChatEventSink::OnBuddyList(int res, TUser * buddy_list)
{
	if (res < 0) {
		return 0;
	}
	for (TUser * user = buddy_list; user != nullptr; user = user->next) { // +0x20
		Wstring name(user->name); // 0x7B4630
		if (!Can_Add_Buddy(name)) { // 0x79C520
			continue;
		}
		Wstring const copy(name); // 0x7B4690
		Buddies.Insert(copy, Buddies.Count);             // 0xB73AA8; 0x7AE5D0
		BuddyFinds.Insert(copy, BuddyFinds.Count);       // 0xB76980; 0x7AE5D0
		LadderQueries.Insert(copy, LadderQueries.Count); // 0xB779B0, in line
		if (BuddyFindName.Length() != 0) { // 0xB73ACC; 0x7B54B0
			if (static_cast<unsigned>(static_cast<int>(std::time(nullptr)) - LastFindTime) < 5) { // 0x7CA67F; 0xB779D0
				continue;
			}
			BuddyFindName.ReleaseBuffer(); // 0x7B5340
		}
		if (BuddyFinds.Count == 0) {
			continue;
		}
		if (BuddyFinds.Get(&BuddyFindName, 0)) { // 0x7ACE30
			BuddyFinds.Remove(0);                // 0x7ACD60
		}
		LastFindTime = static_cast<int>(std::time(nullptr));
		TUser asked; // zeroed (0x1B words)
		Copy_Text(asked.name, Room(asked, asked.name), BuddyFindName.PeekBuffer()); // strcpy; 0x7B5400
		Chat->RequestFind(&asked); // 0xAC116C, slot +0x60
	}
	Send_Ladder_Queries(); // 0x79D110
	Sink::Answered(0x200);  // 0xC4 closed when none is left; focus to 0x540
	if (void * const buddies = UI::FindDialog(0x116)) { // 0x775940
		Refresh_Buddy_List(buddies);         // 0x79AF10
		Platform::Timer_Kill(buddies, 0x704); // KillTimer 0x7E148C
		Platform::Enable_Window(Platform::Get_Dialog_Item(buddies, 0x704), 1); // 0x7E14A8; EnableWindow 0x7E14A0
	}
	return 0;
}
