// VERIFIES 0x71ABC0 (TemporalClass::LetGo). Expected values worked out by
// hand from the pseudocode.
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

bool Cleared(TemporalClass const & t)
{
	return t.Target == nullptr && t.PrevTemporal == nullptr && t.NextTemporal == nullptr && t.SourceSW == nullptr
		&& t.unknown_pointer_38 == nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	FakeTechno owner(AbstractType::Infantry);

	// Alone on a unit.
	{
		FakeTechno target(AbstractType::Unit);
		target.InLimbo = false;
		target.IsOnMap = true;
		target.BeingWarpedOut = true;
		TemporalClass weapon(&owner);
		weapon.Target = &target;
		weapon.unknown_pointer_38 = &owner;
		target.TemporalTargetingMe = &weapon;
		weapon.LetGo();
		Check("the target is released", !target.BeingWarpedOut && target.TemporalTargetingMe == nullptr);
		Check("and marked changed", target.NeedsRedraw);
		Check("the weapon cleared", Cleared(weapon));
	}

	// Alone on a building: its house rechecks, the building comes back.
	{
		HouseClass house;
		BuildingTypeClass type;
		FakeBuilding target;
		target.Type = &type;
		target.Owner = &house;
		target.InLimbo = false;
		target.IsOnMap = true;
		target.BeingWarpedOut = true;
		TemporalClass weapon(&owner);
		weapon.Target = &target;
		target.TemporalTargetingMe = &weapon;
		weapon.LetGo();
		Check("the house rechecks power and the tech tree", house.RecheckPower && house.RecheckTechTree);
		Check("the building is powered again", target.HasPower && !target.BeingWarpedOut && target.NeedsRedraw);
		Check("cleared", Cleared(weapon));
		Retire(target); // the destructor is real (tests/fakes.h)
	}

	// The last of a chain hands the target to the one before it.
	{
		FakeTechno target(AbstractType::Unit);
		target.BeingWarpedOut = true;
		TemporalClass helper(&owner);
		TemporalClass last(&owner);
		helper.NextTemporal = &last;
		last.PrevTemporal = &helper;
		last.Target = &target;
		helper.Target = &target;
		last.WarpRemaining = 40;
		target.TemporalTargetingMe = &last;
		last.LetGo();
		Check("the helper takes over", target.TemporalTargetingMe == &helper && helper.NextTemporal == nullptr
			&& helper.WarpRemaining == 40 && target.BeingWarpedOut);
		Check("the last one cleared", Cleared(last));
		Check("the helper keeps its target", helper.Target == &target);
	}

	// The head and a middle link are unlinked.
	{
		TemporalClass head(&owner);
		TemporalClass middle(&owner);
		TemporalClass last(&owner);
		head.NextTemporal = &middle;
		middle.PrevTemporal = &head;
		middle.NextTemporal = &last;
		last.PrevTemporal = &middle;
		middle.LetGo();
		Check("the middle one drops out", head.NextTemporal == &last && last.PrevTemporal == &head && Cleared(middle));
		head.LetGo();
		Check("the head drops out", last.PrevTemporal == nullptr && Cleared(head));
		last.LetGo();
		Check("alone without a target: just cleared", Cleared(last));
	}

	TemporalClass::Array.Clear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
