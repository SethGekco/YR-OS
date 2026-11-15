// A cooperative campaign's saved progress and scores (wave 18, lower
// range): the section names of coopsave.ini, the players' tallies, the
// progress loaded and saved, and the campaign set from the lobby.

#include "coopcamp/coopcampaignclass.h"

#include "coopcamp/coopcampaignini.h"
#include "file/ccfileclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "runtime/debuglog.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"

#include <cstdio>
#include <cstring>
#include <string>

char CoopCampaignClass::EncodedName[0x400] = {}; // 0x89ED18
char CoopCampaignClass::DecodedName[0x400] = {}; // 0x89F118

namespace {

// isalnum (0x7C9A31) in the C locale. For a byte of 0x80 or more the
// executable passes a negative number, which indexes its table before its
// start (other data of the C library); here such a byte is neither
// (deliberate).
bool IsLetterOrDigit(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

// The value of a hexadecimal digit (either case), 0 for anything else.
unsigned char HexValue(char c)
{
	if (c >= '0' && c <= '9') {
		return static_cast<unsigned char>(c - '0');
	}
	if (c >= 'a' && c <= 'f') {
		return static_cast<unsigned char>(c - 'a' + 10);
	}
	if (c >= 'A' && c <= 'F') {
		return static_cast<unsigned char>(c - 'A' + 10);
	}
	return 0;
}

// The decoding SetCampaignInfo does in line (twice) into DecodedName,
// copied into `field` (cut to 19 characters, deliberate).
void DecodeInto(char (&field)[0x14], char const * text)
{
	if (text == nullptr) {
		field[0] = '\0';
		return;
	}
	char * const out = CoopCampaignClass::DecodedName;
	std::size_t at = 0;
	char const * p = text;
	while (*p != '\0' && at < sizeof(CoopCampaignClass::DecodedName) - 1) { // the bound is deliberate
		char const * last = p;
		if (*p == '=') {
			if (p[1] == '\0') {
				break;
			}
			unsigned char value = HexValue(p[1]);
			last = p + 1;
			if (p[2] != '\0') {
				value = static_cast<unsigned char>((value << 4) | HexValue(p[2]));
				last = p + 2;
			}
			out[at] = static_cast<char>(value);
		} else {
			out[at] = *p;
		}
		++at;
		p = last + 1;
	}
	out[at] = '\0';
	std::strncpy(field, out, sizeof(field) - 1); // a strcpy in the executable
	field[sizeof(field) - 1] = '\0';
}

// The players' section of coopsave.ini: the two names encoded one after
// the other (the executable copies them into a buffer of 100 or 92 bytes;
// here the section has room for both).
std::string SectionName(CoopCampaignClass const & campaign)
{
	std::string section = CoopCampaignClass::EncodeName(campaign.Player1Name);
	section += CoopCampaignClass::EncodeName(campaign.Player2Name);
	return section;
}

// The scenario's elapsed time in system ticks: the ticks gathered, plus
// while it runs those since its start.
int ElapsedTicks()
{
	CDTimerClass const & timer = ScenarioClass::Instance->ElapsedTimer; // +0x614
	int ticks = timer.TimeLeft; // +0x61C
	if (timer.StartTime != -1) {
		ticks += static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
	}
	return ticks;
}

// "%02d:%02d:%02d" of `seconds`, 99:59:59 at most; only logged.
void FormatTime(char (&buffer)[0x100], int seconds)
{
	if (seconds / 3600 > 99) {
		seconds = 359999;
	}
	std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", seconds / 3600, seconds % 3600 / 60, seconds % 3600 % 60);
}

} // namespace

// gamemd 0x49B490 CoopCampaignClass::EncodeName(char const *) (?)
char * CoopCampaignClass::EncodeName(char const * name)
{
	// The name arrives in ECX.
	int at = 0;
	for (char const * p = name; *p != '\0' && at < 0x3FD; ++p) {
		if (IsLetterOrDigit(*p)) {
			EncodedName[at++] = *p;
			continue;
		}
		EncodedName[at++] = '=';
		int const high = static_cast<signed char>(*p) >> 4; // sar
		EncodedName[at++] = high < 0 ? '\0' : HexDigit(high);
		EncodedName[at++] = HexDigit(*p & 0xF);
	}
	EncodedName[at] = '\0';
	return EncodedName;
}

// gamemd 0x49B7E0 CoopCampaignClass::GetPlayerScore(CoopPlayerScore *, bool) (?)
void CoopCampaignClass::GetPlayerScore(CoopPlayerScore * record, bool second)
{
	// The record arrives in ECX, `second` in DL.
	int const count = HouseClass::ArrayCount; // 0xA80238
	for (int i = 0; i < count; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || house->Type->MultiplayPassive || !house->IsHumanPlayer) { // +0x34, +0x1A6; +0x1EC
			continue;
		}
		if (second) {
			second = false;
			continue;
		}
		record->Winner = 0; // +0x2C
		// wcscpy (0x7CA489) of the UIName (+0x1602A); cut, see the header.
		std::size_t length = 0;
		while (length < 0x13 && house->UIName[length] != 0) {
			record->Name[length] = house->UIName[length];
			++length;
		}
		record->Name[length] = 0;
		record->Lost = 0;
		record->Kills = 0;
		record->Built = 0;
		record->Score = 0;
		record->ColorScheme = house->ColorSchemeIndex; // +0x16054
		if (!house->Defeated) { // +0x1F5
			++record->Winner;
		}
		int kills = 0;
		for (int killed : house->KilledUnitsOfHouses) { // +0x53E4, 20
			kills += killed;
		}
		for (int j = 0; j < count && j < 20; ++j) { // +0x5438; see the header
			kills += house->KilledBuildingsOfHouses[j];
		}
		record->Kills = kills;
		record->Lost = house->TotalKilledUnits + house->TotalKilledBuildings; // +0x5434, +0x5488
		int const active = house->ActiveBuildingTypes.GetTotal() + house->ActiveUnitTypes.GetTotal()
			+ house->ActiveInfantryTypes.GetTotal() + house->ActiveAircraftTypes.GetTotal(); // 0x49FB60
		record->Built = house->TotalKilledUnits + house->TotalKilledBuildings + active;
		if (house->PointTotal > 0) { // +0x54E8
			record->Score += house->PointTotal;
		}
		Debug::Log("@@@@ %s: %s\n Scheme: %d\n Lost = %d\n Kills = %d\n Built = %d\n Score = %d\n",
			WideToCharRing(record->Name), record->Winner > 0 ? "Winner" : "Loser", record->ColorScheme,
			record->Lost, record->Kills, record->Built, record->Score);
		return;
	}
}

// gamemd 0x49B930 CoopCampaignClass::NextMap() (?)
bool CoopCampaignClass::NextMap()
{
	if (!IsSet) { // +0x6C
		return false;
	}
	Debug::Log("@@@@ NextMap\n");
	CoopPlayerScore first;
	CoopPlayerScore second;
	GetPlayerScore(&first, false);
	GetPlayerScore(&second, true);
	CoopPlayerScore const * one = &first;
	CoopPlayerScore const * two = &second;
	if (std::strcmp(Player1Name, WideToCharRing(first.Name)) == 0) { // 0x7350C0
		Debug::Log("@@@@ %s is local\n", WideToCharRing(first.Name));
	} else {
		Debug::Log("@@@@ Assuming %s is local\n", WideToCharRing(second.Name));
		one = &second;
		two = &first;
	}
	Scores[0] += one->Kills; // +0x48
	Scores[1] += two->Kills;
	Scores[2] += one->Built; // +0x50
	Scores[3] += two->Built;
	Scores[4] += one->Lost;  // +0x58
	Scores[5] += two->Lost;
	Scores[6] += one->Score; // +0x60
	Scores[7] += two->Score;
	char game[0x100];
	char total[0x100];
	FormatTime(game, ElapsedTicks() / 60);
	Unknown68 += ElapsedTicks(); // +0x68, the timer read again
	// Quirk kept (only logged): the total is shown as if its ticks were
	// seconds.
	FormatTime(total, Unknown68);
	Debug::Log("@@@@ Game Time: %s, Total Time: %s\n", game, total);
	++MapIndex; // +0x38
	return true;
}

// gamemd 0x49BCE0 CoopCampaignClass::GetScores(DynamicVectorClass<CoopPlayerScore *> *, int *) (?)
bool CoopCampaignClass::GetScores(DynamicVectorClass<CoopPlayerScore *> * list, int * time)
{
	if (!IsSet) {
		return false;
	}
	while (list->Count != 0) { // +0x10
		delete list->Items[0]; // 0x7C8B3D
		list->RemoveItem(0); // in line
	}
	CoopPlayerScore * a = new CoopPlayerScore{}; // 0x70 bytes, not cleared in the executable
	GetPlayerScore(a, false);
	CoopPlayerScore * b = new CoopPlayerScore{};
	GetPlayerScore(b, true);
	if (std::strcmp(Player1Name, WideToCharRing(a->Name)) != 0) {
		std::swap(a, b);
	}
	CoopPlayerScore * const records[2] = {a, b};
	for (int i = 0; i < 2; ++i) {
		CoopPlayerScore * const record = records[i];
		record->Kills = Scores[i];     // +0x48 + i*4
		record->Built = Scores[2 + i]; // +0x50
		record->Lost = Scores[4 + i];  // +0x58
		record->Winner = MapIndex;     // +0x38
		record->Score = Scores[6 + i]; // +0x60
		list->AddItem(record); // in line, growing through slot 2
	}
	*time = Unknown68;
	return true;
}

// gamemd 0x49C0D0 CoopCampaignClass::LoadProgress() (?)
bool CoopCampaignClass::LoadProgress()
{
	if (Player1Name[0] == '\0' || Player2Name[0] == '\0') {
		return false;
	}
	std::string const name = SectionName(*this);
	char const * const section = name.c_str();
	CCFileClass file("coopsave.ini"); // 0x4739F0; 0x81F0F8
	CCINIClass ini;
	if (ini.ReadCCFile(&file, false, false) == 0) { // 0x4741F0
		return false;
	}
	MapIndex = ini.ReadInteger(section, "CurrentMap", 0); // 0x5276D0; +0x38
	ini.ReadInteger(section, "Score", 0);
	CampaignIndex = ini.ReadInteger(section, "CampaignType", -1); // +0x44
	Player1House = ini.ReadHouseType(section, "House1", -2); // 0x475540; +0x14
	Player1Color = ini.ReadInteger(section, "Color1", -2);   // +0x18
	Player2House = ini.ReadHouseType(section, "House2", -2); // +0x30
	Player2Color = ini.ReadInteger(section, "Color2", -2);   // +0x34
	static char const * const keys[8] = {"Kills1", "Kills2", "Built1", "Built2", "Lost1", "Lost2", "Score1", "Score2"};
	for (int i = 0; i < 8; ++i) {
		Scores[i] = ini.ReadInteger(section, keys[i], 0); // +0x48 .. +0x64
	}
	Unknown68 = ini.ReadInteger(section, "Time", 0); // +0x68
	int const index = CampaignIndex;
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance; // 0x89F518
	if (!campaigns.Loaded) { // 0x89F578
		campaigns.Load(); // 0x49DB00
	}
	if (index < 0 || index >= campaigns.Count) {
		MapCount = 0; // +0x40; the map list is kept
		return false;
	}
	int const count = static_cast<signed char>(campaigns.Entries[index].MapCount);
	MapCount = count;
	// Quirk kept: an earlier list is not freed. A negative count asks
	// operator new for more than there is: no list here.
	Maps = count < 0 ? nullptr : new char *[static_cast<std::size_t>(count)]; // 0x7C8E17
	for (int i = 0; i < count; ++i) {
		char key[0x20];
		std::snprintf(key, sizeof(key), "Map%d", i + 1); // 0x7C8EF4; 0x81F114
		Maps[i] = new char[0x104];
		ini.ReadString(section, key, "undefined", Maps[i], 0x104); // 0x528A10
	}
	IsSet = true; // +0x6C
	return true;
}

// gamemd 0x49C5A0 CoopCampaignClass::SaveProgress() (?)
bool CoopCampaignClass::SaveProgress()
{
	if (!IsSet || Player1Name[0] == '\0' || Player2Name[0] == '\0') {
		return false;
	}
	int const index = CampaignIndex;
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance;
	if (!campaigns.Loaded) {
		campaigns.Load();
	}
	if (index < 0 || index >= campaigns.Count) {
		return false;
	}
	CoopCampaignINIClass::Entry const & entry = campaigns.Entries[index];
	if (MapCount == MapIndex) { // +0x40, +0x38: every map played
		return true;
	}
	CCFileClass in("coopsave.ini");
	CCINIClass ini;
	ini.ReadCCFile(&in, false, false); // its answer not looked at
	in.Close(); // 0x473CE0
	std::string const name = SectionName(*this);
	char const * const section = name.c_str();
	CCFileClass out; // 0x473A80
	out.SetFileName("coopsave.ini"); // slot 2
	out.Open(FileAccessMode::Write); // slot 7
	ini.Clear(section, nullptr); // 0x5257C0
	ini.WriteInteger(section, "CurrentMap", MapIndex, 0); // 0x5275C0
	ini.WriteInteger(section, "CampaignType", CampaignIndex, 0);
	int const maps = static_cast<signed char>(entry.MapCount);
	for (int i = 0; i < maps; ++i) {
		if (Maps == nullptr || i >= MapCount) {
			break; // the bound is deliberate (see the header)
		}
		char key[0x20];
		std::snprintf(key, sizeof(key), "Map%d", i + 1);
		ini.WriteString(section, key, Maps[i]); // 0x528660
	}
	DynamicVectorClass<NodeNameType *> const & players = NodeNameType::Array; // 0xA8DA74
	if (players.Count != 0) { // 0xA8DA84
		ini.WriteHouseType(section, "House1", players.Items[0]->GetCountry()); // 0x696F10; 0x475610
		ini.WriteInteger(section, "Color1", players.Items[0]->GetColor(), 0); // 0x696F20
	}
	AISlotsStruct const & slots = SessionClass::Instance.Config.AISlots; // Countries at 0xA8B29C
	for (int i = 1; i < players.Count && i < 8; ++i) { // the lobby holds 8 at most
		if (slots.Countries[i] == -1) {
			ini.WriteHouseType(section, "House2", players.Items[i]->GetCountry());
			ini.WriteInteger(section, "Color2", players.Items[i]->GetColor(), 0);
			break;
		}
	}
	ini.WriteInteger(section, "Time", Unknown68, 0);
	static char const * const keys[8] = {"Kills1", "Kills2", "Built1", "Built2", "Lost1", "Lost2", "Score1", "Score2"};
	for (int i = 0; i < 8; ++i) {
		ini.WriteInteger(section, keys[i], Scores[i], 0);
	}
	ini.WriteCCFile(&out, false); // 0x474430
	out.Close();
	IsSet = true;
	return true;
}

// gamemd 0x49CC50 CoopCampaignClass::AddScores(int, int, CoopScoresStruct) (?)
bool CoopCampaignClass::AddScores(int mapIndex, int time, CoopScoresStruct const & scores)
{
	if (mapIndex < 0 || mapIndex >= MapCount) {
		return false;
	}
	CoopPlayerScore const & one = scores.Players[0];
	CoopPlayerScore const & two = scores.Players[1];
	MapIndex = mapIndex;
	Scores[0] += one.Kills; // +0x40 of the record
	Scores[1] += two.Kills;
	Scores[2] += one.Built; // +0x50
	Scores[3] += two.Built;
	Scores[4] += one.Lost;  // +0x30
	Scores[5] += two.Lost;
	Scores[6] += one.Score; // +0x60
	Scores[7] += two.Score;
	Unknown68 = time;
	return true;
}

// gamemd 0x49CCF0 CoopCampaignClass::SetCampaignInfo(int, DynamicVectorClass<int>, char const *, char const *) (?)
bool CoopCampaignClass::SetCampaignInfo(int index, DynamicVectorClass<int> const & choices, char const * player2,
	char const * player1)
{
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance;
	if (!campaigns.Loaded) {
		campaigns.Load();
	}
	if (index < 0 || index >= campaigns.Count) {
		return IsSet;
	}
	CoopCampaignINIClass::Entry const & entry = campaigns.Entries[index];
	MapIndex = -1;
	for (int & score : Scores) {
		score = 0;
	}
	Unknown68 = 0;
	int const count = static_cast<signed char>(entry.MapCount);
	if (count != choices.Count) {
		return false;
	}
	CampaignIndex = index;
	IsSet = true;
	if (Maps != nullptr) {
		for (int i = 0; i < MapCount; ++i) {
			delete[] Maps[i];
		}
		delete[] Maps;
	}
	Maps = nullptr;
	MapCount = 0;
	Maps = count < 0 ? nullptr : new char *[static_cast<std::size_t>(count)];
	for (int i = 0; i < count; ++i) {
		Maps[i] = new char[0x104];
		// The name at (map x 3 + choice) of the campaign's block: a choice
		// outside 0 .. 2 reads a neighbouring map's names. One past the
		// block, which the executable reads all the same, gives an empty
		// name here (deliberate).
		long long const flat = static_cast<long long>(i) * 3 + choices.Items[i];
		if (flat >= 0 && flat < static_cast<long long>(count) * 3) {
			std::strncpy(Maps[i], entry.Maps[flat / 3][flat % 3], 0x103);
		} else {
			Maps[i][0] = '\0';
		}
		Maps[i][0x103] = '\0'; // left as it was in the executable; every name is shorter
	}
	MapCount = count;
	MapIndex = 0;
	DecodeInto(Player1Name, player1); // +0x00
	DecodeInto(Player2Name, player2); // +0x1C
	Debug::Log("@@@@ SetCampaignInfo saw campaign %d\n", CampaignIndex);
	return IsSet;
}

// gamemd 0x49D120 CoopCampaignClass::HasSavedProgress() (?)
bool CoopCampaignClass::HasSavedProgress()
{
	if (Player1Name[0] == '\0' || Player2Name[0] == '\0') {
		return false;
	}
	CCFileClass file("coopsave.ini");
	CCINIClass ini;
	if (ini.ReadCCFile(&file, false, false) == 0) {
		file.Close();
		return false;
	}
	file.Close();
	std::string const name = SectionName(*this);
	return ini.GetSection(name.c_str()) != nullptr; // 0x526810
}

// gamemd 0x49D390 CoopCampaignClass::IsSavedCampaignOver(char *) (?)
bool CoopCampaignClass::IsSavedCampaignOver(char * name)
{
	if (Player1Name[0] == '\0' || Player2Name[0] == '\0') {
		return false;
	}
	CCFileClass file("coopsave.ini");
	CCINIClass ini;
	if (ini.ReadCCFile(&file, false, false) == 0) {
		file.Close();
		return false;
	}
	file.Close();
	std::string const section = SectionName(*this);
	int const current = ini.ReadInteger(section.c_str(), "CurrentMap", 0);
	char key[0x20];
	std::snprintf(key, sizeof(key), "Map%d", current + 1);
	ini.ReadString(section.c_str(), key, "undefined", name, 0x104);
	return std::strcmp(name, "undefined") == 0;
}
