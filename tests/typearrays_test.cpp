// VERIFIES 0x48DCD0 (TechnoTypeClass::GetByTypeAndIndex) over the four type
// arrays; also checks that BuildingTypeClass::ArrayItems / ArrayCount still
// read the vector they became references into. Expected values read off
// the pseudocode's switch.
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "types/technotypeclass.h"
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
	UnitTypeClass units[2];
	AircraftTypeClass aircraft[2];
	BuildingTypeClass buildings[2];
	InfantryTypeClass infantry[2];
	UnitTypeClass * unitItems[2] = {&units[0], &units[1]};
	AircraftTypeClass * aircraftItems[2] = {&aircraft[0], &aircraft[1]};
	BuildingTypeClass * buildingItems[2] = {&buildings[0], &buildings[1]};
	InfantryTypeClass * infantryItems[2] = {&infantry[0], &infantry[1]};
	UnitTypeClass::Array.SetCapacity(2, unitItems);
	UnitTypeClass::Array.Count = 2;
	AircraftTypeClass::Array.SetCapacity(2, aircraftItems);
	AircraftTypeClass::Array.Count = 2;
	BuildingTypeClass::Array.SetCapacity(2, buildingItems);
	BuildingTypeClass::Array.Count = 2;
	InfantryTypeClass::Array.SetCapacity(2, infantryItems);
	InfantryTypeClass::Array.Count = 2;

	Check("kinds", units[0].WhatAmI() == AbstractType::UnitType && aircraft[0].WhatAmI() == AbstractType::AircraftType
		&& infantry[0].WhatAmI() == AbstractType::InfantryType && buildings[0].WhatAmI() == AbstractType::BuildingType);
	Check("Unit and UnitType", TechnoTypeClass::GetByTypeAndIndex(AbstractType::Unit, 1) == &units[1]
		&& TechnoTypeClass::GetByTypeAndIndex(AbstractType::UnitType, 0) == &units[0]);
	Check("Aircraft and AircraftType", TechnoTypeClass::GetByTypeAndIndex(AbstractType::Aircraft, 0) == &aircraft[0]
		&& TechnoTypeClass::GetByTypeAndIndex(AbstractType::AircraftType, 1) == &aircraft[1]);
	Check("Building and BuildingType", TechnoTypeClass::GetByTypeAndIndex(AbstractType::Building, 1) == &buildings[1]
		&& TechnoTypeClass::GetByTypeAndIndex(AbstractType::BuildingType, 0) == &buildings[0]);
	Check("Infantry and InfantryType", TechnoTypeClass::GetByTypeAndIndex(AbstractType::Infantry, 0) == &infantry[0]
		&& TechnoTypeClass::GetByTypeAndIndex(AbstractType::InfantryType, 1) == &infantry[1]);
	Check("other kinds: null", TechnoTypeClass::GetByTypeAndIndex(AbstractType::Cell, 0) == nullptr
		&& TechnoTypeClass::GetByTypeAndIndex(AbstractType::Terrain, 0) == nullptr
		&& TechnoTypeClass::GetByTypeAndIndex(AbstractType::None, 0) == nullptr);
	Check("the building pair reads the vector", BuildingTypeClass::ArrayItems == buildingItems && BuildingTypeClass::ArrayCount == 2);
	BuildingTypeClass::ArrayCount = 1;
	Check("and writes it", BuildingTypeClass::Array.Count == 1);

	UnitTypeClass::Array.SetCapacity(0);
	AircraftTypeClass::Array.SetCapacity(0);
	BuildingTypeClass::Array.SetCapacity(0);
	InfantryTypeClass::Array.SetCapacity(0);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
