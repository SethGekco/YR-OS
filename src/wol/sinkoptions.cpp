// The chat sink's user list and private game options (CChatEventSink
// OnUserList, slot 15, and OnPrivateGameOptions, slot 21, declared in
// wol/eventsinks.h; wave 23w, WOL pass).

#include "wol/sinkoptions.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "lobby/lobbydecode.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/byteorder.h"
#include "platform/window.h"
#include "runtime/debuglog.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "winsock/firewallhelperclass.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/sinkcommon.h"
#include "wol/sinkjoin.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

char WOL::LadderBatch[0x200] = {}; // 0xB78620
bool WOL::PreviewReady = true;     // 0x8316D4 (1 in the image)

namespace {

using namespace WOL;
using Sink::Quick_Match_Mode;

// This player's nickname (0xB73E40, the Wstring the login sets).
char * Nick()
{
	return InitialValues::g_b73e40.PeekBuffer(); // 0x7B5440 / 0x7B5400
}

// Whether `key` is in its bucket of `table` (the bucket walked without a
// look at Count, as the slots' inline lookups do).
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

// The place in Users of the user called `name` (a Wstring made of it,
// 0x7B4630, compared without regard to case, 0x7C8D20), -1 for none.
int User_Index(char const * name)
{
	Wstring const key(name);
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900, read each step
		if (Game_stricmp(key.PeekBuffer(), Users.Items[i].name) == 0) { // +0x24
			return i;
		}
	}
	return -1;
}

// Whether the flagged user First_Flagged_User left (FlaggedUser, its name
// at 0xB777D4) is this player.
bool Is_Me(TUser const * user)
{
	return Game_stricmp(user->name, Nick()) == 0; // 0x7C8D20
}

// The options sent and the lobby's lists refreshed.
void Options_Changed()
{
	NetShare::Send_Game_Options(true, false); // 0x5E32D0
	Refresh_Lobby_Lists(0, false);            // 0x783C80
}

// Row `to` takes row `from`'s firewall behaviour, address and port.
void Copy_Row_Address(int to, int from)
{
	SessionClass & session = SessionClass::Instance;
	session.PlayerFirewall[to] = session.PlayerFirewall[from]; // 0xA8DC2C
	session.unknown_2994[to] = session.unknown_2994[from];     // 0xA8DBCC, the 12 bytes
	session.unknown_2FF8[to] = session.unknown_2FF8[from];     // 0xA8E230
}

// 'P': a guest asked the host for the map preview.
void Preview_Request(char const * name)
{
	if (HostingGame != 1) { // 0xB77E4C
		return;
	}
	Debug::Log("Received private preview request from channel guest\n"); // 0x84AEA0
	if (Users.Count < 2) {
		return;
	}
	// The flagged user (the channel's host) must be this player.
	TUser const * const host = First_Flagged_User(); // inline (0x7931A0)
	if (host == nullptr || !Is_Me(host)) {
		return;
	}
	if (GamePhase != 0 || Channel.type == 0) { // 0xB77E28; 0xB76B10
		return;
	}
	PreviewClass * const preview = ModemLobby::Preview; // 0xAC1154
	if (preview == nullptr || preview->ImageSurface == nullptr || !PreviewReady) { // +0x00; 0x8316D4
		return;
	}
	if (User_Index(name) == -1) {
		return;
	}
	// The asking user's record is copied (next cleared) into the register
	// User_List_To_Session_Players does not read: left out.
	User_List_To_Session_Players(); // 0x792F10
	int const held = ChatHeld; // 0xB77DCC
	ChatHeld = 1;
	NetShare::Send_Preview(preview); // 0x5E7EB0
	ChatHeld = held;
}

// 'Z4': the port the user (in a player row by name) wants to be sent to.
void Port_Notification(char const * name, char const * digits)
{
	Debug::Log("Got PRIVATE_OPTION_PORT_NOTIFICATION from %s\n", name); // 0x84AF80
	long const port = std::atol(digits); // 0x7C9B72
	Debug::Log("Player %s is telling us we should send to port %d\n", name, static_cast<int>(port & 0xFFFF)); // 0x84AF4C
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		// An empty row's name (+0x00 of the null node) is null; the
		// executable compares the null WideToCharRing gives for it (see FIX
		// WOLPortNoticeEmptyRow).
		if constexpr (Fixes::Enabled) {
			if (node == nullptr) { // (see FIX WOLPortNoticeEmptyRow)
				continue;
			}
		}
		if (Game_stricmp(WideToCharRing(node != nullptr ? node->Name : nullptr), name) == 0) { // 0x7350C0; 0x7C8D20
			session.SendPorts[row] = static_cast<unsigned short>(port); // 0xA8E050, a word
			return;
		}
	}
}

// The next field of the options as a number (atol, 0 for none).
int Number_Field(char * text)
{
	char const * const field = std::strtok(text, ","); // 0x7C9CC2; 0x817F70
	return field != nullptr ? static_cast<int>(std::atol(field)) : 0; // 0x7C9B72
}

// The next field as hexadecimal (sscanf "%X", 0 for none). The
// executable tests the field for null except when `tested` is false (the
// address: sscanf gets the null strtok gives; see FIX
// WOLPrivateOptionsNoAddress).
unsigned Hex_Field(bool tested = true)
{
	char const * const field = std::strtok(nullptr, ","); // 0x7C9CC2
	unsigned value = 0;
	if constexpr (Fixes::Enabled) {
		tested = true; // (see FIX WOLPrivateOptionsNoAddress)
	}
	if (!tested || field != nullptr) {
		std::sscanf(field, "%X", &value); // 0x7CA530; 0x825BD0
	}
	return value;
}

// 'R': a user's own options ("R<country>,<color>,<start>,<team>,<address>,
// <firewall>,<port>", the last three hexadecimal) for his player row.
void Private_Options(char const * name, char const * options)
{
	SessionClass & session = SessionClass::Instance;
	// strdup (0x7D5408) and free (0x7C93E8) around the work: a copy.
	std::string copy(options);
	char * const text = copy.data();
	// The row whose node's name (a WideWstring of it, 0x7B66D0, narrowed
	// into a Wstring, 0x7B7F90) is `name` without regard to case.
	int row = 0;
	for (; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		// An empty row gives the empty text (its name, +0x00 of the null
		// node, is null), matched by an empty name, and then the executable
		// reads the null node (see FIX WOLPrivateOptionsEmptyRow).
		if constexpr (Fixes::Enabled) {
			if (node == nullptr) { // (see FIX WOLPrivateOptionsEmptyRow)
				continue;
			}
		}
		WideWstring const wide(node != nullptr ? node->Name : nullptr);
		Wstring narrow;
		narrow.FromWide(wide);
		if (Game_stricmp(narrow.PeekBuffer(), name) == 0) {
			break;
		}
	}
	if (row == 8) {
		return;
	}
	int country = Number_Field(text);
	int color = Number_Field(nullptr);
	int start = Number_Field(nullptr);
	int team = Number_Field(nullptr);
	// The address field untested (see FIX WOLPrivateOptionsNoAddress).
	unsigned const address = Hex_Field(false);
	IPXAddressClass local; // 0x53ECB0
	if (address != 0) {
		unsigned char const network[4] = {};
		unsigned char const node[6] = {static_cast<unsigned char>(address), static_cast<unsigned char>(address >> 8),
			static_cast<unsigned char>(address >> 16), static_cast<unsigned char>(address >> 24), 0, 0};
		local.Set(network, node, 0); // 0x53ED20
		session.unknown_2994[row] = local; // 0xA8DBCC + row * 12
	}
	unsigned const firewall = Hex_Field();
	session.PlayerFirewall[row] = firewall; // 0xA8DC2C
	unsigned const port = Hex_Field();
	session.unknown_2FF8[row] = static_cast<int>(port); // 0xA8E230
	Debug::Log("Got private options from %s: House=%d, Color=%d, Start=%d, Ally=%d, LocalAddress=%s, "
			   "firewall=%08X, port_base=%d\n",
		name, country, color, start, team, local.AsString(nullptr), firewall, port); // 0x84AED8; 0x53F0E0

	void * dialog = UI::FindDialog(0xC2); // 0x775940
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xC9);
	}
	NodeNameType * const node = session.PlayerRowNodes[row];
	int const oldCountry = node->GetCountry(); // 0x696F10
	bool toObserver = false;   // [esp+0x11]
	bool fromObserver = false; // [esp+0x13]
	bool done = false;         // [esp+0x12]
	if (oldCountry == -3) {
		fromObserver = country != -3;
	} else if (country == -3) {
		toObserver = true;
	}
	// The row whose node the settings below go to ([esp+0x18], row * 4):
	// the row found, or the one the node moved to out of the observer row.
	int nodeRow = row;

	// The host's own row (row 0) may not become the observer's when the
	// game mode's slot 47 says no: nothing more.
	if (TUser const * const host = First_Flagged_User()) { // inline
		if (Is_Me(host) && row == 0 && toObserver && session.MPGameMode != nullptr // 0xA8B23C
			&& !session.MPGameMode->vt_entry_BC()) { // slot +0xBC
			toObserver = false;
			done = true;
		}
	}
	// Out of the observer row, done by the host.
	if (fromObserver) {
		TUser const * const host = First_Flagged_User();
		if (host != nullptr && Is_Me(host)) {
			if (NetShare::AreRowsFull()) { // 0x5E9510
				// No player row open: the user's row becomes the open
				// observer slot (quirk kept: he keeps no row).
				NetShare::Row_Node_Changed(dialog, NetShare::RowControlId(row), NodeNameType::OpenObserverSlot,
					0); // 0x5E98F0; 0x5EC9F0; 0xAC11B4
				done = true;
				Send_Slot_List(); // 0x77DB90
				Options_Changed();
			} else {
				node->SetCountry(-2); // 0x696F90
				node->SpectatorFlag = 0; // +0x6B
				NetShare::Row_Node_Changed(dialog, NetShare::RowControlId(NetShare::ObserverRow), // 0x8316A4
					NodeNameType::OpenObserverSlot, 0);
				int const placed = NetShare::PlaceNode(node); // 0x5E9240
				NetShare::Row_Node_Changed(dialog, NetShare::RowControlId(placed), node, 0);
				Send_Slot_List();
				// With no row open (-1; the rows were not full, so one is)
				// the executable writes before the per-row tables and reads
				// the word before PlayerRowNodes as the node (see FIX
				// WOLPrivateOptionsPlacedRow).
				bool placedInRow = true;
				if constexpr (Fixes::Enabled) {
					placedInRow = placed >= 0 && placed < 8; // (see FIX WOLPrivateOptionsPlacedRow)
				}
				if (placedInRow) {
					Copy_Row_Address(placed, row);
					nodeRow = placed;
				}
			}
		}
	}
	// Into the observer row, done by the host.
	if (toObserver) {
		TUser const * const host = First_Flagged_User();
		if (host != nullptr && Is_Me(host)) {
			if (NetShare::NoOpenObserverRow()) { // 0x5E9560
				// No open observer row: the user's row opened (quirk kept:
				// he keeps no row).
				NetShare::Row_Node_Changed(dialog, NetShare::RowControlId(row), NetShare::OpenSlot, 0); // 0xAC119C
				Send_Slot_List();
				Options_Changed();
				return;
			}
			node->SetCountry(-3);
			node->SpectatorFlag = 0xFFFFFFFFu;
			NetShare::Row_Node_Changed(dialog, NetShare::RowControlId(row), NetShare::OpenSlot, 0);
			NetShare::Row_Node_Changed(dialog, NetShare::RowControlId(NetShare::ObserverRow), node, 0);
			Send_Slot_List();
			GDlgSupp::FillObserverCombo(dialog, GDlgSupp::ControlAId(NetShare::ObserverRow)); // 0x4E3B00; 0x4E37D0
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, NetShare::RowControlId(NetShare::ObserverRow)),
				0x4F1, 0, 1); // 0x7E14A8; 0x7E14A4
			int const colorCombo = GDlgSupp::ControlBId(NetShare::ObserverRow); // 0x4E41D0
			GDlgSupp::FillRandomColorCombo(dialog, colorCombo); // 0x4E4770
			GDlgSupp::SelectColor(dialog, colorCombo, 8);       // 0x4E49A0
			int const observerRow = NetShare::ObserverRow;
			Options_Changed();
			// An observer row outside the eight (-1 for none) is written
			// outside the per-row tables in the executable (see FIX
			// WOLPrivateOptionsObserverRow).
			bool observerInRow = true;
			if constexpr (Fixes::Enabled) {
				observerInRow = observerRow >= 0 && observerRow < 8; // (see FIX WOLPrivateOptionsObserverRow)
			}
			if (observerInRow) {
				Copy_Row_Address(observerRow, row);
			}
			return;
		}
	}
	if (done) {
		return;
	}

	// The country: one the game mode turns down (slot 7) becomes the old one
	// when the mode takes that, else the mode's default (slot 10).
	bool countryChanged = oldCountry != country;
	if (session.MPGameMode == nullptr || session.MPGameMode->vt_entry_1C(static_cast<unsigned>(country))) { // slot +0x1C
		if (countryChanged) {
			session.PlayerRowNodes[nodeRow]->SetCountry(country);
		}
	} else {
		if (session.MPGameMode->vt_entry_1C(static_cast<unsigned>(oldCountry))) {
			country = oldCountry;
		} else {
			country = session.MPGameMode->vt_entry_28(); // slot +0x28
		}
		countryChanged = true;
		session.PlayerRowNodes[nodeRow]->SetCountry(country);
	}
	// The colour and the start: a taken one becomes random (-2).
	bool const colorChanged = session.PlayerRowNodes[nodeRow]->GetColor() != color; // 0x696F20
	if (colorChanged) {
		if (session.Is_Color_Taken(color)) { // 0x69B600
			color = -2;
		}
		session.PlayerRowNodes[nodeRow]->SetColor(color); // 0x696FC0
	}
	bool const startChanged = session.PlayerRowNodes[nodeRow]->GetStartPoint() != start; // 0x696F50
	if (startChanged) {
		if (NetShare::StartTaken(start)) { // 0x5E9720
			start = -2;
		}
		session.PlayerRowNodes[nodeRow]->SetStartPoint(start); // 0x696FF0
	}
	// The team: one the game mode cannot ally with (slot 13) becomes the
	// mode's default (slot 11; the executable tests the mode for null again
	// there, -2 without one: dead).
	bool const teamChanged = session.PlayerRowNodes[nodeRow]->GetTeam() != team; // 0x696F70
	if (teamChanged) {
		if (session.MPGameMode != nullptr && !session.MPGameMode->CanAllyWith(team)) { // slot +0x34
			team = session.MPGameMode->vt_entry_2C(); // slot +0x2C
		}
		session.PlayerRowNodes[nodeRow]->SetTeam(team); // 0x697020
	}
	if (countryChanged || colorChanged || startChanged || teamChanged) {
		Options_Changed();
	}
}

// A user's clan: its record asked for when he has a clan (squadID) without
// its abbreviation, else the clan's ladder when the abbreviation is not in
// TournamentLadders.
void Ask_Clan(TUser const * user)
{
	if (user->squadID != 0 && user->squadabbrev[0] == 0) { // +0x14, +0x57
		++SquadRequests; // 0xB77DDC
		bool haveChat = true;
		if constexpr (Fixes::Enabled) {
			haveChat = Chat != nullptr; // (see FIX WOLAskClanNullChat)
		}
		if (haveChat) {
			Chat->RequestSquadInfo(user->squadID); // 0xAC116C, slot +0xB0
		}
		return;
	}
	if (NetUtil == nullptr || user->squadID == 0 || user->squadabbrev[0] == 0) { // 0xAC1170
		return;
	}
	Wstring key(user->squadabbrev); // 0x7B4630
	key.ToLower();                  // 0x7B5B30
	if (!Bucket_Has(TournamentLadders, key)) { // 0xB768C0, its hash 0xB768D8
		// (?) The clan ladder's product number: the constant 0x802100, not
		// ProductSKU.
		NetUtil->RequestLadderList(LadderHost, LadderPort, user->squadabbrev, 0x802100u, -1, 0,
			0); // slot +0x14; 0xB761A8, 0xB77A90
	}
}

// The user put in Users (a copy without next): in a chat channel by
// UserSortMode, in a game channel at the end.
void List_User(TUser const * user)
{
	TUser copy = *user;  // the 0x1B words
	copy.next = nullptr; // +0x20
	if (Channel.type != 0) { // 0xB76B10
		Users.Insert(copy, Users.Count); // 0x7ACA00
		return;
	}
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
}

// LadderBatch's users asked for their ladder records and high scores.
void Ask_Batch()
{
	if constexpr (Fixes::Enabled) {
		if (NetUtil == nullptr) { // (see FIX WOLAskBatchNullNetUtil)
			return;
		}
	}
	unsigned long const sku = ProductSKU & 0xFFFF00u; // 0x84A234
	NetUtil->RequestLadderList(LadderHost, LadderPort, LadderBatch, sku, -1, 0, 0); // slot +0x14
	NetUtil->RequestHighscore(LadderHost, LadderPort, LadderBatch, sku);           // slot +0x38
}

// `text` appended to LadderBatch (strcat, unbounded; 21 names of nine
// characters fit; see FIX WOLLadderBatchBound).
void Batch_Append(char const * text)
{
	if constexpr (Fixes::Enabled) {
		std::size_t const used = std::strlen(LadderBatch); // (see FIX WOLLadderBatchBound)
		std::strncat(LadderBatch, text, sizeof(LadderBatch) - used - 1);
	} else {
		std::strcat(LadderBatch, text);
	}
}

// A guest of a game channel: the user's seat made and, for another user,
// his node added.
void Seat_Guest_User(TUser const * user)
{
	int const index = User_Index(user->name);
	// The user was just listed, so he is normally found among the sixteen
	// seats; for another place the executable clears and writes the 0x94
	// bytes outside GameSeats (see FIX WOLGuestSeatBound).
	bool seated = true;
	if constexpr (Fixes::Enabled) {
		seated = index >= 0 && index < 16; // (see FIX WOLGuestSeatBound)
	}
	if (seated) {
		std::memset(static_cast<void *>(&GameSeats[index]), 0, sizeof(GameSeat)); // 0xB76E40, 0x25 words
		// strcpy (a user's name, 10 bytes, fits the seat's 20).
		std::strcpy(GameSeats[index].Name, user->name);
	}
	if (Game_stricmp(user->name, Nick()) == 0) { // 0x7C8D20
		return;
	}
	if (NodeNameType::Array.Count == 1) { // 0xA8DA84
		// wcscpy (0x7CA489), unbounded (see FIX WOLGuestNameCopyBound).
		WideChar const * const wide = CharToWideRing(user->name); // 0x735120
		if constexpr (Fixes::Enabled) {
			std::size_t i = 0;
			for (; i + 1 < sizeof(Game::NetworkText) / sizeof(Game::NetworkText[0]) && wide[i] != 0; ++i) {
				Game::NetworkText[i] = wide[i]; // 0xA8D610
			}
			Game::NetworkText[i] = 0;
		} else {
			std::char_traits<WideChar>::copy(Game::NetworkText, wide, std::char_traits<WideChar>::length(wide) + 1);
		}
	}
	// operator new of 0x85 bytes (0x7C8E17) and the address's constructor
	// (0x53ECB0) on +0x28, then all 0x85 bytes zeroed. A failed
	// allocation throws here (the executable goes on with null).
	auto * const node = new NodeNameType();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	// The name: a Wstring of it (0x7B4630) widened into a WideWstring
	// (0x7B7ED0) and copied (wcscpy 0x7CA489, unbounded; see FIX
	// WOLGuestNameCopyBound).
	WideWstring wide;
	{
		Wstring const narrow(user->name);
		wide.FromNarrow(narrow);
	}
	WideChar const * const text = wide.PeekBuffer(); // 0x7B7100
	if constexpr (Fixes::Enabled) {
		for (std::size_t i = 0; i + 1 < sizeof(node->Name) / sizeof(node->Name[0]) && text[i] != 0; ++i) {
			node->Name[i] = text[i];
		}
	} else {
		std::char_traits<WideChar>::copy(node->Name, text, std::char_traits<WideChar>::length(text) + 1);
	}
	// The address: the user's (ntohl, 0x7C896E), its bytes high first as
	// the node's first four, the rest, the network number and the port zero
	// (the constructor 0x53ECE0 into a temporary, its 12 bytes copied).
	unsigned const host = Platform_SwapBytes32(user->ipaddr); // +0x18
	unsigned char const network[4] = {};
	unsigned char const part[6] = {static_cast<unsigned char>(host >> 24), static_cast<unsigned char>(host >> 16),
		static_cast<unsigned char>(host >> 8), static_cast<unsigned char>(host), 0, 0};
	IPXAddressClass const address(network, part, 0);
	static_assert(sizeof(IPXAddressClass) == 12);
	std::memcpy(node->Address, &address, sizeof address);
	node->SetCountry(-2); // 0x696F90
	node->SetColor(-2);
	node->SetStartPoint(-2);
	node->SetTeam(-2);
	// DynamicVectorClass::AddItem inline; a node the vector cannot take is
	// lost (quirk kept).
	NodeNameType::Array.AddItem(node); // 0xA8DA74
}

// This player's own options sent to the channel's first user ("Sending
// private game options").
void Send_Own_Options()
{
	SessionClass & session = SessionClass::Instance;
	NetShare::QuietColorInUse = 1; // 0xAC1178
	if (HostingGame == 0) { // 0xB77E4C
		NetShare::EnableOwnRow(UI::FindDialog(0xC9), true); // 0x775940; 0x5EDDE0
	}
	NetShare::ResetOtherMarks(); // 0x5E9850
	WOLAPIOptions options; // both words zeroed
	options.Read();        // 0x5175F0
	RefCountPtr holder;    // rc_ptr<PlayerProfile> (vtable 0x7F3F44); 0x65D430
	if (options.IsBit1Clear()) { // 0x5176B0
		RefCountPtr loaded;
		PlayerProfile::Load(loaded, InitialValues::g_b73e40); // 0x778A20; 0xB73E40
		holder.Assign(loaded.Pointer); // 0x65D480
	} else {
		holder.Assign(HeldProfile.Pointer); // 0xB75E4C
	}
	auto const * const profile = static_cast<PlayerProfile const *>(holder.Pointer);
	if constexpr (Fixes::Enabled) {
		// (see FIX WOLOwnOptionsNoProfile)
		session.SetSide(profile != nullptr ? profile->Country : 0, false); // +0x1C; 0x69B760
		session.SetColor(profile != nullptr ? profile->Color : 0, false);  // +0x20; 0x69B7E0
	} else {
		session.SetSide(profile->Country, false); // +0x1C; 0x69B760
		session.SetColor(profile->Color, false);  // +0x20; 0x69B7E0
	}
	bool const quick = Quick_Match_Mode();
	if (Game::ObserverMode != 0) { // 0xAC10C8
		if (!quick) {
			session.SetSide(-3, false);
			session.SetColor(-2, false);
		}
	} else if (!quick && session.GetChosenSide() == -3) { // 0x69B700
		// Still an observer's side from before: the first node's.
		if (NodeNameType::Array.Count != 0) { // 0xA8DA84
			session.SetSide(NodeNameType::Array.Items[0]->GetCountry(), false); // 0xA8DA78; 0x696F10
			session.SetColor(NodeNameType::Array.Items[0]->GetColor(), false);  // 0x696F20
		} else {
			session.SetSide(-2, false);
			session.SetColor(-2, false);
		}
	}
	unsigned char network[4] = {};
	unsigned char node[6] = {};
	unsigned short port = 0;
	session.unknown_2988.Get(network, node, &port); // 0xA8DBC0; 0x53ED60
	unsigned const local = static_cast<unsigned>(node[0]) | static_cast<unsigned>(node[1]) << 8
		| static_cast<unsigned>(node[2]) << 16 | static_cast<unsigned>(node[3]) << 24;
	char text[0x80] = {}; // 128 bytes
	std::snprintf(text, sizeof text, "R%d,%d,%d,%d,%x,%x,%x", session.GetChosenSide(), session.GetChosenColor(), -2,
		-2, local, FirewallHelperClass::Instance.Behavior & 0xFFFFu,
		static_cast<unsigned>(session.unknown_2FF0)); // 0x7C8EF4; 0x84ADC4; 0xABFEC8, 0xA8E228
	Debug::Log("Sending private game options (%s)\n", text); // 0x84ADA0
	if (Users.Count > 0) { // 0xB77900
		TUser first = Users.Items[0]; // the 0x1B words
		bool haveChat = true;
		if constexpr (Fixes::Enabled) {
			haveChat = Chat != nullptr; // (see FIX WOLOwnOptionsNullChat)
		}
		if (haveChat) {
			Chat->RequestPrivateGameOptions(&first, text); // 0xAC116C, slot +0x38
		}
	}
}

} // namespace

// gamemd 0x7A8260 CChatEventSink::OnPrivateGameOptions(HRESULT, TUser *, char *)
long WOL::CChatEventSink::OnPrivateGameOptions(int res, TUser * User, char * options)
{
	(void)res; // not read
	if (ChatMuted) { // 0xB77DC1
		return 0;
	}
	// Once a game is under way, and in a quick match, only the 'Z' kind.
	if (GamePhase != 0 && options[0] != 'Z') { // 0xB77E28
		return 0;
	}
	if (Quick_Match_Mode() && options[0] != 'Z') {
		return 0;
	}
	char const * const name = User->name; // +0x24
	if (User_Index(name) == -1) {
		return 0;
	}
	switch (options[0]) {
	case 'P':
		Preview_Request(name);
		break;
	case 'R':
		// FIX WOLPrivateOptionsEmptyRow: the executable takes an empty row
		// for an empty name and reads its null node; this skips empty rows
		// (in Private_Options).
		// FIX WOLPrivateOptionsNoAddress: the executable hands sscanf the
		// null strtok gives for a missing address field; this reads 0
		// then (in Hex_Field).
		// FIX WOLPrivateOptionsPlacedRow: with no row open for a user out
		// of the observer row the executable writes before the per-row
		// tables and reads the word before PlayerRowNodes as the node; this
		// keeps the user's row then (in Private_Options).
		// FIX WOLPrivateOptionsObserverRow: the executable copies the
		// address into an observer row outside the eight (-1 for none),
		// outside the per-row tables; this copies nothing then (in
		// Private_Options).
		Private_Options(name, options + 1);
		break;
	case 'Z':
		if (options[1] == '4') {
			// FIX WOLPortNoticeEmptyRow: the executable compares the null
			// name of an empty row (_stricmp through null); this skips
			// empty rows (in Port_Notification).
			Port_Notification(name, options + 2);
		}
		break;
	default:
		break;
	}
	return 0;
}

// gamemd 0x7A7110 CChatEventSink::OnUserList(HRESULT, TChannel *, TUser *)
long WOL::CChatEventSink::OnUserList(int res, TChannel * channel, TUser * users)
{
	(void)channel; // not read: the kept channel (Channel) decides
	if (ChatMuted) { // 0xB77DC1
		return 0;
	}
	std::memset(LadderBatch, 0, sizeof LadderBatch); // 0x80 words at 0xB78620
	Wstring name; // 0x7B4620
	if (res < 0) {
		return 0;
	}
	SessionClass const & session = SessionClass::Instance;
	Platform::Send_Dialog_Item_Message(UI::GetTopDialog(), 0x53E, 0x184, 0, 0); // LB_RESETCONTENT; 0x775B10; 0x7E1490
	Users.Count = 0; // 0xB77900: only the count
	int batched = 0;       // [esp+0x28]
	int seen = 0;          // [esp+0x34]
	bool hostListed = false; // [esp+0x16]
	// The walk keeps its cursor in `users` (the parameter's slot): null
	// after the loop.
	for (; users != nullptr; users = users->next) { // +0x20
		++seen;
		// FIX WOLAskClanNullChat: the executable asks for a user's clan
		// through a null chat object (0xAC116C); this asks nothing then (in
		// Ask_Clan).
		Ask_Clan(users);
		// The name is also copied (strcpy) into the buffer the options text
		// is later printed into: dead, left out.
		unsigned const flags = users->flags;
		List_User(users);
		if ((flags & 1) != 0) {
			hostListed = true;
		}
		name.Set(users->name); // 0x7B5A40; +0x24
		name.ToLower();        // 0x7B5B30
		if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B238, 0xA8B244
			if (!Bucket_Has(Teams, name)) { // 0xB76680, its hash 0xB76698
				TeamQueries.Insert(name, 0); // 0xB777A0; 0x7AE5D0
			}
		}
		if (!Bucket_Has(Locales, name)) { // 0xB76530, its hash 0xB76548
			LocaleQueries.Insert(name, 0); // 0xB765F8; 0x7AE5D0
		}
		bool haveLadders = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLUserListNoLadders: the executable looks each user up in
			// the active ladder table through ActiveLadders (0xB77E0C), null
			// before a table is chosen; this takes it as no record.
			haveLadders = ActiveLadders != nullptr;
		}
		bool const ranked = haveLadders && Bucket_Has(*ActiveLadders, name); // 0xB77E0C
		if (!ranked && seen < 100) {
			// Batched (quirk kept: not from the hundredth user on).
			name.Set(users->name);
			name.ToLower();
			// FIX WOLLadderBatchBound: the executable's strcat appends to
			// LadderBatch (0x200 bytes) unbounded; this cuts at its end (in
			// Batch_Append).
			Batch_Append(name.PeekBuffer()); // 0x7B5400
			Batch_Append(":");               // 0x8318B8
			++batched;
		}
		if (batched > 20) {
			// FIX WOLAskBatchNullNetUtil: the executable asks for the
			// batch's ladder records and high scores through a null utility
			// object (0xAC1170); this asks nothing then (in Ask_Batch).
			Ask_Batch();
			batched = 0;
			std::memset(LadderBatch, 0, sizeof LadderBatch);
		}
		if (Channel.type != 0 && HostingGame == 0) { // 0xB76B10, 0xB77E4C
			// FIX WOLGuestSeatBound: for a user at no place the executable
			// clears and writes the 0x94 bytes before GameSeats (and past
			// them from the seventeenth); this writes no seat then (in
			// Seat_Guest_User).
			// FIX WOLGuestNameCopyBound: the executable's wcscpy copies the
			// widened name into NetworkText and into the node's 20
			// characters unbounded, past them for an unterminated name; this
			// cuts each at 19 (in Seat_Guest_User).
			Seat_Guest_User(users);
		}
	}
	if (LadderBatch[0] != 0) {
		Ask_Batch();
	}
	if (Channel.type != 0) {
		// No host listed: this player leaves (User_Left of his record).
		if (!hostListed) {
			for (int i = 0; i < Users.Count; ++i) {
				TUser copy = Users.Items[i]; // the 0x1B words
				if (Game_stricmp(copy.name, Nick()) == 0) { // 0x7C8D20
					User_Left(&copy); // 0x785740
					break;
				}
			}
		}
		if (Channel.type != 0) {
			// A guest who is the only user: the executable compares the
			// name of the walk's cursor, null here, so it reads address
			// 0x24 and faults.
			bool cursor = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLUserListNullCursor: for a guest who is the only user
				// the executable compares the name of the walk's null cursor
				// (address 0x24) and faults; this does nothing then.
				cursor = users != nullptr;
			}
			if (HostingGame == 0 && Users.Count == 1 && cursor && Game_stricmp(users->name, Nick()) == 0) {
				User_Left(users);
			}
			if (Channel.type != 0) {
				// FIX WOLOwnOptionsNoProfile: the executable reads this
				// player's country and colour through a null profile; this
				// reads 0 then (in Send_Own_Options).
				// FIX WOLOwnOptionsNullChat: the executable sends the options
				// through a null chat object; this sends nothing then (in
				// Send_Own_Options).
				Send_Own_Options();
			}
		}
	}
	if (Quick_Match_Mode() && Channel.type == 0 && !Request_Match()) { // 0x7A0690
		Platform::Set_Event(Events[EventError]); // 0xB73698; SetEvent 0x7E1234
	}
	Refresh_Lobby_Lists(0, false); // 0x783C80
	return 0;
}
