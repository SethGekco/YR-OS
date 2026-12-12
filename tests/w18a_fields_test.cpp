// VERIFIES 0x517590 (HSVColor::operator!=)
// VERIFIES 0x6281F0 (VectorClass<HSVColor>::operator==)
// VERIFIES 0x58BB30 (RMG::StartsToScenario)
// VERIFIES 0x5E6520 (NetShare::MapPlayerCount)
// VERIFIES 0x4AC4F0 (ScenarioClass::Center_Views)
//
// The functions the fields of the wave 17b reports unblocked (wave 18a,
// foundation pass): HSVColor's !=, the scenario's start positions from the
// random-map generator (ScenarioClass +0x112C..+0x11E0), the player count
// of the session's maps (SessionClass +0x690) and the scenario's views
// (+0x348E..+0x349A). Expected values by hand from the disassembly.
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "ui/netshare.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool SameCell(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestHSV()
{
	HSVColor const a{1, 2, 3};
	Check("HSV !=: equal", !(a != HSVColor{1, 2, 3}));
	Check("HSV !=: hue", a != HSVColor{0, 2, 3});
	Check("HSV !=: saturation", a != HSVColor{1, 0, 3});
	Check("HSV !=: value", a != HSVColor{1, 2, 0});
	Check("HSV !=: all three", a != HSVColor{3, 2, 1});

	// VectorClass<HSVColor>::operator==: the capacities, then each element
	// through !=.
	HSVColor left[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
	HSVColor right[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
	VectorClass<HSVColor> one(3, left);
	VectorClass<HSVColor> two(3, right);
	Check("HSV vectors: equal", one == two);
	right[2].Value = 0;
	Check("HSV vectors: the last differs", !(one == two));
	right[2].Value = 9;
	right[0].Hue = 0;
	Check("HSV vectors: the first differs", !(one == two));
	right[0].Hue = 1;
	VectorClass<HSVColor> shorter(2, right);
	Check("HSV vectors: capacities differ", !(one == shorter));
	VectorClass<HSVColor> none(0, nullptr);
	VectorClass<HSVColor> none2(0, nullptr);
	Check("HSV vectors: both empty", none == none2);
}

void TestStarts()
{
	static ScenarioClass scenario;
	ScenarioClass * const saved = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;

	RMG::StartCount = 3;
	for (int i = 0; i < 9; ++i) {
		RMG::StartCells[i] = CellStruct{static_cast<short>(10 + i), static_cast<short>(20 + i)};
		RMG::StartTiles[i][0] = 100 + i;
		RMG::StartTiles[i][1] = 200 + i;
	}
	RMG::TileLeft = 5;
	RMG::TileTop = 6;
	RMG::TileWidth = 70;
	RMG::TileHeight = 80;
	for (int i = 0; i < 8; ++i) {
		scenario.StartingPoints[i] = Point2D{-1, -1};
		scenario.HouseHomeCells[i] = CellStruct{-1, -1};
	}
	scenario.HouseIndices[0] = 77;
	RMG::StartsToScenario();
	Check("StartsToScenario: the count", scenario.NumberStartingPoints == 3);
	bool copied = true;
	for (int i = 0; i < 3; ++i) {
		copied = copied && scenario.StartingPoints[i].X == 100 + i && scenario.StartingPoints[i].Y == 200 + i
			&& SameCell(scenario.HouseHomeCells[i], 10 + i, 20 + i);
	}
	Check("StartsToScenario: the positions", copied);
	Check("StartsToScenario: the rest untouched", scenario.StartingPoints[3].X == -1
		&& SameCell(scenario.HouseHomeCells[3], -1, -1) && scenario.HouseIndices[0] == 77);
	Check("StartsToScenario: the box", scenario.StartX == 5 && scenario.StartY == 6 && scenario.Width == 70
		&& scenario.Height == 80);

	// No start positions: the count and the box only.
	RMG::StartCount = 0;
	RMG::TileLeft = 1;
	scenario.StartingPoints[0] = Point2D{-1, -1};
	RMG::StartsToScenario();
	Check("StartsToScenario: none", scenario.NumberStartingPoints == 0 && scenario.StartingPoints[0].X == -1
		&& scenario.StartX == 1);

	// No scenario: nothing.
	ScenarioClass::Instance = nullptr;
	RMG::StartCount = 2;
	RMG::StartsToScenario();
	Check("StartsToScenario: no scenario", scenario.NumberStartingPoints == 0);

	RMG::StartCount = 0;
	RMG::TileLeft = RMG::TileTop = RMG::TileWidth = RMG::TileHeight = 0;
	ScenarioClass::Instance = saved;
}

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

void TestMapPlayers()
{
	// Five maps: four start waypoints (0, 2, 5, 7; 8 and 9 are not asked,
	// a -1 does not count); none but [RandomMap] NumPlayers 6; neither
	// (8); NumPlayers 0 (8); a file that is missing.
	WriteText("w18a_a.map", "[Waypoints]\n0=100\n2=200\n5=0\n7=7\n8=9\n9=10\n3=-1\n");
	WriteText("w18a_b.map", "[Waypoints]\n10=4\n[RandomMap]\nNumPlayers=6\n");
	WriteText("w18a_c.map", "[Basic]\nName=x\n");
	WriteText("w18a_d.map", "[RandomMap]\nNumPlayers=0\n");
	char const * const names[5] = {"w18a_a.map", "w18a_b.map", "w18a_c.map", "w18a_d.map", "w18a_none.map"};
	std::vector<MultiMission> maps(5);
	std::vector<MultiMission *> items;
	for (int i = 0; i < 5; ++i) {
		std::strcpy(maps[static_cast<std::size_t>(i)].FileName, names[i]);
		items.push_back(&maps[static_cast<std::size_t>(i)]);
	}
	DynamicVectorClass<MultiMission *> & list = SessionClass::Instance.MultiMission;
	list.Items = items.data();
	list.Count = 5;
	Check("MapPlayerCount: waypoints", NetShare::MapPlayerCount(0) == 4);
	Check("MapPlayerCount: NumPlayers", NetShare::MapPlayerCount(1) == 6);
	Check("MapPlayerCount: neither, 8", NetShare::MapPlayerCount(2) == 8);
	Check("MapPlayerCount: NumPlayers 0, 8", NetShare::MapPlayerCount(3) == 8);
	Check("MapPlayerCount: no file", NetShare::MapPlayerCount(4) == 0);
	Check("MapPlayerCount: index -1", NetShare::MapPlayerCount(-1) == 0);
	Check("MapPlayerCount: past the list", NetShare::MapPlayerCount(5) == 0);
	list.Count = 1;
	Check("MapPlayerCount: the count bounds it", NetShare::MapPlayerCount(1) == 0 && NetShare::MapPlayerCount(0) == 4);
	list.Items = nullptr;
	list.Count = 0;
	for (char const * name : names) {
		RemoveFile(name);
	}
}

void TestViews()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	DynamicVectorClass<TechnoClass *> & technos = TechnoClass::Array;
	TechnoClass ** const savedItems = technos.Items;
	int const savedCount = technos.Count;

	// Four technos (raw storage: only the three fields are read).
	alignas(TechnoClass) static unsigned char raw[4][sizeof(TechnoClass)];
	TechnoClass * list[4];
	for (int i = 0; i < 4; ++i) {
		std::memset(raw[i], 0, sizeof(TechnoClass));
		list[i] = reinterpret_cast<TechnoClass *>(raw[i]);
	}
	// Two of the player's on the map, one in limbo, one another house's.
	list[0]->IsOwnedByCurrentPlayer = true;
	list[0]->Location = CoordStruct{1000, 3000, 500};
	list[1]->IsOwnedByCurrentPlayer = true;
	list[1]->InLimbo = true;
	list[1]->Location = CoordStruct{90000, 90000, 0};
	list[2]->IsOwnedByCurrentPlayer = false;
	list[2]->Location = CoordStruct{50000, 0, 0};
	list[3]->IsOwnedByCurrentPlayer = true;
	list[3]->Location = CoordStruct{2001, 5000, 700};
	technos.Items = list;
	technos.Count = 4;
	scenario.HomeCell = 0x12345;
	scenario.AltHomeCell = 9;
	ScenarioClass::Center_Views();
	// (1000 + 2001) / 2 = 1500, (3000 + 5000) / 2 = 4000; / 256: 5, 15.
	Check("Center_Views: the average", SameCell(scenario.View4, 5, 15) && SameCell(scenario.View3, 5, 15)
		&& SameCell(scenario.View2, 5, 15) && SameCell(scenario.View1, 5, 15));
	Check("Center_Views: AltHomeCell takes HomeCell", scenario.AltHomeCell == 0x12345);

	// Negative coordinates: division toward zero.
	list[0]->Location = CoordStruct{-1000, -300, 0};
	list[3]->Location = CoordStruct{-24, 100, 0};
	ScenarioClass::Center_Views();
	// (-1024) / 2 = -512 -> -2; (-200) / 2 = -100 -> 0.
	Check("Center_Views: toward zero", SameCell(scenario.View1, -2, 0) && SameCell(scenario.View4, -2, 0));

	// The tactical view takes the point with Z 0 (the same as setting it
	// directly; no clamping in Armageddon mode).
	static TacticalClass tactical;
	TacticalClass::Instance = &tactical;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
	list[0]->Location = CoordStruct{1000, 3000, 900};
	list[3]->Location = CoordStruct{2001, 5000, 900};
	ScenarioClass::Center_Views();
	Point2D const viaViews = tactical.TacticalCoord1;
	tactical.TacticalCoord1 = Point2D{0, 0};
	CoordStruct const expected{1500, 4000, 0};
	tactical.SetTacticalPosition(&expected);
	Check("Center_Views: the tactical view", viaViews.X == tactical.TacticalCoord1.X
		&& viaViews.Y == tactical.TacticalCoord1.Y && tactical.TacticalCoord1.X != 0);
	Unsorted::ArmageddonMode = savedArmageddon;
	TacticalClass::Instance = nullptr;

	// None of the player's: the base centre of CurrentPlayer.
	list[0]->IsOwnedByCurrentPlayer = false;
	list[3]->InLimbo = true;
	alignas(HouseClass) static unsigned char houseRaw[sizeof(HouseClass)];
	std::memset(houseRaw, 0, sizeof(houseRaw));
	HouseClass * const house = reinterpret_cast<HouseClass *>(houseRaw);
	HouseClass::CurrentPlayer = house;
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	house->BaseCenter = CellStruct{3, 4};
	ScenarioClass::Center_Views();
	// The cell's centre: 896, 1152 -> 3, 4.
	Check("Center_Views: the base centre", SameCell(scenario.View1, 3, 4) && SameCell(scenario.View4, 3, 4));
	house->BaseCenter = CellStruct{0, 0};
	ScenarioClass::Center_Views();
	Check("Center_Views: no base centre", SameCell(scenario.View1, 0, 0));
	// No technos at all.
	technos.Count = 0;
	house->BaseSpawnCell = CellStruct{7, 9};
	ScenarioClass::Center_Views();
	Check("Center_Views: no technos, the spawn cell", SameCell(scenario.View2, 7, 9));
	MapClass::Instance.Cells.Items = savedCells;
	MapClass::Instance.Cells.Capacity = savedCapacity;

	technos.Items = savedItems;
	technos.Count = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
	TacticalClass::Instance = savedTactical;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	mkdir("w18a_fields.d", 0755);
	if (chdir("w18a_fields.d") != 0) {
		std::printf("FAIL cannot enter w18a_fields.d\n");
		return 1;
	}
	TestHSV();
	TestStarts();
	TestMapPlayers();
	TestViews();
	if (chdir("..") == 0) {
		rmdir("w18a_fields.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18a_fields: all passed\n");
	return 0;
}
