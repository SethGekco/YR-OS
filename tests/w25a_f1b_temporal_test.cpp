// The temporal weapon's release of its target without a caller (wave 25a,
// fork 1 second batch): TemporalClass::ReleaseTarget. Expected values by
// hand from the disassembly: LetGo's steps for a target held alone, with
// nothing of the weapon itself changed. Laid out as the LetGo test
// (tests/temporalletgo_test.cpp).
// VERIFIES 0x71ACD0
#include "fakes.h"
#include "w12a_typerules.h"
#include "buildingtype/buildingtypeclass.h"
#include "temporal/temporalclass.h"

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

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	FakeTechno owner(AbstractType::Infantry);
	// No target: nothing at all.
	{
		TemporalClass weapon(&owner);
		TemporalClass helper(&owner);
		weapon.PrevTemporal = &helper;
		weapon.unknown_pointer_38 = &owner;
		weapon.ReleaseTarget();
		Check("no target: nothing", weapon.Target == nullptr && weapon.PrevTemporal == &helper
			&& weapon.unknown_pointer_38 == &owner);
	}
	// A unit: released and marked changed; the weapon keeps everything.
	{
		FakeTechno target(AbstractType::Unit);
		target.InLimbo = false;
		target.IsOnMap = true;
		target.BeingWarpedOut = true;
		TemporalClass weapon(&owner);
		TemporalClass helper(&owner);
		weapon.Target = &target;
		weapon.PrevTemporal = &helper;
		weapon.unknown_pointer_38 = &owner;
		weapon.WarpRemaining = 40;
		target.TemporalTargetingMe = &weapon;
		weapon.ReleaseTarget();
		Check("unit: released", !target.BeingWarpedOut && target.TemporalTargetingMe == nullptr);
		Check("unit: marked changed", target.NeedsRedraw);
		Check("unit: the weapon kept", weapon.Target == &target && weapon.PrevTemporal == &helper
			&& weapon.unknown_pointer_38 == &owner && weapon.WarpRemaining == 40);
		Check("unit: the helper untouched", helper.NextTemporal == nullptr && helper.Target == nullptr);
		// Released twice: the same again.
		target.NeedsRedraw = false;
		weapon.ReleaseTarget();
		Check("unit: again", target.NeedsRedraw && target.TemporalTargetingMe == nullptr);
	}
	// A building: its house rechecks power and the tech tree, the building
	// comes back powered.
	{
		HouseClass house;
		BuildingTypeClass type;
		FakeBuilding target;
		target.Type = &type;
		target.Owner = &house;
		target.InLimbo = false;
		target.IsOnMap = true;
		target.BeingWarpedOut = true;
		house.RecheckPower = false;
		house.RecheckTechTree = false;
		TemporalClass weapon(&owner);
		weapon.Target = &target;
		target.TemporalTargetingMe = &weapon;
		weapon.ReleaseTarget();
		Check("building: the house rechecks", house.RecheckPower && house.RecheckTechTree);
		Check("building: powered again", target.HasPower && !target.BeingWarpedOut && target.NeedsRedraw
			&& target.TemporalTargetingMe == nullptr);
		Check("building: the weapon kept", weapon.Target == &target);
		weapon.Target = nullptr;
		Retire(target); // the destructor is real (tests/fakes.h)
	}
	TemporalClass::Array.Clear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
