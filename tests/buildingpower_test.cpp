// VERIFIES 0x452630 (BuildingClass::CanBeRepaired), VERIFIES 0x44E880
// (GetPowerDrain) and VERIFIES 0x465D40 (BuildingTypeClass::IsVehicle), plus
// the vtable-only BuildingClass slots IsStrange (0x457620), GetType
// (0x459EE0), GetUIName (0x459ED0), GetRenderCoords (0x459EF0),
// ReadyToNextMission (0x454250) and GetOccupantCount (0x4581F0). Expected
// values worked out by hand from the pseudocode and the disassembly.
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include "w12a_typerules.h"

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
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	BuildingTypeClass type;
	UnitTypeClass tank;
	FakeBuilding building;
	building.Type = &type;

	// IsVehicle.
	Check("no UndeploysInto: not a vehicle", !type.IsVehicle());
	type.UndeploysInto = &tank;
	Check("1x1 with UndeploysInto: a vehicle", type.IsVehicle());
	type.Shape = Foundation::_2x2;
	Check("2x2: not", !type.IsVehicle());
	type.Shape = Foundation::_1x2;
	Check("1x2: not", !type.IsVehicle());
	type.Shape = Foundation::_1x1;
	Check("IsStrange is the type's IsVehicle", building.IsStrange());
	type.UndeploysInto = nullptr;
	Check("IsStrange, plain building", !building.IsStrange());

	// CanBeRepaired.
	type.Strength = 100;
	type.Repairable = true;
	building.Health = 0;
	Check("no health: no", !building.CanBeRepaired());
	building.Health = 50;
	Check("not ClickRepairable: no", !building.CanBeRepaired());
	type.ClickRepairable = true;
	type.UndeploysInto = &tank;
	Check("a deployed vehicle: no", !building.CanBeRepaired());
	type.UndeploysInto = nullptr;
	Check("damaged, repairable: yes", building.CanBeRepaired());
	building.Health = 100;
	Check("at full health: no (TechnoClass's test)", !building.CanBeRepaired());
	building.Health = 50;
	type.Repairable = false;
	Check("not Repairable: no (TechnoClass's test)", !building.CanBeRepaired());

	// GetPowerDrain.
	type.Drain = 50;
	type.ExtraPowerDrain = 20;
	BuildingTypeClass upgradeA;
	BuildingTypeClass upgradeB;
	upgradeA.Drain = 30;
	upgradeB.Drain = 5;
	Check("unpowered: nothing", building.GetPowerDrain() == 0);
	building.HasPower = true;
	Check("the type's drain", building.GetPowerDrain() == 50);
	building.HasExtraPowerDrain = true;
	Check("plus the extra drain", building.GetPowerDrain() == 70);
	building.Upgrades[0] = &upgradeA;
	building.Upgrades[2] = &upgradeB;
	Check("upgrades count only once upgraded", building.GetPowerDrain() == 70);
	building.UpgradeLevel = 1;
	Check("plus the upgrades' drain", building.GetPowerDrain() == 105);
	building.BeingWarpedOut = true;
	Check("being warped out: nothing", building.GetPowerDrain() == 0);
	building.BeingWarpedOut = false;

	// The other vtable-only slots.
	static WideChar const name[] = u"Barracks";
	type.UIName = name;
	Check("GetType", building.GetType() == &type && building.GetTechnoType() == &type);
	Check("GetUIName is the type's", building.BuildingClass::GetUIName() == name);
	building.Location = CoordStruct{1000, 2000, 30};
	CoordStruct render;
	Check("GetRenderCoords is half a cell up and left", building.GetRenderCoords(&render) == &render
		&& render.X == 872 && render.Y == 1872 && render.Z == 30);
	Check("ReadyToNextMission is IsReadyToCommence", !building.BuildingClass::ReadyToNextMission());
	building.IsReadyToCommence = true;
	Check("ready to commence", building.BuildingClass::ReadyToNextMission());
	building.Occupants.Count = 3;
	Check("GetOccupantCount", building.GetOccupantCount() == 3);
	Check("kind", building.WhatAmI() == AbstractType::Building);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
