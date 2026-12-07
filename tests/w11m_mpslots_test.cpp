// The multiplayer game mode's start-position and team slots (wave 11b,
// middle range).
// VERIFIES 0x5D6BE0 (MPGameModeClass::StartingPositionsToHouseBaseCells)
// VERIFIES 0x5D6C70 (MPGameModeClass::StartingPositionsToHouseBaseCells2)
// VERIFIES 0x5D74A0 (MPGameModeClass::AllyTeams)
//
// Expected values by hand from the disassembly. The start cells come from
// ScenarioClass::StartingCells (0x688380, converted and verified in
// w12u_sidebarstart_test): the scenario's first four waypoints, with no
// lobby and no AI players asking for more; HouseClass::MakeAlly (separately verified) is called while
// a scenario is set up, so each call sets the bit in Allies and AltAllies;
// AssignStartingPositionsToHouse is the test mode's override, which
// records what it was given (the executable calls it through the vtable).
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstddef>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned Bit(int index) { return 1u << index; }

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

// Seven houses of indices 0 .. 6, lent to HouseClass's array.
struct Seven
{
	Seven()
	{
		for (int i = 0; i < 7; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			House[i].BaseSpawnCell = CellStruct{77, 77};
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 7;
	}
	~Seven()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		Unsorted::ScenarioInit = 0;
	}
	HouseTypeClass Country[7];
	HouseClass House[7];
	HouseClass * Items[7];
	HouseClass ** SavedItems;
	int SavedCount;
};

struct Assigned
{
	int House;
	int Cells;
	std::vector<unsigned char> Taken;
};

// The slots under test are the base class's.
struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }

	// Records the call, takes start point 2 and answers a cell made from
	// the house's index.
	CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int houseIndex,
		DynamicVectorClass<CellStruct> * cells, unsigned char * taken) override
	{
		Calls.push_back(Assigned{houseIndex, cells->Count, std::vector<unsigned char>(taken, taken + 16)});
		taken[2] = 1;
		*result = CellStruct{static_cast<short>(50 + houseIndex), 60};
		return result;
	}
	std::vector<Assigned> Calls;
};

std::vector<CellStruct> const startCells{{10, 11}, {20, 21}, {30, 31}, {40, 41}};

// The start cells as ScenarioClass::StartingCells (0x688380) builds them:
// the four waypoints set, wanted by nobody else (no lobby, no AI players).
void SetStartWaypoints()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	for (std::size_t i = 0; i < startCells.size(); ++i) {
		scenario.Waypoints[i] = startCells[i];
	}
	NodeNameType::Array.Clear();
	SessionClass::Instance.Config.AIPlayers = 0;
}

// --- 0x5D74A0 ---------------------------------------------------------------

void TestAllyTeams()
{
	world.Reset();
	Seven seven;
	HouseClass * const h = seven.House;
	h[0].Team = 1;
	h[1].Team = 2;
	h[2].Team = 1;
	h[3].Team = 1;
	seven.Country[3].MultiplayPassive = true;
	h[4].Team = -1;
	h[5].Team = -1;
	h[6].Team = 2;
	Unsorted::ScenarioInit = 1;
	Mode mode;
	Check("ally teams: true", mode.AllyTeams());
	Check("ally teams: team 1 allied both ways", h[0].Allies == Bit(2) && h[2].Allies == Bit(0)
		&& h[0].AltAllies == Bit(2) && h[2].AltAllies == Bit(0));
	Check("ally teams: team 2 allied both ways", h[1].Allies == Bit(6) && h[6].Allies == Bit(1));
	Check("ally teams: the passive country on team 1 left out", h[3].Allies == 0
		&& (h[0].Allies & Bit(3)) == 0 && (h[2].Allies & Bit(3)) == 0);
	Check("ally teams: team -1 is no team", h[4].Allies == 0 && h[5].Allies == 0);

	// Team -2 is no team either; a passive house is skipped as the first
	// of a pair as well.
	Seven again;
	again.House[0].Team = -2;
	again.House[1].Team = -2;
	again.House[2].Team = 3;
	again.House[3].Team = 3;
	again.Country[2].MultiplayPassive = true;
	for (int i = 4; i < 7; ++i) {
		again.House[i].Team = 10 + i;
	}
	Unsorted::ScenarioInit = 1;
	Check("ally teams again: true", mode.AllyTeams());
	bool none = true;
	for (int i = 0; i < 7; ++i) {
		none = none && again.House[i].Allies == 0;
	}
	Check("ally teams again: no alliances", none);

	// No houses: true.
	HouseClass ** const items = HouseClass::ArrayItems;
	HouseClass::ArrayCount = 0;
	Check("ally teams: no houses, true", mode.AllyTeams());
	HouseClass::ArrayItems = items;
}

// --- 0x5D6BE0 ---------------------------------------------------------------

void TestStartingPositions()
{
	world.Reset();
	Seven seven;
	HouseClass * const h = seven.House;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = -1;
	}
	SetStartWaypoints();
	h[0].StartPoint = 2;
	h[1].StartPoint = -2;
	h[2].StartPoint = 0;
	seven.Country[2].MultiplayPassive = true;
	h[3].StartPoint = 1;
	h[4].StartPoint = 9; // past the four cells, inside the 16 entries
	h[5].StartPoint = -2;
	h[6].StartPoint = -2;
	Mode mode;
	Check("start positions: true", mode.StartingPositionsToHouseBaseCells(7));
	Check("start positions: each house at its start cell", Same(h[0].BaseSpawnCell, startCells[2])
		&& Same(h[3].BaseSpawnCell, startCells[1]));
	Check("start positions: recorded at the start points", scenario.HouseIndices[2] == 0
		&& scenario.HouseIndices[1] == 3 && scenario.HouseIndices[9] == 4);
	Check("start positions: start point -2 and the passive house untouched",
		Same(h[1].BaseSpawnCell, CellStruct{77, 77}) && Same(h[2].BaseSpawnCell, CellStruct{77, 77})
		&& scenario.HouseIndices[0] == -1);
	// With the fixes (StartPointIndexBound) a start point past the cells
	// leaves the spawn cell alone; the executable reads past the vector's
	// count (an unset entry, nothing to pin).
	if constexpr (Fixes::Enabled) {
		Check("start positions: past the cells, the spawn cell left alone (fix)",
			Same(h[4].BaseSpawnCell, CellStruct{77, 77}));
	}
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = 0;
	}
	scenario.ClearWaypoints();
}

// --- 0x5D6C70 ---------------------------------------------------------------

void TestStartingPositions2()
{
	world.Reset();
	Seven seven;
	HouseClass * const h = seven.House;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = -1;
	}
	scenario.HouseIndices[0] = 0;
	scenario.HouseIndices[1] = 2;
	scenario.HouseIndices[3] = 2; // the later point is the one used
	scenario.HouseIndices[12] = 6; // recorded past the four cells
	seven.Country[3].MultiplayPassive = true;
	SetStartWaypoints();
	Mode mode;
	Check("start positions 2: true", mode.StartingPositionsToHouseBaseCells2(true));
	Check("start positions 2: the recorded houses at their cells", Same(h[0].BaseSpawnCell, startCells[0])
		&& Same(h[2].BaseSpawnCell, startCells[3]));
	Check("start positions 2: the others assigned in order, the passive house skipped", mode.Calls.size() == 3
		&& mode.Calls[0].House == 1 && mode.Calls[1].House == 4 && mode.Calls[2].House == 5);
	Check("start positions 2: assigned cells", Same(h[1].BaseSpawnCell, CellStruct{51, 60})
		&& Same(h[4].BaseSpawnCell, CellStruct{54, 60}) && Same(h[5].BaseSpawnCell, CellStruct{55, 60}));
	Check("start positions 2: the assigner sees the built cells", mode.Calls.size() == 3 && mode.Calls[0].Cells == 4);
	std::vector<unsigned char> first(16, 0);
	first[0] = first[1] = first[3] = first[12] = 1;
	std::vector<unsigned char> later = first;
	later[2] = 1;
	Check("start positions 2: taken = the recorded points, shared between the calls", mode.Calls.size() == 3
		&& mode.Calls[0].Taken == first && mode.Calls[1].Taken == later && mode.Calls[2].Taken == later);
	Check("start positions 2: the passive house untouched", Same(h[3].BaseSpawnCell, CellStruct{77, 77}));
	// With the fixes (StartPointCellBound) a point past the cells leaves
	// the spawn cell alone; the executable reads past the vector's count.
	if constexpr (Fixes::Enabled) {
		Check("start positions 2: recorded past the cells, left alone (fix)",
			Same(h[6].BaseSpawnCell, CellStruct{77, 77}));
	}
	Check("start positions 2: HouseIndices only read here", scenario.HouseIndices[2] == -1
		&& scenario.HouseIndices[3] == 2);
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = 0;
	}
	scenario.ClearWaypoints();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestAllyTeams();
	TestStartingPositions();
	TestStartingPositions2();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
