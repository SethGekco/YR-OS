// The internet lobby's user list (wave 22w, WOL pass): Refresh_Lobby_Lists
// and its rank pictures.

#include "wol/lobbylist.h"

#include "coopcamp/coopcampaignini.h"
#include "game/buildinfo.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"
#include "wol/names.h"

#include <cstdarg>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

Dictionary<Wstring, WOL::TLadder> * WOL::ActiveLadders = nullptr; // 0xB77E0C
WideChar WOL::LocaleText[64] = {};                                 // 0xB77840
int WOL::UserNameColumn = 0;     // 0xB779F4
int WOL::UserClanColumn = 0;     // 0xB76604
int WOL::UserLadderColumn = 0;   // 0xB76438
int WOL::UserStatusColumn = 0;   // 0xB73704
int WOL::UserHundredsColumn = 0; // 0xB7619C
int WOL::UserTensColumn = 0;     // 0xB76194
int WOL::UserOnesColumn = 0;     // 0xB76198
int WOL::UserInsigniaColumn = 0; // 0xB766BC
int WOL::UserCoopColumn = 0;     // 0xB76AC8
int WOL::PlayerClanColumn = 0;   // 0xB77D68
int WOL::PlayerSideColumn = 0;   // 0xB76470
int WOL::PlayerMarkColumn = 0;   // 0xB768FC
int WOL::PlayerPingColumn = 0;   // 0xB73AE4

namespace {

char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

// The empty wide string at 0x887734.
WideChar const Empty[1] = {0};

// The COLORREFs of GDlgSupp's colour table (0x8316A8), private to
// ui/gdlgsupp.cpp. MERGE: read GDlgSupp's table once it is exposed.
int const ColorValues[9] = {
	0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732, 0xBD2895, 0xEB9AFF, 0x606060,
};

// A colour of that table, indexed unchecked as the executable does (a
// seat's colour, a team): the words around the table for an index outside
// 0 to 8 (see FIX WOLLobbyTeamColorBound and FIX WOLLobbySeatColorBound).
int Color_Of(int index)
{
	return ColorValues[index];
}

// swprintf (0x7CA564) into `out` (`capacity` characters; unbounded in the
// executable).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The string table's text of `label` as wonline.cpp line `line` asks.
WideChar const * Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, WonlineFile, line); // 0x734E60
}

// The node of `key` in `table`, null for none: the bucket of the table's
// hash walked (Wstring::operator== 0x7B4780). Inline in the executable,
// without the Count test the template's Find has (each caller makes it
// or not, as noted there).
template<class V>
typename Dictionary<Wstring, V>::Node * Walk(Dictionary<Wstring, V> const & table, Wstring const & key)
{
	for (typename Dictionary<Wstring, V>::Node * node = table.Table[table.KeyHash(key)]; node != nullptr;
		node = node->Next) {
		if (node->Key == key) {
			return node;
		}
	}
	return nullptr;
}

// The ladder record of `key` in the active table, copied into `ladder`
// (the 0x1B words): false when the table is empty or has none. The
// executable reads the table through ActiveLadders unchecked, null before
// a ladder table is chosen (see FIX WOLLobbyNoLadders).
bool Find_Ladder(Wstring const & key, WOL::TLadder & ladder)
{
	Dictionary<Wstring, WOL::TLadder> const * const table = WOL::ActiveLadders; // 0xB77E0C
	if constexpr (Fixes::Enabled) {
		if (table == nullptr) { // (see FIX WOLLobbyNoLadders)
			return false;
		}
	}
	if (table->Count == 0) {
		return false;
	}
	Dictionary<Wstring, WOL::TLadder>::Node const * const node = Walk(*table, key); // next at +0x70
	if (node == nullptr) {
		return false;
	}
	ladder = node->Value;
	return true;
}

// The cell sent to `column` of row `row` (the owner-draw message 0x4A8 to
// the list 0x53E of `dialog`).
void Send_Cell(void * dialog, int column, int row, NetShare::ListCell * cell)
{
	std::uintptr_t const where = (static_cast<std::uintptr_t>(row) & 0xFFFF) << 16
		| (static_cast<std::uintptr_t>(column) & 0xFFFF);
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x4A8, where, reinterpret_cast<std::intptr_t>(cell)); // 0x7E1490
}

// The name set's destruction, inline twice in the executable: every node
// freed (its wide name, 0x7B6760, then 0x7C8B3D) and every bucket
// emptied, Count 0, then the table halved down to MinTableSize while
// KeepSize stays clear (each time the nodes rehashed with the set's hash),
// and the table freed.
void Free_Name_Set(NetShare::NameSet & set)
{
	for (unsigned b = 0; b < set.TableSize; ++b) {
		NetShare::NameSet::Node * node = set.Table[b];
		while (node != nullptr) {
			NetShare::NameSet::Node * const next = node->Next;
			delete node;
			node = next;
		}
		set.Table[b] = nullptr;
	}
	set.Count = 0;
	while (static_cast<unsigned>(set.MinTableSize) < set.TableSize && !set.KeepSize) {
		set.Shrink();
	}
	::operator delete(set.Table); // 0x7C8B3D
	set.Table = nullptr;
}

// The runtime's narrow tolower (0x7CAFF4) applied to a wide character, as
// the game channel's rows do: A to Z lowered, everything else kept (the
// "C" locale's answer, also above 0xFF).
WideChar Lower(WideChar c)
{
	return c >= u'A' && c <= u'Z' ? static_cast<WideChar>(c + 0x20) : c;
}

} // namespace

// gamemd 0x783A90 WOL::Rank_Digit_Picture(unsigned) (?)
BSurface * WOL::Rank_Digit_Picture(unsigned digit)
{
	static char const * const names[10] = {
		"number0.pcx", "number1.pcx", "number2.pcx", "number3.pcx", "number4.pcx", // 0x835FC8 .. 0x835F98
		"number5.pcx", "number6.pcx", "number7.pcx", "number8.pcx", "number9.pcx", // 0x835F8C .. 0x835F5C
	};
	if (digit > 9) { // `cmp ecx, 9; ja`
		return nullptr;
	}
	return PCX::Instance.GetSurface(names[digit], nullptr); // 0xAC4848; 0x6BA140
}

// gamemd 0x783B80 WOL::Rank_Insignia_Picture(THighscore const *) (?)
BSurface * WOL::Rank_Insignia_Picture(THighscore const * score)
{
	if (score == nullptr) {
		return nullptr;
	}
	unsigned const points = score->points; // +0x0C
	char const * name = "private.pcx"; // 0x836064
	if (points > 2000) {
		name = "comchief.pcx"; // 0x835FE4
	} else if (points > 1500) {
		name = "stargen.pcx"; // 0x836010
	} else if (points > 1000) {
		name = "general.pcx"; // 0x835FF4
	} else if (points > 500) {
		name = "briggenr.pcx"; // 0x836000
	} else if (points > 250) {
		name = "colonel.pcx"; // 0x83601C
	} else if (points > 150) {
		name = "major.pcx"; // 0x836028
	} else if (points > 80) {
		name = "lieutena.pcx"; // 0x836034
	} else if (points > 60) {
		name = "sergeant.pcx"; // 0x836044
	} else if (points > 31) {
		name = "corporal.pcx"; // 0x836054
	}
	return PCX::Instance.GetSurface(name, nullptr);
}

int const WOL::BuddyColumns[6] = {4, 0xD2, 0xE3, 0xF0, 0x101, 0x1A0}; // 0x84A1C4

namespace {

// One owner-draw cell (0x600630), destroyed with its holder (0x7B6760
// twice).
struct Buddy_Cell
{
	alignas(NetShare::ListCell) unsigned char Storage[sizeof(NetShare::ListCell)];
	NetShare::ListCell * Cell;

	// Kind `kind`, both texts "" (0x7B7600 with 0x887734).
	explicit Buddy_Cell(int kind) : Cell(OwnerDraw::Construct_List_Cell(Storage))
	{
		Cell->Kind = kind;
	}
	~Buddy_Cell() { Cell->~ListCell(); }
	Buddy_Cell(Buddy_Cell const &) = delete;
	Buddy_Cell & operator=(Buddy_Cell const &) = delete;
};

// The buddy dialog's picture `name` (PCX::Instance 0xAC4848; 0x6BA140).
BSurface * Buddy_Picture(char const * name)
{
	return PCX::Instance.GetSurface(name, nullptr);
}

// A quick lobby's shown name ("Lob_41_<n>"): the name of lobby n % 8
// (LobbyNames, u"" for none), then, from n 8 on, " " and n / 8 + 1 (C
// division and remainder; atol 0x7C9B72). A negative number reads the
// word before LobbyNames in the executable (see FIX
// WOLBuddyLobbyNegative).
WideWstring Quick_Lobby_Name(char const * channel)
{
	long const number = std::atol(channel + 7); // 0x7C9B72
	long const index = number % 8;
	long const lobby = number / 8;
	if constexpr (Fixes::Enabled) {
		if (index < 0) { // (see FIX WOLBuddyLobbyNegative)
			return WideWstring(CharToWideRing(channel)); // 0x735120
		}
	}
	WideWstring shown(WOL::LobbyNames[index]); // 0xB73E1C; 0x7B66D0
	if (lobby != 0) {
		shown += u" "; // 0x82083C; 0x7B6AE0
		WideWstring number_text;
		number_text.FromInteger(static_cast<int>(lobby + 1)); // 0x7B7DD0
		shown += number_text; // 0x7B6B60
	}
	return shown;
}

// The game `game` (a copy of an entry of Channels) shown in the cells of
// a buddy in it: the status "%hs %d/%d" (its name, its players and its
// slots), the kind (tournament, clan or plain), the password and the
// observers' pictures and the ping.
void Show_Buddy_Game(WOL::TChannel const & game, NetShare::ListCell & status, NetShare::ListCell & kind,
	NetShare::ListCell & password, NetShare::ListCell & observers, NetShare::ListCell & ping)
{
	using namespace WOL;
	// The extra information copied with strncpy (0x7C91D0) at most 128
	// bytes from the record copy's +0xE0, past its end for an unterminated
	// field (see FIX WOLBuddyGameInfoBound).
	char info[0x80];
	if constexpr (Fixes::Enabled) {
		std::memset(info, 0, sizeof info); // (see FIX WOLBuddyGameInfoBound)
		std::memcpy(info, game.exInfo, sizeof(game.exInfo));
	} else {
		std::strncpy(info, game.exInfo, 0x80); // 0x7C91D0
	}
	int version = 0;
	int checks = 0;
	int third = 0;
	int fourth = 0;
	int fifth = 0;
	Wstring last; // 0x7B4620
	Read_Comma_Fields(info, version, checks, third, fourth, fifth, last); // 0x77E820
	bool const observerSeat = fourth != 0 || fifth != 0;
	WideChar text[0xB2]; // the executable's 0x164-byte buffer at +0x1E8
	Format(text, 0xB2, u"%hs %d/%d", game.name, game.currentUsers - fourth + third,
		game.maxUsers - (observerSeat ? 1 : 0)); // 0x84A724
	status.Label.Set(text); // 0x7B7600

	kind.Kind = 2;
	if (game.tournament != 0) { // +0x14
		kind.Image = Buddy_Picture("woltrny.pcx"); // 0x8360D0
		kind.Text.Set(Text("TXT_TOURNAMENT_GAME", 0x680D)); // 0x84A6FC
	} else if ((game.reserved & 0x100) != 0) { // +0x20
		kind.Image = Buddy_Picture("wolclan.pcx"); // 0x83609C
		kind.Text.Set(Text("TXT_BATTLECLAN_GAME", 0x6810)); // 0x84A710
	} else {
		kind.Image = Buddy_Picture("gt18.bmp"); // 0x84CDA8
		kind.Text.Set(Empty);
	}
	bool const observersOnly = fourth == 0 && fifth != 0;
	if ((game.reserved & 0x600) != 0) {
		observers.Kind = 2;
		observers.Image = Buddy_Picture(observersOnly ? "wolrslkob.pcx" : "wolreslk.pcx"); // 0x83608C, 0x835D14
	} else if (observersOnly) {
		observers.Kind = 2;
		observers.Image = Buddy_Picture("wolob.pcx"); // 0x831DDC
	}
	if ((game.flags & 0x100) != 0) { // +0x1C
		password.Kind = 2;
		password.Image = Buddy_Picture("wolpriv.pcx"); // 0x8360A8
		password.Text.Set(Text("TXT_GAME_PASSWORD", 0x6830)); // 0x84A6E8
	}
	ping.Kind = 3;
	ping.Extra = game.latency; // +0x28
	Format(text, 0xB2, Text("WOL:GamePing", 0x6835), game.latency); // 0x84A6D0
	ping.Text.Set(text);
}

// The entry of Channels named `name` without case (_strcmpi 0x7C8D20,
// each entry copied first), null for none.
WOL::TChannel const * Find_Game(Wstring const & name)
{
	for (int i = 0; i < WOL::Channels.Count; ++i) { // 0xB76AE0
		if (Game_stricmp(WOL::Channels.Items[i].name, name.PeekBuffer()) == 0) { // +0x34
			return &WOL::Channels.Items[i];
		}
	}
	return nullptr;
}

} // namespace

// gamemd 0x79AF10 WOL::Refresh_Buddy_List(void *) (?)
void WOL::Refresh_Buddy_List(void * dialog)
{
	void * const list = Platform::Get_Dialog_Item(dialog, 0x689); // 0x7E14A8
	Platform::Send_Message(list, 0x49D, 0, 1); // 0x7E14A4: the redraw off
	for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8, read each pass
		Wstring name; // 0x7B4620
		if (i >= 0 && i < Buddies.Count) {
			name = Buddies.Items[i]; // 0x7B4940
		}
		WideWstring wide;
		wide.FromNarrow(name); // 0x7B7ED0
		int state = 0;
		if (int const * const found = BuddyStates.Find(name)) { // 0xB76990 inline, Count tested first
			state = *found;
		}
		std::intptr_t row = Platform::Send_Message(list, 0x4C5, 0, reinterpret_cast<std::intptr_t>(name.PeekBuffer()));
		if (row == -1) {
			row = Platform::Send_Message(list, 0x4C8, 0, reinterpret_cast<std::intptr_t>(name.PeekBuffer()));
		}
		Buddy_Cell nameCell(1);
		nameCell.Cell->Label.Set(wide.PeekBuffer()); // 0x7B7100
		nameCell.Cell->Text.Set(Empty);
		Buddy_Cell status(1);
		status.Cell->Text.Set(Empty);
		Buddy_Cell kind(0);
		kind.Cell->Label.Set(Empty);
		kind.Cell->Text.Set(Empty);
		Buddy_Cell password(0);
		password.Cell->Label.Set(Empty);
		password.Cell->Text.Set(Empty);
		Buddy_Cell observers(0);
		observers.Cell->Label.Set(Empty);
		observers.Cell->Text.Set(Empty);
		Buddy_Cell ping(0);
		ping.Cell->Label.Set(Empty);
		ping.Cell->Text.Set(Empty);

		int color = 0x808080;
		switch (state) { // the jump table 0x79BA3C
		case 1:
			status.Cell->Label.Set(Text("WOL:BuddyDisabledFind", 0x67BD)); // 0x84CDF0
			break;
		case 2:
			status.Cell->Label.Set(Text("WOL:BuddyOffline", 0x67C3)); // 0x84CDDC
			break;
		case 3:
			status.Cell->Label.Set(Text("WOL:BuddyOnline", 0x67C9)); // 0x84CDB4
			color = 0xF0F0;
			break;
		case 4: {
			// The chat channel he is in (the record copied, 0x43 words).
			TChannel const * const where = BuddyChannels.Find(name); // 0xB76608 inline, next at +0x110
			if (where == nullptr) {
				status.Cell->Label.Set(Text("WOL:BuddyOnline", 0x67E9));
				color = 0xF0F0;
				break;
			}
			if (where->type == 0 && std::strncmp(where->name, "Lob_41_", 7) == 0) { // 0x84A214; 0x7CA610
				// FIX WOLBuddyLobbyNegative: the executable shows the name at
				// LobbyNames[n % 8] for any number, the word before the table
				// for a negative one (garbage C++ cannot reproduce); this shows
				// the lobby's own name then (in Quick_Lobby_Name).
				WideWstring const shown = Quick_Lobby_Name(where->name);
				status.Cell->Label.Set(shown.PeekBuffer());
			} else {
				status.Cell->Label.Set(CharToWideRing(where->name)); // 0x735120
			}
			color = 0xFF4000;
			break;
		}
		case 5: {
			// The game he is in: its entry in Channels by the name of
			// BuddyChannels' record.
			TChannel const * game = nullptr;
			if (TChannel const * const where = BuddyChannels.Find(name)) {
				Wstring const gameName(where->name); // 0x7B4630
				game = Find_Game(gameName);
			}
			if (game == nullptr) {
				status.Cell->Label.Set(Text("WOL:BuddyOnline", 0x6838));
				color = 0xF0F0;
				break;
			}
			TChannel const copy = *game; // 0x43 words
			// FIX WOLBuddyGameInfoBound: the executable copies the extra
			// information with strncpy, 128 bytes from the record copy's
			// +0xE0, past the record for an unterminated field (garbage C++
			// cannot reproduce); this copies the field's 41 bytes,
			// terminated (in Show_Buddy_Game).
			Show_Buddy_Game(copy, *status.Cell, *kind.Cell, *password.Cell, *observers.Cell, *ping.Cell);
			color = 0xFFFF00;
			break;
		}
		case 6:
			status.Cell->Label.Set(Text("WOL:BuddyPlayingGame", 0x683F)); // 0x84CD90
			color = 0x3050FF;
			break;
		case 7:
		case 8:
			status.Cell->Label.Set(Text("WOL:BuddyQuickMatching", 0x67D0)); // 0x84CDC4
			color = 0x80FF00;
			break;
		default:
			status.Cell->Label.Set(Text("WOL:BuddyUnknownStatus", 0x6845)); // 0x84CD78
			break;
		}
		status.Cell->Color = color;
		nameCell.Cell->Color = color;

		std::uintptr_t const at = (static_cast<std::uintptr_t>(row) & 0xFFFF) << 16;
		NetShare::ListCell * const cells[6] = {
			nameCell.Cell, kind.Cell, password.Cell, observers.Cell, status.Cell, ping.Cell,
		};
		for (int column = 0; column < 6; ++column) {
			Platform::Send_Message(list, 0x4A8, at | (static_cast<std::uintptr_t>(BuddyColumns[column]) & 0xFFFF),
				reinterpret_cast<std::intptr_t>(cells[column])); // 0x84A1C4..
		}
	}

	// The selected buddy made the current item.
	Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
	std::intptr_t current = -1;
	if (selected.Length() != 0) { // 0x7B54B0
		current = Platform::Send_Message(list, 0x4C5, 0, reinterpret_cast<std::intptr_t>(selected.PeekBuffer()));
	}
	if (Platform::Send_Message(list, 0x188, 0, 0) != current) { // LB_GETCURSEL
		Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(current), 0); // LB_SETCURSEL
	}
	Platform::Send_Message(list, 0x49D, 0, 0); // the redraw on
	Platform::Invalidate_Rect(list, nullptr, 0); // 0x7E149C
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x703), selected.Length() != 0 ? 1 : 0); // 0x7E14A0
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x62D), Can_Join_Selected_Buddy() ? 1 : 0);
	int known = 0;
	if (selected.Length() != 0) {
		if (int const * const state = BuddyStates.Find(selected)) {
			known = *state < 0 || *state > 2 ? 1 : 0;
		}
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C2), known);
	Show_Buddy_Ladder(dialog);
}

// gamemd 0x79BC80 WOL::Can_Join_Selected_Buddy() (?)
bool WOL::Can_Join_Selected_Buddy()
{
	Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
	if (selected.Length() == 0) {
		return false;
	}
	int const * const state = BuddyStates.Find(selected); // inline, Count tested first
	if (state == nullptr) {
		return false;
	}
	if (*state == 4) {
		return true;
	}
	if (*state != 5) {
		return false;
	}
	TChannel const * const where = BuddyChannels.Find(selected);
	if (where == nullptr) {
		return false;
	}
	Wstring const gameName(where->name); // 0x7B4630
	TChannel const * const game = Find_Game(gameName);
	if (game == nullptr) {
		return false;
	}
	TChannel const copy = *game; // 0x43 words
	return Can_Join_Game(&copy, false, Game::ObserverMode != 0); // 0xAC10C8
}

// gamemd 0x79BA60 WOL::Can_Join_Game(TChannel const *, bool, bool) (?)
bool WOL::Can_Join_Game(TChannel const * channel, bool report, bool observer)
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	bool const ladderGame = session.GameMode == 4 && (channel->reserved & 0x1800) != 0;
	bool const ladderMode = session.unknown_0C == 3 || session.unknown_0C == 1 || session.unknown_0C == 2; // 0xA8B244
	if (ladderGame != ladderMode) {
		return false;
	}
	auto const fail = [report](char const * label, int line) {
		if (report) {
			NetShare::Print_To_Chat_Output(-1, Text(label, line)); // 0x5E2700
		}
		return false;
	};
	if (session.GameMode == 4 && (channel->reserved & 0x100) != 0 && PlayerSquadID < 1) { // 0xB77DE4
		return fail("TXT_NO_CLAN", 0x686D); // 0x84CE18
	}
	// The extra information copied (strcpy, in line) into a 132-byte
	// buffer up to its terminator.
	char info[132];
	if constexpr (Fixes::Enabled) {
		// FIX WOLCanJoinInfoBound: the executable's strcpy reads past the
		// record's end for an unterminated field (and past the buffer for
		// one longer than 131 characters); this copies the field's 41
		// bytes, terminated.
		std::memset(info, 0, sizeof info);
		std::memcpy(info, channel->exInfo, sizeof(channel->exInfo)); // +0xE0
	} else {
		std::strcpy(info, channel->exInfo); // +0xE0
	}
	int version = 0;
	int checks = 0;
	int third = 0;
	int fourth = 0;
	int fifth = 0;
	Wstring last; // 0x7B4620
	Read_Comma_Fields(info, version, checks, third, fourth, fifth, last); // 0x77E820
	if (BuildInfo::Number_Value() != version || (ArtCRC ^ AICRC ^ RulesCRC) != static_cast<unsigned>(checks)) { // 0x777B50
		return fail("TXT_MISMATCH", 0x6891); // 0x82C6D4
	}
	if (!observer) {
		int const players = channel->currentUsers - fourth + third;
		int const slots = channel->maxUsers - (fourth != 0 || fifth != 0 ? 1 : 0);
		if (players < slots) {
			return true;
		}
		return fail("WOL:GameFull", 0x689C); // 0x84CE08
	}
	if (fifth != 0 && fourth == 0) {
		return true;
	}
	return fail("TXT_OBSERVER_FULL", 0x68A4); // 0x8315FC
}

// gamemd 0x79C040 WOL::Show_Buddy_Ladder(void *) (?)
void WOL::Show_Buddy_Ladder(void * dialog)
{
	void * const title = Platform::Get_Dialog_Item(dialog, 0x6EF); // 0x7E14A8
	void * const rung = Platform::Get_Dialog_Item(dialog, 0x6F4);
	void * const points = Platform::Get_Dialog_Item(dialog, 0x6F5);
	void * const wins = Platform::Get_Dialog_Item(dialog, 0x6F0);
	void * const losses = Platform::Get_Dialog_Item(dialog, 0x6F1);
	void * const disconnects = Platform::Get_Dialog_Item(dialog, 0x701);
	auto const show = [](void * control, WideChar const * text) {
		Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
	};
	Wstring & selected = InitialValues::g_b76e24; // 0xB76E24
	if (selected.Length() == 0) {
		for (void * control : {title, rung, points, wins, losses, disconnects}) {
			show(control, Empty);
		}
		return;
	}
	// The title: the label formatted with the name (a block of twice the
	// two lengths plus 2 bytes, operator new 0x7C8E17; swprintf bounded to
	// it here).
	WideWstring const format(Text("GUI:UserProfileLabel", 0x6902)); // 0x84A194; 0x7B66D0
	std::size_t const size = format.Length() + selected.Length() + 1; // 0x7B71B0, 0x7B54B0
	WideChar * const label = static_cast<WideChar *>(::operator new(size * sizeof(WideChar)));
	Format(label, size, format.PeekBuffer(), selected.PeekBuffer()); // 0x7B5400, 0x7CA564
	show(Platform::Get_Dialog_Item(dialog, 0x6EF), label);
	::operator delete(static_cast<void *>(label)); // 0x7C8B3D

	TLadder ladder{}; // 0x1B words zeroed
	Wstring const key = selected.LowerCopy(); // 0x7B5B80
	TLadder * found = nullptr;
	if (Ladders.FindValue(key, &found)) { // 0xB77D80; 0x7ADC60
		if (found != nullptr) {
			ladder = *found;
		}
		int const values[5] = {
			static_cast<int>(ladder.rung), static_cast<int>(ladder.points), static_cast<int>(ladder.wins),
			static_cast<int>(ladder.losses), static_cast<int>(ladder.disconnects),
		};
		void * const controls[5] = {rung, points, wins, losses, disconnects};
		for (int i = 0; i < 5; ++i) {
			WideWstring text;
			text.FromInteger(values[i]); // 0x7B7DD0
			show(controls[i], text.PeekBuffer()); // 0x7B7140
		}
	} else {
		WideWstring const unknown(Text("GUI:UnknownStats", 0x6913)); // 0x84A16C
		for (void * control : {rung, points, wins, losses, disconnects}) {
			show(control, unknown.PeekBuffer());
		}
	}
}

// gamemd 0x783C80 WOL::Refresh_Lobby_Lists(int, bool) (?)
void WOL::Refresh_Lobby_Lists(int keep, bool flag)
{
	if (void * const lobby = NetShare::Lobby_Dialog()) { // 0x5E26C0
		NetShare::RefreshRows(lobby, flag); // 0x5EA3E0
		return;
	}
	if (UI::FindDialog(0x6B) != nullptr) { // 0x775940
		return;
	}
	void * dialog = UI::FindDialog(0x116);
	if (dialog != nullptr) {
		Refresh_Buddy_List(dialog); // 0x79AF10
	} else {
		dialog = UI::FindDialog(0x113);
	}
	void * const list = Platform::Get_Dialog_Item(dialog, 0x53E); // 0x7E14A8
	if (dialog == nullptr || list == nullptr) {
		return;
	}

	// The selection kept by name (the set inline: 0x80 buckets, the shrink
	// and grow thresholds 0.2 and 0.8, the hash 0x5E2670).
	NetShare::NameSet selected(0x80, &NetShare::HashWideName);
	NetShare::Remember_Selection(list, &selected); // 0x5E5F10
	std::intptr_t const top = Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x18E, 0, 0); // LB_GETTOPINDEX
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x49D, 0, 1);
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x184, 0, 0); // LB_RESETCONTENT
	Wstring key; // 0x7B4620: each row's lower-case name
	TLadder ladder{}; // zeroed once, before the rows
	alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
	NetShare::ListCell * const cell = OwnerDraw::Construct_List_Cell(storage); // 0x600630
	Wstring const me = InitialValues::g_b73e40.LowerCopy(); // 0xB73E40; 0x7B5B80
	SessionClass & session = SessionClass::Instance; // 0xA8B238

	int const count = Users.Count; // 0xB77900, read once
	// The executable's copy of a user is not cleared before the first row
	// (every row is in range); zeroed here.
	TUser user;
	for (int i = 0; i < count; ++i) {
		if (i >= 0 && i < Users.Count) {
			user = Users.Items[i]; // 0x1B words
		}
		Wstring const name(user.name); // 0x7B4630; +0x24
		WideChar line[0xB2]; // the executable's 0x164-byte buffer
		WideChar text[0xB2];
		if (Channel.type == 0) { // 0xB76B10: a chat channel
			Format(line, 0xB2, u"%hs", user.name); // 0x835874
			std::intptr_t const row = Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x4CC,
				static_cast<std::uintptr_t>(-1), reinterpret_cast<std::intptr_t>(line));
			cell->Kind = 1;
			cell->Text.Set(Text("TXT_UNRANKED", 0x104A)); // 0x83FB1C; 0x7B7600
			CharToWideString(line, user.name, -1); // 0x735060
			cell->Label.Set(line);
			cell->Color = -1; // 0x7EEF28
			if (session.GameMode == 4 && session.unknown_0C == 3 && (user.flags & 1) == 0) { // 0xA8B244
				// A quick match: a player who is no operator in his team's
				// colour (Teams, looked up by the narrowed label; the Count
				// is tested only before the second walk). The label is
				// made again from the narrow name.
				Wstring narrow;
				narrow.FromWide(WideWstring(cell->Label.PeekBuffer())); // 0x7B7100, 0x7B66D0, 0x7B7F90
				if (Walk(Teams, narrow) != nullptr) { // 0xB76680, its hash 0xB76698
					int team = 0; // never unset when the walk found the name
					if (Teams.Count != 0) {
						if (Dictionary<Wstring, int>::Node const * const node = Walk(Teams, narrow)) {
							team = node->Value;
						}
					}
					cell->Label = WideWstring(CharToWideRing(narrow.PeekBuffer())); // 0x7B5400, 0x735120; 0x7B68E0
					if constexpr (Fixes::Enabled) {
						// FIX WOLLobbyTeamColorBound: the executable reads the
						// colour table 0x8316A8 at the team unchecked, the words
						// around it for a team outside 0 to 8 (garbage C++
						// cannot reproduce); this shows colour 0 then.
						cell->Color = team >= 0 && team <= 8 ? Color_Of(team) : 0;
					} else {
						cell->Color = Color_Of(team); // 0x8316A8
					}
				}
			}

			key.Set(user.name); // 0x7B5A40
			key.ToLower(); // 0x7B5B30
			std::memset(LocaleText, 0, sizeof(LocaleText)); // 0x20 words
			int locale = 0;
			if (Walk(Locales, key) != nullptr && Chat != nullptr && Locales.Count != 0) { // 0xB76530; 0xAC116C
				if (Dictionary<Wstring, int>::Node const * const node = Walk(Locales, key)) {
					locale = node->Value;
					if (locale != 0) {
						WideWstring const shown = Locale_Name(locale); // 0x780A00
						// Quirk kept: the wide name goes to "%hs" (0x84A794), so
						// only its bytes up to the first zero show (the first
						// letter of a Latin name).
						Format(LocaleText, 64, u"(%hs)", reinterpret_cast<char const *>(shown.PeekBuffer())); // 0x7B7100
					}
				}
			}
			// FIX WOLLobbyNoLadders: the executable reads the active ladder
			// table through ActiveLadders (0xB77E0C) at each rank looked up
			// here and below, null before a ladder table is chosen; this
			// finds no rank then (in Find_Ladder).
			if (Find_Ladder(key, ladder)) {
				Format(text, 0xB2, u"%s %d", Text("TXT_RANK", 0x1083), ladder.rung); // 0x84A788; +0x1C
				cell->Text.Set(text);
			}
			// The locale before the tooltip (the walk without the Count
			// test).
			if (Walk(Locales, key) != nullptr) {
				if (locale != 0) {
					cell->Text.Insert(u" ", 0); // 0x82083C; 0x7B71D0
				}
				cell->Text.Insert(LocaleText, 0);
			}
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x53E), 0x19A, static_cast<std::uintptr_t>(row), i); // LB_SETITEMDATA
			Send_Cell(dialog, UserNameColumn, i, cell);

			// The clan: "[abbreviation]", its full name the tooltip.
			cell->Kind = 1;
			key.Set(user.name);
			key.ToLower();
			text[0] = 0;
			if (std::strlen(user.squadabbrev) != 0) { // +0x57
				Format(text, 0xB2, u"[%hs]", user.squadabbrev); // 0x84A77C
				WideChar full[0x100];
				CharToWideString(full, user.squadname, -1); // +0x2E
				cell->Text.Set(full);
			}
			cell->Label.Set(text);
			Send_Cell(dialog, UserClanColumn, i, cell);

			// The ladder rung.
			text[0] = 0;
			if (Find_Ladder(key, ladder)) {
				Format(text, 0xB2, u"%d", ladder.rung); // 0x81B3D0
				cell->Text.Set(Empty);
			}
			cell->Label.Set(text);
			Send_Cell(dialog, UserLadderColumn, i, cell);

			// An operator's or a voiced user's mark.
			cell->Kind = 1;
			if ((user.flags & 1) != 0) {
				cell->Kind = 2;
				cell->Image = PCX::Instance.GetSurface("woloper.pcx", nullptr); // 0x8360EC
				cell->Text.Set(Text("TXT_OPER", 0x10B7)); // 0x84A770
			} else if ((user.flags & 2) != 0) {
				cell->Kind = 2;
				cell->Image = PCX::Instance.GetSurface("wolvoice.pcx", nullptr); // 0x8360B4
				cell->Text.Set(Text("TXT_VOICE", 0x10BD)); // 0x84A764
			} else {
				cell->Label.Set(Empty);
				cell->Text.Set(Empty);
			}
			Send_Cell(dialog, UserStatusColumn, i, cell);

			// The high-score record (Highscores, the node's next at +0x48):
			// without one the row ends here.
			THighscore score{}; // the 0x11 words zeroed
			if (Highscores.Count == 0) { // 0xB76644
				continue;
			}
			Dictionary<Wstring, THighscore>::Node const * const found = Walk(Highscores, key);
			if (found == nullptr) {
				continue;
			}
			score = found->Value;
			unsigned const rank = score.rank; // +0x10
			// The rank's three digits as pictures (a rank of 1 to 999; the
			// hundreds from 100, the tens from 10). Quirk kept: each digit's
			// tooltip is TXT_OPER, as the operator's mark.
			cell->Kind = 1;
			if (rank <= 999 && rank >= 100) {
				cell->Kind = 2;
				cell->Image = Rank_Digit_Picture(rank % 1000 / 100); // 0x783A90
			} else {
				cell->Label.Set(Empty);
			}
			cell->Text.Set(Text("TXT_OPER", 0x10D4));
			Send_Cell(dialog, UserHundredsColumn, i, cell);
			cell->Kind = 1;
			if (rank <= 999 && rank >= 10) {
				cell->Kind = 2;
				cell->Image = Rank_Digit_Picture(rank % 100 / 10);
			} else {
				cell->Label.Set(Empty);
			}
			cell->Text.Set(Text("TXT_OPER", 0x10DF));
			Send_Cell(dialog, UserTensColumn, i, cell);
			cell->Kind = 1;
			if (rank <= 999 && rank >= 1) {
				cell->Kind = 2;
				cell->Image = Rank_Digit_Picture(rank % 10);
			} else {
				cell->Label.Set(Empty);
			}
			cell->Text.Set(Text("TXT_OPER", 0x10EA));
			Send_Cell(dialog, UserOnesColumn, i, cell);
			// The insignia of the points (stored even when null).
			cell->Image = Rank_Insignia_Picture(&score); // 0x783B80
			if (cell->Image != nullptr) {
				cell->Kind = 2;
			} else {
				cell->Kind = 1;
				cell->Label.Set(Empty);
			}
			cell->Text.Set(Text("TXT_OPER", 0x10F5));
			Send_Cell(dialog, UserInsigniaColumn, i, cell);
			// Every co-operative mission won: the low `missions` bits of the
			// accomplishments all set (the shift's count masked to 5 bits).
			int missions = 0;
			CoopCampaignINIClass::Instance.GetCount(&missions); // 0x89F518; 0x49E4F0
			unsigned const mask = (1u << (static_cast<unsigned>(missions) & 31)) - 1;
			if ((score.accomplishments & mask) == mask && missions > 0) { // +0x14
				cell->Kind = 2;
				cell->Image = PCX::Instance.GetSurface("cooperat.pcx", nullptr); // 0x835FD4
			} else {
				cell->Kind = 1;
				cell->Label.Set(Empty);
			}
			cell->Text.Set(Text("TXT_OPER", 0x1105));
			Send_Cell(dialog, UserCoopColumn, i, cell);
			continue;
		}

		// A game channel. Quirk kept: with no more than one house type the
		// list is left half made (its redraw still off, the selection not
		// put back, the top not restored) and the refresh ends.
		if (HouseTypeClass::ArrayCount <= 1) { // 0xA83CA8
			Free_Name_Set(selected);
			cell->~ListCell(); // 0x7B6760 twice
			return;
		}
		// The user's seat: his place in Users (the first name that matches
		// without case, _strcmpi 0x7C8D20); its side (negative is 0) and
		// whether he accepted. The host's seat (place 0) is marked accepted.
		int place = -1;
		{
			Wstring const own(user.name); // 0x7B4630
			for (int j = 0; j < Users.Count; ++j) {
				if (Game_stricmp(own.PeekBuffer(), Users.Items[j].name) == 0) { // 0x7B5440; +0x24
					place = j;
					break;
				}
			}
		}
		int mark = 0;
		int side = 0;
		if (place != -1) {
			bool seated = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLLobbySeatPlaceBound: the executable reads the seat
				// of any place, past the 16 seats of 0xB76E40 from the
				// seventeenth user on (garbage C++ cannot reproduce); this
				// reads none then (side 0, no mark).
				seated = place < 16;
			}
			if (seated) {
				side = GameSeats[place].Side; // 0xB76E58
				if (GameSeats[place].Accepted != 0) { // 0xB76E60
					mark = 1;
				}
			}
			if (place == 0) {
				GameSeats[0].Accepted = 1;
				mark = 2;
			}
		}
		side = side <= 0 ? 0 : side; // setle, dec, and
		key.Set(user.name);
		key.ToLower();
		// The row's text is the name lowered (towlower 0x7CAFF4 over it,
		// wcslen 0x7CA405 measured again each step).
		Format(line, 0xB2, u"%hs", user.name);
		for (int c = 0; c < static_cast<int>(std::char_traits<char16_t>::length(line)); ++c) {
			line[c] = Lower(line[c]);
		}
		Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x4CC, static_cast<std::uintptr_t>(-1),
			reinterpret_cast<std::intptr_t>(line)); // the row's index not kept
		// The colour swatch, the rank the tooltip.
		cell->Kind = 4;
		if constexpr (Fixes::Enabled) {
			// FIX WOLLobbySeatColorBound: the executable reads the colour of
			// seat `place` unchecked (the word before the seats' table for
			// no place, past it from the seventeenth) and the colour table
			// 0x8316A8 at that index unchecked (garbage C++ cannot
			// reproduce); this shows colour 0 then and for a colour outside
			// 0 to 8.
			int const color = place >= 0 && place < 16 ? GameSeats[place].Color : -1;
			cell->Color = color >= 0 && color <= 8 ? Color_Of(color) : 0;
		} else {
			cell->Color = Color_Of(GameSeats[place].Color); // 0xB76E54
		}
		cell->Text.Set(Text("TXT_UNRANKED", 0x114C));
		if (Find_Ladder(key, ladder)) {
			Format(text, 0xB2, u"%s %d", Text("TXT_RANK", 0x114F), ladder.rung);
			cell->Text.Set(text);
		}
		Send_Cell(dialog, UserNameColumn, i, cell);
		// The clan's abbreviation (its name the tooltip), else the rung
		// "(Rank n)".
		cell->Kind = 1;
		if (std::strlen(user.squadabbrev) != 0) {
			CharToWideString(line, user.squadname, -1);
			cell->Text.Set(line);
			CharToWideString(line, user.squadabbrev, -1);
		} else {
			if (Find_Ladder(key, ladder)) {
				Format(line, 0xB2, u"(%s %d)", Text("TXT_RANK", 0x1162), ladder.rung); // 0x84A754
			} else {
				Format(line, 0xB2, Empty); // swprintf with the empty format
			}
			cell->Text.Set(Empty);
		}
		cell->Label.Set(line);
		Send_Cell(dialog, PlayerClanColumn, i, cell);
		// The side's flag and name (TXT_GDI for 0 to 4, TXT_NOD for 5 to 8).
		// Quirk kept: another side keeps the picture and the text before
		// (the clan's text in `line`).
		cell->Kind = 2;
		static char const * const flags[9] = {
			"usai.pcx", "japi.pcx", "frai.pcx", "geri.pcx", "gbri.pcx", // 0x8363A0, 0x836394, 0x836388, 0x83637C, 0x836370
			"djbi.pcx", "arbi.pcx", "lati.pcx", "rusi.pcx",            // 0x836364, 0x836358, 0x83634C, 0x836340
		};
		if (side <= 8) { // the jump table at 0x785330
			cell->Image = PCX::Instance.GetSurface(flags[side], nullptr);
			Format(line, 0xB2, u"%s", Text(side <= 4 ? "TXT_GDI" : "TXT_NOD", 0x1186 + side * 4)); // 0x831280, 0x831278; 0x8240B4
		}
		cell->Text.Set(line);
		Send_Cell(dialog, PlayerSideColumn, i, cell);
		// The host's or an accepted player's mark.
		cell->Kind = 2;
		if (mark == 0) {
			cell->Kind = 0;
			cell->Text.Set(Empty);
		} else {
			cell->Image = PCX::Instance.GetSurface(mark == 2 ? "wolhost.pcx" : "wolacpt.pcx", nullptr); // 0x81B2B8, 0x81B2AC
			cell->Text.Set(Text("TXT_ACCEPTED", 0x11B4)); // 0x84A744
		}
		Send_Cell(dialog, PlayerMarkColumn, i, cell);
		if (session.MPGameMode != nullptr) { // 0xA8B23C
			session.MPGameMode->vt_entry_78(dialog); // slot 30
		}
		// The ping (the net-util object's average for the user's address,
		// negative 0); none on this player's own row (kind 0).
		int ping = 0;
		bool haveNetUtil = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLLobbyPingNullNetUtil: the executable calls through a
			// null NetUtil (0xAC1170); this leaves the ping 0.
			haveNetUtil = NetUtil != nullptr;
		}
		if (haveNetUtil) {
			NetUtil->GetAvgPing(user.ipaddr, &ping); // 0xAC1170, slot +0x20; +0x18
		}
		if (ping < 0) {
			ping = 0;
		}
		cell->Kind = 3;
		cell->Extra = ping;
		WideChar pingText[0xC8]; // the executable's 400-byte buffer
		Format(pingText, 0xC8, Text("MSG:PingInfo", 0x11C8), ping); // 0x84A6C0
		if (ping == 0) {
			Format(pingText, 0xC8, Text("TXT_UNKNOWN_PING", 0x11CA)); // 0x84A6AC
		}
		cell->Text.Set(pingText);
		if (Wstring(user.name).LowerCopy() == me) { // 0x7B4630, 0x7B5B80, 0x7B4780
			cell->Kind = 0;
		}
		Send_Cell(dialog, PlayerPingColumn, i, cell);
	}

	if (keep == 0) {
		NetShare::Restore_Selection(list, &selected); // 0x5E6230
	}
	// The count of users (and of those selected) in control 0x60B.
	std::intptr_t const chosen = Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x190, 0, 0); // LB_GETSELCOUNT
	char counts[40];
	if (chosen > 0) {
		std::snprintf(counts, sizeof(counts), "%d  (%d)", Users.Count, static_cast<int>(chosen)); // 0x7C8EF4; 0x84A738
	} else {
		std::snprintf(counts, sizeof(counts), "%d", Users.Count); // 0x817F6C
	}
	Platform::Send_Dialog_Item_Message(dialog, 0x60B, 0x4B4, 0, reinterpret_cast<std::intptr_t>(counts));
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x197, static_cast<std::uintptr_t>(top), 0); // LB_SETTOPINDEX
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x49D, 0, 0);
	Platform::Invalidate_Rect(Platform::Get_Dialog_Item(dialog, 0x53E), nullptr, 0); // 0x7E149C
	Free_Name_Set(selected);
	cell->~ListCell();
}

// gamemd 0x79CBA0 WOL::Remove_Buddy(Wstring const &) (?)
void WOL::Remove_Buddy(Wstring const & name)
{
	int index = 0;
	for (;; ++index) {
		if (index >= Buddies.Count) { // 0xB73AA8
			return;
		}
		Wstring buddy; // 0x7B4620
		if (index >= 0 && index < Buddies.Count) {
			buddy = Buddies.Items[index]; // 0xB73AB0; 0x7B4940 (the list's Get, inline)
		}
		if (buddy == name) { // 0x7B4780
			break;
		}
	}
	Buddies.Remove(index); // inline: 0x7B46F0, memmove 0x7CA090, the shrink
	Wstring const key(name); // 0x7B4690
	TChannel channel;
	BuddyChannels.Remove(key, &channel); // 0xB76608; 0x7AE950
	// Inline: the template's Remove without the value copied out (the
	// guarded shrink 0x7AE830 after it).
	int state = 0;
	BuddyStates.Remove(key, &state); // 0xB76990
	TUser user;
	std::memset(static_cast<void *>(&user), 0, sizeof(user)); // 0x6C bytes zeroed (rep stosd)
	std::strncpy(user.name, name.PeekBuffer(), 9); // 0x7C91D0; 0x7B5440
	bool haveChat = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLRemoveBuddyNullChat: the executable calls through a null
		// chat object (0xAC116C); this asks nothing then.
		haveChat = Chat != nullptr;
	}
	if (haveChat) {
		Chat->RequestBuddyDelete(&user); // 0xAC116C, slot +0xE4
	}
}
