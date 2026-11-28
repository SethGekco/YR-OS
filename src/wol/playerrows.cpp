// The internet lobby's player rows as the game options decoder and the
// accept button change them (wave 22w, WOL pass).

#include "wol/playerrows.h"

#include "game/initialvalues.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/lists.h"

#include <ctime>

namespace {

// Whether a node's name, narrowed (WideWstring 0x7B66D0, Wstring::FromWide
// 0x7B7F90) and lower-cased (0x7B5B80), is `lower` (0x7B4780). A null node
// reads as the empty name, as the executable's wide copy of it does.
bool Node_Named(NodeNameType const * node, Wstring const & lower)
{
	Wstring narrow;
	narrow.FromWide(WideWstring(node != nullptr ? node->Name : nullptr));
	return narrow.LowerCopy() == lower;
}

} // namespace

// gamemd 0x77E900 WOL::Set_User_Accepted(Wstring const *, int) (?)
void WOL::Set_User_Accepted(Wstring const * name, int accepted)
{
	Wstring const who(name->Length() != 0 ? *name : InitialValues::g_b73e40); // 0x7B54B0; 0x7B4690
	if (who == InitialValues::g_b73e40 && accepted == 0) { // 0x7B4780
		NetShare::EnableOwnRow(UI::FindDialog(0xC9), true); // 0x775940; 0x5EDDE0
	}
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		if (Game_stricmp(who.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; 0x7C8D20; +0x24
			bool seated = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLUserAcceptedSeatBound: the executable writes the seat
				// of any place (0x94 bytes each from 0xB76E40), past the 16
				// seats from the seventeenth user on; this writes none then.
				seated = i < 16;
			}
			if (seated) {
				GameSeats[i].Accepted = accepted; // 0xB76E60
			}
			Refresh_Lobby_Lists(0, false); // 0x783C80
			break;
		}
	}
	bool const hosting = HostingGame == 1; // 0xB77E4C
	Wstring const lower = who.LowerCopy(); // 0x7B5B80
	int found = 0;
	for (; found < NodeNameType::Array.Count; ++found) { // 0xA8DA84
		if (Node_Named(NodeNameType::Array.Items[found], lower)) { // 0xA8DA78
			break;
		}
	}
	if (found >= NodeNameType::Array.Count) {
		return; // both names destroyed (0x7B46F0)
	}
	NodeNameType::Array.Items[found]->unknown_int_77 = static_cast<unsigned>(accepted); // +0x77
	int const mode = SessionClass::Instance.unknown_0C; // 0xA8B244
	if (hosting && (mode == 3 || mode == 1 || mode == 2) && !GameStartSent && found == 1 && Users.Count == 2) { // 0xB77DEC
		// The users copied into a list, each new entry before the last
		// (`next` at +0x20; the copy of an entry out of range would keep
		// the one before it, none is).
		TUser * list = nullptr;
		for (int i = 0; i < Users.Count; ++i) {
			auto * const entry = new TUser(Users.Items[i]); // 0x7C8E17, 0x6C bytes
			entry->next = list;
			list = entry;
		}
		MatchResult = 0;    // 0xB77E14
		MatchState = 9;     // 0xB73A20
		MatchTimeout = 0x5A; // 0xB77D70
		MatchStateTime = static_cast<int>(std::time(nullptr)); // 0x7CA67F; 0xB77A88
		Chat->RequestGameStart(list); // 0xAC116C, slot +0x48
		GameStartSent = true;
		while (list != nullptr) {
			TUser * const next = list->next;
			delete list; // 0x7C8B3D
			list = next;
		}
	}
	Refresh_Lobby_Lists(0, false); // 0x783C80
}

// gamemd 0x77ED00 WOL::Apply_Player_Options(Wstring const *, int, int, int, int) (?)
bool WOL::Apply_Player_Options(Wstring const * name, int country, int color, int start, int team)
{
	SessionClass & session = SessionClass::Instance;
	Wstring const lower = name->LowerCopy(); // 0x7B5B80
	int row = -1;
	for (int i = 0; i < 8; ++i) { // 0xA8DA90 .. 0xA8DAB0
		// An empty row reads as the empty name, so an empty `name` matches
		// it and the executable goes on through the null node.
		if constexpr (Fixes::Enabled) {
			// FIX WOLPlayerOptionsEmptyRow: the executable takes an empty row
			// for an empty name and calls through its null node; this skips
			// empty rows.
			if (session.PlayerRowNodes[i] == nullptr) {
				continue;
			}
		}
		if (Node_Named(session.PlayerRowNodes[i], lower)) {
			row = i;
			break;
		}
	}
	if (row == -1) {
		return false;
	}
	void * dialog = UI::FindDialog(0xC2); // 0x775940
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xC9);
	}
	NodeNameType * const node = session.PlayerRowNodes[row];
	bool changed = false;
	if (node->GetStartPoint() != start) { // 0x696F50
		changed = true;
		node->SetStartPoint(start); // 0x696FF0
	}
	if (session.PlayerRowNodes[row]->GetTeam() != team) { // 0x696F70
		changed = true;
		node->SetTeam(team); // 0x697020
	}
	if (session.PlayerRowNodes[row]->GetCountry() != country) { // 0x696F10
		changed = true;
		node->SetCountry(country); // 0x696F90
		int const sideId = GDlgSupp::ControlAId(row); // 0x4E37D0
		bool const wasObserver = GDlgSupp::SelectedSide(dialog, sideId, -1) == -3; // 0x4E4170
		if (country == -3) {
			if (!wasObserver) {
				GDlgSupp::FillObserverCombo(dialog, sideId); // 0x4E3B00
				GDlgSupp::FillRandomStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E4E60; 0x4E5260
				GDlgSupp::FillNoTeamCombo(dialog, GDlgSupp::ControlDId(row)); // 0x4E5940; 0x4E5CB0
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, NetShare::RowControlId(row)), 0x4F1, 0, 1); // 0x5E98F0
				int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
				GDlgSupp::FillRandomColorCombo(dialog, colorId); // 0x4E4770
				GDlgSupp::SelectColor(dialog, colorId, 8); // 0x4E49A0
			}
		} else if (wasObserver) {
			GDlgSupp::FillSideCombo(dialog, sideId); // 0x4E3A00
			GDlgSupp::FillStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E50C0
			GDlgSupp::FillTeamCombo(dialog, GDlgSupp::ControlDId(row)); // 0x4E5B60
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, NetShare::RowControlId(row)), 0x4F1, 0, 0);
			int const colorId = GDlgSupp::ControlBId(row);
			GDlgSupp::FillColorCombo(dialog, colorId); // 0x4E45A0
			GDlgSupp::SelectColor(dialog, colorId, -2);
		}
		if (node->GetCountry() == -3) {
			node->SpectatorFlag = 0xFFFFFFFFu; // +0x6B
		}
	}
	if (session.PlayerRowNodes[row]->GetColor() != color) { // 0x696F20
		node->SetColor(color); // 0x696FC0
	}
	if (session.PlayerRowNodes[row] == NodeNameType::Array.Items[0]) { // 0xA8DA78, read unchecked
		session.PlayerColor = color; // +0x15C, 0xA8B394
	}
	Refresh_Lobby_Lists(0, false); // 0x783C80
	return changed;
}
