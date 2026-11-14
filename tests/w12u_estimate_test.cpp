// TechnoClass::EstimateDamage and PickDistributedFireTarget: what a shot
// is expected to do, and a DistributedFire object's choice of target
// (wave 12b, upper range).
// VERIFIES 0x6FDB80
// VERIFIES 0x709550
//
// Expected values by hand from the disassembly. The world is the 16 x 16
// one of wave 10a; the objects are the fakes of tests/fakes.h, whose
// SetTarget (slot 242) records what it was told.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

struct Fixture
{
	Fixture()
	{
		country.ArmorUnitsMult = 2.0f;
		country.ArmorInfantryMult = 4.0f;
		me.Type = &country;
		them.Type = &country;
		me.ArrayIndex = 0;
		them.ArrayIndex = 1;
		me.FirepowerMultiplier = 1.5;
		for (double & verses : half->Verses) {
			verses = 0.5;
		}
		for (double & verses : whole->Verses) {
			verses = 1.0;
		}
		gun->Damage = 40;
		gun->Warhead = half;
		RulesClass & rules = *RulesClass::Instance;
		rules.MaxDamage = 10000;
		rules.VeteranCombat = 1.25;
		rules.VeteranArmor = 1.5;
	}
	HouseTypeClass country;
	HouseClass me;
	HouseClass them;
	UnitTypeClass * tank = new UnitTypeClass;
	InfantryTypeClass * rifle = new InfantryTypeClass;
	WarheadTypeClass * half = new WarheadTypeClass;
	WarheadTypeClass * whole = new WarheadTypeClass;
	WeaponTypeClass * gun = new WeaponTypeClass;
};

Fixture * fx = nullptr;

void TestEstimate()
{
	FakeUnit firer;
	firer.Owner = &fx->me;
	firer.Type = fx->tank;
	FakeUnit target;
	target.Owner = &fx->them;
	target.Type = fx->tank;
	WeaponTypeClass & gun = *fx->gun;

	// 40 x 1.5 x 1.0 = 60; / (2.0 x 1.0) = 30; x 0.5 = 15.
	Check("estimate: firepower, armor, warhead", firer.EstimateDamage(&target, &gun) == 15);
	// FIREPOWER: 60 x 1.25 = 75; / 2 = 37; x 0.5 = 18.
	firer.Veterancy.Veterancy = 1.0f;
	fx->tank->VeteranAbilities.Flags[2] = true;
	Check("estimate: FIREPOWER", firer.EstimateDamage(&target, &gun) == 18);
	fx->tank->VeteranAbilities.Flags[2] = false;
	firer.Veterancy.Veterancy = 0.0f;
	// The target's STRONGER: 30 / 1.5 = 20; x 0.5 = 10.
	target.Veterancy.Veterancy = 2.0f;
	fx->tank->EliteAbilities.Flags[1] = true;
	Check("estimate: the target's STRONGER", firer.EstimateDamage(&target, &gun) == 10);
	fx->tank->EliteAbilities.Flags[1] = false;
	target.Veterancy.Veterancy = 0.0f;
	// Quirk: an infantry target's house is asked about the firer's (unit)
	// type: 60 / 2.0, not / 4.0.
	FakeInfantry soldier;
	soldier.Owner = &fx->them;
	soldier.Type = fx->rifle;
	Check("estimate: the firer's type's armor multiplier", firer.EstimateDamage(&soldier, &gun) == 15);
	// Quirk: the firer's own ArmorMultiplier divides: 60 / 3 = 20; 10.
	firer.ArmorMultiplier = 1.5;
	Check("estimate: the firer's ArmorMultiplier", firer.EstimateDamage(&target, &gun) == 10);
	firer.ArmorMultiplier = 1.0;
	// At least 1 before the warhead: 1 x 1.5 = 1; / 2 = 0; 1.
	WeaponTypeClass weak;
	weak.Damage = 1;
	weak.Warhead = fx->whole;
	Check("estimate: at least 1", firer.EstimateDamage(&target, &weak) == 1);
	// Nothing for no target, a sonic or fire-particle weapon; a Damage of
	// 0 or less as it is.
	Check("estimate: no target", firer.EstimateDamage(nullptr, &gun) == 0);
	gun.IsSonic = true;
	Check("estimate: sonic", firer.EstimateDamage(&target, &gun) == 0);
	gun.IsSonic = false;
	gun.UseFireParticles = true;
	Check("estimate: fire particles", firer.EstimateDamage(&target, &gun) == 0);
	gun.UseFireParticles = false;
	weak.Damage = 0;
	Check("estimate: no damage", firer.EstimateDamage(&target, &weak) == 0);
	weak.Damage = -5;
	Check("estimate: healing as it is", firer.EstimateDamage(&target, &weak) == -5);
}

void List(FakeUnit & firer, std::initializer_list<AbstractClass *> targets, std::initializer_list<int> values,
	std::initializer_list<AbstractClass *> attacked)
{
	firer.CurrentTargets.Clear();
	firer.CurrentTargetThreatValues.Clear();
	firer.AttackedTargets.Clear();
	for (AbstractClass * target : targets) {
		firer.CurrentTargets.AddItem(target);
	}
	for (int value : values) {
		firer.CurrentTargetThreatValues.AddItem(value);
	}
	for (AbstractClass * target : attacked) {
		firer.AttackedTargets.AddItem(target);
	}
}

void TestDistributed()
{
	FakeUnit firer;
	firer.Owner = &fx->me;
	firer.Type = fx->tank;
	FakeUnit a, b, c, gone;

	// b was attacked, gone no longer listed: the best of a and c.
	List(firer, {&a, &b, &c}, {5, 9, 7}, {&b, &gone});
	firer.PickDistributedFireTarget();
	Check("distributed: the best not yet attacked", firer.TargetsSet == 1 && firer.LastTargetSet == &c);
	Check("distributed: the unlisted forgotten", firer.AttackedTargets.Count == 1 && firer.AttackedTargets.Items[0] == &b);

	// Every listed target attacked: the list starts over, the best of all.
	List(firer, {&a, &b, &c}, {5, 9, 7}, {&c, &a, &b});
	firer.PickDistributedFireTarget();
	Check("distributed: all attacked, the best of all", firer.TargetsSet == 2 && firer.LastTargetSet == &b
		&& firer.AttackedTargets.Count == 0);

	// Nothing attacked yet: the best of all.
	List(firer, {&a, &b, &c}, {5, 9, 9}, {});
	firer.PickDistributedFireTarget();
	Check("distributed: nothing attacked, the first best", firer.TargetsSet == 3 && firer.LastTargetSet == &b);

	// Values of 0 or less: no target.
	List(firer, {&a, &b}, {0, -3}, {&gone});
	firer.PickDistributedFireTarget();
	Check("distributed: nothing above 0", firer.TargetsSet == 4 && firer.LastTargetSet == nullptr
		&& firer.AttackedTargets.Count == 0);

	// Fresh targets only of value 0: no target, the attacked list kept.
	List(firer, {&a, &b}, {0, 4}, {&b});
	firer.PickDistributedFireTarget();
	Check("distributed: a fresh target of value 0", firer.TargetsSet == 5 && firer.LastTargetSet == nullptr
		&& firer.AttackedTargets.Count == 1);

	// Nothing listed: the attacked list emptied, no target set.
	List(firer, {}, {}, {&a});
	firer.PickDistributedFireTarget();
	Check("distributed: nothing listed", firer.TargetsSet == 5 && firer.AttackedTargets.Count == 0);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	static Fixture fixture;
	fx = &fixture;
	TestEstimate();
	TestDistributed();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
