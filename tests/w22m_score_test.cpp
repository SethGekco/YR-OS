// Wave 22b (middle range): the multiplayer score screen's helpers
// (MPScore.cpp): the time text (0x5C97B0), the score table filled from the
// houses (0x5C98A0) and the zeroed globals next to them (0x5C9700).
//
// Expected values by hand from the disassembly. The time text is the
// string table's TXT_TIME_FORMAT_HOURS given hours, minutes and seconds,
// the hours capped at 99. A line of the table is a house that is there,
// not MultiplayPassive and not the observer; only the first element of
// Lost, Kills, Built and Score is written. A house still standing has its
// score raised by RandomRanged(score / 2, score) + score / 2 on the
// scenario's generator; with the generator disabled that is its minimum.
// VERIFIES 0x5C9700
// VERIFIES 0x5C97B0
// VERIFIES 0x5C98A0
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpscore.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstddef>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool WideEquals(WideChar const * a, WideChar const * b)
{
	for (;; ++a, ++b) {
		if (*a != *b) {
			return false;
		}
		if (*a == 0) {
			return true;
		}
	}
}

WideChar * WideCopy(WideChar const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	WideChar * copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

void SetName(HouseClass & house, WideChar const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		house.UIName[i] = name[i];
	}
	house.UIName[i] = 0;
}

void TestGlobals()
{
	bool zero = MPScore::unknown_ABF9F4 == 0 && MPScore::unknown_ABF9F8 == 0;
	for (int value : MPScore::unknown_ABF958) {
		zero = zero && value == 0;
	}
	Check("globals: zero before any game", zero);
}

void TestTime()
{
	MPScore::Format_Time(nullptr, 3725); // nothing to write to
	CSFLabel * const labels = new CSFLabel[1];
	std::memset(labels, 0, sizeof(CSFLabel));
	std::strcpy(labels[0].Name, "TXT_TIME_FORMAT_HOURS");
	labels[0].NumValues = 1;
	labels[0].FirstValueIndex = 0;
	WideChar ** const values = new WideChar *[1];
	values[0] = WideCopy(u"%d:%02d:%02d");
	char ** const extras = new char *[1];
	extras[0] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::MaxLabelLen = 21;
	StringTable::IsLoaded = true;
	WideChar buffer[128] = {};
	MPScore::Format_Time(buffer, 3725);
	Check("time: 3725 s is 1:02:05", WideEquals(buffer, u"1:02:05"));
	MPScore::Format_Time(buffer, 59);
	Check("time: 59 s is 0:00:59", WideEquals(buffer, u"0:00:59"));
	MPScore::Format_Time(buffer, 359999);
	Check("time: 99 hours stand", WideEquals(buffer, u"99:59:59"));
	MPScore::Format_Time(buffer, 360000);
	Check("time: 100 hours capped at 99:59:59", WideEquals(buffer, u"99:59:59"));
	MPScore::Format_Time(buffer, 1000000);
	Check("time: far past capped at 99:59:59", WideEquals(buffer, u"99:59:59"));
	StringTable::Unload();
}

// Seven houses lent to HouseClass's array: 0 standing, 1 defeated, 2 a
// passive country, 3 the observer, 4 an empty slot, 5 standing with a
// negative score, 6 standing.
struct Seven
{
	Seven()
	{
		for (int i = 0; i < 7; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			House[i].ColorSchemeIndex = 10 + i;
			Items[i] = &House[i];
		}
		Items[4] = nullptr;
		Country[2].MultiplayPassive = true;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		SavedObserver = HouseClass::Observer;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 7;
		HouseClass::Observer = &House[3];
	}
	~Seven()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		HouseClass::Observer = SavedObserver;
	}
	HouseTypeClass Country[7];
	HouseClass House[7];
	HouseClass * Items[7];
	HouseClass ** SavedItems;
	int SavedCount;
	HouseClass * SavedObserver;
};

void TestTable()
{
	world.Reset();
	SessionClass & session = SessionClass::Instance;
	for (CampaignScoreType & line : session.Scores) {
		line.Lost[0] = line.Kills[0] = line.Built[0] = line.Score[0] = 999;
		line.Lost[1] = line.Kills[1] = line.Built[1] = line.Score[1] = 555;
		line.Survived = 7;
	}
	session.ScoreCount = 3;
	session.ScoreSurvivor = -1;
	Seven seven;
	HouseClass * const house = seven.House;
	SetName(house[0], u"Alpha");
	SetName(house[1], u"Bravo");
	SetName(house[2], u"Passive");
	SetName(house[3], u"Observer");
	SetName(house[5], u"Echo");
	SetName(house[6], u"ABCDEFGHIJKLMNOPQRST"); // 20 characters
	house[0].KilledUnitsOfHouses[0] = 3;
	house[0].KilledUnitsOfHouses[19] = 4;
	house[0].KilledBuildingsOfHouses[5] = 2;
	house[0].TotalKilledBuildings = 5;
	house[0].TotalKilledUnits = 6;
	house[0].FactoryProducedBuildingTypes.Increment(0);
	house[0].FactoryProducedBuildingTypes.Increment(0);
	house[0].FactoryProducedUnitTypes.Increment(3);
	house[0].FactoryProducedInfantryTypes.Increment(1);
	house[0].FactoryProducedInfantryTypes.Increment(1);
	house[0].FactoryProducedInfantryTypes.Increment(2);
	house[0].FactoryProducedAircraftTypes.Increment(0);
	house[0].PointTotal = 101;
	house[1].Defeated = true;
	house[1].PointTotal = 77;
	house[1].KilledBuildingsOfHouses[19] = 1;
	house[1].TotalKilledUnits = 12;
	house[5].PointTotal = -40;
	house[6].PointTotal = 10;
	ScenarioClass::Instance->Random.Disabled = true; // RandomRanged answers its minimum
	MPScore::Fill_Score_Table();
	ScenarioClass::Instance->Random.Disabled = false;
	Check("table: four lines (passive, observer, empty left out)", session.ScoreCount == 4);
	Check("table: the survivor is the last standing line", session.ScoreSurvivor == 3);
	CampaignScoreType const & alpha = session.Scores[0];
	Check("alpha: name", WideEquals(alpha.Name, u"Alpha"));
	Check("alpha: color", alpha.Color == 10);
	Check("alpha: survived", alpha.Survived == 1);
	Check("alpha: kills of units and buildings", alpha.Kills[0] == 9);
	Check("alpha: lost", alpha.Lost[0] == 11);
	Check("alpha: built (four counters)", alpha.Built[0] == 7);
	Check("alpha: 101 + 50 + 50 (generator at its minimum)", alpha.Score[0] == 201);
	Check("alpha: only the first elements written", alpha.Lost[1] == 555 && alpha.Kills[1] == 555 && alpha.Built[1] == 555 && alpha.Score[1] == 555);
	CampaignScoreType const & bravo = session.Scores[1];
	Check("bravo: name", WideEquals(bravo.Name, u"Bravo"));
	Check("bravo: color", bravo.Color == 11);
	Check("bravo: defeated", bravo.Survived == 0);
	Check("bravo: kills", bravo.Kills[0] == 1);
	Check("bravo: lost", bravo.Lost[0] == 12);
	Check("bravo: built nothing", bravo.Built[0] == 0);
	Check("bravo: score not raised", bravo.Score[0] == 77);
	CampaignScoreType const & echo = session.Scores[2];
	Check("echo: color of house 5", echo.Color == 15);
	Check("echo: negative score not added", echo.Score[0] == 0);
	Check("echo: survived", echo.Survived == 1);
	CampaignScoreType const & last = session.Scores[3];
	bool name = true;
	for (int i = 0; i < 20; ++i) {
		name = name && last.Name[i] == u"ABCDEFGHIJKLMNOPQRST"[i];
	}
	Check("20 characters: name whole", name);
	Check("20 characters: color written after it", last.Color == 16);
	Check("last: 10 + 5 + 5", last.Score[0] == 20);
	Check("line past the table untouched", session.Scores[4].Score[0] == 999 && session.Scores[4].Survived == 7);

	// With the generator running the raise is in [score / 2, score].
	bool inRange = true;
	for (int round = 0; round < 50; ++round) {
		MPScore::Fill_Score_Table();
		int const score = session.Scores[0].Score[0];
		inRange = inRange && score >= 101 + 50 + 50 && score <= 101 + 50 + 101;
	}
	Check("alpha: raised score in [201, 252]", inRange);
	Check("defeated: never raised", session.Scores[1].Score[0] == 77);
}

// Ten standing houses: the executable writes on past the eight-line
// table; with the fix it stops at eight lines (run only then).
void TestFull()
{
	world.Reset();
	SessionClass & session = SessionClass::Instance;
	HouseTypeClass * const countries = new HouseTypeClass[10];
	HouseClass * const houses = new HouseClass[10];
	HouseClass * items[10];
	for (int i = 0; i < 10; ++i) {
		houses[i].Type = &countries[i];
		houses[i].ArrayIndex = i;
		houses[i].ColorSchemeIndex = i;
		items[i] = &houses[i];
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = 10;
	HouseClass::Observer = nullptr;
	MPScore::Fill_Score_Table();
	Check("full: eight lines (fix)", session.ScoreCount == 8);
	Check("full: the eighth house is the survivor (fix)", session.ScoreSurvivor == 7);
	Check("full: the eighth line is house 7 (fix)", session.Scores[7].Color == 7);
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::Observer = savedObserver;
	delete[] houses;
	delete[] countries;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestGlobals();
	TestTime();
	TestTable();
	if constexpr (Fixes::Enabled) {
		TestFull();
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
