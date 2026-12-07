#include "scenario/scenarioclass.h"

#include "color/colorscheme.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstring>

namespace {

// A name of up to 20 characters as the executable stores one: strncpy of 20
// (0x7C91D0) into a 21-byte buffer whose last byte is cleared, the buffer
// copied whole (five words and a byte) to PlainName (+0x15FF4).
void Set_Plain_Name(HouseClass * house, char const * name)
{
	char buffer[21] = {};
	std::strncpy(buffer, name, 20);
	buffer[20] = 0;
	std::memcpy(house->PlainName, buffer, sizeof(buffer)); // +0x15FF4
}

// wcsncpy (0x7CA422) of 21 characters: the text, the rest zeros.
void Copy_UI_Name(HouseClass * house, WideChar const * text)
{
	int i = 0;
	for (; i < 21 && text[i] != 0; ++i) {
		house->UIName[i] = text[i]; // +0x1602A
	}
	for (; i < 21; ++i) {
		house->UIName[i] = 0;
	}
}

} // namespace

// gamemd 0x687F10 ScenarioClass::AssignHouses()
void ScenarioClass::AssignHouses()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const players = NodeNameType::Array.Count; // 0xA8DA84, read once
	for (int i = 0; i < players; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (node->Country == -3) { // +0x4B
			node->SetCountry(0); // 0x696F90
		}
	}
	// Which players have their house (eight bytes on the stack): a lobby
	// of more than eight players (it never holds more) reads and writes
	// past them.
	bool taken[8] = {};
	// FIX AssignHousesTakenBound: the executable reads and marks the flags
	// of a ninth and later player past its eight bytes; this marks only
	// the first eight.
	HouseClass::Observer = nullptr; // 0xAC1198
	for (int round = 0; round < players; ++round) {
		// The untaken player with the lowest Color; -1 starts the search.
		// Quirk kept: a Color of -1 restarts it, so the next untaken
		// player wins.
		int lowest = -1;
		int pick = -1;
		for (int i = 0; i < players; ++i) {
			bool const isTaken = (!Fixes::Enabled || i < 8) && taken[i];
			int const color = NodeNameType::Array.Items[i]->Color; // +0x53
			if (!isTaken && (lowest == -1 || color < lowest)) {
				lowest = color;
				pick = i;
			}
		}
		NodeNameType * const node = NodeNameType::Array.Items[pick];
		if (!Fixes::Enabled || pick < 8) { // FIX AssignHousesTakenBound (as above)
			taken[pick] = true;
		}
		HouseClass * const house = new HouseClass(HouseTypeClass::ArrayItems[node->Country]); // 0x7C8E17, 0x4F54A0; +0x4B
		if (session.GameMode == static_cast<int>(GameMode::Internet)) { // 4
			// The player's name narrowed (WideWstring 0x7B66D0,
			// Wstring::FromWide 0x7B7F90, PeekBuffer 0x7B5400), up to 20
			// characters. For a null text the original clears only the
			// first byte and copies 20 bytes of stack after it; here the
			// name is empty (the observable intent).
			Wstring narrow;
			{
				WideWstring const wide(node->Name); // +0x00
				narrow.FromWide(wide);
			} // 0x7B6760
			char const * const text = narrow.PeekBuffer();
			Set_Plain_Name(house, text != nullptr ? text : "");
		} // 0x7B46F0
		else {
			Set_Plain_Name(house, "<human player>"); // 0x83DC8C
		}
		Copy_UI_Name(house, node->Name); // 0x7CA422; +0x00
		house->UIName[20] = 0;           // +0x16052
		house->IsHumanPlayer = true;     // +0x1EC
		house->SetColorSchemeAndCredits(node->Color, node->Country, session.Config.Money); // 0x4FCE00; +0x53, +0x4B, 0xA8B25C
		house->ColorSchemeIndex = PlayerColorToColorScheme(node->Color); // +0x16054; 0x69A310
		house->SetColorFromScheme(); // 0x50B840
		house->UpdateLaserColor();   // 0x50BA00
		house->StartPoint = node->GetStartPoint(); // +0x16058; 0x696F50
		house->Team = node->Team;                  // +0x1605C; +0x63
		if (pick == 0) {
			HouseClass::CurrentPlayer = house; // 0xA83D4C
			house->IsInPlayerControl = true;   // +0x1ED
		}
		if (node->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
			HouseClass::Observer = house;         // 0xAC1198
		}
		house->TechLevel = Unsorted::TechLevel; // +0x1D4; 0x822CF4
		house->AssignHandicap(1); // 0x4F6EC0
		node->HouseIndex = house->ArrayIndex; // +0x6F; +0x30
	}

	// The computer players, from the session's AI slots.
	AISlotsStruct const & slots = session.Config.AISlots; // 0xA8B27C
	int const wanted = session.Config.AIPlayers; // 0xA8B274, read once
	int made = 0;
	for (int slot = 0; slot < 8; ++slot) {
		int const country = slots.Countries[slot]; // 0xA8B29C
		if (made >= wanted || country == -1 || country == -3) {
			continue;
		}
		int const color = slots.Colors[slot]; // 0xA8B2BC
		++made;
		HouseClass * const house = new HouseClass(HouseTypeClass::ArrayItems[country]); // 0x7C8E17, 0x4F54A0
		house->IsHumanPlayer = false;           // +0x1EC
		house->TechLevel = Unsorted::TechLevel; // +0x1D4; 0x822CF4
		house->SetColorSchemeAndCredits(color, country, session.Config.Money); // 0x4FCE00; 0xA8B25C
		house->ColorSchemeIndex = PlayerColorToColorScheme(color); // +0x16054; 0x69A310
		house->SetColorFromScheme(); // 0x50B840
		house->UpdateLaserColor();   // 0x50BA00
		house->StartPoint = slots.Starts[slot]; // +0x16058; 0xA8B2DC
		int const team = slots.Allies[slot];    // 0xA8B2FC
		house->Team = team;                     // +0x1605C
		if (team != -1) {
			Instance->TeamsPresent = true; // 0xA8B230 +0x11E0
		}
		Set_Plain_Name(house, "Computer"); // 0x824FD8
		WideChar const * const text = StringTable::LoadString("TXT_COMPUTER", nullptr, "D:\\ra2mdpost\\Scenario.CPP",
			0xFC0); // 0x734E60; 0x824FC8, 0x83D838
		// wcscpy (0x7CA489) into UIName, unbounded as in the original: a
		// text over 20 characters copies on into ColorSchemeIndex and what
		// follows.
		if constexpr (Fixes::Enabled) {
			// FIX AssignComputerNameUnbounded: the executable copies the
			// text unbounded, past the 21 units into ColorSchemeIndex and
			// what follows; this copies at most 20 characters and the
			// terminator.
			int i = 0;
			for (; i < 20 && text[i] != 0; ++i) {
				house->UIName[i] = text[i]; // +0x1602A
			}
			house->UIName[i] = 0;
		} else {
			WideChar * const target = house->UIName; // +0x1602A
			for (int i = 0; (target[i] = text[i]) != 0; ++i) {
			}
		}
		if (session.GameMode != static_cast<int>(GameMode::Campaign)) { // 0xA8B238
			house->IQLevel2 = RulesClass::Instance->MaxIQLevels; // +0x24C; 0x8871E0 +0x1434
		}
		int difficulty = slots.Difficulties[slot]; // 0xA8B27C
		if (NodeNameType::Array.Count > 1 && RulesClass::Instance->CompEasyBonus && difficulty > 0) { // 0xA8DA84; +0x17E3
			--difficulty;
		}
		house->AssignHandicap(difficulty); // 0x4F6EC0
	}

	// The two houses every game has.
	HouseClass * const neutral = new HouseClass(HouseTypeClass::ArrayItems[HouseTypeClass::FindIndexOfName("Neutral")]); // 0x5117D0; 0x82BA08
	neutral->ColorSchemeIndex = ColorScheme::FindIndex("LightGrey", 0x35); // +0x16054; 0x68CAB0, 0x836ECC
	neutral->SetColorFromScheme(); // 0x50B840
	HouseClass * const special = new HouseClass(HouseTypeClass::ArrayItems[HouseTypeClass::FindIndexOfName("Special")]); // 0x5117D0; 0x817318
	special->ColorSchemeIndex = ColorScheme::FindIndex("LightGrey", 0x35); // +0x16054
	special->SetColorFromScheme(); // 0x50B840
}
