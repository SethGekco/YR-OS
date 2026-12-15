// The [Basic] part of a map (wave 20b, upper range), on the wave 10a
// world: ScenarioClass::Read_Basic (0x689E90) in a campaign.
//
// [Header]: StartX 2, Width 50, NumberStartingPoints 2, Waypoint1 "3,4"
// (Waypoint2 absent: its point kept). [Basic]: NextScenario named,
// AltNextScenario absent (kept), MultiplayerOnly, NewINIFormat 4,
// CarryOverMoney 1.5 capped to 1.0, CarryOverCap 500, Percent 30,
// StartingDropships 2, TruckCrate; five allowable units already listed
// and no maximums: three -1 maximums added (the loop compares its count
// with the difference recomputed after each: 0 < 5, 1 < 4, 2 < 3, then
// 3 < 2 fails), and one dropship count of 0 per maximum appended to the
// one already there. [Ranking]: OverParMessage given, UnderParTitle its
// default "GUI:NoUnderParTitle", ParTimeMedium kept. [Lighting], every
// step chopped: Ambient 0.5 (50, into the original, current and target
// levels), Red 1.2 (1.2 * 100 chops to 119.99999999999998, plus 0.01,
// truncated: 120), Ground 0.008 in thousandths (8), IonAmbient absent
// (75 -> 0.75 -> 75), Level absent (32 -> 32 * 0.001f = 0.0320000015...
// -> 32.0000015 + 0.01 -> 32), NukeAmbientChangeRate 2.9 (truncated
// alone: 2), DominatorAmbientChangeRate 0.25 (read as thousandths:
// 250). Player names the second house: it becomes the player, its
// country's ArrayIndex the HumanPlayerHouseTypeIndex, human, in control,
// dropship 0. Game::CallBack runs seven times: four calls of its own
// (after the variable names, after the lighting, after the player, at the
// end) and one in each of the three SetProgress calls (55, 58, 60). The
// answer is true.
// A Player naming nobody picks the first house.
// Expected values by hand from the disassembly.
// VERIFIES 0x689E90
#include "w10a_world.h"
#include "w19l_callbackprobe.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

int callbacks = 0;

void TestReadBasic(World & world)
{
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = false;
	int const savedFormat = ScenarioClass::NewINIFormat;

	HouseTypeClass country[2];
	HouseClass house[2];
	HouseClass * items[2] = {&house[0], &house[1]};
	for (int i = 0; i < 2; ++i) {
		country[i].ArrayIndex = 5 + i;
		house[i].Type = &country[i];
		house[i].CurrentDropshipIndex = 7;
	}
	std::strcpy(house[0].PlainName, "W20UGOOD");
	std::strcpy(house[1].PlainName, "W20UBAD");
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = 2;

	alignas(16) static unsigned char stand[5][16];
	scenario.AllowableUnits.Clear();
	for (auto & one : stand) {
		scenario.AllowableUnits.AddItem(reinterpret_cast<TechnoTypeClass *>(one));
	}
	scenario.AllowableUnitMaximums.Clear();
	scenario.DropshipUnitCounts.Clear();
	scenario.DropshipUnitCounts.AddItem(9);
	scenario.StartingPoints[1] = Point2D{7, 8};
	std::strcpy(scenario.AltNextScenario, "ALT01");
	scenario.ParTimeMedium = 1234;
	scenario.IonAmbient = 75;
	scenario.NormalLighting.Level = 32;
	scenario.TruckCrate = false;

	CCINIClass ini;
	ini.WriteString("Header", "StartX", "2");
	ini.WriteString("Header", "Width", "50");
	ini.WriteString("Header", "NumberStartingPoints", "2");
	ini.WriteString("Header", "Waypoint1", "3,4");
	ini.WriteString("Basic", "NextScenario", "ALL02");
	ini.WriteString("Basic", "MultiplayerOnly", "yes");
	ini.WriteString("Basic", "NewINIFormat", "4");
	ini.WriteString("Basic", "CarryOverMoney", "1.5");
	ini.WriteString("Basic", "CarryOverCap", "500");
	ini.WriteString("Basic", "Percent", "30");
	ini.WriteString("Basic", "StartingDropships", "2");
	ini.WriteString("Basic", "TruckCrate", "yes");
	ini.WriteString("Basic", "Player", "W20UBAD");
	ini.WriteString("Ranking", "OverParMessage", "W20U:Over");
	ini.WriteString("Lighting", "Ambient", "0.5");
	ini.WriteString("Lighting", "Red", "1.2");
	ini.WriteString("Lighting", "Ground", "0.008");
	ini.WriteString("Lighting", "NukeAmbientChangeRate", "2.9");
	ini.WriteString("Lighting", "DominatorAmbientChangeRate", "0.25");

	callbacks = 0;
	bool const answer = scenario.Read_Basic(ini);

	Check("answer true", answer);
	Check("header: StartX, Width, two points", scenario.StartX == 2 && scenario.Width == 50
		&& scenario.NumberStartingPoints == 2);
	Check("header: Waypoint1 read, Waypoint2 kept", scenario.StartingPoints[0].X == 3 && scenario.StartingPoints[0].Y == 4
		&& scenario.StartingPoints[1].X == 7 && scenario.StartingPoints[1].Y == 8);
	Check("basic: the next maps", std::strcmp(scenario.NextScenario, "ALL02") == 0
		&& std::strcmp(scenario.AltNextScenario, "ALT01") == 0);
	Check("basic: flags", scenario.MultiplayerOnly && scenario.TruckCrate);
	CheckIs("basic: NewINIFormat", ScenarioClass::NewINIFormat, 4);
	Check("basic: CarryOverMoney capped", scenario.CarryOverMoney == 1.0);
	Check("basic: numbers", scenario.CarryOverCap == 500 && scenario.Percent == 30 && scenario.StartingDropships == 2);
	CheckIs("lists: units kept", scenario.AllowableUnits.Count, 5);
	CheckIs("lists: three maximums added", scenario.AllowableUnitMaximums.Count, 3);
	Check("lists: each -1", scenario.AllowableUnitMaximums.Count == 3 && scenario.AllowableUnitMaximums.Items[0] == -1
		&& scenario.AllowableUnitMaximums.Items[2] == -1);
	CheckIs("lists: three dropship counts appended", scenario.DropshipUnitCounts.Count, 4);
	Check("lists: the old count first, zeros after", scenario.DropshipUnitCounts.Count == 4
		&& scenario.DropshipUnitCounts.Items[0] == 9 && scenario.DropshipUnitCounts.Items[3] == 0);
	Check("ranking: texts", std::strcmp(scenario.UnderParTitle, "GUI:NoUnderParTitle") == 0
		&& std::strcmp(scenario.OverParMessage, "W20U:Over") == 0);
	CheckIs("ranking: medium kept", scenario.ParTimeMedium, 1234);
	Check("lighting: ambient everywhere", scenario.AmbientOriginal == 50 && scenario.AmbientCurrent == 50
		&& scenario.AmbientTarget == 50);
	CheckIs("lighting: red", scenario.NormalLighting.Tint.Red, 120);
	CheckIs("lighting: ground", scenario.NormalLighting.Ground, 8);
	CheckIs("lighting: ion ambient kept", scenario.IonAmbient, 75);
	CheckIs("lighting: level kept", scenario.NormalLighting.Level, 32);
	CheckIs("lighting: nuke rate", scenario.NukeAmbientChangeRate, 2);
	CheckIs("lighting: dominator rate in thousandths", scenario.DominatorAmbientChangeRate, 250);
	Check("player: the second house", HouseClass::CurrentPlayer == &house[1]);
	CheckIs("player: its country's index", scenario.HumanPlayerHouseTypeIndex, 6);
	Check("player: human, in control, dropship 0", house[1].IsHumanPlayer && house[1].IsInPlayerControl
		&& house[1].CurrentDropshipIndex == 0);
	Check("player: the other house untouched", !house[0].IsHumanPlayer && house[0].CurrentDropshipIndex == 7);
	CheckIs("seven callbacks", callbacks, 7);

	// Nobody named: the first house.
	CCINIClass other;
	other.WriteString("Basic", "Player", "W20UNOBODY");
	scenario.Read_Basic(other);
	Check("unknown player: the first house", HouseClass::CurrentPlayer == &house[0] && house[0].IsHumanPlayer);

	// LIBRARY Delta4 (Phobos 0.4): a campaign map's start points unread.
	CCINIClass points;
	points.WriteString("Header", "NumberStartingPoints", "1");
	points.WriteString("Header", "Waypoint1", "9,9");
	scenario.StartingPoints[0] = Point2D{1, 1};
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	scenario.Read_Basic(points);
	Check("delta4: a campaign map's points unread", scenario.NumberStartingPoints == 1 && scenario.StartingPoints[0].X == 1
		&& scenario.StartingPoints[0].Y == 1);
	Library::Clear();
	scenario.StartingPoints[0] = Point2D{1, 1};
	scenario.Read_Basic(points);
	Check("no series: a campaign map's read", scenario.StartingPoints[0].X == 9 && scenario.StartingPoints[0].Y == 9);

	scenario.AllowableUnits.Clear();
	scenario.AllowableUnitMaximums.Clear();
	scenario.DropshipUnitCounts.Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
	ScenarioClass::NewINIFormat = savedFormat;
	Unsorted::ArmageddonMode = savedArmageddon;
}

} // namespace

int main()
{
	static World theWorld;
	CallBackProbe::Probe callback{[]() { ++callbacks; }};
	TestReadBasic(theWorld);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
