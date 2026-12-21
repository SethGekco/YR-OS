#include "techno/technoclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "bullettype/bullettypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "mission/missioncontrolclass.h"
#include "planning/planningtokenclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 AttachEffect.FirepowerMultiplier= (Ares 0.4).
		damage = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(FPU::Chop_Multiply(Owner->FirepowerMultiplier,
			FirepowerMultiplier), Library::Gamma4::Effect_Firepower(this)), static_cast<double>(damage)));
	} else {
		damage = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(Owner->FirepowerMultiplier, FirepowerMultiplier),
			static_cast<double>(damage))); // +0x21C, +0x188; +0x160
	}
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 AttachEffect.ArmorMultiplier= (Ares 0.4): the
		// target's (gamemd's quirk above kept).
		// Delta4 ArmorMultiplier= (Phobos 0.4), by the warhead.
		double const effect = FPU::Chop_Multiply(Library::Gamma4::Effect_Armor(target),
			Library::Delta4::Attached_Armor(target, weapon->Warhead));
		if (effect != 1.0) {
			damage = FPU::Ftol(FPU::Chop_Divide(amount, FPU::Chop_Multiply(armor, effect)));
		}
	}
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

// gamemd 0x707F60 TechnoClass::IsInSameZoneAsCoords(CoordStruct const &)
bool TechnoClass::IsInSameZoneAsCoords(CoordStruct const & coords)
{
	int const zone = GetTechnoType()->MovementZone; // slot 33; +0x5B4
	if (zone == -1) {
		return true;
	}
	if (coords.X == 0 && coords.Y == 0 && coords.Z == 0) { // 0xB0EA90
		return true;
	}
	// (Signed division by 256, toward zero.)
	CellStruct const there{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	CoordStruct buffer;
	CoordStruct const * const mine = GetDestination(&buffer, nullptr); // slot 19
	CellStruct const here{static_cast<short>(mine->X / 256), static_cast<short>(mine->Y / 256)};
	bool const mayLeave = vt_entry_320(); // slot 200
	bool const thereOnBridge = (MapClass::Instance.GetCellAt(there)->Flags & 0x100u) != 0; // +0x140: a bridge head
	bool const hereOnBridge = IsOnBridge(nullptr); // slot 47
	return MapClass::Instance.AreCellsInSameZone(&here, &there, zone, hereOnBridge, thereOnBridge, mayLeave);
}

// gamemd 0x709820 TechnoClass::TargetAndEstimateDamage(CoordStruct *, unsigned)
bool TechnoClass::TargetAndEstimateDamage(CoordStruct * coords, unsigned threat)
{
	unknown_4FC = static_cast<unsigned>(Unsorted::CurrentFrame); // +0x4FC; 0xA8ED84
	int const extra = ScenarioClass::Instance->Random.RandomRanged(0, 2); // 0xA8B230, +0x218; 0x65C7E0
	int delay = CurrentMission == Mission::Area_Guard // +0xAC
		? RulesClass::Instance->GuardAreaTargetingDelay  // +0xE04
		: RulesClass::Instance->NormalTargetingDelay;    // +0xE08
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5): the AI/Player, normal, area guard
		// and attack move delays of the techno or [General].
		delay = Library::Delta6::Scan_Delay(this, delay);
	}
	// The original also stores a stale stack word into the timer's Clock;
	// the Clock is left alone here.
	TargetingTimer.Start(delay + extra); // +0x180
	if (Target != nullptr && (ShouldLoseTargetNow & 0xFFu) != 0) { // +0x2B4; +0x50C, a byte test
		int const error = GetFireError(Target, SelectWeapon(Target), true); // slots 240, 185
		if (error == 6) { // CANT
			if (SpawnManager != nullptr) { // +0x2D0
				SpawnManager->ResetTarget(); // 0x6B7BB0
			} else {
				SetTarget(nullptr); // slot 242
			}
		} else if (error == 5 || error == 8) { // ILLEGAL, RANGE
			SetTarget(nullptr);
		}
	}
	if (Target == nullptr) {
		AbstractClass * const found = GreatestThreat(threat & 3u, coords, false); // slot 241
		if (GetTechnoType()->DistributedFire) { // slot 33; +0x6B0
			PickDistributedFireTarget(); // 0x709550
		} else {
			if (found != nullptr) {
				SetTarget(found);
			}
			int const weaponIndex = SelectWeapon(Target); // slot 185
			// Only a techno has its health estimated.
			TechnoClass * const techno = found != nullptr
					&& (found->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
				? static_cast<TechnoClass *>(found) : nullptr;
			WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
			if (techno != nullptr && weapon != nullptr && !weapon->Projectile->Inaccurate) { // +0xA0, +0x2A2
				techno->EstimatedHealth -= EstimateDamage(techno, weapon); // +0x70; 0x6FDB80
			}
		}
	}
	return Target != nullptr;
}

// gamemd 0x709290 TechnoClass::ShouldLookForTarget() const (?)
bool TechnoClass::ShouldLookForTarget() const
{
	TechnoClass * const self = const_cast<TechnoClass *>(this);
	bool const isFoot = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14
	FootClass const * const foot = isFoot ? static_cast<FootClass const *>(this) : nullptr;
	// A computer house's foot in an aggressive team on the move looks at
	// once, whatever else holds.
	if (Target == nullptr && !Owner->IsControlledByHuman() && foot != nullptr && foot->Team != nullptr) { // +0x2B4; +0x21C, 0x50B730; +0x5D4
		TeamTypeClass const * const teamType = foot->Team->Type; // +0x24
		if (!teamType->Suicide && teamType->Aggressive && CurrentMission == Mission::Move) { // +0xAF, +0xAD; +0xAC
			return true;
		}
	}
	if (!CanPassiveAcquireTargets()) { // 0x7091D0
		return false;
	}
	if (CurrentMission == Mission::Move) {
		if (GetTechnoType()->BalloonHover) { // slot 33; +0xD6A
			if (foot == nullptr) {
				return false;
			}
			if (foot->Destination == GetCell()) { // +0x5A4; slot 111
				if (PlanningToken == nullptr || PlanningToken->GetNodeCount() <= 0) { // +0x514; 0x636DC0
					return true;
				}
			}
		}
		if (CurrentMission == Mission::Move && WhatAmI() == AbstractType::Unit // slot 11
			&& static_cast<UnitClass const *>(this)->Type->IsSimpleDeployer) { // +0x6C4; +0xE13
			// The foot cast again (a unit always is one).
			if (foot->Destination == GetCell()) {
				if (PlanningToken == nullptr || PlanningToken->GetNodeCount() <= 0) {
					return true;
				}
			}
		}
	}
	if (GetTechnoType()->OpportunityFire) { // +0x6AF
		return true;
	}
	if (CurrentMission != Mission::Guard) {
		return false;
	}
	int const weaponIndex = IsNotSprayAttack(); // slot 249
	WeaponStruct const * const weapon = self->GetWeapon(weaponIndex); // slot 254
	bool const areaFire = weapon != nullptr && weapon->WeaponType != nullptr && weapon->WeaponType->AreaFire; // +0x150
	bool const sameWeapon = SelectWeapon(Target) == weaponIndex; // slot 185
	return !(areaFire && sameWeapon);
}

// gamemd 0x709480 TechnoClass::Look_For_Target() (?)
bool TechnoClass::Look_For_Target()
{
	if (!ShouldLookForTarget()) { // 0x709290
		return false;
	}
	AbstractClass * const before = Target; // +0x2B4
	unknown_4FC = static_cast<unsigned>(Unsorted::CurrentFrame); // 0xA8ED84
	CoordStruct buffer;
	bool const found = TargetAndEstimateDamage(GetCoords(&buffer), 1); // slot 18; slot 231
	if (found && Target != before) {
		// Only the low byte is written.
		ShouldLoseTargetNow = (ShouldLoseTargetNow & ~0xFFu) | 1u; // +0x50C
	}
	return found;
}
