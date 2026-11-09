#include "techno/technoclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// Frames left on a timer: TimeLeft less the frames since StartTime, 0 once
// those exceed it; the whole TimeLeft while the timer never started. The
// converted methods inline this arithmetic.
int FramesLeft(CDTimerClass const & timer)
{
	int left = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int elapsed = Unsorted::CurrentFrame - timer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	return left;
}

// product / 2^shift rounded toward zero: the original adds 2^shift - 1 to a
// negative product before the arithmetic shift.
int ShiftTowardZero(int product, int shift)
{
	return (product + ((product >> 31) & ((1 << shift) - 1))) >> shift;
}

} // namespace

// gamemd 0x70ECE0 RecoilData::Fire()
void RecoilData::Fire()
{
	if (Travel != 0) {
		State = Compressing;
		TravelFramesLeft = CompressFrames;
		if (CompressFrames < 1) {
			TravelFramesLeft = 1;
		}
		// Float policy: an x87 division of the two ints stored as a float;
		// exact whenever the quotient is representable, else subject to the
		// game's truncating rounding.
		TravelPerFrame = static_cast<float>(static_cast<double>(Travel) / static_cast<double>(TravelFramesLeft));
	}
}

// gamemd 0x70ED10 RecoilData::Update()
void RecoilData::Update()
{
	int state = State;
	if (state == Inactive) {
		return;
	}
	TravelSoFar = static_cast<float>(static_cast<double>(TravelPerFrame) + static_cast<double>(TravelSoFar));
	int left = TravelFramesLeft - 1;
	TravelFramesLeft = left;
	if (left > 0) {
		return;
	}
	if (state == Compressing) {
		State = Holding;
		TravelFramesLeft = HoldFrames;
		TravelPerFrame = 0.0f;
		if (HoldFrames > 1) {
			return;
		}
		// A hold of one frame or less goes straight on to recovering.
	} else if (state != Holding) {
		if (state == Recovering) {
			State = Inactive;
			TravelSoFar = 0.0f;
		}
		return;
	}
	State = Recovering;
	TravelFramesLeft = RecoverFrames;
	if (RecoverFrames < 1) {
		TravelFramesLeft = 1;
	}
	TravelPerFrame = static_cast<float>(-(static_cast<double>(Travel) / static_cast<double>(TravelFramesLeft)));
}

// gamemd 0x70C610 TechnoClass::SetArchiveTarget(AbstractClass * target)
void TechnoClass::SetArchiveTarget(AbstractClass * target)
{
	ArchiveTarget = target;
}

// gamemd 0x705D20 TechnoClass::GetPlanningToken() const
// (?) named by behavior, see the header
PlanningTokenClass * TechnoClass::GetPlanningToken() const
{
	return PlanningToken;
}

// gamemd 0x705D10 TechnoClass::SetPlanningToken(PlanningTokenClass * token)
// (?) named by behavior, see the header
void TechnoClass::SetPlanningToken(PlanningTokenClass * token)
{
	PlanningToken = token;
}

// gamemd 0x70D0D0 TechnoClass::HasAbility(int ability) const
bool TechnoClass::HasAbility(int ability) const
{
	if (!Veterancy.IsVeteran() && !Veterancy.IsElite()) {
		return false;
	}
	TechnoTypeClass const * type = GetTechnoType();
	// Unchecked index into the 18-entry ability lists, as in the original.
	if (Veterancy.IsVeteran() && type->VeteranAbilities.Flags[ability]) {
		return true;
	}
	if (Veterancy.IsElite() && (type->VeteranAbilities.Flags[ability] || type->EliteAbilities.Flags[ability])) {
		return true;
	}
	return false;
}

// gamemd 0x70E1A0 TechnoClass::GetTurretWeapon()
// Slot 253; the body is the same in every class's vtable.
WeaponStruct * TechnoClass::GetTurretWeapon()
{
	if (GetTechnoType()->HasMultipleTurrets()) {
		return GetWeapon(CurrentWeaponNumber);
	}
	return GetWeapon(0);
}

// gamemd 0x6F3970 TechnoClass::CombatDamage(int which)
int TechnoClass::CombatDamage(int which)
{
	if (which != -1) {
		// The slot is dereferenced without a null check here (the original
		// calls GetWeapon three times for the same slot).
		WeaponStruct const * slot = GetWeapon(which);
		int total = 0;
		if (slot->WeaponType != nullptr) {
			total = slot->WeaponType->Damage + slot->WeaponType->AmbientDamage;
		}
		return total;
	}
	if (!GetTechnoType()->HasMultipleTurrets() || GetTechnoType()->IsGattling) {
		int total = 0;
		int counted = 0;
		WeaponStruct const * primary = GetWeapon(0);
		if (primary->WeaponType != nullptr) {
			total = primary->WeaponType->Damage + primary->WeaponType->AmbientDamage;
			counted = 1;
		}
		WeaponStruct const * secondary = GetWeapon(1);
		if (secondary->WeaponType != nullptr) {
			total += secondary->WeaponType->Damage + secondary->WeaponType->AmbientDamage;
			++counted;
		}
		if (counted == 0) {
			return 0;
		}
		return total / counted;
	}
	WeaponStruct const * current = GetWeapon(CurrentWeaponNumber);
	if (current == nullptr) {
		return 0;
	}
	if (current->WeaponType != nullptr) {
		// The original divides by 1 here: the average of one weapon.
		return (current->WeaponType->Damage + current->WeaponType->AmbientDamage) / 1;
	}
	return 0;
}

// gamemd 0x6339B0 TechnoClass::GetControllingHouse() const
int TechnoClass::GetControllingHouse() const
{
	int index = Owner->ArrayIndex;
	if (Owner->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) {
		return HouseClass::CurrentPlayer->ArrayIndex;
	}
	return index;
}

// gamemd 0x7105E0 TechnoClass::IsMindControlled() const
bool TechnoClass::IsMindControlled() const
{
	return MindControlledBy != nullptr || MindControlledByAUnit;
}

// gamemd 0x70F7E0 TechnoClass::TargetingTimerFinished() const
bool TechnoClass::TargetingTimerFinished() const
{
	return FramesLeft(TargetingTimer) == 0;
}

// gamemd 0x70DDD0 TechnoClass::SetCurrentWeaponStage(int stage)
void TechnoClass::SetCurrentWeaponStage(int stage)
{
	if (stage >= 0) {
		CurrentGattlingStage = stage;
	}
}

// gamemd 0x70DE00 TechnoClass::SetGattlingValue(int value)
// (?) YRpp: sub_70DE00; named by behavior
void TechnoClass::SetGattlingValue(int value)
{
	if (value >= 0) {
		GattlingValue = value;
	}
}

// gamemd 0x70E380 TechnoClass::GetInvulnerabilityTintIntensity(int intensity) const
int TechnoClass::GetInvulnerabilityTintIntensity(int intensity) const
{
	int left = FramesLeft(IronTintTimer);
	int scale;
	switch (IronTintStage) {
	case 1:
		scale = ((12 - left) * 256) / 6;
		break;
	case 2:
	case 8:
		scale = 0x200;
		break;
	case 3:
		scale = (left * 0x1CD + 0x3FC) / 0x14;
		break;
	case 4:
		scale = ShiftTowardZero(left * -0x4D + 0x400, 3);
		break;
	case 5:
		scale = ShiftTowardZero(left * 0x4D + 0x330, 4);
		break;
	case 6:
		scale = 0x33;
		break;
	case 7:
		scale = (left * -0x1CD + 0xC00) / 6;
		break;
	case 9:
		scale = ((left + 0x14) * 256) / 0x14;
		break;
	default:
		return intensity;
	}
	// Arithmetic shift: a negative product rounds toward minus infinity.
	int result = (scale * intensity) >> 8;
	return result > 2000 ? 2000 : result;
}

// gamemd 0x70E4B0 TechnoClass::GetAirstrikeTintIntensity(int intensity) const
int TechnoClass::GetAirstrikeTintIntensity(int intensity) const
{
	int left = FramesLeft(AirstrikeTintTimer);
	int scale;
	switch (AirstrikeTintStage) {
	case 1:
	case 7:
		scale = ((12 - left) * 256) / 6;
		break;
	case 2:
	case 8:
		scale = 0x200;
		break;
	case 3:
	case 9:
		scale = ((left + 0x14) * 256) / 0x14;
		break;
	case 4:
		scale = ShiftTowardZero((0x80 - left) * 256, 6);
		break;
	case 5:
		scale = ShiftTowardZero((left + 0x40) * 256, 6);
		break;
	case 6:
		scale = 0x100;
		break;
	default:
		return intensity;
	}
	int result = (scale * intensity) >> 8;
	return result > 2000 ? 2000 : result;
}

// gamemd 0x70FEC0 TechnoClass::IsBeingDrained() const
// YRpp: BuildingClass::IsBeingDrained; reads a TechnoClass field only.
bool TechnoClass::IsBeingDrained() const
{
	return DrainingMe != nullptr;
}

// gamemd 0x70FBD0 TechnoClass::IsDeactivated() const
// YRpp: UnitClass::IsDeactivated; reads a TechnoClass field only.
bool TechnoClass::IsDeactivated() const
{
	return Deactivated;
}

#include "capture/capturemanagerclass.h"

TechnoClass * TechnoClass::SidebarTabObjects[2] = {nullptr, nullptr};

// gamemd 0x70E360 TechnoClass::GetEffectTintIntensity(int intensity) const
int TechnoClass::GetEffectTintIntensity(int intensity) const
{
	return GetAirstrikeTintIntensity(GetInvulnerabilityTintIntensity(intensity));
}

// gamemd 0x70F820 TechnoClass::GetOriginalOwner() const
HouseClass * TechnoClass::GetOriginalOwner() const
{
	if (MindControlledBy != nullptr) {
		return MindControlledBy->CaptureManager->GetOriginalOwner(this);
	}
	if (MindControlledByHouse != nullptr) {
		return OriginallyOwnedByHouse;
	}
	return Owner;
}

// gamemd 0x734270 TechnoClass::ClearSidebarTabObject(TechnoClass * techno)
// A member in the executable (the object in ECX, null allowed).
void TechnoClass::ClearSidebarTabObject(TechnoClass * techno)
{
	if (techno == nullptr) {
		SidebarTabObjects[0] = nullptr;
		SidebarTabObjects[1] = nullptr;
		return;
	}
	if (techno == SidebarTabObjects[0]) {
		SidebarTabObjects[0] = nullptr;
		return;
	}
	if (techno == SidebarTabObjects[1]) {
		SidebarTabObjects[1] = nullptr;
	}
}

#include "types/objecttypeclass.h"

// TechnoClass::GetTechnoType() const at 0x6F3270: no pseudocode
// (vtable-only); the disassembly is `mov eax, [ecx]; jmp [eax+0x88]`: the
// type slot's answer, which the four concrete classes fill with their Type.
TechnoTypeClass * TechnoClass::GetTechnoType() const
{
	return static_cast<TechnoTypeClass *>(GetType());
}

// gamemd 0x701140 TechnoClass::CanBeRepaired() const
// (Ghidra's FUN_00701140; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::CanBeRepaired() const
{
	if (WhatAmI() != AbstractType::Building) {
		return false;
	}
	if (GetTechnoType()->Repairable) {
		// Health against the type's Strength, the latter through slot 34.
		if (Health != GetType()->Strength) {
			return true;
		}
	}
	return false;
}

// TechnoClass::Reveal() at 0x703850: no pseudocode (vtable-only); the
// disassembly pushes 0 and calls slot 279: Uncloak(false).
void TechnoClass::Reveal()
{
	Uncloak(false);
}

// TechnoClass::IsIronCurtained() const at 0x41BF40: no pseudocode
// (vtable-only); from the disassembly, the frames left on IronCurtainTimer
// (TimeLeft less the frames since StartTime while it runs, 0 once those
// exceed it) are compared with zero.
bool TechnoClass::IsIronCurtained() const
{
	return FramesLeft(IronCurtainTimer) > 0;
}

// TechnoClass::GetLastFlightMapCoords(CellStruct *) const at 0x459DB0: no
// pseudocode (vtable-only); the disassembly copies the dword at 0x89C818,
// uninitialized storage nothing in the pseudocode writes.
CellStruct * TechnoClass::GetLastFlightMapCoords(CellStruct * result) const
{
	*result = CellStruct{0, 0};
	return result;
}

// gamemd 0x70F850 TechnoClass::Guard()
// (Ghidra's FUN_0070f850; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::Guard()
{
	SetDestination(nullptr, true); // slot 288
	SetTarget(nullptr);            // slot 242
	ArchiveTarget = nullptr;
	ForceMission(Mission::Guard);  // slot 124
}

// gamemd 0x70E140 TechnoClass::GetWeapon(int)
// (Ghidra's FUN_0070e140; the name is the slot's in YRpp's TechnoClass.h)
WeaponStruct * TechnoClass::GetWeapon(int index)
{
	if (index == -1) {
		return nullptr;
	}
	if (Veterancy.IsElite()) {
		// The type is fetched through slot 33 for each lookup.
		WeaponStruct * const elite = GetTechnoType()->GetEliteWeapon(index);
		if (elite != nullptr && elite->WeaponType != nullptr) {
			return elite;
		}
	}
	return GetTechnoType()->GetWeapon(index);
}

// gamemd 0x709A30 TechnoClass::SetDestination(AbstractClass*, bool)
// (Ghidra's FUN_00709a30; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::SetDestination(AbstractClass *, bool)
{
	// A bare `ret 8`: a TechnoClass that is not a FootClass or a
	// BuildingClass goes nowhere.
}

// gamemd 0x70E280 TechnoClass::DisguiseAs(AbstractClass*)
void TechnoClass::DisguiseAs(AbstractClass * target)
{
	if (target != nullptr) {
		Disguised = true;
		DisguiseCreationFrame = Unsorted::CurrentFrame;
	}
	RadarTrackingFlash(); // slot 295
}

// gamemd 0x7104A0 TechnoClass::ExitedOpenTopped(TechnoClass*)
void TechnoClass::ExitedOpenTopped(TechnoClass * passenger) const
{
	if (passenger != nullptr) {
		passenger->InOpenToppedTransport = false;
	}
}

#include "temporal/temporalclass.h"

TechnoClass ** TechnoClass::ArrayItems = nullptr;
int TechnoClass::ArrayCount = 0;

// gamemd 0x6FB080 TechnoClass::StartReloading()
void TechnoClass::StartReloading()
{
	// The type is fetched through slot 33 before every read, as in the
	// original.
	if (Ammo < GetTechnoType()->Ammo) {
		if (Ammo == 0 && GetTechnoType()->EmptyReload != -1) {
			// The timer's clock word (+0x200) receives an uninitialized stack
			// word in the original; it is left alone here.
			ReloadTimer.StartTime = Unsorted::CurrentFrame;
			ReloadTimer.TimeLeft = GetTechnoType()->EmptyReload;
			return;
		}
		int units = 1;
		if (GetTechnoType()->PipWrap != 0) {
			units = Ammo / GetTechnoType()->PipWrap;
		}
		ReloadTimer.StartTime = Unsorted::CurrentFrame;
		ReloadTimer.TimeLeft = GetTechnoType()->Reload + GetTechnoType()->ReloadIncrement * units * units;
	}
}

// gamemd 0x70DC60 TechnoClass::HasMultipleTurrets() const
// (?) Ghidra's FUN_0070DC60; named by behavior
bool TechnoClass::HasMultipleTurrets() const
{
	return GetTechnoType()->HasMultipleTurrets();
}

// gamemd 0x70E2B0 TechnoClass::IronCurtain(int, HouseClass*, bool)
// (Ghidra's FUN_0070E2B0; the name is the slot's in YRpp's ObjectClass.h)
void TechnoClass::IronCurtain(int duration, HouseClass * /*source*/, bool forceShield)
{
	// The timer's clock word receives an uninitialized stack word in the
	// original; left alone here.
	IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	IronTintStage = 0;
	IronCurtainTimer.TimeLeft = duration;
	ForceShielded = forceShield ? 1 : 0;
}

// gamemd 0x70C5C0 TechnoClass::IsWarpingIn() const
// (Ghidra's FUN_0070C5C0; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::IsWarpingIn() const
{
	return WarpingOut;
}

// gamemd 0x70C5D0 TechnoClass::IsWarpingSomethingOut() const
// (Ghidra's FUN_0070C5D0; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::IsWarpingSomethingOut() const
{
	return TemporalImUsing != nullptr && TemporalImUsing->Target != nullptr;
}

// gamemd 0x701120 TechnoClass::IsArmed() const
// (Ghidra's FUN_00701120; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::IsArmed() const
{
	WeaponStruct const * weapon = const_cast<TechnoClass *>(this)->GetTurretWeapon(); // slot 253
	return weapon != nullptr && weapon->WeaponType != nullptr;
}

// gamemd 0x41BF30 TechnoClass::IsEngineer() const
// (Ghidra's FUN_0041BF30; the name is the slot's in YRpp's TechnoClass.h.
// The body lies in the lower range; it is this class's slot.)
bool TechnoClass::IsEngineer() const
{
	return false;
}

// gamemd 0x41BFB0 TechnoClass::CanOccupyFire() const
// (Ghidra's FUN_0041BFB0; the slot's name in YRpp's TechnoClass.h; the
// body lies in the lower range.)
bool TechnoClass::CanOccupyFire() const
{
	return false;
}

// gamemd 0x70F110 TechnoClass::RefreshMegaMission()
// (Ghidra's FUN_0070F110; the slot's name in YRpp's TechnoClass.h)
bool TechnoClass::RefreshMegaMission()
{
	return false;
}

// gamemd 0x6F3820 TechnoClass::SelectNavalTargeting(AbstractClass*) const
// (Ghidra's FUN_006F3820; the slot's name in YRpp's TechnoClass.h)
int TechnoClass::SelectNavalTargeting(AbstractClass * target) const
{
	if (target == nullptr || (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return -1;
	}
	TechnoClass const * techno = static_cast<TechnoClass const *>(target);
	// Four fetches of the target's type through slot 33 in the original.
	bool const underwater = techno->GetTechnoType()->Underwater;
	bool const organic = techno->GetTechnoType()->Organic;
	int const speedType = techno->GetTechnoType()->SpeedType;
	bool const unnatural = techno->GetTechnoType()->Unnatural;
	switch (GetTechnoType()->NavalTargeting) {
	case 0: // Underwater_Never
		if (!underwater) {
			return 0;
		}
		return techno->CloakState != 0 ? -1 : 0;
	case 1: // Underwater_Secondary
		return underwater ? 1 : 0;
	case 2: // Underwater_Only
		return underwater ? 0 : -1;
	case 3: // Organic_Secondary
		if (organic || unnatural) {
			return 1;
		}
		break;
	case 4: // Seal_Special: SpeedType 3 (Amphibious) is spared
		if (speedType != 3 && !organic) {
			return 1;
		}
		break;
	case 6: // Naval_None
		return -1;
	default:
		break;
	}
	return 0;
}

#include "rules/rulesclass.h"

// gamemd 0x6F4A70 TechnoClass::Mark(MarkType)
bool TechnoClass::Mark(MarkType mark)
{
	if (!ObjectClass::Mark(mark)) {
		return false;
	}
	if (IsTether) {
		SendToFirstLink(RadioCommand::RequestRedraw); // slot 157
	}
	return true;
}

// gamemd 0x708B40 TechnoClass::GetThreatValue() const
int TechnoClass::GetThreatValue() const
{
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	if (type == nullptr) {
		return 0;
	}
	if (WhatAmI() == AbstractType::Building) {
		// The occupant count is asked twice (slot 258), the rule read in
		// between.
		if (GetOccupantCount() > 0) {
			int const perOccupant = RulesClass::Instance->ThreatPerOccupant;
			return GetOccupantCount() * perOccupant;
		}
		if (BunkerLinkedItem != nullptr) {
			return BunkerLinkedItem->GetTechnoType()->ThreatPosed;
		}
	}
	return type->ThreatPosed;
}

// gamemd 0x705D50 TechnoClass::IsNotWarpingIn() const
bool TechnoClass::IsNotWarpingIn() const
{
	return !IsWarpingIn(); // slot 118
}

// gamemd 0x70EFE0 TechnoClass::GetDefaultSpeed() const
int TechnoClass::GetDefaultSpeed() const
{
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	if (type != nullptr) {
		return type->Speed;
	}
	return 0;
}
