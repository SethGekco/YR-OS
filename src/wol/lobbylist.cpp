// The internet lobby's user list (wave 22w, WOL pass): Refresh_Lobby_Lists
// and its rank pictures.

#include "wol/lobbylist.h"

#include "coopcamp/coopcampaignini.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/pending.h"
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
#include "wol/lists.h"
#include "wol/names.h"

#include <cstdarg>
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

// A colour of that table. Deliberate guard: the executable indexes the
// table unchecked (a seat's colour, a team), reading the words around it
// for an index outside 0 to 8; 0 here.
int Color_Of(int index)
{
	return index >= 0 && index <= 8 ? ColorValues[index] : 0;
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
// (the 0x1B words): false when the table is empty or has none.
// Deliberate guard: no table yet (ActiveLadders null) counts as an empty
// one; the executable reads through the pointer.
bool Find_Ladder(Wstring const & key, WOL::TLadder & ladder)
{
	Dictionary<Wstring, WOL::TLadder> const * const table = WOL::ActiveLadders; // 0xB77E0C
	if (table == nullptr || table->Count == 0) {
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

// pending 0x79AF10 WOL::Refresh_Buddy_List(void *) (?)
void WOL::Refresh_Buddy_List(void * dialog)
{
	Pending::Call<void>(0x79AF10, dialog);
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
					cell->Color = Color_Of(team); // 0x8316A8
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
			// Deliberate guard: a place past the 16 seats reads past the
			// table in the executable; none here.
			if (place < 16) {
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
		// The colour swatch, the rank the tooltip. Deliberate guard: a user
		// with no place reads the word before the seats' table in the
		// executable; colour 0 here.
		cell->Kind = 4;
		cell->Color = place >= 0 && place < 16 ? Color_Of(GameSeats[place].Color) : 0; // 0xB76E54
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
		// Deliberate guard: the executable calls through a null NetUtil.
		if (NetUtil != nullptr) { // 0xAC1170
			NetUtil->GetAvgPing(user.ipaddr, &ping); // slot +0x20; +0x18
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
