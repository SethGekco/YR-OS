// A house's base plan forgets a building that is gone (wave 12a).
// VERIFIES 0x50A490 (HouseClass::ForgetBaseNode)
//
// Expected values by hand from the disassembly. The node that matches the
// building (its type's index and its cell, each lepton coordinate divided
// by 256 toward zero) is the one the walk stops at: every other node at the
// same cell goes to the zero cell; a base defense in a game that is not a
// campaign also clears the matching node itself (type -1, the zero cell).
// Armageddon mode leaves the plan alone.
#include "fakes.h"

#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "session/sessionclass.h"
#include "w12a_typerules.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Node(HouseClass const & house, int index, int type, int x, int y)
{
	BaseNodeClass const & node = house.Base.BaseNodes.Items[index];
	return node.BuildingTypeIndex == type && node.MapCoords.X == x && node.MapCoords.Y == y;
}

// The plan: type 3 at (5, 6) twice, type 8 at (5, 6), type 3 at (9, 9),
// type 4 at (5, 6).
void Plan(HouseClass & house)
{
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{8, CellStruct{5, 6}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{9, 9}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{5, 6}, true, 2});
	house.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{5, 6}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{4, CellStruct{5, 6}, false, 0});
}

void Test()
{
	int const savedMode = SessionClass::Instance.GameMode;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = false;
	static HouseClass house;
	static BuildingTypeClass type;
	type.ArrayIndex = 3;
	FakeBuilding building;
	building.Type = &type;
	// (5, 6) from inside the cell.
	building.Location = CoordStruct{5 * 256 + 255, 6 * 256 + 1, 40};

	// The first match is node 2: nodes 0, 3 and 4 at its cell go to the
	// zero cell (their types kept); node 2 itself and node 1 elsewhere
	// stay.
	SessionClass::Instance.GameMode = 0;
	Plan(house);
	house.ForgetBaseNode(&building);
	Check("forget: the others at the cell moved to the zero cell", Node(house, 0, 8, 0, 0) && Node(house, 3, 3, 0, 0)
		&& Node(house, 4, 4, 0, 0));
	Check("forget: the match and the node elsewhere stay", Node(house, 2, 3, 5, 6) && Node(house, 1, 3, 9, 9)
		&& house.Base.BaseNodes.Items[2].Placed && house.Base.BaseNodes.Items[2].Attempts == 2);
	Check("forget: nothing removed", house.Base.BaseNodes.Count == 5);

	// A base defense in a campaign: the same.
	type.IsBaseDefense = true;
	Plan(house);
	house.ForgetBaseNode(&building);
	Check("defense, campaign: the match stays", Node(house, 2, 3, 5, 6) && Node(house, 0, 8, 0, 0));
	// In a skirmish the match is cleared too.
	SessionClass::Instance.GameMode = 5;
	Plan(house);
	house.ForgetBaseNode(&building);
	Check("defense, skirmish: the match cleared", Node(house, 2, -1, 0, 0) && Node(house, 3, 3, 0, 0)
		&& Node(house, 1, 3, 9, 9));
	type.IsBaseDefense = false;

	// No match (another type at the cell): nothing changes.
	type.ArrayIndex = 6;
	Plan(house);
	house.ForgetBaseNode(&building);
	Check("no match: the plan as it was", Node(house, 0, 8, 5, 6) && Node(house, 2, 3, 5, 6) && Node(house, 3, 3, 5, 6)
		&& Node(house, 4, 4, 5, 6));
	type.ArrayIndex = 3;

	// Negative coordinates round toward zero: -1 lepton is cell 0.
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{0, 2}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{9, CellStruct{0, 2}, false, 0});
	building.Location = CoordStruct{-1, 2 * 256 + 7, 0};
	house.ForgetBaseNode(&building);
	Check("toward zero: -1 lepton is in cell 0", Node(house, 1, 9, 0, 0) && Node(house, 0, 3, 0, 2));
	building.Location = CoordStruct{5 * 256 + 255, 6 * 256 + 1, 40};

	// Armageddon: nothing at all.
	Unsorted::ArmageddonMode = true;
	type.IsBaseDefense = true;
	Plan(house);
	house.ForgetBaseNode(&building);
	Check("armageddon: the plan as it was", Node(house, 0, 8, 5, 6) && Node(house, 2, 3, 5, 6));
	type.IsBaseDefense = false;
	Unsorted::ArmageddonMode = savedArmageddon;
	SessionClass::Instance.GameMode = savedMode;
	house.Base.BaseNodes.Clear();

	// An empty plan: the building's type is not read (the original tests
	// the count first; tools/oracle/match, 2026-12-08, found the
	// conversion reading it before).
	building.Type = nullptr;
	house.ForgetBaseNode(&building);
	Check("empty plan: nothing read, nothing added", house.Base.BaseNodes.Count == 0);
	building.Type = &type;
	Retire(building);
}

} // namespace

int main()
{
	RulesToTheEnd();
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
