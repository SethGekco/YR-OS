#include "techno/technoclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The distance between two positions as the inlined code takes it: the
// differences squared and summed on the x87 (exact for any map distance),
// Math::sqrt (0x4CAC40), then _ftol.
int Distance_Between(CoordStruct const & from, CoordStruct const & to)
{
	double const x = static_cast<double>(to.X - from.X);
	double const y = static_cast<double>(to.Y - from.Y);
	double const z = static_cast<double>(to.Z - from.Z);
	return FPU::Ftol(Math::sqrt(x * x + z * z + y * y));
}

// MERGE: InfantryTypeClass::C4 (+0xEC2), YRpp's name, is not declared in
// src/infantrytype/infantrytypeclass.h yet. Until it is, no infantry type
// has it.
template<class InfantryType>
bool C4Of(InfantryType const * type)
{
	if constexpr (requires { type->C4; }) {
		return type->C4;
	} else {
		return false;
	}
}

// The C4 flag of the veteran and elite abilities (YRpp Ability C4).
int const C4Ability = 14;

bool Is_Zero(CoordStruct const & coords)
{
	return coords.X == 0 && coords.Y == 0 && coords.Z == 0;
}

} // namespace

// pending 0x6F8DF0 TechnoClass::GreatestThreat(unsigned, CoordStruct *, bool)
AbstractClass * TechnoClass::GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy)
{
	return Pending::Call<AbstractClass *>(0x6F8DF0, this, threat, coords, onlyTargetHouseEnemy);
}

// gamemd 0x70CD10 TechnoClass::ThreatCoeffients(ObjectClass const *, CoordStruct const *) const
double TechnoClass::ThreatCoeffients(ObjectClass const * target, CoordStruct const * coords) const
{
	TechnoTypeClass * const type = GetTechnoType(); // slot 33
	if (target->GetType() == nullptr) { // slot 34
		return 0.0; // 0x7E2800
	}
	double my;
	double theirs;
	double special;
	double strength;
	double far;
	if (Owner->HasThreatNode) { // +0x21C; +0x1FB
		my = type->MyEffectivenessCoefficient; // +0x2C8
		theirs = type->TargetEffectivenessCoefficient; // +0x2D0
		special = type->TargetSpecialThreatCoefficient; // +0x2D8
		strength = type->TargetStrengthCoefficient; // +0x2E0
		far = type->TargetDistanceCoefficient; // +0x2E8
	} else {
		RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
		my = rules->DumbMyEffectivenessCoefficient; // +0x1068
		theirs = rules->DumbTargetEffectivenessCoefficient;
		special = rules->DumbTargetSpecialThreatCoefficient;
		strength = rules->DumbTargetStrengthCoefficient;
		far = rules->DumbTargetDistanceCoefficient;
	}
	TechnoClass * const self = const_cast<TechnoClass *>(this);
	ObjectClass * const object = const_cast<ObjectClass *>(target);
	WeaponTypeClass * const weapon = self->GetWeapon(SelectWeapon(object))->WeaponType; // slot 185; slot 254
	double sum = 0.0;
	AbstractType const kind = target->WhatAmI(); // slot 11
	if (kind == AbstractType::Building || kind == AbstractType::Infantry || kind == AbstractType::Unit
		|| kind == AbstractType::Aircraft) {
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		WeaponTypeClass * const answer = techno->GetWeapon(techno->SelectWeapon(self))->WeaponType;
		if (answer != nullptr && answer->Warhead != nullptr) { // +0xAC
			double const effect = FPU::Chop_Multiply(theirs, answer->Warhead->Verses[type->Armor]); // +0xA0; +0x9C
			sum = techno->Target == this ? -effect : effect; // +0x2B4
		}
		sum = FPU::Chop_Add(FPU::Chop_Multiply(special, techno->GetTechnoType()->SpecialThreatValue), sum); // +0x2C0
		int const enemy = Owner->EnemyHouseIndex; // +0x5600
		if (enemy != -1 && enemy == techno->Owner->ArrayIndex) { // +0x30
			sum = FPU::Chop_Add(sum, RulesClass::Instance->EnemyHouseThreatBonus); // +0x1090
		}
	}
	if (weapon != nullptr && weapon->Warhead != nullptr) {
		sum = FPU::Chop_Add(FPU::Chop_Multiply(my, weapon->Warhead->Verses[target->GetType()->Armor]), sum);
	}
	sum = FPU::Chop_Add(FPU::Chop_Multiply(target->GetHealthPercentage(), strength), sum); // 0x5F5C60
	int const range = (weapon != nullptr ? weapon->Range : GetTechnoType()->GuardRange) / 256; // +0xB4; +0x5B8
	int distance;
	CoordStruct there;
	target->GetCoords(&there); // slot 18
	if (Is_Zero(*coords)) { // 0xB0EA90
		CoordStruct here;
		GetCoords(&here);
		distance = Distance_Between(there, here) / 256;
	} else {
		distance = Distance_Between(there, *coords);
	}
	int const beyond = static_cast<int>(static_cast<unsigned>(distance) - static_cast<unsigned>(range));
	double const cells = static_cast<double>(beyond < 0 ? 0 : beyond);
	return FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(cells, far), sum), 100000.0); // 0x7F4E90
}

// gamemd 0x7087C0 TechnoClass::CanRetaliateToAttacker(ObjectClass *, WarheadTypeClass *)
bool TechnoClass::CanRetaliateToAttacker(ObjectClass * attacker, WarheadTypeClass * warhead)
{
	(void)warhead;
	if (attacker == nullptr || !GetTechnoType()->CanRetaliate) { // slot 33; +0xD9A
		return false;
	}
	if (SlaveOwner != nullptr || SlaveManager != nullptr) { // +0x2DC; +0x2D8
		return false;
	}
	if (DrainTarget != nullptr && !Owner->IsHumanPlayer) { // +0x1CC; +0x21C; +0x1EC
		return false;
	}
	if (CaptureManager != nullptr && CaptureManager->CannotControlAnyMore()) { // +0x2BC; 0x4722A0
		return false;
	}
	if (SpawnManager != nullptr) { // +0x2D0
		return false;
	}
	if (Owner->IsControlledByHuman() && Target != nullptr) { // 0x50B730; +0x2B4
		return false;
	}
	if (!GetMissionControl()->Retaliate) { // 0x5B3A00; +0x08
		return false;
	}
	if (Owner->IsAlliedWith(attacker) || attacker->IsDisguisedAs(Owner)) { // 0x4F9A90; slot 50
		return false;
	}
	if (CombatDamage(-1) <= 0 || !IsArmed()) { // 0x6F3970; slot 171
		return false;
	}
	TechnoTypeClass * const type = GetTechnoType();
	int const weapon = SelectWeapon(attacker); // slot 185
	int const error = GetFireErrorWithoutRange(attacker, weapon); // slot 239
	if (error == 5 || error == 6) { // ILLEGAL, CANT
		return false;
	}
	if (Owner->IsControlledByHuman() && attacker->WhatAmI() == AbstractType::Building) {
		if (WhatAmI() == AbstractType::Infantry && C4Of(static_cast<InfantryTypeClass *>(type))) { // +0xEC2
			return false;
		}
		if (Veterancy.IsVeteran() || Veterancy.IsElite()) { // +0x150; 0x74FF90; 0x750010
			TechnoTypeClass * const again = GetTechnoType();
			if (Veterancy.IsVeteran() && again->VeteranAbilities.Flags[C4Ability]) { // +0x2AA
				return false;
			}
			if (Veterancy.IsElite()
				&& (again->VeteranAbilities.Flags[C4Ability] || again->EliteAbilities.Flags[C4Ability])) { // +0x2BC
				return false;
			}
		}
	}
	if (Owner->IsControlledByHuman() && WhatAmI() == AbstractType::Unit) {
		BuildingTypeClass * const into = static_cast<UnitClass *>(this)->Type->DeploysInto; // +0x6C4; +0x404
		if (into != nullptr && into->Artillary) { // +0x16CA
			return false;
		}
	}
	if (Owner->IsControlledByHuman() && !RulesClass::Instance->PlayerReturnFire // +0x17EC
		&& WhatAmI() != AbstractType::Building && CurrentMission != Mission::Area_Guard // +0xAC
		&& CurrentMission != Mission::Guard && CurrentMission != Mission::Patrol) {
		return false;
	}
	bool const isFoot = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14
	if (isFoot) {
		TeamClass const * const team = static_cast<FootClass *>(this)->Team; // +0x5D4
		if (team != nullptr && team->Type->Suicide) { // +0x24; +0xAF
			return false;
		}
	}
	// A computer's object target is kept when it is worth more than the
	// attacker (or the comparison is unordered).
	if (!Owner->IsControlledByHuman() && Target != nullptr
		&& (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) {
		CoordStruct const zero{0, 0, 0}; // 0xB0EA90
		double const current = ThreatCoeffients(static_cast<ObjectClass *>(Target), &zero);
		if (!(ThreatCoeffients(attacker, &zero) >= current)) {
			return false;
		}
	}
	if (isFoot && attacker == static_cast<FootClass *>(this)->ParasiteEatingMe) { // +0x694
		return false;
	}
	WeaponTypeClass * const arms = GetWeapon(weapon)->WeaponType; // slot 254
	if (arms != nullptr && arms->Warhead != nullptr) { // +0xAC
		// The attacker's type is read unchecked, as in the executable.
		double const verses = arms->Warhead->Verses[attacker->GetTechnoType()->Armor]; // +0xA0; +0x9C
		if (!(verses > static_cast<double>(0.01f))) { // 0x7F4E34
			return false;
		}
	}
	return true;
}

// gamemd 0x6F79A0 TechnoClass::ShouldSuppress(CellStruct *) const
double TechnoClass::ShouldSuppress(CellStruct * cell) const
{
	WeaponStruct const * const turret = const_cast<TechnoClass *>(this)->GetTurretWeapon(); // slot 253
	if (turret == nullptr || turret->WeaponType == nullptr || !turret->WeaponType->Supress) { // +0x146
		return 1.0; // 0x7E1718
	}
	double factor = 1.0;
	// Halved (0x7E1738) for an allied building in the cell (x, y).
	auto const look = [this, &factor](int x, int y) {
		CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
		ObjectClass * const building = MapClass::Instance.GetCellAt(at)->GetBuilding(); // 0x5657A0; 0x47C520
		if (building != nullptr && Owner->IsAlliedWith(building)) { // +0x21C; 0x4F9A90
			factor = FPU::Chop_Multiply(factor, 0.5);
		}
	};
	LTRBStruct const & bounds = MapClass::Instance.MapCoordBounds; // 0x87F90C
	int const rings = RulesClass::Instance->FireSupress / 256; // +0x1430
	int const x = cell->X;
	int const y = cell->Y;
	for (int ring = 1; ring < rings; ++ring) {
		// The rows above and below, corners included ...
		for (int dx = -ring; dx <= ring; ++dx) {
			if (x + dx < bounds.Left || x + dx >= bounds.Left + bounds.Right) {
				continue;
			}
			if (y - ring >= bounds.Top) {
				look(x + dx, y - ring);
			}
			if (y + ring < bounds.Top + bounds.Bottom) {
				look(x + dx, y + ring);
			}
		}
		// ... then the columns left and right between them.
		for (int dy = -ring + 1; dy < ring; ++dy) {
			if (y + dy < bounds.Top || y + dy >= bounds.Top + bounds.Bottom) {
				continue;
			}
			if (x - ring >= bounds.Left) {
				look(x - ring, y + dy);
			}
			if (x + ring < bounds.Left + bounds.Right) {
				look(x + ring, y + dy);
			}
		}
	}
	return factor;
}
