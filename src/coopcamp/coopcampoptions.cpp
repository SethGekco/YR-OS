// The co-operative campaign's options over the network and its score table
// (wave 19a, network pass): the CampScor.cpp helpers the setup and score
// dialogs call.
#include "coopcamp/coopcampdialog.h"

#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"

#include <cstring>
#include <string_view>

namespace {

// A row that holds a node other than the open and closed placeholders
// (the waiting one counts as a player here).
bool HoldsNode(NodeNameType const * node)
{
	return node != nullptr && node != NetShare::OpenSlot && node != NetShare::ClosedSlot; // 0xAC119C, 0xAC11A0
}

// GDlgSupp's taken tests index their tables unchecked: a value outside
// them reads other words as the owner. Random (-2), the one such value a
// lobby sends, reads 0x8B4028 for a colour and 0x8B3F20 for a start
// point, words of two globals the start-up zeroes (0x4E32E0, 0x4E24E0)
// and nothing writes: an owner of 0, so taken (the node still ends up
// random, as SetColor and SetStartPoint would make it).
bool ColorTaken(int color)
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopChoiceTakenBound: the executable tests the colour and
		// start tables with the packet's choice unchecked, reading other
		// words as the owner of a choice outside them (random, or a
		// malformed packet's); this counts such a choice as not taken.
		if (color < 0 || color >= 9) {
			if constexpr (Library::Points) {
				bool taken = false;
				if (Library::Alpha7::Color_Taken(color, &taken)) {
					return taken;
				}
			}
			return false;
		}
	}
	if (color == -2) {
		return true; // 0x8B4028: 0, not -1
	}
	return GDlgSupp::ColorTaken(color); // 0x4E4580, unchecked
}

bool StartTaken(int start)
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopChoiceTakenBound (see ColorTaken).
		if (start < 0 || start >= 9) {
			return false;
		}
	}
	if (start == -2) {
		return true; // 0x8B3F20: 0, not -1
	}
	return GDlgSupp::StartTaken(start); // 0x4E50A0, unchecked
}

// Copies `value` into `slot`, noting a change.
void Take(int & slot, int value, bool & changed)
{
	if (slot != value) {
		changed = true;
	}
	slot = value;
}

} // namespace

// gamemd 0x46FB50 CoopCampaignDialog::Enable_Accept(HWND) (?)
void CoopCampaignDialog::Enable_Accept(void * dialog)
{
	void * const accept = Platform::Get_Dialog_Item(dialog, 0x6D1); // GetDlgItem 0x7E14A8
	void * const other = Platform::Get_Dialog_Item(dialog, 0x5C0);
	if (accept == nullptr) {
		return;
	}
	SessionClass const & session = SessionClass::Instance;
	if (NodeNameType::Array.Count < session.ScoreCount) { // 0xA8DA84, 0xA8D580
		Platform::Enable_Window(accept, 0); // EnableWindow 0x7E14A0
		if (other != nullptr) {
			Platform::Enable_Window(other, 1);
		}
		return;
	}
	Platform::Enable_Window(accept, Accepted[session.OwnRow] ? 0 : 1); // 0x89E000; 0xA8DA8C, unchecked
}

// gamemd 0x46D4A0 CoopCampaignDialog::Send_Options() (?)
void CoopCampaignDialog::Send_Options()
{
	SessionClass & session = SessionClass::Instance;
	CampaignOptionsPacket packet;
	packet.Command = 0x32;
	std::strcpy(packet.Name, session.Handle); // 0xA8B380
	if (!NetShare::IsHandleNetworkName()) { // 0x5E8760
		return;
	}
	// "Sending Campaign Options..." (0x81B390) to the compiled-out log.
	packet.Difficulty = static_cast<signed char>(GameOptionsClass::Instance.CampDifficulty); // 0xA8EB68, low byte
	AISlotsStruct const & ai = session.Config.AISlots; // 0xA8B27C
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (HoldsNode(node)) {
			packet.Starts[row] = node->GetStartPoint(); // 0x696F50
			packet.Countries[row] = node->GetCountry();  // 0x696F10
			packet.Colors[row] = node->GetColor();       // 0x696F20
		} else {
			packet.Starts[row] = -1;
			packet.Countries[row] = -1;
			packet.Colors[row] = -1;
		}
		// "Player %i %s: Start %i, Country %i, Color %i" (0x81B360) with
		// the node's name (WideToCharRing 0x7350C0, a null node read in the
		// original) to the compiled-out log.
		packet.AICountries[row] = ai.Countries[row];       // 0xA8B29C
		packet.AIColors[row] = ai.Colors[row];             // 0xA8B2BC
		packet.AIDifficulties[row] = ai.Difficulties[row]; // 0xA8B27C
		packet.AIStarts[row] = ai.Starts[row];             // 0xA8B2DC
		packet.AIAllies[row] = ai.Allies[row];             // 0xA8B2FC
		// "AI %i: Difficulty %i, Country %i, Color %i, Start %i, Ally %i"
		// (0x81B320) to the compiled-out log.
	}
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	for (int row = 1; row < 8; ++row) {
		NodeNameType * const node = session.PlayerRowNodes[row]; // 0xA8DA94 .. 0xA8DAAC
		if (node != nullptr && NetShare::IsPlayerNode(node)) { // 0x5E93F0
			ipx.Send_Named_Message(&packet, sizeof(packet), 1, node->Name); // 0x541260; the node's name is its first field
			ipx.Service(); // 0x541820
		}
	}
}

// gamemd 0x46D810 CoopCampaignDialog::Send_Player_Options() (?)
void CoopCampaignDialog::Send_Player_Options()
{
	SessionClass & session = SessionClass::Instance;
	PlayerOptionsPacket packet; // the executable's stack; zeros here
	packet.Command = 0x33;
	std::strcpy(packet.Name, session.Handle); // 0xA8B380, unbounded (in line)
	bool read = true; // the executable reads the first node unchecked
	if constexpr (Fixes::Enabled) {
		// FIX CoopPlayerOptionsNoNode: the executable reads the lobby's
		// first node through an empty list (a fault); this leaves the
		// three choices 0 without one.
		read = NodeNameType::Array.Count > 0;
	}
	if (read) {
		NodeNameType * const first = NodeNameType::Array.Items[0]; // 0xA8DA78, read unchecked
		packet.Start = first->GetStartPoint(); // 0x696F50; +0x2F
		packet.Country = first->GetCountry();  // 0x696F10; +0x33
		packet.Color = first->GetColor();      // 0x696F20; +0x37
	}
	NodeNameType * const host = session.PlayerRowNodes[0]; // 0xA8DA90
	if (host != nullptr) {
		IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
		ipx.Send_Named_Message(&packet, sizeof(packet), 1, host->Name); // 0x541260; the node's name is its first field
		ipx.Service(); // 0x541820
	}
}

// gamemd 0x46D650 CoopCampaignDialog::Decode_Options() (?)
bool CoopCampaignDialog::Decode_Options()
{
	SessionClass & session = SessionClass::Instance;
	CampaignOptionsPacket packet;
	std::memcpy(static_cast<void *>(&packet), &session.GlobalReceivePacket, sizeof(packet)); // 0xA8D638
	if (packet.Command != 0x32) {
		return false;
	}
	// "Decoding Campaign Options..." (0x81B3B0) to the compiled-out log.
	bool changed = false;
	int & difficulty = GameOptionsClass::Instance.CampDifficulty; // 0xA8EB68
	Take(difficulty, packet.Difficulty, changed); // movsx
	if (void * const dialog = UI::FindDialog(0xBC6)) { // 0x775940
		if (void * const control = Platform::Get_Dialog_Item(dialog, 0x732)) {
			Platform_PostMessage(control, 0x405, 1, difficulty); // PostMessageA 0x7E14AC
		}
	}
	AISlotsStruct & ai = session.Config.AISlots; // 0xA8B27C
	for (int row = 0; row < 8; ++row) {
		NodeNameType * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (HoldsNode(node)) {
			if (node->GetStartPoint() != packet.Starts[row]) { // 0x696F50
				changed = true;
			}
			node->SetStartPoint(packet.Starts[row]); // 0x696FF0
			if (node->GetCountry() != packet.Countries[row]) { // 0x696F10
				changed = true;
			}
			node->SetCountry(packet.Countries[row]); // 0x696F90
			if (node->GetColor() != packet.Colors[row]) { // 0x696F20
				changed = true;
			}
			node->SetColor(packet.Colors[row]); // 0x696FC0
		}
		// The "Player %i %s: ..." log line (0x81B360) is compiled out; its
		// arguments read the row's node even when it is null (a crash in
		// the original for an empty row): not evaluated here.
		Take(ai.Countries[row], packet.AICountries[row], changed);       // 0xA8B29C
		Take(ai.Colors[row], packet.AIColors[row], changed);             // 0xA8B2BC
		Take(ai.Difficulties[row], packet.AIDifficulties[row], changed); // 0xA8B27C
		Take(ai.Starts[row], packet.AIStarts[row], changed);             // 0xA8B2DC
		Take(ai.Allies[row], packet.AIAllies[row], changed);             // 0xA8B2FC
		// "AI %i: ..." (0x81B320) to the compiled-out log.
	}
	return changed;
}

// gamemd 0x46D8B0 CoopCampaignDialog::Decode_Player_Options() (?)
bool CoopCampaignDialog::Decode_Player_Options()
{
	SessionClass & session = SessionClass::Instance;
	PlayerOptionsPacket packet;
	std::memcpy(static_cast<void *>(&packet), &session.GlobalReceivePacket, sizeof(packet)); // 0xA8D638
	// The row whose node is named as the sender (wcscmp 0x7CA5D3 of the
	// packet's name made wide, CharToWideRing 0x735120, each time). The
	// node is compared unchecked (its name is its first field): a row
	// without a node faults.
	int row = 0;
	for (;; ++row) {
		if (row == 8) {
			return false;
		}
		WideChar const * const sender = CharToWideRing(session.GlobalReceivePacket.Name); // 0xA8D63C
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if constexpr (Fixes::Enabled) {
			// FIX CoopPlayerRowNullNode: the executable compares the
			// sender's name with the name of a row's node unchecked (a
			// row without a node: a fault); this lets such a row not
			// match.
			if (node == nullptr) {
				continue;
			}
		}
		if (std::u16string_view(sender) == std::u16string_view(node->Name)) {
			break;
		}
	}
	// (The original then tests the row for -1, which it cannot be.)
	NodeNameType * const node = session.PlayerRowNodes[row];
	bool changed = node->GetCountry() != packet.Country; // 0x696F10; +0x33
	if (MPGameModeClass * const mode = session.MPGameMode) { // 0xA8B23C, read again before each call
		if (mode->vt_entry_1C(static_cast<unsigned>(packet.Country))) { // slot 7
			node->SetCountry(packet.Country); // 0x696F90
		} else if (!mode->vt_entry_1C(static_cast<unsigned>(node->GetCountry()))) {
			node->SetCountry(mode->vt_entry_28()); // slot 10
		}
	}
	if (node->GetColor() != packet.Color) { // 0x696F20; +0x37
		changed = true;
	}
	if (!ColorTaken(packet.Color)) {
		node->SetColor(packet.Color); // 0x696FC0
	} else if (node->GetColor() != packet.Color) {
		node->SetColor(-2);
		changed = true;
	}
	// Quirk kept: the colour is compared with the start point asked for.
	if (node->GetColor() != packet.Start) { // +0x2F
		changed = true;
	}
	if (!StartTaken(packet.Start)) {
		node->SetStartPoint(packet.Start); // 0x696FF0
	} else if (node->GetStartPoint() != packet.Start) { // 0x696F50
		node->SetStartPoint(-2); // not counted as a change
	}
	return changed;
}

// gamemd 0x46DA70 CoopCampaignDialog::Fill_Score_Table() (?)
void CoopCampaignDialog::Fill_Score_Table()
{
	SessionClass & session = SessionClass::Instance;
	int const houses = HouseClass::ArrayCount; // 0xA80238, read once
	session.ScoreCount = 0; // 0xA8D580
	for (int i = 0; i < houses; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || house->Type->MultiplayPassive || !house->IsControlledByHuman()) { // +0x34 +0x1A6; 0x50B730
			continue;
		}
		if (session.ScoreCount >= 8) {
			continue; // Modelling: unreachable (see the header)
		}
		int const line = session.ScoreCount++;
		CampaignScoreType & score = session.Scores[line]; // 0xA8D1FC + 0x70 each
		score.Survived = 0; // +0x2C
		// wcscpy (0x7CA489): a 20-character name's terminator lands in
		// Color, written next.
		int c = 0;
		for (; c < 20 && house->UIName[c] != 0; ++c) { // +0x1602A
			score.Name[c] = house->UIName[c];
		}
		if (c < 20) {
			score.Name[c] = 0;
		}
		score.Lost[0] = 0;
		score.Kills[0] = 0;
		score.Built[0] = 0;
		score.Score[0] = 0;
		score.Color = house->ColorSchemeIndex; // +0x16054
		if (!house->Defeated) { // +0x1F5
			++score.Survived;
			session.ScoreSurvivor = line; // 0xA8D584
		}
		int kills = 0;
		for (int k = 0; k < 20; ++k) {
			kills += house->KilledUnitsOfHouses[k]; // +0x53E4
		}
		for (int k = 0; k < 20; ++k) {
			kills += house->KilledBuildingsOfHouses[k]; // +0x5438
		}
		score.Kills[0] = kills;
		score.Lost[0] = house->TotalKilledUnits + house->TotalKilledBuildings; // +0x5434, +0x5488
		int const active = house->ActiveBuildingTypes.GetTotal() + house->ActiveUnitTypes.GetTotal() // 0x49FB60
			+ house->ActiveInfantryTypes.GetTotal() + house->ActiveAircraftTypes.GetTotal();
		score.Built[0] = house->TotalKilledUnits + active + house->TotalKilledBuildings;
		if (house->PointTotal > 0) { // +0x54E8
			score.Score[0] += house->PointTotal;
		}
		// "%s: %s\n Scheme: %d ..." (0x81B3D8) with "Winner" or "Loser" to
		// the compiled-out log.
	}
}
