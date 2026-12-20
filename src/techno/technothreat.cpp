#include "techno/technoclass.h"

#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "library/library.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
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

// The C4 flag of the veteran and elite abilities (YRpp Ability C4).
int const C4Ability = 14;

bool Is_Zero(CoordStruct const & coords)
{
	return coords.X == 0 && coords.Y == 0 && coords.Z == 0;
}

// The cell of a point in leptons, each axis divided by 256 toward zero
// (the original adds 255 to a negative value before the shift).
CellStruct CellOf(CoordStruct const & where)
{
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

} // namespace

int TechnoClass::GreatestThreatCalls = 0; // 0xA8EC34 (?)

// gamemd 0x6F8DF0 TechnoClass::GreatestThreat(unsigned, CoordStruct *, bool)
AbstractClass * TechnoClass::GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy)
{
	++GreatestThreatCalls; // 0xA8EC34, read nowhere else
	int best = -1;
	AbstractClass * bestTarget = nullptr;
	int zone = -1;
	if (GetTechnoType()->NoAutoFire && Owner->IsControlledByHuman()) { // slot 33; +0xD20; +0x21C
		return nullptr;
	}
	if ((threat & 1u) == 0 && WhatAmI() != AbstractType::Building && WhatAmI() != AbstractType::Aircraft) { // slot 11
		CoordStruct where;
		CellStruct const cell = CellOf(*GetCoords(&where)); // slot 18
		zone = MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(GetTechnoType()->MovementZone),
			true); // 0x56D230; +0x5B4
	}
	// Healers look for the wounded among their own (0x4000) and engineers
	// for no vehicles or infantry.
	if (WhatAmI() == AbstractType::Infantry) {
		if (CombatDamage(-1) < 0) { // 0x6F3970
			threat = (threat & 3u) | 0x4008u;
		} else if (static_cast<InfantryClass *>(this)->Type->Engineer) { // +0x6C0; +0xEC3
			threat &= ~0x18u;
		}
	} else if (WhatAmI() == AbstractType::Unit && CombatDamage(-1) < 0) {
		threat = (threat & 3u) | 0x4010u;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 mechanics and ambulances (Ares 0.D): a healer of
		// either kind looks for soldiers and vehicles.
		threat = Library::Gamma9::Healer_Threat(threat);
		// LIBRARY Delta4 (Phobos 0.4): one that heals aircraft, them too.
		threat = Library::Delta4::Healer_Air(this, threat);
	}
	// The classes (bits 1 << WhatAmI) the threat bits ask for.
	int canTarget = 0;
	if ((threat & 0x100u) != 0) {
		canTarget = 0x8042; // infantry, buildings, vehicles
	}
	if ((threat & 4u) != 0) {
		canTarget |= 4; // aircraft
	}
	if ((threat & 0x1BA60u) != 0) {
		canTarget |= 0x40;
	}
	if ((threat & 8u) != 0) {
		canTarget |= 0x8000;
	}
	if ((threat & 0x50u) != 0) {
		canTarget |= 2;
	}
	bool const distributed = GetTechnoType()->DistributedFire; // +0x6B0
	if (distributed) {
		CurrentTargets.Clear(); // +0x458; slot 3
		CurrentTargetThreatValues.Clear(); // +0x440; slot 3
	}
	// A passenger of an open-topped transport that is mind-controlled
	// takes on its own side too.
	// (LIBRARY Delta3 Passengers.SyncOwner= (Phobos 0.3): not when they
	// follow its owner.)
	bool const controlled = Transporter != nullptr && Transporter->GetTechnoType()->OpenTopped // +0x11C; +0x5E4
		&& Transporter->MindControlledBy != nullptr // +0x2C0
		&& !(Library::Points && Library::Delta3::Synced(Transporter));
	bool const attackFriends = GetTechnoType()->AttackFriendlies || Berzerk || controlled; // +0x6C0; +0x298
	CoordStruct const zero{0, 0, 0}; // 0xB0EA90

	if ((threat & 3u) == 0) {
		// Everything on the map.
		if ((canTarget & 4) != 0) {
			for (int i = 0; i < AircraftClass::Array.Count; ++i) { // 0xA8E390
				AircraftClass * const aircraft = AircraftClass::Array.Items[i];
				int value = 0;
				// LIBRARY Delta4 (Phobos 0.4): not for a healer of aircraft.
				if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(aircraft)) && !attackFriends // 0x4F9A90
					&& !(Library::Points && Library::Delta4::Allied_Air(threat))) {
					continue;
				}
				if (onlyTargetHouseEnemy && aircraft->Owner->ArrayIndex != Owner->EnemyHouseIndex) { // +0x30; +0x5600
					continue;
				}
				if ((threat & 0x4000u) != 0 && !Owner->IsAlliedWith(static_cast<HouseClass const *>(aircraft->Owner))) { // 0x4F9A50
					continue;
				}
				if (CanAutoTargetObject(threat, canTarget, -1, aircraft, &value, -1, &zero) && value > best) { // 0x6F7CA0
					bestTarget = aircraft;
					best = value;
				}
			}
		}
		if ((threat & 0x10u) != 0) {
			canTarget |= 4;
		}
		for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC78
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			int value = 0;
			if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(techno))) {
				// Allies only for a healer, a computer player's engineer or
				// one that takes on its own side.
				bool const healer = CombatDamage(-1) < 0;
				bool const engineer = !healer && !Owner->IsControlledByHuman() && WhatAmI() == AbstractType::Infantry // 0x50B730
					&& static_cast<InfantryClass *>(this)->Type->Engineer;
				if (!healer && !engineer && !attackFriends) {
					continue;
				}
			}
			if (techno->LastLayer != Layer::Ground) { // +0x94
				continue;
			}
			if (onlyTargetHouseEnemy && techno->Owner->ArrayIndex != Owner->EnemyHouseIndex) {
				continue;
			}
			if ((threat & 0x4000u) != 0 && !Owner->IsAlliedWith(static_cast<HouseClass const *>(techno->Owner))) {
				continue;
			}
			if (CanAutoTargetObject(threat, canTarget, -1, techno, &value, zone, coords) && value > best) {
				bestTarget = techno;
				best = value;
			}
		}
		return bestTarget;
	}

	// Ring by ring around `coords`: how far.
	int range = 0;
	if ((threat & 1u) != 0) {
		range = GetGuardRange(0); // slot 199
	} else if ((threat & 2u) != 0) {
		range = GetGuardRange(CurrentMission == Mission::Patrol ? 2 : 1); // +0xAC
	}
	if (CombatDamage(-1) < 0 && CurrentMission == Mission::Guard) {
		range = 0x200;
	}
	int rings = range / 256; // toward zero (the `cdq; and 0xFF` rounding)
	if (range == 0) {
		TechnoTypeClass * const type = GetTechnoType();
		int reach;
		if (type->HasMultipleTurrets() && !GetTechnoType()->IsGattling) { // 0x717880; +0xCD5
			reach = GetWeaponRange(CurrentWeaponNumber); // slot 90; +0x138
		} else if (GetTechnoType()->Underwater && GetTechnoType()->Organic && GetTechnoType()->SelfHealing) { // +0xD69; +0xD97; +0xD14
			reach = GetTechnoType()->GuardRange; // +0x5B8
		} else {
			// Both slots asked, then the longer once more.
			int const second = GetWeaponRange(1);
			int const first = GetWeaponRange(0);
			reach = first > second ? GetWeaponRange(0) : GetWeaponRange(1);
		}
		rings = reach / 256 + 1 + GetTechnoType()->AirRangeBonus / 256; // +0x68C
	}
	CellStruct const centre = CellOf(*coords);
	if (CanOccupyFire()) { // slot 256
		// LIBRARY Beta6 OccupyBuildingRange= (NPSE 2.0).
		int const occupy = RulesClass::Instance->OccupyWeaponRange; // +0xF48
		rings = GetOccupyRangeBonus() + 1 + (Library::Points ? Library::Beta4::Occupy_Acquire(occupy) : occupy); // slot 257
	}

	if ((threat & 4u) != 0) {
		// The aircraft near enough (only those off the ground).
		AircraftTrackerClass::Instance.FillCurrentVector(MapClass::Instance.GetCellAt(centre), rings); // 0x887888; 0x412B40
		for (TechnoClass * aircraft = AircraftTrackerClass::Instance.Get(); aircraft != nullptr;
			aircraft = AircraftTrackerClass::Instance.Get()) { // 0x4137A0
			int value = 0;
			if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(aircraft)) && !attackFriends
				&& !(Library::Points && Library::Delta4::Allied_Air(threat))) { // LIBRARY Delta4, as above
				continue;
			}
			if ((threat & 0x4000u) != 0 && !Owner->IsAlliedWith(static_cast<HouseClass const *>(aircraft->Owner))) {
				continue;
			}
			if (!aircraft->IsOnMap || aircraft->InWhichLayer() == Layer::Ground) { // +0x74; slot 30
				continue;
			}
			if (onlyTargetHouseEnemy && aircraft->Owner->ArrayIndex != Owner->EnemyHouseIndex) {
				continue;
			}
			if (!CanAutoTargetObject(threat, canTarget | 0x8002, range, aircraft, &value, -1, &zero)) {
				continue;
			}
			if (GetTechnoType()->DistributedFire) {
				CurrentTargets.AddItem(aircraft);
				CurrentTargetThreatValues.AddItem(value);
			}
			if (value > best) {
				bestTarget = aircraft;
				best = value;
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): something falling (a
		// paratrooper, a dropped vehicle) is in the tracker only when its
		// type is ConsideredAircraft, and a weapon that shoots only the
		// air (threat 5) looks no further than the tracker: the falling
		// within the tracker's square are asked too, unless the cells
		// below ask for their kind anyway. Modelled: the page names no
		// cause.
		if ((threat & 4u) != 0 && Library::Delta6::In_Series()) {
			for (int i = 0; i < TechnoClass::Array.Count; ++i) {
				TechnoClass * const techno = TechnoClass::Array.Items[i];
				if (techno == nullptr || techno == this || !techno->IsFallingDown || !techno->IsOnMap
					|| techno->InLimbo || techno->GetTechnoType()->ConsideredAircraft
					|| (threat != 5u && (canTarget & (1 << static_cast<int>(techno->WhatAmI()))) != 0)) {
					continue;
				}
				CoordStruct where;
				CellStruct const cell = CellOf(*techno->GetCoords(&where));
				int const across = cell.X > centre.X ? cell.X - centre.X : centre.X - cell.X;
				int const down = cell.Y > centre.Y ? cell.Y - centre.Y : centre.Y - cell.Y;
				if (across > rings || down > rings) {
					continue;
				}
				if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(techno)) && !attackFriends) {
					continue;
				}
				if ((threat & 0x4000u) != 0 && !Owner->IsAlliedWith(static_cast<HouseClass const *>(techno->Owner))) {
					continue;
				}
				if (onlyTargetHouseEnemy && techno->Owner->ArrayIndex != Owner->EnemyHouseIndex) {
					continue;
				}
				int value = 0;
				if (!CanAutoTargetObject(threat, canTarget | 0x8002, range, techno, &value, -1, &zero)) {
					continue;
				}
				if (GetTechnoType()->DistributedFire) {
					CurrentTargets.AddItem(techno);
					CurrentTargetThreatValues.AddItem(value);
				}
				if (value > best) {
					bestTarget = techno;
					best = value;
				}
			}
		}
	}
	if ((threat & 0x10u) != 0) {
		canTarget |= 4;
	}
	if (threat == 5u) {
		return bestTarget;
	}

	int bestWall = 0;
	CellStruct bestWallCell{0, 0};
	// One cell: its candidate, and while nothing is found the wall there.
	auto const look = [&](CellStruct cell) {
		if (!MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
			return;
		}
		TechnoClass * found = nullptr;
		int value = 0;
		if (TryAutoTargetObject(threat, canTarget, &cell, range, &found, &value, zone) && found != nullptr // 0x6F8960
			&& (!onlyTargetHouseEnemy || found->Owner->ArrayIndex == Owner->EnemyHouseIndex)
			&& ((threat & 0x4000u) == 0 || Owner->IsAlliedWith(static_cast<HouseClass const *>(found->Owner)))) {
			if (GetTechnoType()->DistributedFire) {
				CurrentTargets.AddItem(found);
				CurrentTargetThreatValues.AddItem(value);
			}
			if (value > best) {
				best = value;
				bestTarget = found;
			}
		}
		if (bestTarget == nullptr) {
			int const margin = WallTargetMargin(&cell); // 0x6F8C10
			if (margin > bestWall) {
				bestWall = margin;
				bestWallCell = cell;
			}
		}
	};
	auto const at = [&](int dx, int dy) {
		return CellStruct{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
	};
	for (int ring = 0; ring < rings; ++ring) {
		// The top and bottom rows, then the sides between them (ring 0
		// looks at the centre twice).
		for (int x = -ring; x <= ring; ++x) {
			look(at(x, -ring));
			look(at(x, ring));
		}
		for (int y = 1 - ring; y < ring; ++y) {
			look(at(-ring, y));
			look(at(ring, y));
		}
		// A target found stops the search a quarter and half the way out;
		// a wall cell (found in this ring before any target) is answered
		// at the end of its ring even when a target came after it.
		// LIBRARY Delta6 DisableOveroptimizationInTargeting= (Phobos 0.5):
		// the search goes on.
		if (bestTarget != nullptr && (ring == rings / 4 || ring == rings / 2)
			&& !(Library::Points && Library::Delta6::Full_Scan())) {
			return bestTarget;
		}
		if (bestWallCell.X != 0 || bestWallCell.Y != 0) { // 0xB0EA50
			return MapClass::Instance.GetCellAt(bestWallCell); // 0x5657A0
		}
	}
	return bestTarget;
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
		if constexpr (Library::Points) {
			// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
			if (answer != nullptr && answer->Warhead != nullptr) {
				double const effect = FPU::Chop_Multiply(theirs, Library::Alpha8::Verse(answer->Warhead, type->Armor));
				sum = techno->Target == this ? -effect : effect;
			}
		} else {
			if (answer != nullptr && answer->Warhead != nullptr) { // +0xAC
				double const effect = FPU::Chop_Multiply(theirs, answer->Warhead->Verses[type->Armor]); // +0xA0; +0x9C
				sum = techno->Target == this ? -effect : effect; // +0x2B4
			}
		}
		sum = FPU::Chop_Add(FPU::Chop_Multiply(special, techno->GetTechnoType()->SpecialThreatValue), sum); // +0x2C0
		int const enemy = Owner->EnemyHouseIndex; // +0x5600
		if (enemy != -1 && enemy == techno->Owner->ArrayIndex) { // +0x30
			sum = FPU::Chop_Add(sum, RulesClass::Instance->EnemyHouseThreatBonus); // +0x1090
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
		if (weapon != nullptr && weapon->Warhead != nullptr) {
			sum = FPU::Chop_Add(FPU::Chop_Multiply(my, Library::Alpha8::Verse(weapon->Warhead, target->GetType()->Armor)), sum);
		}
	} else {
		if (weapon != nullptr && weapon->Warhead != nullptr) {
			sum = FPU::Chop_Add(FPU::Chop_Multiply(my, weapon->Warhead->Verses[target->GetType()->Armor]), sum);
		}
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
	if constexpr (Library::Points) {
		// LIBRARY Delta6 ExtraThreat.* (Phobos 0.5).
		sum += Library::Delta6::Extra_Threat(this, target, coords, range);
	}
	return FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(cells, far), sum), 100000.0); // 0x7F4E90
}

// gamemd 0x7087C0 TechnoClass::CanRetaliateToAttacker(ObjectClass *, WarheadTypeClass *)
bool TechnoClass::CanRetaliateToAttacker(ObjectClass * attacker, WarheadTypeClass * warhead)
{
	(void)warhead;
	if (attacker == nullptr || !GetTechnoType()->CanRetaliate) { // slot 33; +0xD9A
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 Doggie= (Ares 0.8): a badly hurt fiend runs.
		if (Library::Gamma6::Doggie_Hurt(this)) {
			return false;
		}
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
	// LIBRARY Gamma6 Doggie= (Ares 0.8): a fiend is easily aggravated.
	if (!(Library::Points ? Library::Gamma6::Doggie_Retaliates(this, GetMissionControl()->Retaliate)
			: GetMissionControl()->Retaliate)) { // 0x5B3A00; +0x08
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
		if (WhatAmI() == AbstractType::Infantry && static_cast<InfantryTypeClass *>(type)->C4) { // +0xEC2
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
	if (Owner->IsControlledByHuman()
		&& !(Library::Points ? Library::Gamma6::Doggie_Return_Fire(this, RulesClass::Instance->PlayerReturnFire)
			: RulesClass::Instance->PlayerReturnFire) // +0x17EC; LIBRARY Gamma6 Doggie= (Ares 0.8)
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
		double const threat = ThreatCoeffients(attacker, &zero);
		if (!(threat >= current)) {
			return false;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.5's fix): another attacker of the
			// same worth leaves the target alone; gamemd answers it, so two
			// such attackers take turns as the target.
			if (threat == current && attacker != Target && Library::Delta6::In_Series()) {
				return false;
			}
		}
	}
	if (isFoot && attacker == static_cast<FootClass *>(this)->ParasiteEatingMe) { // +0x694
		return false;
	}
	WeaponTypeClass * const arms = GetWeapon(weapon)->WeaponType; // slot 254
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
		// LIBRARY Gamma1 (Ares 0.1): 1% itself answers nothing.
		// LIBRARY Beta4 (NPatch Extended's fix 67): the same test.
		if (arms != nullptr && arms->Warhead != nullptr
			// LIBRARY Delta2 shields (Phobos 0.2): the shield's armor.
			&& (Library::Gamma1::In_Series()
				? !Library::Gamma1::Retaliates(arms->Warhead,
					Library::Delta2::Armor_Of(attacker, attacker->GetTechnoType()->Armor, arms->Warhead))
				: !(Library::Alpha8::Verse(arms->Warhead,
					Library::Delta2::Armor_Of(attacker, attacker->GetTechnoType()->Armor, arms->Warhead)) > Library::Beta4::Verses_Threshold(0.01, static_cast<double>(0.01f))))) {
			return false;
		}
	} else {
		if (arms != nullptr && arms->Warhead != nullptr) { // +0xAC
			// The attacker's type is read unchecked, as in the executable.
			double const verses = arms->Warhead->Verses[attacker->GetTechnoType()->Armor]; // +0xA0; +0x9C
			if (!(verses > static_cast<double>(0.01f))) { // 0x7F4E34
				return false;
			}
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
