// A cooperative campaign's saved progress and scores (wave 18, lower
// range): the section names, the players' tallies, the scores added and
// handed out, the progress loaded from and saved to coopsave.ini, the
// campaign set from the lobby, and the two questions about the save.
//
// Expected values by hand from the disassembly. The campaigns are the
// test's, set into CoopCampaignINIClass::Instance (loaded); coopsave.ini
// is written to the working directory by the test (and by the code under
// test) and removed at the end. The houses are default-built HouseClass
// objects in HouseClass::ArrayItems; the countries are made by name
// (HouseTypeClass(char const *)), so their indices are looked up.
// VERIFIES 0x49B490
// VERIFIES 0x49B7E0
// VERIFIES 0x49B930
// VERIFIES 0x49BCE0
// VERIFIES 0x49C0D0
// VERIFIES 0x49C5A0
// VERIFIES 0x49CC50
// VERIFIES 0x49CCF0
// VERIFIES 0x49D120
// VERIFIES 0x49D390
#include "w12n_common.h"

#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "file/ccfileclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

char const SaveFile[] = "coopsave.ini";

void WriteText(char const * text)
{
	std::FILE * const file = std::fopen(SaveFile, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", SaveFile);
		++failures;
		return;
	}
	std::fputs(text, file);
	std::fclose(file);
}

void SetNames(CoopCampaignClass & campaign, char const * one, char const * two)
{
	std::strcpy(campaign.Player1Name, one);
	std::strcpy(campaign.Player2Name, two);
}

void TestEncode()
{
	Check("encode: letters and digits", std::strcmp(CoopCampaignClass::EncodeName("Bob42"), "Bob42") == 0);
	Check("encode: others as =XX", std::strcmp(CoopCampaignClass::EncodeName("Bob Smith"), "Bob=20Smith") == 0);
	Check("encode: punctuation", std::strcmp(CoopCampaignClass::EncodeName("a-b_c.d"), "a=2Db=5Fc=2Ed") == 0);
	Check("encode: empty", std::strcmp(CoopCampaignClass::EncodeName(""), "") == 0);
	Check("encode: the static buffer", CoopCampaignClass::EncodeName("x") == CoopCampaignClass::EncodedName);
	// A byte of 0x80 or more: '=', then '\0' for the high digit (the
	// quirk), then the low digit.
	char const high[] = {'x', static_cast<char>(0xE9), 'y', '\0'};
	char const * const encoded = CoopCampaignClass::EncodeName(high);
	Check("encode: a high byte ends the string", std::strcmp(encoded, "x=") == 0 && encoded[2] == '\0'
		&& encoded[3] == '9' && encoded[4] == 'y');
	// A high byte the executable's isalnum counts as a letter (it reads
	// the C library's data before its table, which has a bit of 0x107 for
	// 0xE8; from the executable's image by a small Python model) is copied
	// as it is.
	char const letter[] = {'x', static_cast<char>(0xE8), 'y', '\0'};
	Check("encode: a high byte read as a letter", std::strcmp(CoopCampaignClass::EncodeName(letter), letter) == 0);
	char const first[] = {static_cast<char>(0x80), '\0'};
	Check("encode: 0x80 read as a letter", std::strcmp(CoopCampaignClass::EncodeName(first), first) == 0);
	// 400 dashes: a byte is begun only below 0x3FD written, so 341 of
	// them (1,023 bytes).
	std::string const dashes(400, '-');
	Check("encode: the limit", std::strlen(CoopCampaignClass::EncodeName(dashes.c_str())) == 1023);
}

// Two campaigns: 0 with two maps, 1 with three.
CoopCampaignINIClass::MapNames mapsA[2];
CoopCampaignINIClass::MapNames mapsB[3];
CoopCampaignINIClass::Entry entries[2];

void SetUpCampaigns()
{
	for (int m = 0; m < 2; ++m) {
		for (int k = 0; k < 3; ++k) {
			std::snprintf(mapsA[m][k], 0x104, "a%d%c.map", m + 1, 'x' + k);
		}
	}
	for (int m = 0; m < 3; ++m) {
		for (int k = 0; k < 3; ++k) {
			std::snprintf(mapsB[m][k], 0x104, "b%d%c.map", m + 1, 'x' + k);
		}
	}
	entries[0].MapCount = 2;
	entries[0].Maps = mapsA;
	entries[1].MapCount = 3;
	entries[1].Maps = mapsB;
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance;
	campaigns.Entries = entries;
	campaigns.Count = 2;
	campaigns.Loaded = true;
}

void TearDownCampaigns()
{
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance;
	campaigns.Entries = nullptr;
	campaigns.Count = 0;
	campaigns.Loaded = false;
	entries[0].Maps = nullptr;
	entries[1].Maps = nullptr;
}

bool MapsAre(CoopCampaignClass const & campaign, std::initializer_list<char const *> names)
{
	if (campaign.MapCount != static_cast<int>(names.size()) || campaign.Maps == nullptr) {
		return false;
	}
	int i = 0;
	for (char const * name : names) {
		if (std::strcmp(campaign.Maps[i++], name) != 0) {
			return false;
		}
	}
	return true;
}

void TestSetCampaignInfo()
{
	CoopCampaignClass campaign;
	campaign.Scores[3] = 9;
	campaign.Unknown68 = 5;
	DynamicVectorClass<int> choices;
	choices.AddItem(2);
	choices.AddItem(0);
	choices.AddItem(1);
	// Campaign 1, three choices: maps 1z, 2x, 3y; the names decoded.
	Check("info: set", campaign.SetCampaignInfo(1, choices, "Ann=2dLee", "Bob=20Smith"));
	Check("info: the maps", MapsAre(campaign, {"b1z.map", "b2x.map", "b3y.map"}) && campaign.MapIndex == 0
		&& campaign.CampaignIndex == 1 && campaign.IsSet);
	Check("info: the names", std::strcmp(campaign.Player1Name, "Bob Smith") == 0
		&& std::strcmp(campaign.Player2Name, "Ann-Lee") == 0);
	Check("info: the scores cleared", campaign.Scores[3] == 0 && campaign.Unknown68 == 0);
	Check("info: decoded in the static buffer", std::strcmp(CoopCampaignClass::DecodedName, "Ann-Lee") == 0);
	// Decoding: an invalid digit counts 0, one digit at the end is that
	// digit, '=' at the end stops; null leaves a name empty.
	Check("info: decoding edges", campaign.SetCampaignInfo(1, choices, nullptr, "a=G1b=4"));
	Check("info: =G1 is 1, =4 at the end 4", std::strcmp(campaign.Player1Name, "a\x01" "b\x04") == 0
		&& campaign.Player2Name[0] == '\0');
	campaign.SetCampaignInfo(1, choices, "x=", "y=3");
	Check("info: '=' at the end", std::strcmp(campaign.Player2Name, "x") == 0 && std::strcmp(campaign.Player1Name, "y\x03") == 0);
	// A long name is cut to 19 characters under FIX CoopDecodeNameBound
	// (the executable's strcpy runs on over the next fields).
	if constexpr (Fixes::Enabled) {
		campaign.SetCampaignInfo(1, choices, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "Bob");
		Check("info: cut at 19", std::strcmp(campaign.Player2Name, "ABCDEFGHIJKLMNOPQRS") == 0);
	}
	// A choice of 3 reads the next map's first name, 5 the last map's
	// third; past the block an empty name under FIX CoopMapChoiceBound (the
	// executable reads past the block).
	DynamicVectorClass<int> odd;
	odd.AddItem(3);
	odd.AddItem(5);
	odd.AddItem(Fixes::Enabled ? 5 : 0);
	campaign.SetCampaignInfo(1, odd, "Ann", "Bob");
	if constexpr (Fixes::Enabled) {
		Check("info: a neighbouring map's name, and past the block", MapsAre(campaign, {"b2x.map", "b3z.map", ""}));
	} else {
		Check("info: a neighbouring map's name", MapsAre(campaign, {"b2x.map", "b3z.map", "b3x.map"}));
	}
	// The count must match: campaign 0 has two maps. MapIndex and the
	// scores are cleared first.
	campaign.MapIndex = 2;
	campaign.Scores[0] = 4;
	Check("info: wrong count", !campaign.SetCampaignInfo(0, choices, "Ann", "Bob"));
	Check("info: wrong count keeps the campaign", campaign.CampaignIndex == 1 && campaign.MapIndex == -1
		&& campaign.Scores[0] == 0 && campaign.MapCount == 3 && std::strcmp(campaign.Player1Name, "Bob") == 0);
	// No such campaign: IsSet as it is, nothing else.
	campaign.MapIndex = 1;
	Check("info: no campaign 2", campaign.SetCampaignInfo(2, choices, "X", "Y") && campaign.MapIndex == 1
		&& campaign.CampaignIndex == 1);
	CoopCampaignClass fresh;
	Check("info: no campaign, not set", !fresh.SetCampaignInfo(-1, choices, "X", "Y") && fresh.MapIndex == -1);
}

void TestAddScores()
{
	CoopCampaignClass campaign;
	campaign.MapCount = 3;
	CoopScoresStruct scores;
	scores.Players[0].Kills = 1;
	scores.Players[0].Built = 2;
	scores.Players[0].Lost = 3;
	scores.Players[0].Score = 4;
	scores.Players[1].Kills = 10;
	scores.Players[1].Built = 20;
	scores.Players[1].Lost = 30;
	scores.Players[1].Score = 40;
	scores.Players[0].unknown_34[0] = 99; // between the counts: not read
	campaign.Scores[0] = 100;
	Check("add: in range", campaign.AddScores(2, 777, scores));
	Check("add: the scores", campaign.Scores[0] == 101 && campaign.Scores[1] == 10 && campaign.Scores[2] == 2
		&& campaign.Scores[3] == 20 && campaign.Scores[4] == 3 && campaign.Scores[5] == 30 && campaign.Scores[6] == 4
		&& campaign.Scores[7] == 40);
	Check("add: the map and the time", campaign.MapIndex == 2 && campaign.Unknown68 == 777);
	Check("add: past the maps", !campaign.AddScores(3, 1, scores) && campaign.MapIndex == 2 && campaign.Scores[0] == 101);
	Check("add: below 0", !campaign.AddScores(-1, 1, scores) && campaign.Unknown68 == 777);
}

void SetUName(HouseClass & house, char const * name)
{
	std::size_t i = 0;
	for (; name[i] != '\0'; ++i) {
		house.UIName[i] = static_cast<WideChar>(name[i]);
	}
	house.UIName[i] = 0;
}

bool NameIs(CoopPlayerScore const & record, char const * name)
{
	std::size_t i = 0;
	for (; name[i] != '\0'; ++i) {
		if (record.Name[i] != static_cast<WideChar>(name[i])) {
			return false;
		}
	}
	return record.Name[i] == 0;
}

void TestScores()
{
	HouseTypeClass * const normal = new HouseTypeClass("W18Normal"); // never deleted (Rules)
	HouseTypeClass * const passive = new HouseTypeClass("W18Passive");
	passive->MultiplayPassive = true;

	HouseClass passiveHuman;
	passiveHuman.Type = passive;
	passiveHuman.IsHumanPlayer = true;
	HouseClass computer;
	computer.Type = normal;
	HouseClass bob;
	bob.Type = normal;
	bob.IsHumanPlayer = true;
	SetUName(bob, "Bob Smith");
	bob.ColorSchemeIndex = 6;
	bob.KilledUnitsOfHouses[0] = 3;
	bob.KilledUnitsOfHouses[19] = 4;
	bob.KilledBuildingsOfHouses[1] = 5;
	bob.KilledBuildingsOfHouses[4] = 6;
	bob.KilledBuildingsOfHouses[5] = 1000; // past the five houses: not counted
	bob.TotalKilledUnits = 7;
	bob.TotalKilledBuildings = 2;
	bob.ActiveBuildingTypes.Increment(0);
	bob.ActiveUnitTypes.Increment(3);
	bob.ActiveUnitTypes.Increment(3);
	bob.ActiveAircraftTypes.Increment(1);
	bob.PointTotal = 500;
	HouseClass ann;
	ann.Type = normal;
	ann.IsHumanPlayer = true;
	SetUName(ann, "AnnWithAVeryLongName"); // 20: the field holds 21
	ann.Defeated = true;
	ann.PointTotal = -5;
	ann.TotalKilledUnits = 1;

	HouseClass * houses[5] = {nullptr, &passiveHuman, &computer, &bob, &ann};
	HouseClass ** const oldItems = HouseClass::ArrayItems;
	int const oldCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 5;

	// The first human house: Bob.
	CoopPlayerScore first;
	first.unknown_34[1] = 77;
	CoopCampaignClass::GetPlayerScore(&first, false);
	Check("tally: Bob's name and scheme", NameIs(first, "Bob Smith") && first.ColorScheme == 6);
	Check("tally: a winner", first.Winner == 1);
	// Kills: 3 + 4 + 5 + 6 (five houses' buildings); Lost 7 + 2; Built 9 +
	// 1 + 2 + 0 + 1; Score 500.
	Check("tally: Bob's counts", first.Kills == 18 && first.Lost == 9 && first.Built == 13 && first.Score == 500);
	Check("tally: the words between untouched", first.unknown_34[1] == 77);
	// The second: Ann, defeated, a negative score 0. Her name of 20 fills
	// the 20 units: the executable's wcscpy puts the terminator on
	// ColorScheme's low half, written over by her scheme (0) after; FIX
	// CoopScoreNameBound cuts it to 19.
	CoopPlayerScore second;
	CoopCampaignClass::GetPlayerScore(&second, true);
	Check("tally: Ann", second.Winner == 0 && second.Score == 0 && second.Lost == 1 && second.Kills == 0
		&& second.Built == 1 && second.ColorScheme == 0);
	char const * const annFull = "AnnWithAVeryLongName";
	bool annName = true;
	for (int i = 0; i < 20; ++i) {
		annName = annName && second.Name[i] == static_cast<WideChar>(annFull[i]);
	}
	if constexpr (Fixes::Enabled) {
		Check("tally: Ann's name cut to 19", NameIs(second, "AnnWithAVeryLongNam"));
	} else {
		Check("tally: Ann's name, all 20 units", annName);
	}
	// No third: nothing written.
	houses[3] = nullptr;
	CoopPlayerScore none;
	none.Kills = 42;
	CoopCampaignClass::GetPlayerScore(&none, true);
	Check("tally: no second human house", none.Kills == 42 && none.Name[0] == 0);
	houses[3] = &bob;

	// NextMap: Bob's name is player 1's.
	CoopCampaignClass campaign;
	Check("next: not set", !campaign.NextMap());
	campaign.IsSet = true;
	campaign.MapIndex = 1;
	SetNames(campaign, "Bob Smith", "Ann");
	campaign.Scores[0] = 1000;
	campaign.Unknown68 = 50;
	CDTimerClass & timer = ScenarioClass::Instance->ElapsedTimer;
	CDTimerClass const oldTimer = timer;
	timer.StartTime = -1;
	timer.TimeLeft = 3600;
	Check("next: true", campaign.NextMap());
	Check("next: Bob is player 1", campaign.Scores[0] == 1018 && campaign.Scores[1] == 0 && campaign.Scores[2] == 13
		&& campaign.Scores[3] == 1 && campaign.Scores[4] == 9 && campaign.Scores[5] == 1 && campaign.Scores[6] == 500
		&& campaign.Scores[7] == 0);
	Check("next: the time and the map", campaign.Unknown68 == 3650 && campaign.MapIndex == 2);
	// Player 1 is Ann: the other way round.
	CoopCampaignClass other;
	other.IsSet = true;
	SetNames(other, "Ann", "Bob Smith");
	other.NextMap();
	Check("next: Ann is player 1", other.Scores[0] == 0 && other.Scores[1] == 18 && other.Scores[6] == 0
		&& other.Scores[7] == 500 && other.Scores[4] == 1 && other.Scores[5] == 9 && other.MapIndex == 0);

	// GetScores: the list emptied, player 1's record first, the campaign's
	// counts and the map number in it.
	DynamicVectorClass<CoopPlayerScore *> list;
	list.AddItem(new CoopPlayerScore);
	int time = 0;
	other.MapIndex = 2;
	Check("scores: not set", !CoopCampaignClass{}.GetScores(&list, &time) && list.Count == 1);
	Check("scores: true", other.GetScores(&list, &time));
	bool annFirst = list.Count == 2;
	for (int i = 0; annFirst && i < (Fixes::Enabled ? 19 : 20); ++i) {
		annFirst = list.Items[0]->Name[i] == static_cast<WideChar>(annFull[i]);
	}
	Check("scores: two records, Ann's first", annFirst && NameIs(*list.Items[1], "Bob Smith"));
	Check("scores: the campaign's counts", list.Items[0]->Kills == 0 && list.Items[1]->Kills == 18
		&& list.Items[1]->Score == 500 && list.Items[0]->Lost == 1 && list.Items[1]->Built == 13);
	Check("scores: the map number for the winner flag", list.Items[0]->Winner == 2 && list.Items[1]->Winner == 2);
	Check("scores: the time", time == other.Unknown68 && time == 3600);
	for (int i = 0; i < list.Count; ++i) {
		delete list.Items[i];
	}
	list.Clear();

	timer = oldTimer;
	HouseClass::ArrayItems = oldItems;
	HouseClass::ArrayCount = oldCount;
}

int ReadInt(CCINIClass & ini, char const * section, char const * key)
{
	return ini.ReadInteger(section, key, -12345);
}

std::string ReadText(CCINIClass & ini, char const * section, char const * key)
{
	char buffer[0x104] = {};
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void TestSaveAndLoad()
{
	HouseTypeClass * const red = new HouseTypeClass("W18Red"); // never deleted (Rules)
	HouseTypeClass * const blue = new HouseTypeClass("W18Blue");
	int const redIndex = HouseTypeClass::FindIndexOfName("W18Red");
	int const blueIndex = HouseTypeClass::FindIndexOfName("W18Blue");
	Check("countries made", red != nullptr && blue != nullptr && redIndex >= 0 && blueIndex >= 0);

	// Load: the section of "Bob Smith" and "Ann".
	WriteText("[Bob=20SmithAnn]\nCurrentMap=1\nCampaignType=1\nHouse1=W18Red\nColor1=3\nHouse2=W18Blue\n"
		"Score=5\nKills1=11\nKills2=12\nBuilt1=13\nBuilt2=14\nLost1=15\nLost2=16\nScore1=17\nScore2=18\nTime=900\n"
		"Map1=one.map\nMap3=three.map\n[Other]\nCurrentMap=0\n");
	CoopCampaignClass campaign;
	Check("load: no names", !campaign.LoadProgress() && !campaign.IsSet);
	SetNames(campaign, "Bob Smith", "Ann");
	Check("load: true", campaign.LoadProgress() && campaign.IsSet);
	Check("load: the words", campaign.MapIndex == 1 && campaign.CampaignIndex == 1 && campaign.Player1House == redIndex
		&& campaign.Player1Color == 3 && campaign.Player2House == blueIndex && campaign.Player2Color == -2);
	Check("load: the scores and time", campaign.Scores[0] == 11 && campaign.Scores[3] == 14 && campaign.Scores[7] == 18
		&& campaign.Unknown68 == 900);
	Check("load: the maps, undefined for the missing one", MapsAre(campaign, {"one.map", "undefined", "three.map"}));

	// The questions about the save.
	Check("saved: the section is there", campaign.HasSavedProgress());
	char name[0x104] = {};
	Check("saved: the next map (Map2) missing: over", campaign.IsSavedCampaignOver(name) && std::strcmp(name, "undefined") == 0);
	CoopCampaignClass stranger;
	SetNames(stranger, "Zed", "Ann");
	Check("saved: no section for others", !stranger.HasSavedProgress());
	Check("saved: no section, CurrentMap 0, Map1 missing: over", stranger.IsSavedCampaignOver(name));
	CoopCampaignClass nobody;
	Check("saved: no names", !nobody.HasSavedProgress() && !nobody.IsSavedCampaignOver(name));

	// Save: the lobby's first player red (colour 2), the second slot an AI
	// (country 0), the third the other human (blue, colour 5).
	NodeNameType one{};
	one.Country = redIndex;
	one.Color = 2;
	NodeNameType ai{};
	ai.Country = 0;
	ai.Color = 1;
	NodeNameType two{};
	two.Country = blueIndex;
	two.Color = 5;
	DynamicVectorClass<NodeNameType *> & players = NodeNameType::Array;
	players.Clear();
	players.AddItem(&one);
	players.AddItem(&ai);
	players.AddItem(&two);
	AISlotsStruct & slots = SessionClass::Instance.Config.AISlots;
	AISlotsStruct const oldSlots = slots;
	slots.Countries[1] = 4;
	slots.Countries[2] = -1;
	campaign.MapIndex = 2;
	campaign.Scores[1] = 99;
	campaign.Unknown68 = 1234;
	std::strcpy(campaign.Maps[1], "two.map");
	Check("save: true", campaign.SaveProgress());
	{
		CCFileClass file(SaveFile);
		CCINIClass ini;
		Check("save: the file reads", ini.ReadCCFile(&file, false, false) != 0);
		char const * const section = "Bob=20SmithAnn";
		Check("save: the map and campaign", ReadInt(ini, section, "CurrentMap") == 2 && ReadInt(ini, section, "CampaignType") == 1);
		Check("save: the maps", ReadText(ini, section, "Map1") == "one.map" && ReadText(ini, section, "Map2") == "two.map"
			&& ReadText(ini, section, "Map3") == "three.map");
		Check("save: the players", ReadText(ini, section, "House1") == "W18Red" && ReadInt(ini, section, "Color1") == 2
			&& ReadText(ini, section, "House2") == "W18Blue" && ReadInt(ini, section, "Color2") == 5);
		Check("save: the scores and time", ReadInt(ini, section, "Kills1") == 11 && ReadInt(ini, section, "Kills2") == 99
			&& ReadInt(ini, section, "Score2") == 18 && ReadInt(ini, section, "Time") == 1234);
		Check("save: the old keys gone (the section emptied)", ReadInt(ini, section, "Score") == -12345);
		Check("save: another section kept", ReadInt(ini, "Other", "CurrentMap") == 0);
	}
	Check("saved again: Map3 next, not over", !campaign.IsSavedCampaignOver(name) && std::strcmp(name, "three.map") == 0);

	// Every map played: true, nothing written.
	campaign.MapIndex = 3;
	campaign.Scores[1] = 1;
	Check("save: done", campaign.SaveProgress());
	{
		CCFileClass file(SaveFile);
		CCINIClass ini;
		ini.ReadCCFile(&file, false, false);
		Check("save: done writes nothing", ReadInt(ini, "Bob=20SmithAnn", "Kills2") == 99);
	}
	// Not set, or no such campaign: false.
	campaign.IsSet = false;
	Check("save: not set", !campaign.SaveProgress());
	campaign.IsSet = true;
	campaign.CampaignIndex = 7;
	Check("save: no campaign", !campaign.SaveProgress());

	// Load with a campaign that is not there: MapCount 0, the list kept.
	WriteText("[Bob=20SmithAnn]\nCampaignType=5\n");
	char ** const kept = campaign.Maps;
	campaign.MapCount = 3;
	campaign.IsSet = false;
	Check("load: no such campaign", !campaign.LoadProgress() && campaign.MapCount == 0 && campaign.Maps == kept
		&& !campaign.IsSet && campaign.CampaignIndex == 5);
	campaign.MapCount = 3; // the list is the campaign's to free

	// No file: false everywhere.
	std::remove(SaveFile);
	Check("no file: load", !campaign.LoadProgress());
	Check("no file: saved", !campaign.HasSavedProgress() && !campaign.IsSavedCampaignOver(name));

	players.Clear();
	slots = oldSlots;
}

} // namespace

int main()
{
	World world;
	SetUpCampaigns();
	TestEncode();
	TestSetCampaignInfo();
	TestAddScores();
	TestScores();
	TestSaveAndLoad();
	TearDownCampaigns();
	std::remove(SaveFile);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_coopsave: all passed\n");
	return 0;
}
