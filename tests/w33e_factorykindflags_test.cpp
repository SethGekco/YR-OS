// Wave 33e: HouseClass's factory kind flags. In FlagFactoryKind and
// SetFactoryKindFlag the infantry case has no break: after the infantry
// flag (+0x53D1) it goes on into the vehicles' case and sets the vehicles'
// flag (+0x53D2), or the ships' (+0x53D3) when naval. tools/oracle/match
// ran Begin_Production for infantry on a house with the vehicles' flag set
// (2026-12-08): the executable cleared it, the conversion kept it.
//
// VERIFIES 0x5005B0, VERIFIES 0x5007A0
#include "house/houseclass.h"

#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Expect(char const * what, int got, int want)
{
	if (got != want) {
		std::printf("FAIL %s: %d, expected %d\n", what, got, want);
		++failures;
	}
}

} // namespace

int main()
{
	RulesClass rules;
	RulesClass::Instance = &rules;
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;

	house.FlagFactoryKind(AbstractType::Infantry, false, 0);
	Expect("FlagFactoryKind infantry: infantry", house.InfantryType_53D1, 1);
	Expect("FlagFactoryKind infantry: vehicles", house.VehicleType_53D2, 1);
	Expect("FlagFactoryKind infantry: ships", house.ShipType_53D3, 0);
	house.FlagFactoryKind(AbstractType::InfantryType, true, 0);
	Expect("FlagFactoryKind naval infantry: ships", house.ShipType_53D3, 1);
	Expect("FlagFactoryKind infantry: aircraft untouched", house.AircraftType_53D0, 0);
	Expect("FlagFactoryKind infantry: buildings untouched", house.BuildingType_53D4, 0);

	house.SetFactoryKindFlag(AbstractType::Infantry, false, 0, false);
	Expect("SetFactoryKindFlag infantry: infantry", house.InfantryType_53D1, 0);
	Expect("SetFactoryKindFlag infantry: vehicles", house.VehicleType_53D2, 0);
	Expect("SetFactoryKindFlag infantry: ships kept", house.ShipType_53D3, 1);
	house.SetFactoryKindFlag(AbstractType::InfantryType, true, 0, false);
	Expect("SetFactoryKindFlag naval infantry: ships", house.ShipType_53D3, 0);

	// The vehicles' case alone leaves the infantry flag.
	house.InfantryType_53D1 = 1;
	house.SetFactoryKindFlag(AbstractType::Unit, false, 0, true);
	Expect("SetFactoryKindFlag unit: vehicles", house.VehicleType_53D2, 1);
	Expect("SetFactoryKindFlag unit: infantry kept", house.InfantryType_53D1, 1);

	if (failures == 0) {
		std::printf("w33e_factorykindflags: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
