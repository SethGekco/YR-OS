// VERIFIES 0x6FB080 (TechnoClass::StartReloading), VERIFIES 0x70E2B0
// (IronCurtain), VERIFIES 0x70C5C0 (IsWarpingIn), VERIFIES 0x70C5D0
// (IsWarpingSomethingOut), VERIFIES 0x701120 (IsArmed), VERIFIES 0x41BF30
// (IsEngineer), VERIFIES 0x41BFB0 (CanOccupyFire), VERIFIES 0x70F110
// (RefreshMegaMission), VERIFIES 0x70DC60 (HasMultipleTurrets) and VERIFIES
// 0x6F3820 (SelectNavalTargeting). Expected values worked out by hand from
// the pseudocode.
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
	UnitTypeClass type;
	FakeTechno techno(AbstractType::Unit);
	techno.TypePtr = &type;
	Unsorted::CurrentFrame = 200;

	// StartReloading.
	type.Ammo = 5;
	type.EmptyReload = 30;
	type.Reload = 40;
	type.ReloadIncrement = 3;
	type.PipWrap = 0;
	techno.Ammo = 0;
	techno.StartReloading();
	Check("empty magazine: EmptyReload", techno.ReloadTimer.StartTime == 200 && techno.ReloadTimer.TimeLeft == 30);
	type.EmptyReload = -1;
	techno.StartReloading();
	Check("no EmptyReload: one unit", techno.ReloadTimer.TimeLeft == 43);
	techno.Ammo = 3;
	type.PipWrap = 2;
	techno.StartReloading();
	Check("3 of 5 in pairs: one unit", techno.ReloadTimer.TimeLeft == 43);
	techno.Ammo = 4;
	techno.StartReloading();
	Check("4 of 5 in pairs: two units squared", techno.ReloadTimer.TimeLeft == 40 + 3 * 4);
	techno.Ammo = 5;
	techno.ReloadTimer.TimeLeft = 7;
	techno.StartReloading();
	Check("full: untouched", techno.ReloadTimer.TimeLeft == 7);

	// IronCurtain.
	techno.IronTintStage = 4;
	techno.IronCurtain(90, nullptr, false);
	Check("curtain", techno.IronCurtainTimer.StartTime == 200 && techno.IronCurtainTimer.TimeLeft == 90
		&& techno.IronTintStage == 0 && techno.ForceShielded == 0 && techno.IsIronCurtained());
	techno.IronCurtain(5, nullptr, true);
	Check("force shield", techno.ForceShielded == 1 && techno.IronCurtainTimer.TimeLeft == 5);

	// Warping.
	Check("not warping", !techno.IsWarpingIn() && !techno.IsWarpingSomethingOut());
	techno.WarpingOut = true;
	Check("warping in", techno.IsWarpingIn());
	TemporalClass temporal;
	techno.TemporalImUsing = &temporal;
	Check("a temporal weapon without a target warps nothing out", !techno.IsWarpingSomethingOut());
	FakeTechno victim;
	temporal.Target = &victim;
	Check("with a target it does", techno.IsWarpingSomethingOut());
	// The destructor would delete the temporal weapon on the stack.
	techno.TemporalImUsing = nullptr;

	// IsArmed through the (now virtual) turret weapon.
	Check("unarmed", !techno.IsArmed());
	WeaponTypeClass weapon;
	type.Weapon[0].WeaponType = &weapon;
	Check("armed", techno.IsArmed() && techno.GetTurretWeapon() == &type.Weapon[0]);
	type.TurretCount = 2;
	techno.CurrentWeaponNumber = 1;
	Check("multi-turret: the current weapon", techno.HasMultipleTurrets() && techno.GetTurretWeapon() == &type.Weapon[1] && !techno.IsArmed());
	type.TurretCount = 0;

	// The constant slots.
	Check("constants", !techno.IsEngineer() && !techno.CanOccupyFire() && !techno.RefreshMegaMission());

	// SelectNavalTargeting.
	UnitTypeClass targetType;
	FakeTechno target(AbstractType::Unit);
	target.TypePtr = &targetType;
	// The constructors that set the flags are not converted; a techno
	// carries Techno | Object.
	target.AbstractFlags = 0x3;
	Check("no target: -1", techno.SelectNavalTargeting(nullptr) == -1);
	Check("a non-techno: -1", techno.SelectNavalTargeting(&type) == -1);
	type.NavalTargeting = 0; // Underwater_Never
	Check("never: surface target primary", techno.SelectNavalTargeting(&target) == 0);
	targetType.Underwater = true;
	Check("never: uncloaked submarine primary", techno.SelectNavalTargeting(&target) == 0);
	target.CloakState = 2;
	Check("never: cloaked submarine none", techno.SelectNavalTargeting(&target) == -1);
	type.NavalTargeting = 1; // Underwater_Secondary
	Check("secondary: submarine 1", techno.SelectNavalTargeting(&target) == 1);
	targetType.Underwater = false;
	Check("secondary: surface 0", techno.SelectNavalTargeting(&target) == 0);
	type.NavalTargeting = 2; // Underwater_Only
	Check("only: surface none", techno.SelectNavalTargeting(&target) == -1);
	targetType.Underwater = true;
	Check("only: submarine 0", techno.SelectNavalTargeting(&target) == 0);
	type.NavalTargeting = 3; // Organic_Secondary
	Check("organic: a tank 0", techno.SelectNavalTargeting(&target) == 0);
	targetType.Unnatural = true;
	Check("organic: unnatural 1", techno.SelectNavalTargeting(&target) == 1);
	targetType.Unnatural = false;
	targetType.Organic = true;
	Check("organic: organic 1", techno.SelectNavalTargeting(&target) == 1);
	type.NavalTargeting = 4; // Seal_Special
	Check("seal: organic 0", techno.SelectNavalTargeting(&target) == 0);
	targetType.Organic = false;
	targetType.SpeedType = 3;
	Check("seal: amphibious 0", techno.SelectNavalTargeting(&target) == 0);
	targetType.SpeedType = 4;
	Check("seal: the rest 1", techno.SelectNavalTargeting(&target) == 1);
	type.NavalTargeting = 5; // Naval_All
	Check("all: 0", techno.SelectNavalTargeting(&target) == 0);
	type.NavalTargeting = 6; // Naval_None
	Check("none: -1", techno.SelectNavalTargeting(&target) == -1);
	type.NavalTargeting = 7; // Naval_Primary
	Check("primary: 0", techno.SelectNavalTargeting(&target) == 0);

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
