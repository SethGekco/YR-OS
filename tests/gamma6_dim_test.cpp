// Library Gamma 6 (Ares 0.7): a deactivated voxel vehicle is dimmed by the
// first reason that holds: EMP (DeactivateDimEMP=, 0.8), no operator
// (DeactivateDimOperator=, 0.65), no power (DeactivateDimPowered=, 0.5);
// another reason keeps gamemd's half. Only an unpowered unit sparks. The
// hooks (UnitClass::Update's sparks, the voxel draw's light) are checked by
// the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestDim()
{
	static HouseTypeClass plainType;
	HouseClass & house = *new HouseClass; // kept
	house.Type = &plainType;
	house.PoweredUnitCenters = 0;
	UnitTypeClass & robot = *new UnitTypeClass("G6ROBOT"); // kept
	robot.PoweredUnit = true;
	UnitTypeClass & tank = *new UnitTypeClass("G6DIMTANK"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	unit.Owner = &house;
	CCINIClass ini;
	ini.WriteString("AudioVisual", "DeactivateDimPowered", "0.25");

	Library::Clear();
	Check("gamemd: half", Library::Gamma6::Deactivated_Light(&unit, 1001) == 500);
	Check("gamemd: sparks", !Library::Gamma6::No_Sparks(&unit));

	Library::Select(Library::Id::Gamma6);
	CCINIClass empty;
	Library::Read_General(&empty);
	Check("gamma6: no reason, gamemd's half", Library::Gamma6::Deactivated_Light(&unit, 1001) == 500);
	Check("gamma6: no reason, no sparks", Library::Gamma6::No_Sparks(&unit));
	unit.Type = &robot;
	Check("gamma6: unpowered, 0.5", Library::Gamma6::Deactivated_Light(&unit, 1000) == 500);
	Check("gamma6: unpowered, sparks", !Library::Gamma6::No_Sparks(&unit));
	unit.EMPLockRemaining = 30;
	Check("gamma6: EMP first, 0.8", Library::Gamma6::Deactivated_Light(&unit, 1000) == 800);
	Check("gamma6: unpowered under EMP still sparks", !Library::Gamma6::No_Sparks(&unit));
	unit.Type = &tank;
	Check("gamma6: EMP alone, no sparks", Library::Gamma6::No_Sparks(&unit));
	unit.EMPLockRemaining = 0;
	unit.Type = &robot;
	Library::Read_General(&ini);
	Check("gamma6: DeactivateDimPowered=", Library::Gamma6::Deactivated_Light(&unit, 1000) == 250);
	house.PoweredUnitCenters = 1;
	Check("gamma6: powered again, no reason", Library::Gamma6::Deactivated_Light(&unit, 1000) == 500
		&& Library::Gamma6::No_Sparks(&unit));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestDim();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
