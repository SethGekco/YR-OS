// VERIFIES 0x5D6890 (MPGameModeClass::AssignStartingPositionsToHouse).
// Expected cells worked out by hand from the pseudocode; the random picks
// are compared with a second generator of the same seed.
#include "house/houseclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The slots that are not converted, filled in so that a mode can be made.
struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

void Name(WideChar * to, char const * from)
{
	while ((*to++ = static_cast<WideChar>(*from++)) != 0) {
	}
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	SessionClass::Instance.GameMode = static_cast<decltype(SessionClass::Instance.GameMode)>(3); // not a campaign: a human house is IsHumanPlayer

	// Four houses: 0 and 1 computers, 2 a human player, 3 a human observer.
	auto computer = std::make_unique<HouseClass>();
	auto second = std::make_unique<HouseClass>();
	auto player = std::make_unique<HouseClass>();
	auto watcher = std::make_unique<HouseClass>();
	player->IsHumanPlayer = true;
	watcher->IsHumanPlayer = true;
	Name(player->UIName, "Ann");
	Name(watcher->UIName, "Bob");
	Name(second->UIName, "Bob"); // the observer's name, but no human
	HouseClass * houses[4] = {computer.get(), second.get(), player.get(), watcher.get()};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	HouseClass::ArrayItems = houses;

	static NodeNameType nodes[2] = {};
	Name(nodes[0].Name, "Ann");
	nodes[0].SpectatorFlag = 0;
	Name(nodes[1].Name, "Bob");
	nodes[1].SpectatorFlag = 0xFFFFFFFFu;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&nodes[0]);
	NodeNameType::Array.AddItem(&nodes[1]);

	// Four cells on a line: 0, 10, 14 and 40 along X.
	DynamicVectorClass<CellStruct> cells;
	cells.AddItem(CellStruct{0, 5});
	cells.AddItem(CellStruct{10, 5});
	cells.AddItem(CellStruct{14, 5});
	cells.AddItem(CellStruct{40, 5});
	Mode mode;
	auto const fresh = [&](unsigned char * taken) {
		for (int & index : scenario.HouseIndices) {
			index = -1;
		}
		for (int i = 0; i < 4; ++i) {
			taken[i] = 0;
		}
		scenario.Random = Randomizer{1234u};
		MPGameModeClass::ObserverHoldsCell = true;
		MPGameModeClass::ObserverCellHandedOn = true;
	};

	// The first house: a random cell, recorded; both statics cleared.
	{
		unsigned char taken[4];
		fresh(taken);
		Randomizer twin{1234u};
		int const pick = twin.RandomRanged(0, 3);
		CellStruct got{-1, -1};
		CellStruct * const answer = mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 0, &cells, taken);
		Check("first house: the random cell", answer == &got && got.X == cells.Items[pick].X && got.Y == 5);
		bool onlyPick = true;
		for (int i = 0; i < 4; ++i) {
			onlyPick = onlyPick && taken[i] == (i == pick ? 1 : 0) && scenario.HouseIndices[i] == (i == pick ? 0 : -1);
		}
		Check("first house: taken and recorded", onlyPick);
		Check("first house: no observer about", !MPGameModeClass::ObserverHoldsCell && !MPGameModeClass::ObserverCellHandedOn);
	}

	// Later houses: the free cell farthest from the taken ones.
	{
		unsigned char taken[4];
		fresh(taken);
		MPGameModeClass::ObserverHoldsCell = false;
		MPGameModeClass::ObserverCellHandedOn = false;
		taken[1] = 1;
		scenario.HouseIndices[1] = 0;
		CellStruct got{-1, -1};
		// From 10: cell 0 is 10 away, cell 14 is 4, cell 40 is 30.
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 2, &cells, taken);
		Check("second house (a player): the farthest free cell", got.X == 40 && taken[3] == 1 && scenario.HouseIndices[3] == 2);
		// Taken 10 and 40: cell 0 sums 10 + 40 = 50, cell 14 sums 4 + 26 = 30.
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 1, &cells, taken);
		Check("third house: the larger sum of distances", got.X == 0 && taken[0] == 1 && scenario.HouseIndices[0] == 1);
		Check("a computer with an observer's name is no observer", !MPGameModeClass::ObserverHoldsCell);
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 0, &cells, taken);
		Check("fourth house: the cell that is left", got.X == 14 && taken[2] == 1 && scenario.HouseIndices[2] == 0);
		// No cell left: the executable marks the words before the marks and
		// HouseIndices and answers the cell before the list; with the fix
		// the result is left alone.
		if constexpr (Fixes::Enabled) {
			got = CellStruct{-7, -7};
			mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 0, &cells, taken);
			Check("no cell left: the result is left alone (fix)", got.X == -7 && got.Y == -7);
		}
	}

	// A tie goes to the first cell; distances are truncated square roots.
	{
		unsigned char taken[4];
		fresh(taken);
		MPGameModeClass::ObserverHoldsCell = false;
		MPGameModeClass::ObserverCellHandedOn = false;
		DynamicVectorClass<CellStruct> square;
		square.AddItem(CellStruct{0, 0});
		square.AddItem(CellStruct{3, 4});   // 5 from the first
		square.AddItem(CellStruct{-3, -4}); // 5 as well
		square.AddItem(CellStruct{1, 1});   // 1.41 -> 1
		taken[0] = 1;
		scenario.HouseIndices[0] = 0;
		CellStruct got{-1, -1};
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 1, &square, taken);
		Check("a tie: the first of the farthest", got.X == 3 && got.Y == 4 && taken[1] == 1 && taken[2] == 0);
	}

	// An observer first: a random cell, marked; the next house takes it
	// over.
	{
		unsigned char taken[4];
		fresh(taken);
		Randomizer twin{1234u};
		int const pick = twin.RandomRanged(0, 3);
		CellStruct got{-1, -1};
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 3, &cells, taken);
		Check("observer first: a random cell, marked as the observer's", got.X == cells.Items[pick].X && taken[pick] == 1
			&& scenario.HouseIndices[pick] == 3 && MPGameModeClass::ObserverHoldsCell && !MPGameModeClass::ObserverCellHandedOn);
		got = CellStruct{-1, -1};
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 2, &cells, taken);
		int takenCount = 0;
		for (int i = 0; i < 4; ++i) {
			takenCount += taken[i];
		}
		Check("the next house takes the observer's cell over", got.X == cells.Items[pick].X && scenario.HouseIndices[pick] == 2
			&& takenCount == 1 && MPGameModeClass::ObserverHoldsCell && MPGameModeClass::ObserverCellHandedOn);
	}

	// An observer coming later watches the first given cell, unrecorded.
	{
		unsigned char taken[4];
		fresh(taken);
		MPGameModeClass::ObserverHoldsCell = false;
		MPGameModeClass::ObserverCellHandedOn = false;
		taken[2] = 1;
		scenario.HouseIndices[2] = 0;
		CellStruct got{-1, -1};
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 3, &cells, taken);
		Check("observer later: the first given cell, nothing recorded", got.X == 14 && scenario.HouseIndices[2] == 0
			&& taken[0] == 0 && taken[1] == 0 && taken[3] == 0 && MPGameModeClass::ObserverHoldsCell
			&& MPGameModeClass::ObserverCellHandedOn);
		// A player whose node is no spectator is placed like anyone.
		MPGameModeClass::ObserverHoldsCell = false;
		MPGameModeClass::ObserverCellHandedOn = false;
		mode.MPGameModeClass::AssignStartingPositionsToHouse(&got, 2, &cells, taken);
		Check("a player is placed", got.X == 40 && scenario.HouseIndices[3] == 2);
	}

	NodeNameType::Array.Clear();
	HouseClass::ArrayItems = savedItems;
	ScenarioClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
