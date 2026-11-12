// VERIFIES 0x71A4E0 (TemporalClass::TemporalClass), VERIFIES 0x71ADE0
// (Detach), VERIFIES 0x71AB10 (GetWarpPerStep) and VERIFIES 0x71B1A0
// (WhatAmI). Expected values worked out by hand from the pseudocode.
#include "fakes.h"
#include "w13a_lastingrules.h"

#include "game/globals.h"
#include "temporal/temporalclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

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
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	Unsorted::CurrentFrame = 77;
	UnitTypeClass type;
	WeaponTypeClass weapon;
	weapon.Damage = 25;
	type.Weapon[0].WeaponType = &weapon;
	FakeTechno owner;
	owner.TypePtr = &type;

	TemporalClass first(&owner);
	Check("constructor", first.Owner == &owner && first.Target == nullptr && first.LifeTimer.StartTime == 77
		&& first.LifeTimer.TimeLeft == 0 && first.NextTemporal == nullptr && first.PrevTemporal == nullptr
		&& first.WarpRemaining == 0 && first.WarpPerStep == 0 && first.SourceSW == nullptr);
	Check("in the array", TemporalClass::Array.Count == 1 && TemporalClass::Array.Items[0] == &first);
	Check("kind", first.WhatAmI() == AbstractType::Temporal);

	// GetWarpPerStep: the owner's weapon, plus the chain before it.
	Check("warp per step alone", first.GetWarpPerStep() == 25 && first.WarpPerStep == 25);
	UnitTypeClass helperType;
	WeaponTypeClass helperWeapon;
	helperWeapon.Damage = 10;
	helperType.Weapon[0].WeaponType = &helperWeapon;
	FakeTechno helperOwner;
	helperOwner.TypePtr = &helperType;
	TemporalClass helper(&helperOwner);
	first.PrevTemporal = &helper;
	helper.NextTemporal = &first;
	Check("with a helper before it", first.GetWarpPerStep() == 35 && helper.WarpPerStep == 10);
	Check("the recursion stops at 51 helpers deep", first.GetWarpPerStep(0x33) == 25 && first.GetWarpPerStep(0x32) == 35);

	// Detach: the target is let go, the neighbours detach too.
	FakeTechno target;
	target.BeingWarpedOut = true;
	target.TemporalTargetingMe = &first;
	first.Target = &target;
	helper.Target = &target;
	first.SourceSW = reinterpret_cast<SuperClass *>(0x10);
	first.Detach();
	Check("target released", !target.BeingWarpedOut && target.TemporalTargetingMe == nullptr);
	Check("chain cleared", first.Target == nullptr && first.PrevTemporal == nullptr && first.NextTemporal == nullptr
		&& first.SourceSW == nullptr && helper.Target == nullptr && helper.NextTemporal == nullptr);
	// A weapon without a target detaches quietly (the original writes through null).
	TemporalClass lone(&owner);
	lone.Detach();
	Check("no target: no crash", lone.Target == nullptr);

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
