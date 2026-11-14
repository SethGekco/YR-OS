#include "infantry/infantryclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x521760 InfantryClass::SpawnParachuted(CoordStruct const &)
bool InfantryClass::SpawnParachuted(CoordStruct const & coords)
{
	if (!ObjectClass::SpawnParachuted(coords)) { // 0x5F5940
		return false;
	}
	// The owner is asked without a null check.
	QueueMission(Owner->IsControlledByHuman() ? Mission::Guard : Mission::Hunt, false); // +0x21C; 0x50B730; slot 122
	PlayAnim(Sequence::Paradrop, true, false); // slot 342
	return true;
}

// gamemd 0x521D30 InfantryClass::vt_entry_300(CoordStruct *, DWORD) const
CoordStruct * InfantryClass::vt_entry_300(CoordStruct * result, int weaponIndex) const
{
	// Into a buffer of its own, then copied.
	CoordStruct flh;
	*result = *GetFLH(&flh, weaponIndex, CoordStruct{0, 0, 0}); // slot 44
	return result;
}

// gamemd 0x51F330 InfantryClass::vt_entry_428()
void InfantryClass::vt_entry_428()
{
	int const weapon = SelectWeapon(nullptr); // slot 185
	if (Target != nullptr && IsCloseEnough(Target, weapon)) { // +0x2B4; slot 234
		return;
	}
	CoordStruct here = Location; // +0x9C
	AbstractClass * const threat = GreatestThreat(1, &here, false); // slot 241
	if (Target != nullptr || threat != nullptr) {
		SetTarget(threat); // slot 242
		if (threat != nullptr) {
			return;
		}
	}
	if (CurrentMission != Mission::Guard && !GetTechnoType()->JumpJet) { // +0xAC; slot 33, +0xD94
		EnterIdleMode(false, true); // slot 289
	}
}

// gamemd 0x522700 InfantryClass::DisguiseAs(AbstractClass *)
void InfantryClass::DisguiseAs(AbstractClass * target)
{
	if (target == nullptr || target->WhatAmI() != AbstractType::Infantry) { // slot 11
		return;
	}
	TechnoClass::DisguiseAs(target); // 0x70E280
	ObjectClass * const other = static_cast<ObjectClass *>(target);
	if (other->IsDisguised()) { // slot 49
		Disguise = other->GetDisguise(true);                 // slot 51; +0x518
		DisguisedAsHouse = other->GetDisguiseHouse(true);    // slot 52; +0x51C
		return;
	}
	Disguise = other->GetType();                // slot 34
	DisguisedAsHouse = other->GetOwningHouse(); // slot 15
}

// gamemd 0x51F660 InfantryClass::Mission_Move()
int InfantryClass::Mission_Move()
{
	if (SequenceAnim == Sequence::Deploy || SequenceAnim == Sequence::Deployed // +0x6C4
		|| SequenceAnim == Sequence::DeployedFire || SequenceAnim == Sequence::DeployedIdle) {
		if (GetOwningHouse()->IsControlledByHuman()) { // slot 15; 0x50B730
			SetDestination(nullptr, true); // slot 288
			return 1;
		}
		if (Type->UndeployDelay <= -1) { // +0x6C0, +0x6C4
			PlayAnim(Sequence::Undeploy, false, false); // slot 342
			return Type->Sequence->Sequences[static_cast<int>(Sequence::Undeploy)].CountFrames; // +0xE3C, +0x460
		}
	}
	return FootClass::Mission_Move(); // 0x4D4200
}

// gamemd 0x51F3E0 InfantryClass::Mission_Attack()
int InfantryClass::Mission_Attack()
{
	if ((Type->C4 || HasAbility(14)) && Target != nullptr && Target->WhatAmI() == AbstractType::Building) { // +0x6C0, +0xEC2; 0x70D0D0; +0x2B4
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(Target)->Type; // +0x520
		if (type->CanC4 && !type->InvisibleInGame) { // +0x1577, +0x1701
			SetDestination(Target, true); // slot 288
			QueueMission(Mission::Sabotage, false); // slot 122
			return 1;
		}
	}
	if (!Owner->IsControlledByHuman() && Target != nullptr && Target->WhatAmI() == AbstractType::Building) { // +0x21C; 0x50B730
		if (Type->Infiltrate // +0xEBE
			|| ((Type->Occupier || Type->Assaulter) // +0xEB4, +0xEB5
				&& static_cast<BuildingClass *>(Target)->CanBeOccupiedBy(this))) { // 0x457CE0
			SetDestination(Target, true); // slot 288
			ForceMission(Mission::Capture); // slot 124
			return 1;
		}
	}
	if (Owner->IsControlledByHuman()
		&& (SequenceAnim == Sequence::Deploy || SequenceAnim == Sequence::Deployed // +0x6C4
			|| SequenceAnim == Sequence::DeployedFire || SequenceAnim == Sequence::DeployedIdle)) {
		vt_entry_428(); // slot 266
		int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
		return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
	}
	return FootClass::Mission_Attack(); // 0x4D4DC0
}

// gamemd 0x51F540 InfantryClass::Mission_Hunt()
int InfantryClass::Mission_Hunt()
{
	if (!Owner->IsControlledByHuman() && Target != nullptr && Target->WhatAmI() == AbstractType::Building) { // +0x21C; 0x50B730; +0x2B4
		if (Type->Infiltrate // +0x6C0, +0xEBE
			|| ((Type->Occupier || Type->Assaulter) // +0xEB4, +0xEB5
				&& static_cast<BuildingClass *>(Target)->CanBeOccupiedBy(this))) { // 0x457CE0
			SetDestination(Target, true); // slot 288
			ForceMission(Mission::Capture); // slot 124
			return 1;
		}
	}
	if (!Owner->IsControlledByHuman()
		&& (SequenceAnim == Sequence::Deploy || SequenceAnim == Sequence::Deployed // +0x6C4
			|| SequenceAnim == Sequence::DeployedFire || SequenceAnim == Sequence::DeployedIdle)
		&& Target == nullptr) {
		PlayAnim(Sequence::Undeploy, false, false); // slot 342
		return 1;
	}
	return FootClass::Mission_Hunt(); // 0x4D5350
}

// gamemd 0x51E140 InfantryClass::GreatestThreat(unsigned, CoordStruct *, bool)
AbstractClass * InfantryClass::GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy)
{
	if (!Owner->IsControlledByHuman() && Type->Engineer) { // +0x21C; 0x50B730; +0x6C0, +0xEC3
		AbstractClass * const capture = Owner->ToCapture; // +0x54E0
		if (capture != nullptr) {
			CoordStruct there;
			capture->GetCoords(&there); // slot 18
			CoordStruct here;
			GetCoords(&here);
			double const dx = static_cast<double>(here.X - there.X);
			double const dy = static_cast<double>(here.Y - there.Y);
			double const dz = static_cast<double>(here.Z - there.Z);
			int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x4CAC40; 0x7C5F00
			if (distance < 0xF00) {
				return Owner->ToCapture;
			}
		}
		threat |= 0x200;
	}
	if (Type->VehicleThief && Destination != nullptr // +0xEC6; +0x5A4
		&& (Destination->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
		ObjectClass * const vehicle = static_cast<ObjectClass *>(Destination);
		if (vehicle->IsStrange() && !vehicle->GetTechnoType()->IsTrain // slot 32; slot 33, +0xC94
			&& DistanceFrom3D(Destination) < 0xF00) { // 0x5F6360
			return Destination;
		}
	}
	if (!IsArmed()) { // slot 171
		if (Type->VehicleThief) {
			threat = (threat & ~0xA4u) | 0x10u;
		} else if (!Type->Infiltrate) { // +0xEBE
			return nullptr;
		}
	}
	if ((threat & 0x1B978u) == 0) {
		if (GetWeapon(0)->WeaponType != nullptr) { // slot 254
			threat |= GetWeapon(0)->WeaponType->AllowedThreats(); // 0x772A90
		}
		if (GetWeapon(1)->WeaponType != nullptr) {
			threat |= GetWeapon(1)->WeaponType->AllowedThreats();
		}
	}
	if (IsArmed()) {
		// The original reads the primary weapon's warhead without a test;
		// a soldier armed without one (or a warhead) keeps its bits here.
		WeaponTypeClass const * const weapon = GetWeapon(0)->WeaponType;
		if (weapon != nullptr && weapon->Warhead != nullptr && weapon->Warhead->unknown_bool_149) { // +0xAC, +0x149
			threat &= ~0xB4u;
		}
	}
	if ((Type->C4 || HasAbility(14)) && !Owner->IsControlledByHuman()) { // +0xEC2; 0x70D0D0
		threat |= 0x20;
	}
	if (Type->Thief) { // +0xEC5
		threat |= 0x240;
	}
	return FootClass::GreatestThreat(threat, coords, onlyTargetHouseEnemy); // 0x4D9920
}
