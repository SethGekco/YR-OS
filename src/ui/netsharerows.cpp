// The rows' updates from the other players and the random map's settings
// hash (ui/netshare.h), wave 21b (middle range). Named by behavior.

#include "ui/netshare.h"

#include "game/globals.h"
#include "session/netsharelobby.h"
#include "mapseed/mapseedclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "ui/gdlgsupp.h"
#include "ui/ui.h"

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace {

// The C runtime's wcscmp (0x7CA5D3) on the game's 16-bit characters: 0
// when equal.
int Wide_Compare(WideChar const * left, WideChar const * right)
{
	for (;; ++left, ++right) {
		if (*left != *right) {
			return *left < *right ? -1 : 1;
		}
		if (*left == 0) {
			return 0;
		}
	}
}

// The most players a game takes, as the rows count them: 8; in an internet
// game 6, or 2 in a tournament that does not lock the teams.
int Most_Rows()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return 8;
	}
	if (WOL::IsTournamentGame() && !WOL::IsTeamLockedGame()) { // 0x77D940; 0x77D970
		return 2;
	}
	return 6;
}

// Whether `node` is an observer's for the rows: the open observer
// placeholder, or a node that is not null, open, closed or waiting (and,
// with `notAI`, no computer placeholder) whose SpectatorFlag is -1.
bool Is_Observer_Node(NodeNameType const * node, bool notAI)
{
	if (node == NodeNameType::OpenObserverSlot) {
		return true;
	}
	if (node == nullptr || node == NetShare::OpenSlot || node == NetShare::ClosedSlot || node == NetShare::WaitingSlot) {
		return false;
	}
	if (notAI && (node == NetShare::EasyAISlot || node == NetShare::NormalAISlot || node == NetShare::HardAISlot)) {
		return false;
	}
	return node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B
}

} // namespace

// gamemd 0x5DBE20 NetShare::Set_Accepted(char const *, int) (?)
void NetShare::Set_Accepted(char const * name, int accepted)
{
	if (name == nullptr) {
		name = SessionClass::Instance.Handle; // 0xA8B380
		if (accepted == 0) {
			EnableOwnRow(UI::FindDialog(0xBD), true); // 0x775940; 0x5EDDE0
		}
	}
	if (Wide_Compare(CharToWideRing(name), Game::NetworkText) == 0) { // 0x735120; 0x7CA5D3; 0xA8D610
		accepted = 1;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (Platform_Stricmp(WideToCharRing(node->Name), name) == 0) { // 0x7350C0; 0x7C8D20
			node->unknown_int_77 = static_cast<unsigned>(accepted); // +0x77
			break;
		}
	}
	Refresh_Player_List(false); // 0x5DAFE0
}

// gamemd 0x5DBF50 NetShare::Apply_Player_Options(char const *, int, int, int, int) (?)
bool NetShare::Apply_Player_Options(char const * name, int country, int color, int start, int team)
{
	SessionClass & session = SessionClass::Instance;
	int row = -1;
	for (int i = 0; i < 8; ++i) { // 0xA8DA90 .. 0xA8DAB0
		NodeNameType const * const node = session.PlayerRowNodes[i];
		if constexpr (Fixes::Enabled) {
			// FIX NetShareApplyOptionsNullNode: the executable widens the
			// name of every row's node, through null for an empty row (a
			// fault); this passes an empty row over.
			if (node == nullptr) {
				continue;
			}
		}
		if (Platform_Stricmp(WideToCharRing(node->Name), name) == 0) { // 0x7350C0; 0x7C8D20
			row = i;
			break;
		}
	}
	if (row == -1) {
		return false;
	}
	void * dialog = UI::FindDialog(0xBC); // 0x775940
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xBD);
	}
	NodeNameType * const node = session.PlayerRowNodes[row];
	bool changed = false;
	if (node->GetCountry() != country) { // 0x696F10
		node->SetCountry(country); // 0x696F90
		changed = true;
	}
	if (node->GetStartPoint() != start) { // 0x696F50
		node->SetStartPoint(start); // 0x696FF0
		changed = true;
	}
	if (node->GetTeam() != team) { // 0x696F70
		node->SetTeam(team); // 0x697020
		changed = true;
	}
	int const sideId = GDlgSupp::ControlAId(row); // 0x4E37D0
	bool const wasObserver = GDlgSupp::SelectedSide(dialog, sideId, -1) == -3; // 0x4E4170
	if (country == -3) {
		if (!wasObserver) {
			GDlgSupp::FillObserverCombo(dialog, sideId); // 0x4E3B00
			GDlgSupp::FillRandomStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E4E60; 0x4E5260
			GDlgSupp::FillNoTeamCombo(dialog, GDlgSupp::ControlDId(row)); // 0x4E5940; 0x4E5CB0
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 0x4F1, 0, 1); // 0x5E98F0
			int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
			GDlgSupp::FillRandomColorCombo(dialog, colorId); // 0x4E4770
			GDlgSupp::SelectColor(dialog, colorId, 8); // 0x4E49A0
		}
	} else if (wasObserver) {
		GDlgSupp::FillSideCombo(dialog, sideId); // 0x4E3A00
		GDlgSupp::FillStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E50C0
		GDlgSupp::FillTeamCombo(dialog, GDlgSupp::ControlDId(row)); // 0x4E5B60
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 0x4F1, 0, 0);
		int const colorId = GDlgSupp::ControlBId(row);
		GDlgSupp::FillColorCombo(dialog, colorId); // 0x4E45A0
		GDlgSupp::SelectColor(dialog, colorId, -2);
	}
	if (session.PlayerRowNodes[row]->GetColor() != color) { // 0x696F20
		node->SetColor(color); // 0x696FC0
	}
	if (session.PlayerRowNodes[row] == NodeNameType::Array.Items[0]) { // 0xA8DA78, read unchecked
		session.PlayerColor = color; // +0x15C, 0xA8B394
	}
	Refresh_Player_List(false); // 0x5DAFE0
	return changed;
}

// gamemd 0x5EBDD0 NetShare::Change_Row_Count(HWND, int, int, MPGameModeClass *) (?)
void NetShare::Change_Row_Count(void * dialog, int oldCount, int newCount, MPGameModeClass * newMode)
{
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
	if (mode != nullptr && !mode->vt_entry_40() && !WOL::IsTournamentGame()) { // slot 16
		int const most = Most_Rows();
		if (oldCount > most) {
			oldCount = most;
		}
	}
	if ((newMode != nullptr && !newMode->vt_entry_40()) || WOL::IsTournamentGame()) {
		int const most = Most_Rows();
		if (newCount > most) {
			newCount = most;
		}
	}
	int const more = newCount - oldCount;
	if (more > 0) {
		ShowRows(dialog, oldCount, more); // 0x5EB7B0
	} else if (more < 0) {
		HideRowsFrom(dialog, newCount); // 0x5EBC00
	}
	ShowObserverRow(dialog); // 0x5EBA00
}

// gamemd 0x5E84D0 NetShare::Settings_Hash_Text() (?)
char * NetShare::Settings_Hash_Text()
{
	MapSeedClass & seed = MapSeedClass::Instance; // 0xABE010 is &Instance.Theater
	unsigned char kept[sizeof seed.DescriptionBuffer];
	static_assert(sizeof seed.DescriptionBuffer == 0x100, "the description is 0x100 bytes");
	std::memcpy(kept, seed.DescriptionBuffer, sizeof kept); // 0xABE050
	std::memset(seed.DescriptionBuffer, 0, sizeof seed.DescriptionBuffer);
	unsigned char const * const settings = reinterpret_cast<unsigned char const *>(&seed.Theater);
	unsigned hash = 0;
	// 0x140 bytes are 80 words: the executable's tail for fewer than four
	// bytes (them read high byte first) never runs.
	for (int at = 0; at < 0x140; at += 4) {
		unsigned word = 0;
		std::memcpy(&word, settings + at, sizeof word);
		hash = word + ((hash << 1) | (hash >> 31)); // add, then the sign bit's carry: a rotate by one
	}
	char * const text = static_cast<char *>(::operator new(0xC)); // 0x7C8E17, unchecked
	std::snprintf(text, 0xC, "%08X", hash); // sprintf 0x7C8EF4, 0x817828
	std::memcpy(seed.DescriptionBuffer, kept, sizeof kept);
	return text;
}

// gamemd 0x5E8EA0 NetShare::Apply_Rows_Text(WideChar const *) (?)
void NetShare::Apply_Rows_Text(WideChar const * text)
{
	if (text[0] == 0) {
		return;
	}
	// The frame as the executable lays it out: the eight rows' observer
	// marks, then the 340-byte copy (a mark past the eighth row is a byte
	// of the copy).
	struct Frame {
		char Marks[8];        // the entry ESP - 0x15C
		WideChar Copy[0xAA];  // the entry ESP - 0x154, 340 bytes
	} frame;
	static_assert(offsetof(Frame, Copy) == 8);
	WideChar * const copy = frame.Copy;
	int length = 0;
	if constexpr (Fixes::Enabled) {
		// FIX NetShareRowsTextBound: the executable copies the text
		// unbounded into its 340-byte buffer (wcscpy, onto the stack past
		// it for a longer text) and fills a row for every item, the ninth
		// and later past the eight rows (the session's words after them,
		// the observer mark read from the copy, control id -1); this cuts
		// the copy at 169 characters and stops after the eighth row.
		for (; text[length] != 0 && length < 0xA9; ++length) {
			copy[length] = text[length];
		}
	} else {
		for (; text[length] != 0; ++length) { // wcscpy (0x7CA489), unbounded
			copy[length] = text[length];
		}
	}
	copy[length] = 0;
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) { // 0xA8DA90 .. 0xA8DAB0
		frame.Marks[row] = Is_Observer_Node(session.PlayerRowNodes[row], false) ? 1 : 0;
	}
	// The mark of row `row`, read as the executable does (past the eight
	// marks, a byte of the copy).
	auto wasObserver = [&frame](int row) {
		return reinterpret_cast<char const *>(&frame)[row] != 0;
	};
	int const most = Most_Rows();
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = row < most ? OpenSlot : ClosedSlot; // 0xAC119C, 0xAC11A0
	}
	// wcstok (0x7CB911) with L"," (0x8304FC) over the copy.
	WideChar * next = copy;
	auto token = [&next]() -> WideChar * {
		while (*next == u',') {
			++next;
		}
		if (*next == 0) {
			return nullptr;
		}
		WideChar * const start = next;
		while (*next != 0 && *next != u',') {
			++next;
		}
		if (*next != 0) {
			*next++ = 0;
		}
		return start;
	};
	// The rows written through a pointer: the executable writes past the
	// eighth (0xA8DAB0 on).
	NodeNameType ** const rows = session.PlayerRowNodes;
	int row = 0;
	for (WideChar * item = token(); item != nullptr; item = token()) {
		if constexpr (Fixes::Enabled) {
			if (row >= 8) { // FIX NetShareRowsTextBound
				break;
			}
		}
		NodeNameType * node = nullptr;
		{
			WideWstring const code(item); // 0x7B66D0
			node = PlaceholderOfCode(code); // 0x5EDFC0
		} // 0x7B6760
		if (node == nullptr) {
			node = FindNode(item); // 0x5E8BF0
			if (node == nullptr) {
				node = WaitingSlot; // 0xAC11B0
			}
		}
		void * const dialog = Lobby_Dialog(); // 0xC2, 0xC9, 0xBC, 0xBD (inline)
		if (Is_Observer_Node(node, true)) {
			if (!wasObserver(row)) {
				rows[row] = node;
				GDlgSupp::FillObserverCombo(dialog, GDlgSupp::ControlAId(row)); // 0x4E37D0; 0x4E3B00
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 0x4F1, 0, 1); // inline 0x5E98F0
				int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
				GDlgSupp::FillRandomColorCombo(dialog, colorId); // 0x4E4770
				GDlgSupp::SelectColor(dialog, colorId, 8); // 0x4E49A0
			}
		} else if (wasObserver(row)) {
			int const sideId = GDlgSupp::ControlAId(row);
			if (GDlgSupp::SelectedSide(dialog, sideId, -1) == -3) { // 0x4E4170
				GDlgSupp::FillSideCombo(dialog, sideId); // 0x4E3A00
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 0x4F1, 0, 0);
				int const colorId = GDlgSupp::ControlBId(row);
				GDlgSupp::FillColorCombo(dialog, colorId); // 0x4E45A0
				GDlgSupp::SelectColor(dialog, colorId, -2);
			}
		}
		rows[row] = node;
		++row;
	}
}
