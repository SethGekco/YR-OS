// Wave 23a: ScenarioClass::Write_Basic, the map writer's [Basic], [Header],
// [VariableNames], [Ranking] and [Lighting], on the W10a world (cells 0 ..
// 15 square, the cell walk stopping at the first missing one). Expected
// values by hand from the disassembly; the [Header] extent from a small
// Python model of the cell walk and the pixel arithmetic (column 256 +
// floor((x - y) / 2), row floor((x + y + 1) / 2) for a cell's centre): all
// 84 cells the walk visits are usable with the world's visible rectangle
// (StartX 254, StartY 3, Width 3, Height 11); with VisibleRect {-10, 3,
// 30, 5} the 42 with 10 < x + y <= 22 (StartX 254, StartY 6, Width 3,
// Height 5).
// VERIFIES 0x68AD70
#include "w10a_world.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

using W10a::Check;

std::string Get(CCINIClass & ini, char const * section, char const * key)
{
	char buffer[256] = {};
	ini.ReadString(section, key, "<absent>", buffer, sizeof(buffer));
	return buffer;
}

bool Is(CCINIClass & ini, char const * section, char const * key, char const * expected)
{
	std::string const got = Get(ini, section, key);
	if (got != expected) {
		std::printf("  [%s] %s = '%s', expected '%s'\n", section, key, got.c_str(), expected);
		return false;
	}
	return true;
}

ScenarioClass & Scenario()
{
	ScenarioClass & self = *new ScenarioClass;
	std::strcpy(self.BriefingCSF, "BRF:Self");
	std::strcpy(self.NextScenario, "ALL02");
	self.Name[0] = 'A';
	self.Name[1] = 0;
	self.NumCoopHumanStartSpots = 3;
	self.CarryOverCap = -250; // toward zero: -2
	self.EndOfGame = true;
	self.OneTimeOnly = true;
	self.TrainCrate = true;
	self.Percent = 40;
	self.AllowableUnitMaximums.AddItem(3);
	self.AllowableUnitMaximums.AddItem(-1);
	self.IntroMovie = 1;
	self.BriefMovie = 5;
	self.CarryOverMoney = 0.5;
	self.FillSilos = true;
	self.StartingDropships = 2;
	self.HomeCell = 98;
	self.AltHomeCell = 99;
	self.MultiplayerOnly = true;
	self.VeinGrowthEnabled = true;
	self.InitTime = 7;
	std::strcpy(self.LocalVariables[0].Name, "Alpha");
	self.LocalVariables[0].Value = true;
	std::strcpy(self.LocalVariables[5].Name, "Beta");
	self.ParTimeEasy = (3 * 3600 + 25 * 60 + 7) * 60; // 3:25:07 in sixtieths of a second
	std::strcpy(self.UnderParTitle, "Quick");
	self.AmbientOriginal = 85;
	self.NormalLighting.Tint.Red = 110;
	self.NormalLighting.Ground = 25;
	self.IonLighting.Level = 32;
	self.DominatorAmbientChangeRate = 9;
	self.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	return self;
}

} // namespace

int main()
{
	static W10a::World world;
	MapClass & map = MapClass::Instance;
	ScenarioClass & global = *ScenarioClass::Instance;
	std::strcpy(global.BriefingCSF, "BRF:Global");
	global.UIName[0] = '\0';
	// Waypoints 0 and 2 set, 1 not (the unset cell is 0, 0): two counted,
	// waypoints 0 and 1 written. Waypoint 8 is past the eight.
	global.Waypoints[0] = CellStruct{5, 3};
	global.Waypoints[2] = CellStruct{7, 9};
	global.Waypoints[8] = CellStruct{3, 3};

	HouseClass & player = *new HouseClass;
	std::strcpy(player.PlainName, "Hero");
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	char const * movies[2] = {"A0", "B1"};
	W10a::LentArray<char const *> lentMovies(MovieInfo::Array, movies, 2);
	UnitTypeClass & tank = *new UnitTypeClass;
	std::strcpy(tank.ID, "HTNK");

	ScenarioClass & self = Scenario();
	self.AllowableUnits.AddItem(&tank);

	{
		CCINIClass ini;
		ini.WriteString("Basic", "Stale", "1");
		ini.WriteString("Basic", "CivEvac", "yes");
		ini.WriteString("Header", "Stale", "1");
		ini.WriteString("VariableNames", "9", "Old,1");
		ini.WriteString("Lighting", "Stale", "1");
		Check("Write_Basic: true", self.Write_Basic(ini, false));

		Check("emptied: [Basic], [VariableNames], [Lighting]",
			!ini.Exists("Basic", "Stale") && !ini.Exists("Basic", "CivEvac") && !ini.Exists("VariableNames", "9")
				&& !ini.Exists("Lighting", "Stale"));
		Check("quirk: [Header] is not emptied", Is(ini, "Header", "Stale", "1"));
		Check("quirk: the briefing label is the global scenario's", Is(ini, "Basic", "Briefing", "BRF:Global"));
		Check("an empty UI name is not written", !ini.Exists("Basic", "UIName"));

		Check("header: the usable extent",
			Is(ini, "Header", "StartX", "254") && Is(ini, "Header", "StartY", "3") && Is(ini, "Header", "Width", "3")
				&& Is(ini, "Header", "Height", "11"));
		Check("header: two starts, the co-op spots",
			Is(ini, "Header", "NumberStartingPoints", "2") && Is(ini, "Header", "NumCoopHumanStartSpots", "3"));
		Check("quirk: the first two waypoints written (the unset one too), the rest 0, 0",
			Is(ini, "Header", "Waypoint1", "257,4") && Is(ini, "Header", "Waypoint2", "256,0")
				&& Is(ini, "Header", "Waypoint3", "0,0") && Is(ini, "Header", "Waypoint8", "0,0"));

		Check("special flags written", Is(ini, "SpecialFlags", "FogOfWar", "yes") && Is(ini, "SpecialFlags", "Inert", "no"));
		Check("basic: names and format",
			Is(ini, "Basic", "NextScenario", "ALL02") && !ini.Exists("Basic", "AltNextScenario")
				&& Is(ini, "Basic", "Name", "41,") && Is(ini, "Basic", "NewINIFormat", "4"));
		Check("basic: CarryOverCap in hundreds, toward zero", Is(ini, "Basic", "CarryOverCap", "-2"));
		Check("basic: the flags",
			Is(ini, "Basic", "EndOfGame", "yes") && Is(ini, "Basic", "SkipScore", "no")
				&& Is(ini, "Basic", "OneTimeOnly", "yes") && Is(ini, "Basic", "Official", "yes")
				&& Is(ini, "Basic", "TrainCrate", "yes") && Is(ini, "Basic", "TruckCrate", "no"));
		Check("basic: percent, units, maximums, theme",
			Is(ini, "Basic", "Percent", "40") && Is(ini, "Basic", "AllowableUnits", "HTNK")
				&& Is(ini, "Basic", "AllowableUnitMaximums", "3,-1") && Is(ini, "Basic", "Theme", "No theme"));
		Check("campaign: the player and the movies",
			Is(ini, "Basic", "Player", "Hero") && Is(ini, "Basic", "Intro", "B1") && Is(ini, "Basic", "Brief", "<none>")
				&& Is(ini, "Basic", "Win", "A0"));
		Check("campaign: money, silos, dropships, home cells",
			Is(ini, "Basic", "CarryOverMoney", "0.500000") && Is(ini, "Basic", "FillSilos", "yes")
				&& Is(ini, "Basic", "TimerInherit", "no") && Is(ini, "Basic", "StartingDropships", "2")
				&& Is(ini, "Basic", "HomeCell", "98") && Is(ini, "Basic", "AltHomeCell", "99"));
		Check("quirk: MultiplayerOnly as an integer", Is(ini, "Basic", "MultiplayerOnly", "1"));
		Check("basic: growth, radar, time",
			Is(ini, "Basic", "VeinGrowthEnabled", "yes") && Is(ini, "Basic", "IceGrowthEnabled", "no")
				&& Is(ini, "Basic", "FreeRadar", "no") && Is(ini, "Basic", "InitTime", "7"));
		Check("variables: the named ones",
			Is(ini, "VariableNames", "0", "Alpha,1") && Is(ini, "VariableNames", "5", "Beta,0")
				&& !ini.Exists("VariableNames", "1"));
		Check("ranking: a par time", Is(ini, "Ranking", "ParTimeEasy", "03:25:07"));
		Check("ranking: titles", Is(ini, "Ranking", "UnderParTitle", "Quick") && !ini.Exists("Ranking", "OverParTitle"));
		Check("lighting: hundredths and thousandths",
			Is(ini, "Lighting", "Ambient", "0.850000") && Is(ini, "Lighting", "Red", "1.100000")
				&& Is(ini, "Lighting", "Green", "0.000000") && Is(ini, "Lighting", "Ground", "0.025000")
				&& Is(ini, "Lighting", "IonLevel", "0.032000")
				&& Is(ini, "Lighting", "DominatorAmbientChangeRate", "0.009000"));
	}
	{
		// Multiplayer: no campaign keys; a narrower visible rectangle.
		RectangleStruct const visible = map.VisibleRect;
		map.VisibleRect = RectangleStruct{-10, 3, 30, 5};
		CCINIClass ini;
		self.Write_Basic(ini, true);
		Check("multiplayer: no campaign keys",
			!ini.Exists("Basic", "Player") && !ini.Exists("Basic", "Intro") && !ini.Exists("Basic", "CarryOverMoney")
				&& !ini.Exists("Basic", "HomeCell"));
		Check("multiplayer: the rest still written",
			Is(ini, "Basic", "MultiplayerOnly", "1") && Is(ini, "Basic", "InitTime", "7"));
		Check("narrower: the usable extent",
			Is(ini, "Header", "StartX", "254") && Is(ini, "Header", "StartY", "6") && Is(ini, "Header", "Width", "3")
				&& Is(ini, "Header", "Height", "5"));
		map.VisibleRect = visible;
	}
	{
		// No usable cell: the extent's starting values.
		RectangleStruct const visible = map.VisibleRect;
		map.VisibleRect = RectangleStruct{-10, 100, 30, 5};
		CCINIClass ini;
		self.Write_Basic(ini, true);
		Check("none usable: 10000, 10000, -10000, -10000",
			Is(ini, "Header", "StartX", "10000") && Is(ini, "Header", "StartY", "10000")
				&& Is(ini, "Header", "Width", "-10000") && Is(ini, "Header", "Height", "-10000"));
		map.VisibleRect = visible;
	}
	HouseClass::CurrentPlayer = savedPlayer;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
