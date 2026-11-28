// The multiplayer start cells, and a cameo forgetting its factory (wave
// 12b, upper range).
// VERIFIES 0x688380
// VERIFIES 0x6ABB60
// VERIFIES 0x6ABAD0
//
// Expected values by hand from the disassembly. The random start cells are
// expected where MapClass::NearByLocation (separately verified) puts the
// guesses drawn from a copy of the scenario's randomizer.
#include "w10a_world.h"

#include "runtime/fixes.h"
#include "factory/factoryclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "techno/technoclass.h"

#include <vector>

using namespace W10a;

namespace {

World * theWorld = nullptr;

std::vector<NodeNameType> nodes(8);

void Lobby(int players, int observers)
{
	NodeNameType::Array.Clear();
	for (int i = 0; i < players + observers; ++i) {
		nodes[i] = NodeNameType{};
		nodes[i].SpectatorFlag = i < observers ? 0xFFFFFFFFu : 0u;
		NodeNameType::Array.AddItem(&nodes[i]);
	}
}

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

void TestWaypointsOnly()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	scenario.Waypoints[0] = CellStruct{3, 4};
	scenario.Waypoints[1] = CellStruct{5, 6};
	scenario.Waypoints[2] = CellStruct{7, 8};
	// 2 players, one an observer, and an AI player: 2 wanted; the three
	// waypoints set win.
	Lobby(1, 1);
	SessionClass::Instance.Config.AIPlayers = 1;
	DynamicVectorClass<CellStruct> cells;
	ScenarioClass::StartingCells(&cells);
	Check("waypoints: the three set", cells.Count == 3 && Same(cells.Items[0], CellStruct{3, 4})
		&& Same(cells.Items[1], CellStruct{5, 6}) && Same(cells.Items[2], CellStruct{7, 8}));
	Check("waypoints: the list's growth 10", cells.CapacityIncrement == 10);

	// Asked again: the old contents replaced, not added to.
	scenario.Waypoints[2] = CellStruct{1, 9};
	ScenarioClass::StartingCells(&cells);
	Check("waypoints: the old contents replaced", cells.Count == 3 && Same(cells.Items[2], CellStruct{1, 9}));
	scenario.ClearWaypoints();
}

void TestRandomCells()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	MapClass & map = MapClass::Instance;
	LTRBStruct const savedBounds = map.MapCoordBounds;
	map.MapCoordBounds = LTRBStruct{-4, -6, 25, 14};
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	scenario.ClearWaypoints();
	scenario.Waypoints[0] = CellStruct{6, 6};
	Lobby(2, 1);
	SessionClass::Instance.Config.AIPlayers = 1; // three wanted

	// The two guesses, as the function draws them: y first.
	Randomizer copy = scenario.Random;
	std::vector<CellStruct> expected;
	auto const guessAt = [&copy, &map]() {
		int const y = copy.RandomRanged(0, 14 - 10);
		int const x = copy.RandomRanged(10, 25 - 10);
		CellStruct const guess{static_cast<short>(x - 4), static_cast<short>(y + 10 - 6)};
		CellStruct found;
		CellStruct const nowhere{0, 0};
		return *map.NearByLocation(found, guess, 1, -1, static_cast<MovementZone>(0), false, 8, 8, false, false, false,
			true, nowhere, false, false);
	};
	for (int i = 0; i < 2; ++i) {
		expected.push_back(guessAt());
	}
	bool const placeable = !Same(expected[0], UndefinedWaypointCell) && !Same(expected[1], UndefinedWaypointCell);
	Check("random: both guesses find a cell (precondition)", placeable);
	if (placeable) {
		DynamicVectorClass<CellStruct> cells;
		ScenarioClass::StartingCells(&cells);
		Check("random: the waypoint, then the two found cells", cells.Count == 3
			&& Same(cells.Items[0], CellStruct{6, 6}) && Same(cells.Items[1], expected[0])
			&& Same(cells.Items[2], expected[1]));
	}

	// A gap: waypoint 2 unset ends the defined count at 2, but waypoint 3
	// is still taken (four wanted: three players and an AI), and one
	// random cell makes up the rest.
	scenario.Waypoints[1] = CellStruct{7, 7};
	scenario.Waypoints[3] = CellStruct{8, 8};
	Lobby(3, 1);
	copy = scenario.Random;
	CellStruct const extra = guessAt();
	Check("gap: the guess finds a cell (precondition)", !Same(extra, UndefinedWaypointCell));
	if (!Same(extra, UndefinedWaypointCell)) {
		DynamicVectorClass<CellStruct> cells;
		ScenarioClass::StartingCells(&cells);
		Check("gap: waypoints 0, 1 and 3, then one found cell", cells.Count == 4
			&& Same(cells.Items[0], CellStruct{6, 6}) && Same(cells.Items[1], CellStruct{7, 7})
			&& Same(cells.Items[2], CellStruct{8, 8}) && Same(cells.Items[3], extra));
	}
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	map.MapCoordBounds = savedBounds;
	scenario.ClearWaypoints();
	SessionClass::Instance.Config.AIPlayers = 0;
	NodeNameType::Array.Clear();
}

void TestAbandon()
{
	TabClass & sidebar = TabClass::Instance;
	StripClass & strip = sidebar.Tabs[3];
	FactoryClass line;    // nothing in production: AbandonProduction answers false
	FactoryClass other;
	strip.CameoCount = 3;
	strip.Cameos[0].CurrentFactory = &line;
	strip.Cameos[0].unknown_10 = 7;
	strip.Cameos[1].CurrentFactory = nullptr;
	strip.Cameos[2].CurrentFactory = &line;
	strip.Cameos[2].unknown_10 = 9;
	strip.NeedsRedraw = false;
	strip.unknown_3D = 1;
	SidebarClass::CameosChanged = false;
	Check("abandon: found", strip.AbandonFactory(&line));
	Check("abandon: both cameos lose it", strip.Cameos[0].CurrentFactory == nullptr && strip.Cameos[0].unknown_10 == 0
		&& strip.Cameos[2].CurrentFactory == nullptr && strip.Cameos[2].unknown_10 == 0);
	Check("abandon: flagged, no other factory", strip.NeedsRedraw && SidebarClass::CameosChanged && strip.unknown_3D == 0);

	// Another factory still listed: the byte stays.
	strip.Cameos[0].CurrentFactory = &line;
	strip.Cameos[1].CurrentFactory = &other;
	strip.NeedsRedraw = false;
	strip.unknown_3D = 1;
	Check("abandon: another factory, found", strip.AbandonFactory(&line) && strip.Cameos[1].CurrentFactory == &other
		&& strip.unknown_3D == 1 && strip.NeedsRedraw);

	// Not listed: nothing changes but the byte when no factory is left.
	strip.NeedsRedraw = false;
	SidebarClass::CameosChanged = false;
	Check("abandon: not listed, false", !strip.AbandonFactory(&line) && !strip.NeedsRedraw && !SidebarClass::CameosChanged
		&& strip.unknown_3D == 1);
	strip.Cameos[1].CurrentFactory = nullptr;
	Check("abandon: none left, the byte cleared", !strip.AbandonFactory(&line) && strip.unknown_3D == 0);
	strip.CameoCount = 0;
	strip.unknown_3D = 1;
	Check("abandon: an empty strip, the byte cleared", !strip.AbandonFactory(&line) && strip.unknown_3D == 0);

	// A building in production: the sidebar's tab objects forget it.
	FakeBuilding building;
	line.Object = &building;
	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = &building;
	strip.AbandonFactory(&line);
	Check("abandon: a building, the tab object forgotten", TechnoClass::SidebarTabObjects[1] == nullptr);
	line.Object = nullptr;
	Retire(building);

	// AbandonCameo: the tab of the kind. A vehicle type: tab 3.
	strip.CameoCount = 1;
	strip.Cameos[0].CurrentFactory = &line;
	sidebar.Tabs[2].CameoCount = 1;
	sidebar.Tabs[2].Cameos[0].CurrentFactory = &line;
	Check("cameo: a vehicle's tab", sidebar.AbandonCameo(AbstractType::UnitType, 0, &line)
		&& strip.Cameos[0].CurrentFactory == nullptr && sidebar.Tabs[2].Cameos[0].CurrentFactory == &line);
	Check("cameo: an infantry's tab", sidebar.AbandonCameo(AbstractType::Infantry, 0, &line)
		&& sidebar.Tabs[2].Cameos[0].CurrentFactory == nullptr);
	if constexpr (Fixes::Enabled) {
		// FIX AbandonCameoNoTab (the executable works on the memory before
		// the first strip).
		Check("cameo: a kind of no tab, false (FIX)", !sidebar.AbandonCameo(AbstractType::Anim, 0, &line));
	}
	strip.CameoCount = 0;
	sidebar.Tabs[2].CameoCount = 0;
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	TestWaypointsOnly();
	TestRandomCells();
	TestAbandon();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
