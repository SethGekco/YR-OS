// VERIFIES 0x457CE0 (BuildingClass::CanBeOccupiedBy) and VERIFIES 0x43EF90
// (GetShapeNumber). Expected values worked out by hand: the usable area of
// the test map (width 50, visible rectangle 2, 3, 40, 60) is
// 56 < x + y <= 178, x - y < 34, y - x < 46; with ConditionYellow 0.5 and
// ConditionRed 0.25 a building of 100 Strength is green from 51 health,
// yellow from 26 to 50 and red up to 25.
#include "fakes.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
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

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	std::vector<CellClass *> cells(0x40000);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 50, 0};
	MapClass::Instance.VisibleRect = RectangleStruct{2, 3, 40, 60};

	RulesClass rules;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;

	// CanBeOccupiedBy
	{
		HouseTypeClass country;
		HouseTypeClass neutralCountry;
		HouseClass owner;
		owner.ArrayIndex = 0;
		owner.Type = &country;
		HouseClass enemy;
		enemy.ArrayIndex = 1;
		enemy.Type = &country;

		BuildingTypeClass type;
		type.CanBeOccupied = true;
		type.MaxNumberOccupants = 2;
		type.Strength = 100;

		FakeBuilding building;
		building.Type = &type;
		building.Owner = &owner;
		building.Health = 100;
		building.Location = CoordStruct{40 * 256, 40 * 256, 0};  // x + y = 80: inside

		InfantryTypeClass soldierType;
		soldierType.Occupier = true;
		FakeInfantry soldier;
		soldier.Type = &soldierType;
		soldier.Owner = &owner;

		Check("occupy: an occupier of the owner gets in", building.CanBeOccupiedBy(&soldier));
		Check("occupy: nobody is nobody", !building.CanBeOccupiedBy(nullptr));

		type.CanBeOccupied = false;
		Check("occupy: not a building of that kind", !building.CanBeOccupiedBy(&soldier));
		type.CanBeOccupied = true;

		building.CurrentMission = Mission::Construction;
		Check("occupy: not while it is built", !building.CanBeOccupiedBy(&soldier));
		building.CurrentMission = Mission::Selling;
		Check("occupy: not while it is sold", !building.CanBeOccupiedBy(&soldier));
		building.CurrentMission = Mission::Guard;

		building.Location = CoordStruct{20 * 256, 20 * 256, 0};  // x + y = 40: above the top edge
		Check("occupy: not outside the usable area", !building.CanBeOccupiedBy(&soldier));
		building.Location = CoordStruct{40 * 256, 40 * 256, 0};

		building.BeingWarpedOut = true;
		Check("occupy: not while warped out", !building.CanBeOccupiedBy(&soldier));
		building.BeingWarpedOut = false;

		soldier.Owner = &enemy;
		Check("occupy: not somebody else's building", !building.CanBeOccupiedBy(&soldier));
		neutralCountry.MultiplayPassive = true;
		owner.Type = &neutralCountry;
		Check("occupy: a passive country's building is open to all", building.CanBeOccupiedBy(&soldier));
		owner.Type = &country;
		soldier.Owner = &owner;

		FakeInfantry inside[3];
		building.Occupants.AddItem(&inside[0]);
		Check("occupy: room for a second", building.CanBeOccupiedBy(&soldier));
		building.Occupants.AddItem(&inside[1]);
		Check("occupy: full", !building.CanBeOccupiedBy(&soldier));
		building.Occupants.AddItem(&inside[2]);
		Check("occupy: over the limit counts as room (not-equal test)", building.CanBeOccupiedBy(&soldier));
		building.Occupants.Clear();

		building.Health = 25;
		Check("occupy: not into a building in the red", !building.CanBeOccupiedBy(&soldier));
		building.Health = 26;
		Check("occupy: yellow is fine", building.CanBeOccupiedBy(&soldier));
		building.Health = 100;

		soldier.MindControlledByAUnit = true;
		Check("occupy: not a mind controlled soldier", !building.CanBeOccupiedBy(&soldier));
		soldier.MindControlledByAUnit = false;

		// Assaulters
		soldierType.Occupier = false;
		Check("occupy: neither occupier nor assaulter", !building.CanBeOccupiedBy(&soldier));
		soldierType.Assaulter = true;
		soldier.Owner = &enemy;
		Check("assault: nothing to clear out of an empty building", !building.CanBeOccupiedBy(&soldier));
		building.Occupants.AddItem(&inside[0]);
		Check("assault: an enemy garrison", building.CanBeOccupiedBy(&soldier));
		soldier.Owner = &owner;
		Check("assault: not one's own garrison", !building.CanBeOccupiedBy(&soldier));
		building.Occupants.Clear();
	}

	// GetShapeNumber
	{
		BuildingTypeClass type;
		type.Strength = 100;
		type.TechLevel = 5;
		type.BuildingAnimFrame[0] = {0, 10, 1};
		type.BuildingAnimFrame[1] = {0, 3, 1};
		type.BuildingAnimFrame[2] = {3, 4, 1};
		type.BuildingAnimFrame[3] = {50, 50, 1};  // never looked at
		type.BuildingAnimFrame[4] = {2, 5, 1};
		type.BuildingAnimFrame[5] = {1, 2, 1};

		FakeBuilding building;
		building.Type = &type;
		building.Health = 100;
		building.Animation.Value = 4;
		building.LaserFenceFrame = 11;
		building.FirestormWallFrame = 12;

		// Construction (state 0)
		building.BState = 0;
		building.CurrentMission = Mission::Construction;
		Check("shape: the buildup frame", building.GetShapeNumber() == 4);
		building.CurrentMission = Mission::Selling;
		Check("shape: selling runs the buildup backward", building.GetShapeNumber() == 10 + 0 - 4 - 1);
		type.Gate = true;
		Check("shape: a gate being sold is reversed twice", building.GetShapeNumber() == 4);
		building.CurrentMission = Mission::Construction;
		Check("shape: a gate builds backward", building.GetShapeNumber() == 5);

		// A gate at rest
		building.BState = 1;
		type.GateStages = 6;
		Check("shape: a healthy gate", building.GetShapeNumber() == 0);
		building.Health = 50;
		Check("shape: a damaged gate", building.GetShapeNumber() == 7);
		building.Health = 100;
		type.Gate = false;

		// Fences come first
		type.FirestormWall = true;
		Check("shape: a firestorm wall's own frame", building.GetShapeNumber() == 12);
		type.LaserFence = true;
		Check("shape: a laser fence's own frame", building.GetShapeNumber() == 11);
		type.LaserFence = false;
		type.FirestormWall = false;

		// Plain buildings
		Check("shape: healthy and idle", building.GetShapeNumber() == 4);
		building.Health = 50;
		Check("shape: damaged and idle is the next frame", building.GetShapeNumber() == 5);
		building.BState = 2;
		// The ends are 3, 7, 7 and 3: the damaged set starts at frame 7.
		Check("shape: damaged and active follows the longest animation", building.GetShapeNumber() == 4 + 7);
		building.Health = 51;
		Check("shape: healthy and active", building.GetShapeNumber() == 4);

		// Garrisonable buildings
		type.CanBeOccupied = true;
		building.Health = 100;
		Check("shape: empty", building.GetShapeNumber() == 0);
		building.Health = 50;
		Check("shape: empty and yellow (TechLevel above 0)", building.GetShapeNumber() == 1);
		FakeInfantry soldier;
		building.Occupants.AddItem(&soldier);
		Check("shape: garrisoned and yellow", building.GetShapeNumber() == 3);
		building.Health = 100;
		Check("shape: garrisoned", building.GetShapeNumber() == 2);
		type.TechLevel = 0;
		building.Health = 50;
		Check("shape: yellow does not count without a TechLevel", building.GetShapeNumber() == 2);
		building.Health = 25;
		Check("shape: red does", building.GetShapeNumber() == 3);
		type.TechLevel = -1;
		Check("shape: no fourth frame for TechLevel -1", building.GetShapeNumber() == 1);
		building.Occupants.Clear();
		Check("shape: empty and red, TechLevel -1", building.GetShapeNumber() == 1);
	}

	RulesClass::Instance = savedRules;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
