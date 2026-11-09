// VERIFIES 0x701140 (TechnoClass::CanBeRepaired), VERIFIES 0x70E140
// (GetWeapon), VERIFIES 0x70F850 (Guard), VERIFIES 0x709A30
// (SetDestination), VERIFIES 0x70E280 (DisguiseAs) and VERIFIES 0x7104A0
// (ExitedOpenTopped), plus the vtable-only IsIronCurtained (0x41BF40), Reveal
// (0x703850), IsBeingWarpedOut (0x70C5B0), GetLastFlightMapCoords (0x459DB0 /
// 0x41C150), SetLastFlightMapCoords (0x459DC0 / 0x41C160), IsStandingStill
// (0x426410 / 0x41C070) and GetOccupantCount (0x41BFD0). Expected values
// worked out by hand from the pseudocode and the disassembly.
#include "fakes.h"

#include "game/globals.h"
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
	UnitTypeClass type;
	type.Strength = 100;
	FakeTechno techno(AbstractType::Building);
	techno.TypePtr = &type;
	techno.Health = 50;

	// CanBeRepaired.
	Check("not Repairable", !techno.CanBeRepaired());
	type.Repairable = true;
	Check("Repairable and damaged", techno.CanBeRepaired());
	techno.Health = 100;
	Check("Repairable at full health: no", !techno.CanBeRepaired());
	techno.Health = 50;
	techno.Kind = AbstractType::Unit;
	Check("only buildings", !techno.CanBeRepaired());
	Check("ObjectClass's own answer is no", !techno.ObjectClass::CanBeRepaired());

	// GetWeapon.
	WeaponTypeClass normal0;
	WeaponTypeClass elite0;
	WeaponTypeClass normal1;
	type.Weapon[0].WeaponType = &normal0;
	type.Weapon[1].WeaponType = &normal1;
	type.EliteWeapon[0].WeaponType = &elite0;
	techno.Veterancy.Veterancy = 0.0f;
	Check("rookie: the type's weapon", techno.GetWeapon(0) == &type.Weapon[0] && techno.GetWeapon(1) == &type.Weapon[1]);
	Check("-1: none", techno.GetWeapon(-1) == nullptr);
	techno.Veterancy.Veterancy = 1.0f;
	Check("veteran: still the type's", techno.GetWeapon(0) == &type.Weapon[0]);
	techno.Veterancy.Veterancy = 2.0f;
	Check("elite: the elite weapon when it has a type", techno.GetWeapon(0) == &type.EliteWeapon[0]);
	Check("elite: the normal slot when the elite one is empty", techno.GetWeapon(1) == &type.Weapon[1]);
	Check("elite: an empty normal slot is still answered", techno.GetWeapon(2) == &type.Weapon[2]);
	Check("elite -1: none", techno.GetWeapon(-1) == nullptr);

	// Guard.
	AbstractClass * const something = &type;
	techno.ArchiveTarget = something;
	techno.CurrentMission = Mission::Attack;
	techno.Guard();
	Check("Guard clears the destination", techno.DestinationsSet == 1 && techno.LastDestinationSet == nullptr);
	Check("Guard clears the target", techno.TargetsSet == 1 && techno.LastTargetSet == nullptr);
	Check("Guard clears the archive target and forces the mission", techno.ArchiveTarget == nullptr
		&& techno.CurrentMission == Mission::Guard && techno.QueuedMission == Mission::None);

	// SetDestination: TechnoClass's own body does nothing.
	techno.TechnoClass::SetDestination(something, true);
	Check("TechnoClass::SetDestination is a no-op", techno.DestinationsSet == 1 && techno.ArchiveTarget == nullptr);

	// DisguiseAs.
	Unsorted::CurrentFrame = 55;
	techno.DisguiseAs(nullptr);
	Check("no target: only the radar flash", !techno.Disguised && techno.DisguiseCreationFrame == 0 && techno.RadarFlashes == 1);
	techno.DisguiseAs(something);
	Check("a target: disguised now", techno.Disguised && techno.DisguiseCreationFrame == 55 && techno.RadarFlashes == 2);

	// ExitedOpenTopped.
	FakeTechno passenger(AbstractType::Infantry);
	passenger.InOpenToppedTransport = true;
	techno.ExitedOpenTopped(&passenger);
	Check("the passenger is no longer riding", !passenger.InOpenToppedTransport);
	techno.ExitedOpenTopped(nullptr);

	// IsIronCurtained: frames left on the timer.
	Check("no curtain", !techno.IsIronCurtained());
	techno.IronCurtainTimer.StartTime = -1;
	techno.IronCurtainTimer.TimeLeft = 3;
	Check("a stopped timer with time left counts", techno.IsIronCurtained());
	techno.IronCurtainTimer.StartTime = 100;
	techno.IronCurtainTimer.TimeLeft = 10;
	Unsorted::CurrentFrame = 105;
	Check("running, half spent", techno.IsIronCurtained());
	Unsorted::CurrentFrame = 110;
	Check("running, spent", !techno.IsIronCurtained());
	Unsorted::CurrentFrame = 115;
	Check("running, over", !techno.IsIronCurtained());
	Check("ObjectClass's own answer is no", !techno.ObjectClass::IsIronCurtained());

	// Reveal uncloaks; IsBeingWarpedOut reads the flag.
	techno.Reveal();
	Check("Reveal uncloaks", techno.Uncloaks == 1);
	Check("not warped", !techno.IsBeingWarpedOut());
	techno.BeingWarpedOut = true;
	Check("warped", techno.IsBeingWarpedOut() && !techno.ObjectClass::IsBeingWarpedOut());

	// Flight coordinates and standing still: TechnoClass against FootClass.
	CellStruct cell{5, 6};
	techno.SetLastFlightMapCoords(CellStruct{9, 9});
	Check("a bare techno keeps no flight cell", techno.GetLastFlightMapCoords(&cell) == &cell && cell.X == 0 && cell.Y == 0);
	FakeFoot foot;
	foot.SetLastFlightMapCoords(CellStruct{9, 8});
	Check("a foot does", foot.GetLastFlightMapCoords(&cell) == &cell && cell.X == 9 && cell.Y == 8
		&& foot.LastFlightMapCoords.X == 9);
	Check("a bare techno always stands still", techno.IsStandingStill());
	Check("a foot stands still when frozen", !foot.IsStandingStill());
	foot.FrozenStill = true;
	Check("frozen", foot.IsStandingStill());
	Check("no occupants", techno.GetOccupantCount() == 0);
	Check("not a factory", !techno.IsUnitFactory());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
