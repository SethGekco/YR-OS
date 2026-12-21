// TechnoClass's scan helpers under GreatestThreat (wave 13b, upper range):
// the test of one object, the candidate of one cell and the wall worth
// shooting at.
#include "techno/technoclass.h"

#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

// YRpp ThreatType bits CanAutoTargetObject reads.
unsigned const ThreatCivilians = 0x100u;
unsigned const ThreatCapture = 0x200u;
unsigned const ThreatTiberium = 0x40u;
unsigned const ThreatPower = 0x800u;
unsigned const ThreatFactories = 0x1000u;
unsigned const ThreatBaseDefense = 0x2000u;
unsigned const ThreatOccupiable = 0x8000u;
unsigned const ThreatTechBuildings = 0x10000u;

// GetFireError's ILLEGAL (YRpp FireError).
int const FireIllegal = 5;

// YRpp VHPScan values: Normal, Strong.
int const VHPScanNormal = 1;
int const VHPScanStrong = 2;

// The empty coordinates TryAutoTargetObject hands on (0xB0EA90).
CoordStruct const NoCoords{0, 0, 0};

// The cell of a point in leptons, each axis divided by 256 toward zero
// (the original adds 255 to a negative value before the shift).
CellStruct CellOf(CoordStruct const & where)
{
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

// `value` doubled the way `shl 1` does it (wrapping).
int Doubled(int value)
{
	return static_cast<int>(static_cast<unsigned>(value) << 1);
}

// `count` thousands added the way the executable's lea/shl does it.
int PlusThousands(int value, int count)
{
	return static_cast<int>(static_cast<unsigned>(value) + static_cast<unsigned>(count) * 1000u);
}

} // namespace

// gamemd 0x6F7CA0 TechnoClass::CanAutoTargetObject(ThreatType, int, int, TechnoClass*, int*, DWORD, CoordStruct*)
bool TechnoClass::CanAutoTargetObject(unsigned threat, int canTargetWhatAmI, int wantedDistance, TechnoClass * target,
	int * threatPosed, int zone, CoordStruct const * coords)
{
	bool const isEngineer = IsEngineer(); // slot 204
	int const weaponIndex = SelectWeapon(target); // slot 185
	WeaponStruct * const slot = GetWeapon(weaponIndex); // slot 254
	// The executable reads the weapon type through the slot unchecked; a
	// slot that is not there (index -1) counts as no weapon here.
	WeaponTypeClass * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
	if ((threat & (ThreatCapture | ThreatOccupiable | ThreatTechBuildings)) == 0
		&& GetFireErrorWithoutRange(target, weaponIndex) == FireIllegal) { // slot 239
		return false;
	}
	// The executable reads the target from here on and tests it for null
	// only a few lines further down; a missing target is refused at once.
	if (target == nullptr) {
		return false;
	}
	if (target->EstimatedHealth <= 0 && GetTechnoType()->VHPScan == VHPScanStrong) { // +0x70; slot 33; +0x394
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AutoTarget.IronCurtained= (Phobos 0.5): a human
		// player's techno leaves an iron-curtained one alone.
		if (Library::Delta6::Curtain_Skipped(this, weaponIndex, target)) {
			return false;
		}
		// LIBRARY Delta6 MindControl.ThreatDelay= (Phobos 0.5): just taken
		// from this side.
		if (Library::Delta6::Threat_Delayed(this, target)) {
			return false;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
		// LIBRARY Gamma1 (Ares 0.1): 2% itself acquires nothing.
		// LIBRARY Beta4 (NPatch Extended's fix 67): the same test.
		if (weapon != nullptr && weapon->Warhead != nullptr
			// LIBRARY Delta2 shields (Phobos 0.2): the shield's armor.
			&& (Library::Gamma1::In_Series()
				? !Library::Gamma1::Acquires(weapon->Warhead,
					Library::Delta2::Armor_Of(target, target->GetTechnoType()->Armor, weapon->Warhead))
				: !(Library::Alpha8::Verse(weapon->Warhead,
					Library::Delta2::Armor_Of(target, target->GetTechnoType()->Armor, weapon->Warhead)) > Library::Beta4::Verses_Threshold(0.02, static_cast<double>(0.02f))))) {
			return false;
		}
	} else {
		if (weapon != nullptr && weapon->Warhead != nullptr) { // +0xAC
			double const verses = weapon->Warhead->Verses[target->GetTechnoType()->Armor]; // +0xA0; slot 33; +0x9C
			// fcomp against the float 0.02 (0x7F4E38): at or below it, or
			// unordered, the warhead does nothing worth the shot.
			if (!(verses > static_cast<double>(0.02f))) {
				return false;
			}
		}
	}
	if (GetTechnoType()->LandTargeting == 2 && target->IsOnFloor() // +0x604; slot 20
		&& target->GetCell()->Land != LandType::Water) { // slot 111; +0xEC
		return false;
	}
	if (target == nullptr || target->InLimbo || target->Health == 0) { // +0x81; +0x6C
		return false;
	}
	if (target->CloakState == 2) { // +0x220; cloaked
		int const house = Owner->ArrayIndex; // +0x21C; +0x30
		CoordStruct where;
		CoordStruct const * const at = target->GetCoords(&where); // slot 18
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y}); // 0x565730
		if (!cell->IsSensedByHouse(house) && Owner != target->Owner) { // 0x4870D0
			return false;
		}
	}
	if (!target->IsInPlayfield) { // +0x3D5
		return false;
	}
	if (target->GetMissionControl()->NoThreat) { // 0x5B3A00; +0x04
		return false;
	}
	if (target->GetHeight() < -20) { // slot 114
		return false;
	}
	CoordStruct where;
	CoordStruct const at = *target->GetCoords(&where); // slot 18
	if (zone != -1) {
		CellStruct const cell = CellOf(at);
		// (LIBRARY Delta4 TargetZoneScanType= (Phobos 0.4): another zone
		// allowed, or when in range.)
		if (MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(GetTechnoType()->MovementZone),
				target->OnBridge) != zone // 0x56D230; +0x5B4; +0x8C
			&& !(Library::Points && Library::Delta4::Zone_Allows(this, target))) {
			return false;
		}
	}

	// A passenger of an open-topped transport that is mind-controlled
	// answers to the controller's house.
	HouseClass * controller = nullptr;
	bool controlled = false;
	// (LIBRARY Delta3 Passengers.SyncOwner= (Phobos 0.3): not when they
	// follow its owner.)
	if (Transporter != nullptr && Transporter->GetTechnoType()->OpenTopped // +0x11C; +0x5E4
		&& Transporter->MindControlledBy != nullptr // +0x2C0
		&& !(Library::Points && Library::Delta3::Synced(Transporter))) {
		controller = Transporter->MindControlledBy->Owner; // +0x21C
		controlled = true;
	}
	// LIBRARY Delta6 [Weapon] AttackFriendlies= (Phobos 0.5): the weapon's.
	bool const anyHouse = (WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(this)->PermanentBerzerk) // +0x6D8
		|| (Library::Points ? Library::Delta6::Attack_Friendlies(this, target, GetTechnoType()->AttackFriendlies)
							: GetTechnoType()->AttackFriendlies)
		|| Berzerk; // +0x6C0; +0x298
	if (anyHouse || controlled) {
		if (controlled && controller != nullptr && controller->IsAlliedWith(static_cast<ObjectClass const *>(target))) {
			return false;
		}
	} else if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(target))) {
		// Allies: only for healing or engineering.
		if (CombatDamage(-1) >= 0 && !isEngineer) {
			return false;
		}
		double const health = target->GetHealthPercentage();
		double const full = RulesClass::Instance->unknown_double_16F8; // +0x16F8
		// fcomp, C3: equal or unordered. LIBRARY Delta3 shields (Phobos
		// 0.3): a shield up and not full wants healing too, unless the
		// warhead has Shield.Penetrate=.
		if (!(health < full) && !(health > full)
			&& !(Library::Points && Library::Delta2::Shield_Wants_Heal(target, weapon != nullptr ? weapon->Warhead : nullptr))) {
			return false;
		}
		if (target->WhatAmI() == AbstractType::Aircraft && WhatAmI() == AbstractType::Unit) {
			// LIBRARY Delta4 (Phobos 0.4): a healer of aircraft takes one in
			// the air.
			if (target->GetHeight() > 0 && !(Library::Points && Library::Delta4::Allied_Air(threat))) { // slot 114
				return false;
			}
			CoordStruct spot;
			CoordStruct const * const there = target->GetCoords(&spot); // slot 18
			// LIBRARY Beta4 fix 36 (NPatch Extended): one on a pad too.
			if (MapClass::Instance.GetTargetCell(Point2D{there->X, there->Y})->GetBuilding() != nullptr // 0x47C520
				&& !(Library::Points && Library::Beta4::Repairs_On_Pads())) {
				return false;
			}
		} else if (WhatAmI() == AbstractType::Unit && !target->IsStrange()) { // slot 32
			return false;
		} else if (WhatAmI() == AbstractType::Unit && Library::Points && Library::Beta4::Organic_Unrepaired(target)) {
			// LIBRARY Beta4 fix 37 (NPatch Extended): no Organic=yes vehicle.
			return false;
		}
	}
	if (this == target) {
		return false;
	}
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0) { // 0xA8B230
		ObjectTypeClass const * const type = target->GetType(); // slot 34
		DynamicVectorClass<UnitTypeClass *> const & harvesters = RulesClass::Instance->HarvesterUnit; // +0xB3C
		for (int i = 0; i < harvesters.Count; ++i) {
			if (static_cast<ObjectTypeClass const *>(harvesters.Items[i]) == type) {
				return false;
			}
		}
	}

	int distance;
	if (target->IsInAir()) { // slot 21
		// Flat distance to a flying target.
		CoordStruct a;
		CoordStruct b;
		CoordStruct c;
		CoordStruct const * there = target->GetCoords(&a);
		CoordStruct const * here = GetCoords(&b);
		double const dx = static_cast<double>(there->X - here->X);
		there = target->GetCoords(&a);
		here = GetCoords(&c);
		double const dy = static_cast<double>(there->Y - here->Y);
		distance = FPU::Ftol(Math::sqrt(dy * dy + dx * dx)); // 0x4CAC40; 0x7C5F00
	} else {
		CoordStruct a;
		CoordStruct c;
		CoordStruct const * const there = target->GetCoords(&c);
		CoordStruct const * const here = GetCoords(&a);
		double const dx = static_cast<double>(here->X - there->X);
		double const dy = static_cast<double>(here->Y - there->Y);
		double const dz = static_cast<double>(here->Z - there->Z);
		distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	}
	if (wantedDistance > 0) {
		if (distance > wantedDistance) {
			return false;
		}
	} else if (wantedDistance == 0) {
		if (IsArmed()) { // slot 171
			if (!IsCloseEnough(target, weaponIndex)) { // slot 234
				return false;
			}
		} else if (distance > GetTechnoType()->GuardRange) { // +0x5B8
			return false;
		}
	}

	if (Owner->IsControlledByCurrentPlayer() && !target->IsOwnedByCurrentPlayer && !target->DiscoveredByCurrentPlayer // +0x41A; +0x41B
		&& SessionClass::Instance.GameMode == 0 && target->WhatAmI() != AbstractType::Aircraft) { // 0xA8B238
		return false;
	}
	// LIBRARY Beta4 fix 96 (NPatch Extended): not a crashing soldier.
	if (Library::Points && Library::Beta4::Crashing_Target(target)) {
		return false;
	}
	if (target->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass *>(target)->Type->InvisibleInGame) { // +0x520; +0x1701
		return false;
	}
	AbstractType const what = target->WhatAmI();
	int const whatIndex = static_cast<int>(what);
	// shl takes the count modulo 32.
	if ((static_cast<unsigned>(canTargetWhatAmI) & (1u << (whatIndex & 31))) == 0) {
		if ((canTargetWhatAmI & 2) == 0 || !target->IsStrange()) { // slot 32
			return false;
		}
	}
	TechnoTypeClass * const targetType = target->GetTechnoType(); // slot 33
	if (!targetType->LegalTarget) { // +0x231
		return false;
	}

	// The executable's two copies of one test: a passive country's or an
	// insignificant object is fair game only for a computer infantry in a
	// multiplayer game, not of a base defense team, that would engineer or
	// occupy the building.
	auto const infantryTakesBuilding = [&]() -> bool {
		if (Owner->IsControlledByHuman()) {
			return false;
		}
		if (target->WhatAmI() != AbstractType::Building || WhatAmI() != AbstractType::Infantry) {
			return false;
		}
		TeamClass const * const team = static_cast<FootClass *>(this)->Team; // +0x5D4
		bool const baseDefense = team != nullptr && team->Type->IsBaseDefense; // +0x24; +0xF6
		BuildingClass * const building = static_cast<BuildingClass *>(target);
		InfantryClass * const infantry = static_cast<InfantryClass *>(this);
		bool const engineer = building->Type->NeedsEngineer && infantry->Type->Engineer // +0x520; +0x1552; +0x6C0; +0xEC3
			&& target->Owner != Owner;
		bool const occupier = infantry->Type->Occupier && building->CanBeOccupiedBy(infantry); // +0xEB4; 0x457CE0
		if (SessionClass::Instance.GameMode == 0 || baseDefense) {
			return false;
		}
		return engineer || occupier;
	};
	bool hostile = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 CivilianEnemy=, AutoRepel= and PlayerAutoRepel=
		// (Ares 0.7): not neutral.
		hostile = Library::Gamma6::Civilian_Enemy(this, target);
	}
	if (hostile) {
	} else {
		if (SessionClass::Instance.GameMode != 0 && target->Owner->Type->MultiplayPassive) { // +0x34; +0x1A6
			if (!infantryTakesBuilding()) {
				return false;
			}
		}
		if (targetType->Insignificant && target->MindControlledBy == nullptr && !target->MindControlledByAUnit // +0x232; +0x2C0; +0x2C4
			&& (target->WhatAmI() != AbstractType::Building || target->Owner->Type->MultiplayPassive)) {
			if (!infantryTakesBuilding()) {
				return false;
			}
		}
	}
	if (targetType->IsTrain && WhatAmI() == AbstractType::Infantry // +0xC94
		&& static_cast<InfantryClass *>(this)->Type->VehicleThief) { // +0xEC6
		return false;
	}
	if (target->IsDisguisedAs(Owner) && !GetTechnoType()->DetectDisguise) { // slot 50; +0xD31
		// The blink timer's arithmetic is inlined in the executable.
		if (target->DisguiseBlinkTimer.GetTimeLeft() == 0) { // +0x1EC
			return false;
		}
		if (Owner->IsControlledByHuman()) {
			return false;
		}
		int const roll = ScenarioClass::Instance->Random.RandomRanged(0, 99); // +0x218
		if (roll > RulesClass::Instance->DisabledDisguiseDetectionPercent.Items[Owner->AIDifficulty]) { // +0xE10; +0x184
			return false;
		}
	}
	if ((threat & ThreatCivilians) != 0) {
		// The owning house is asked and its answer dropped: civilians are
		// never picked this way.
		target->GetOwningHouse(); // slot 15
		return false;
	}
	BuildingTypeClass const * const buildingType = static_cast<BuildingTypeClass const *>(targetType); // read for buildings only
	if ((threat & ThreatCapture) != 0
		&& (what != AbstractType::Building || !buildingType->Capturable)) { // +0x1572
		return false;
	}
	bool const footInTeam = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
		&& static_cast<FootClass *>(this)->Team != nullptr; // +0x5D4
	// LIBRARY Delta6 AutoTarget.NoThreatBuildings=, AutoTargetAI.
	// NoThreatBuildings=, AttackNoThreatBuildings= (Phobos 0.5): which
	// houses' technos leave unarmed buildings alone (gamemd: a human's).
	if (!footInTeam
		&& (Library::Points ? Library::Delta6::Skips_No_Threat(this, target, Owner->IsControlledByHuman())
							: Owner->IsControlledByHuman())
		&& !target->IsStrange() && what == AbstractType::Building) {
		WeaponStruct * const turret = target->GetTurretWeapon(); // slot 253
		bool const armed = turret != nullptr && turret->WeaponType != nullptr && target->GetThreatValue() != 0; // slot 176
		// LIBRARY Beta6 ActiveAttack= (NPSE 2.0): unarmed ones too.
		if (!armed && !isEngineer && !(Library::Points && Library::Beta4::Active_Attack(this))) {
			return false;
		}
	}
	if (isEngineer) {
		if (target->WhatAmI() != AbstractType::Building) {
			return false;
		}
		if (Owner->IsAlliedWith(static_cast<HouseClass const *>(target->Owner))) {
			if (target->GetHealthPercentage() > RulesClass::Instance->ConditionRed) { // +0x1708
				return false;
			}
			if (static_cast<BuildingClass *>(target)->Type->GetActualCost(Owner) == 0) { // slot 33
				return false;
			}
		}
	}
	if ((threat & ThreatTiberium) != 0 && targetType->Storage == 0) { // +0x800
		return false;
	}
	CellClass const * const here = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // +0x9C
	CellClass const * const there = MapClass::Instance.GetTargetCell(Point2D{target->Location.X, target->Location.Y});
	unsigned const bridge = static_cast<unsigned>(CellFlag::BridgeHead);
	if ((here->Flags & bridge) != 0 && (there->Flags & bridge) != 0 && OnBridge != target->OnBridge) { // +0x140; +0x8C
		return false;
	}

	*threatPosed = FPU::Ftol(ThreatCoeffients(target, coords)); // 0x70CD10
	if (GetTechnoType()->VHPScan == VHPScanNormal) {
		if (target->EstimatedHealth <= 0) {
			*threatPosed /= 2;
		} else if (target->EstimatedHealth <= target->GetTechnoType()->Strength / 2) { // +0xA0
			*threatPosed = Doubled(*threatPosed);
		}
	}
	if (Owner->AllToHunt && Owner->EnemyHouseIndex != -1 // +0x249; +0x5600
		&& HouseClass::ArrayItems[Owner->EnemyHouseIndex] != target->Owner) {
		*threatPosed = 1;
	}
	if ((threat & ThreatPower) != 0 && what == AbstractType::Building) {
		if (buildingType->Power > 0) { // +0xEE0
			*threatPosed = PlusThousands(*threatPosed, buildingType->Power);
		} else {
			*threatPosed = 0;
		}
	}
	if ((threat & ThreatOccupiable) != 0) {
		if (what != AbstractType::Building || buildingType->MaxNumberOccupants <= 0) { // +0x1580
			return false;
		}
		*threatPosed = PlusThousands(*threatPosed, buildingType->MaxNumberOccupants);
	}
	if ((threat & ThreatTechBuildings) != 0) {
		if (what != AbstractType::Building || !buildingType->NeedsEngineer) { // +0x1552
			return false;
		}
		*threatPosed = PlusThousands(*threatPosed, 1);
	}
	if ((threat & ThreatFactories) != 0 && what == AbstractType::Building
		&& buildingType->Factory == AbstractType::None) { // +0xEB8
		*threatPosed = 0;
	}
	if ((threat & ThreatBaseDefense) != 0) {
		if (target->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(target)->Type->CanBeOccupied) { // +0x157B
			if (static_cast<BuildingClass *>(target)->GetOccupantCount() == 0) { // slot 258
				return false;
			}
		} else {
			WeaponStruct * const turret = target->GetTurretWeapon(); // slot 253
			if (turret == nullptr || turret->WeaponType == nullptr || what != AbstractType::Building) {
				return false;
			}
		}
	}
	CoordStruct spot;
	CellStruct cell = CellOf(*target->GetCoords(&spot)); // slot 18
	double const suppress = ShouldSuppress(&cell); // 0x6F79A0
	// fcom against 1.0 (0x7E1718): scaled unless equal or unordered.
	if (suppress < 1.0 || suppress > 1.0) {
		*threatPosed = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(*threatPosed), suppress));
	}
	if (*threatPosed == 0) {
		*threatPosed = 0;
		return false;
	}
	if (*threatPosed < 1) {
		*threatPosed = 1;
	}
	return true;
}

// gamemd 0x6F8960 TechnoClass::TryAutoTargetObject(ThreatType, int, CellStruct*, DWORD, DWORD*, int*, DWORD)
bool TechnoClass::TryAutoTargetObject(unsigned threat, int canTargetWhatAmI, CellStruct * cell, int wantedDistance,
	TechnoClass ** target, int * threatPosed, int zone)
{
	*target = nullptr;
	*threatPosed = 0;
	CellClass * const there = MapClass::Instance.GetCellAt(*cell); // 0x5657A0
	if (zone != -1
		&& MapClass::Instance.GetMovementZoneType(*cell, static_cast<MovementZone>(GetTechnoType()->MovementZone), true)
			!= zone) { // 0x56D230; +0x5B4
		return false;
	}
	ObjectClass * object = there->AltObject; // +0xE8
	if (object == nullptr) {
		object = there->FirstObject; // +0xE4
	}
	HouseClass * controller = nullptr;
	bool controlled = false;
	// (LIBRARY Delta3 Passengers.SyncOwner= (Phobos 0.3): not when they
	// follow its owner.)
	if (Transporter != nullptr && Transporter->GetTechnoType()->OpenTopped // +0x11C; +0x5E4
		&& Transporter->MindControlledBy != nullptr // +0x2C0
		&& !(Library::Points && Library::Delta3::Synced(Transporter))) {
		controller = Transporter->MindControlledBy->Owner; // +0x21C
		controlled = true;
	}
	if (object == nullptr) {
		return false;
	}

	// The last techno looked at stays the candidate when none passes.
	TechnoClass * found = nullptr;
	for (; object != nullptr; object = object->NextObject) { // +0x30
		if (object == this) {
			continue;
		}
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			found = nullptr;
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		found = techno;
		if (CombatDamage(-1) < 0) {
			// A healer: a hurt ally.
			double const health = techno->GetHealthPercentage();
			// fcomp, C0: below, or unordered.
			bool const below = health < RulesClass::Instance->unknown_double_16F8 || health != health; // +0x16F8
			if (below && Owner->IsAlliedWith(static_cast<ObjectClass const *>(techno))) {
				break;
			}
			continue;
		}
		if (!Owner->IsAlliedWith(static_cast<ObjectClass const *>(techno)) && !controlled) {
			break;
		}
		// LIBRARY Delta6 [Weapon] AttackFriendlies= (Phobos 0.5): the weapon's.
		if ((Library::Points ? Library::Delta6::Attack_Friendlies(this, techno, GetTechnoType()->AttackFriendlies)
							 : GetTechnoType()->AttackFriendlies)
			|| Berzerk) { // +0x6C0; +0x298
			break;
		}
		if (controlled && controller != nullptr && controller->IsAlliedWith(static_cast<ObjectClass const *>(techno))) {
			break;
		}
		if (WhatAmI() != AbstractType::Infantry) {
			continue;
		}
		InfantryClass * const infantry = static_cast<InfantryClass *>(this);
		if (infantry->PermanentBerzerk) { // +0x6D8
			break;
		}
		if (!infantry->Type->Engineer || CurrentMission != Mission::Area_Guard) { // +0x6C0; +0xEC3; +0xAC
			continue;
		}
		if (techno->GetHealthPercentage() > RulesClass::Instance->ConditionRed) { // +0x1708
			continue;
		}
		if (techno->WhatAmI() != AbstractType::Building) {
			continue;
		}
		if (static_cast<BuildingClass *>(techno)->Type->GetActualCost(techno->Owner) > 0) { // +0x520; slot 33
			break;
		}
	}
	if (found == nullptr) {
		return false;
	}
	*target = found;
	if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(found)) && CombatDamage(-1) >= 0) {
		bool const engineer = !Owner->IsControlledByHuman() && WhatAmI() == AbstractType::Infantry
			&& static_cast<InfantryClass *>(this)->Type->Engineer; // +0x6C0; +0xEC3
		// LIBRARY Delta6 [Weapon] AttackFriendlies= (Phobos 0.5): the weapon's.
		if (!engineer
			&& !(Library::Points ? Library::Delta6::Attack_Friendlies(this, found, GetTechnoType()->AttackFriendlies)
								 : GetTechnoType()->AttackFriendlies)
			&& !Berzerk && !controlled) {
			return false;
		}
	}
	return CanAutoTargetObject(threat, canTargetWhatAmI, wantedDistance, found, threatPosed, -1, &NoCoords);
}

// gamemd 0x6F8C10 TechnoClass::WallTargetMargin(CellStruct const *) (?)
int TechnoClass::WallTargetMargin(CellStruct const * cell)
{
	if (Owner->IsControlledByHuman()) { // +0x21C
		return 0;
	}
	if (!RulesClass::Instance->Difficulties[Owner->AIDifficulty].DestroyWalls) { // +0x184; +0x1538 + 0x49
		return 0;
	}
	CellClass * const there = MapClass::Instance.GetCellAt(*cell); // 0x5657A0
	if (there->OverlayTypeIndex == -1 || !OverlayTypeClass::Array.Items[there->OverlayTypeIndex]->Wall) { // +0x44; +0x2A8
		return 0;
	}
	int const weaponIndex = SelectWeapon(MapClass::Instance.GetCellAt(*cell)); // slot 185
	CoordStruct const middle{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
	if (!IsCloseEnough3D(&middle, weaponIndex)) { // slot 89
		return 0;
	}
	WeaponStruct * const turret = GetTurretWeapon(); // slot 253
	if (turret == nullptr || turret->WeaponType == nullptr) {
		return 0;
	}
	WeaponTypeClass const * const weapon = turret->WeaponType;
	if (weapon->Warhead == nullptr) { // +0xAC
		return 0;
	}
	if (weapon->Projectile != nullptr && !weapon->Projectile->AG) { // +0xA0; +0x2A5
		return 0;
	}
	if (!weapon->Warhead->Wall || there->WallOwnerIndex == -1) { // +0x144; +0x50
		return 0;
	}
	if (Owner->IsAlliedWith(static_cast<HouseClass const *>(HouseClass::ArrayItems[there->WallOwnerIndex]))) { // 0xA8022C
		return 0;
	}
	CoordStruct where;
	CoordStruct const * const here = GetCoords(&where); // slot 18
	double const dx = static_cast<double>(here->X - (cell->X * 256 + 128));
	double const dy = static_cast<double>(here->Y - (cell->Y * 256 + 128));
	double const dz = static_cast<double>(here->Z);
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x4CAC40; 0x7C5F00
	return GetWeaponRange(0) - distance; // slot 90
}
