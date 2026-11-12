#include "techno/technoclass.h"

#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

namespace {

constexpr int STRONGER = 1; // the ability indices (technotypeclass.h)
constexpr int FIREPOWER = 2;

} // namespace

// gamemd 0x6FDB80 TechnoClass::EstimateDamage(TechnoClass *, WeaponTypeClass *) (?)
int TechnoClass::EstimateDamage(TechnoClass * target, WeaponTypeClass * weapon)
{
	if (target == nullptr) {
		return 0;
	}
	int damage = weapon->Damage; // +0xA4
	if (weapon->IsSonic || weapon->UseFireParticles) { // +0x130, +0x129
		return 0;
	}
	if (damage <= 0) {
		return damage;
	}
	// fldl, fmull, fimull: the two multipliers first, then the damage.
	damage = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(Owner->FirepowerMultiplier, FirepowerMultiplier),
		static_cast<double>(damage))); // +0x21C, +0x188; +0x160
	// (The ability tests are HasAbility's, inlined: IsVeteran, IsElite and
	// slot 33 in the same order.)
	if (HasAbility(FIREPOWER)) { // +0x29E, +0x2B0
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), RulesClass::Instance->VeteranCombat)); // +0x670
	}
	// Quirk kept: the target's house is asked about this object's type,
	// and this object's ArmorMultiplier divides as well.
	double const amount = static_cast<double>(damage);
	double const armor = FPU::Chop_Multiply(target->Owner->GetArmorMultiplier(GetTechnoType()), ArmorMultiplier); // 0x50BD30; +0x158
	damage = FPU::Ftol(FPU::Chop_Divide(amount, armor));
	if (target->HasAbility(STRONGER)) { // +0x29D, +0x2AF
		damage = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(damage), RulesClass::Instance->VeteranArmor)); // +0x688
	}
	if (damage < 1) {
		damage = 1;
	}
	return MapClass::GetTotalDamage(damage, weapon->Warhead, target->GetType()->Armor, 0); // +0xAC; slot 34, +0x9C; 0x489180
}

// gamemd 0x709550 TechnoClass::PickDistributedFireTarget() (?)
void TechnoClass::PickDistributedFireTarget()
{
	if (CurrentTargets.Count == 0) { // +0x468
		AttackedTargets.Clear(); // +0x470, slot 3
		return;
	}
	// The attacked targets the last scan no longer lists are forgotten,
	// the last first.
	for (int i = AttackedTargets.Count - 1; i >= 0; --i) { // +0x480
		AbstractClass * const attacked = AttackedTargets.Items[i]; // +0x474
		bool listed = false;
		for (int j = 0; j < CurrentTargets.Count; ++j) {
			if (CurrentTargets.Items[j] == attacked) { // +0x45C
				listed = true;
				break;
			}
		}
		if (!listed) {
			AttackedTargets.RemoveItem(i);
		}
	}
	// The listed targets not attacked yet and their values; only looked
	// for when something was attacked.
	DynamicVectorClass<AbstractClass *> fresh;
	DynamicVectorClass<int> values;
	if (AttackedTargets.Count > 0) {
		for (int i = 0; i < CurrentTargets.Count; ++i) {
			AbstractClass * const candidate = CurrentTargets.Items[i];
			bool attacked = false;
			for (int j = 0; j < AttackedTargets.Count; ++j) {
				if (AttackedTargets.Items[j] == candidate) {
					attacked = true;
					break;
				}
			}
			if (attacked) {
				continue;
			}
			fresh.AddItem(candidate);
			values.AddItem(CurrentTargetThreatValues.Items[i]); // +0x444
		}
	}
	// The highest value above 0 wins; the first of equals.
	AbstractClass * best = nullptr;
	int bestValue = 0;
	if (fresh.Count == 0) {
		AttackedTargets.Clear();
		for (int i = 0; i < CurrentTargets.Count; ++i) {
			if (CurrentTargetThreatValues.Items[i] > bestValue) {
				bestValue = CurrentTargetThreatValues.Items[i];
				best = CurrentTargets.Items[i];
			}
		}
	} else {
		for (int i = 0; i < fresh.Count; ++i) {
			if (values.Items[i] > bestValue) {
				bestValue = values.Items[i];
				best = fresh.Items[i];
			}
		}
	}
	SetTarget(best); // slot 242
}
