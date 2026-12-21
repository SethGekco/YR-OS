#include "techno/technoclass.h"

#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "platform/time.h"

#include "bullettype/bullettypeclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/voxlib.h"
#include "runtime/math.h"
#include "trajectory/ballistics.h"
#include "trajectory/trajectoryhelper.h"
#include "runtime/fpu.h"
#include "event/eventclass.h"
#include "house/houseclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// Frames left on a timer: TimeLeft less the frames since StartTime, 0 once
// those exceed it; the whole TimeLeft while the timer never started. The
// converted methods inline this arithmetic.
int FramesLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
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

TechnoClass * TechnoClass::SidebarTabObjects[2] = {nullptr, nullptr}; // 0xB0FE5C

// gamemd 0x7342A0 TechnoClass::GetStructureTabObject() (?)
TechnoClass * TechnoClass::GetStructureTabObject()
{
	return SidebarTabObjects[0]; // 0xB0FE5C
}

// gamemd 0x7342B0 TechnoClass::GetDefenseTabObject() (?)
TechnoClass * TechnoClass::GetDefenseTabObject()
{
	return SidebarTabObjects[1]; // 0xB0FE60
}

// gamemd 0x70E360 TechnoClass::GetEffectTintIntensity(int intensity) const
int TechnoClass::GetEffectTintIntensity(int intensity) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 IronCurtain.ExtraTintIntensity=,
		// ForceShield.ExtraTintIntensity= (Phobos 0.4).
		return GetAirstrikeTintIntensity(Library::Delta4::Extra_Tint_Intensity(this, GetInvulnerabilityTintIntensity(intensity)));
	} else {
		return GetAirstrikeTintIntensity(GetInvulnerabilityTintIntensity(intensity));
	}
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

unsigned TechnoClass::TeamSelectTime = 0xFFFFFF9Cu; // 0x845550
int TechnoClass::TeamSelectNumber = -1;             // 0x845554
unsigned TechnoClass::EventJumpTime = 0xFFFFFF9Cu;  // 0x845558
int TechnoClass::CheerFrame = -100;                 // 0x84555C

// gamemd 0x734210 TechnoClass::Reset_Hotkey_Timers() (?)
void TechnoClass::Reset_Hotkey_Timers()
{
	TeamSelectTime = Platform_TimeGetTime() - 1601u; // 0x641
	TeamSelectNumber = -1;
	unsigned const now = Platform_TimeGetTime();
	CheerFrame = -100;
	EventJumpTime = now - 1601u;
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

// gamemd 0x6F3270 TechnoClass::GetTechnoType() const
// `mov eax, [ecx]; jmp [eax+0x88]`: the type slot's answer, which the four
// concrete classes fill with their Type.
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

// gamemd 0x703850 TechnoClass::Reveal()
// Pushes 0 and calls slot 279: Uncloak(false).
void TechnoClass::Reveal()
{
	Uncloak(false);
}

// gamemd 0x41BF40 TechnoClass::IsIronCurtained() const
// The frames left on IronCurtainTimer (+0x18C; TimeLeft +0x194 less the
// frames since StartTime while it runs, 0 once those reach it) compared
// with zero.
bool TechnoClass::IsIronCurtained() const
{
	return FramesLeft(IronCurtainTimer) > 0;
}

// gamemd 0x459DB0 TechnoClass::GetLastFlightMapCoords(CellStruct *) const
// Copies the dword at 0x89C818, the zero cell nothing writes.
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


#include "game/initialvalues.h"
#include "object/pointerexpirednotification.h"
#include "scenario/scenarioclass.h"

DynamicVectorClass<TechnoClass *> & TechnoClass::Array = InitialValues::TechnoClass_Array;
DynamicVectorClass<AbstractClass *> & TechnoClass::NotifyInvalidHouse = PointerExpiredNotification::NotifyInvalidHouse.Array;

// gamemd 0x6F2B40 TechnoClass::TechnoClass(HouseClass*)
TechnoClass::TechnoClass(HouseClass * owner)
	: RadioClass()
{
	// The field stores in the order of the original; the member
	// constructors it calls are named where they run. Every timer is
	// started at the current frame with nothing left, except the targeting
	// timer (45 frames).
	int const frame = Unsorted::CurrentFrame;
	Flashing.DurationRemaining = 0;
	Flashing.FlashingNow = false;
	Animation.Value = 0;
	Animation.HasChanged = false;
	Animation.Timer.TimeLeft = 0;
	Animation.Timer.StartTime = frame;
	Animation.Rate = 0;
	Animation.Step = 1;
	Passengers.NumPassengers = 0;
	Passengers.FirstPassenger = nullptr;
	Transporter = nullptr;
	LastFireBulletFrame = -100;
	CurrentTurretNumber = -1;
	unknown_int_128 = -1;
	BehindAnim = nullptr;
	DeployAnim = nullptr;
	InAir = false;
	CurrentWeaponNumber = 0;
	CurrentRanking = -1;
	CurrentGattlingStage = 0;
	GattlingValue = 0;
	TurretAnimFrame = 0;
	Veterancy = VeterancyStruct();
	ArmorMultiplier = 1.0;
	FirepowerMultiplier = 1.0;
	IdleActionTimer.StartTime = frame;
	IdleActionTimer.TimeLeft = 0;
	RadarFlashTimer.TimeLeft = 0;
	RadarFlashTimer.StartTime = frame;
	TargetingTimer.StartTime = frame;
	TargetingTimer.TimeLeft = 45;
	IronCurtainTimer.TimeLeft = 0;
	IronCurtainTimer.StartTime = frame;
	IronTintTimer.StartTime = frame;
	IronTintTimer.TimeLeft = 0;
	IronTintStage = 10;
	AirstrikeTimer.StartTime = frame;
	AirstrikeTimer.TimeLeft = 0;
	AirstrikeTintTimer.TimeLeft = 0;
	AirstrikeTintTimer.StartTime = frame;
	ForceShielded = 0;
	Deactivated = false;
	DrainTarget = nullptr;
	DrainingMe = nullptr;
	DrainAnim = nullptr;
	Disguised = false;
	DisguiseCreationFrame = 0;
	InfantryBlinkTimer.TimeLeft = 0;
	InfantryBlinkTimer.StartTime = frame;
	DisguiseBlinkTimer.StartTime = frame;
	DisguiseBlinkTimer.TimeLeft = 0;
	UnlimboingInfantry = false;
	ReloadTimer.StartTime = frame;
	ReloadTimer.TimeLeft = 0;
	RadarPosition = Point2D{0, 0};
	DisplayProductionTo = 0;
	Group = -1;
	ArchiveTarget = nullptr;
	Owner = owner;
	CloakState = 0;
	CloakProgress.Value = 0;
	CloakProgress.HasChanged = false;
	CloakProgress.Timer.StartTime = frame;
	CloakProgress.Timer.TimeLeft = 0;
	CloakProgress.Rate = 0;
	CloakProgress.Step = 1;
	CloakDelayTimer.TimeLeft = 0;
	CloakDelayTimer.StartTime = frame;
	WarpFactor = 0.0f;
	unknown_bool_250 = false;
	// Copied from the zero CoordStruct at 0xB0EA90 (YRpp:
	// CoordStruct::Empty), as is ChronoDestCoords below.
	LastSightCoords = CoordStruct{0, 0, 0};
	LastSightRange = 0;
	LastSightHeight = 0;
	GapSuperCharged = false;
	GeneratingGap = false;
	GapRadius = 0;
	BeingWarpedOut = false;
	WarpingOut = false;
	unknown_bool_272 = false;
	TemporalImUsing = nullptr;
	TemporalTargetingMe = nullptr;
	IsImmobilized = false;
	unknown_280 = 0;
	ChronoLockRemaining = 0;
	ChronoDestCoords = CoordStruct{0, 0, 0};
	BunkerLinkedItem = nullptr;
	PitchAngle = 0.0f;
	Airstrike = nullptr;
	Berzerk = false;
	BerzerkDurationLeft = 0;
	SprayOffsetIndex = 0;
	Uncrushable = false;
	DirectRockerLinkedUnit = nullptr;
	LocomotorTarget = nullptr;
	LocomotorSource = nullptr;
	Target = nullptr;
	LastTarget = nullptr;
	CaptureManager = nullptr;
	MindControlledBy = nullptr;
	MindControlledByAUnit = false;
	MindControlRingAnim = nullptr;
	MindControlledByHouse = nullptr;
	SpawnManager = nullptr;
	SpawnOwner = nullptr;
	SlaveManager = nullptr;
	SlaveOwner = nullptr;
	OriginallyOwnedByHouse = nullptr;
	RearmTimer.StartTime = frame;
	RearmTimer.TimeLeft = 0;
	ChargeTurretDelay = 0;
	Ammo = -1;
	Value = 0;
	Wave = nullptr;
	AngleRotatedSideways = 0.0f;
	AngleRotatedForwards = 0.0f;
	RockingSidewaysPerFrame = 0.0f;
	RockingForwardsPerFrame = 0.0f;
	HijackerInfantryType = -1;
	Tiberium = StorageClass();
	UnloadTimer = TransitionTimer();
	// FacingClass's constructors (0x4C91E0 with a rate of turn, 0x4C91C0
	// without) are the lower range's and not converted; their effect is
	// written out: both facings zero, the turn timer started with nothing
	// left, and the rate of turn (capped at 127) in the high byte of ROT.
	// The barrel turns at 3.
	BarrelFacing.DesiredFacing.Raw = 0;
	BarrelFacing.StartFacing.Raw = 0;
	BarrelFacing.RotationTimer.TimeLeft = 0;
	BarrelFacing.RotationTimer.StartTime = frame;
	BarrelFacing.ROT.Raw = static_cast<unsigned short>(3 << 8);
	PrimaryFacing.DesiredFacing.Raw = 0;
	PrimaryFacing.StartFacing.Raw = 0;
	PrimaryFacing.RotationTimer.TimeLeft = 0;
	PrimaryFacing.RotationTimer.StartTime = frame;
	PrimaryFacing.ROT.Raw = 0;
	SecondaryFacing.DesiredFacing.Raw = 0;
	SecondaryFacing.StartFacing.Raw = 0;
	SecondaryFacing.RotationTimer.TimeLeft = 0;
	SecondaryFacing.RotationTimer.StartTime = frame;
	SecondaryFacing.ROT.Raw = 0;
	CurrentBurstIndex = 0;
	TargetLaserTimer.StartTime = frame;
	TargetLaserTimer.TimeLeft = 0;
	SinkClipLine = 0;
	CountedAsOwned = false;
	IsSinking = false;
	WasSinkingAlready = false;
	unknown_bool_3CF = false;
	IsUseless = false;
	HasBeenAttacked = false;
	Cloakable = false;
	IsPrimaryFactory = false;
	Spawned = false;
	IsInPlayfield = false;
	// The recoils: travel 2 over one frame each way and one held;
	// TravelPerFrame and TravelFramesLeft are left alone.
	TurretRecoil.Travel = 2;
	TurretRecoil.CompressFrames = 1;
	TurretRecoil.RecoverFrames = 1;
	TurretRecoil.HoldFrames = 1;
	TurretRecoil.TravelSoFar = 0.0f;
	TurretRecoil.State = RecoilData::Inactive;
	BarrelRecoil.Travel = 2;
	BarrelRecoil.CompressFrames = 1;
	BarrelRecoil.RecoverFrames = 1;
	BarrelRecoil.HoldFrames = 1;
	BarrelRecoil.TravelSoFar = 0.0f;
	BarrelRecoil.State = RecoilData::Inactive;
	IsTether = false;
	IsAlternativeTether = false;
	IsOwnedByCurrentPlayer = false;
	DiscoveredByCurrentPlayer = false;
	DiscoveredByComputer = false;
	unknown_bool_41D = false;
	unknown_bool_41E = false;
	unknown_bool_41F = false;
	SightIncrease = 0;
	RecruitableA = true;
	RecruitableB = true;
	IsRadarTracked = false;
	IsOnCarryall = false;
	IsCrashing = false;
	WasCrashingAlready = false;
	IsBeingManipulated = false;
	BeingManipulatedBy = nullptr;
	ChronoWarpedByHouse = nullptr;
	unknown_bool_430 = false;
	IsMouseHovering = false;
	ShouldBeReselectOnUnlimbo = false;
	OldTeam = nullptr;
	CountedAsOwnedSpecial = false;
	Absorbed = false;
	unknown_bool_43A = false;
	unknown_43C = 0;
	// The three target vectors are built empty in place (no storage, a
	// growth step of 10): the members' own constructors here. The four
	// AudioControllers are constructed by 0x405BE0 (the lower range's, not
	// converted; the struct's default initializers stand in for it).
	TurretRotateSoundController = AudioController{};
	// Quirk kept: a fresh techno's turret sound counts as playing.
	IsTurretRotateSoundPlaying = 1;
	TurretIsRotating = 0;
	GattlingSoundController = AudioController{};
	IsGattlingSoundPlaying = false;
	unknown_4BC = 0;
	UnusedGattlingSoundController = AudioController{};
	IsUnusedGattlingSoundPlaying = false;
	unknown_4D8 = 0;
	QueuedVoiceSoundController = AudioController{};
	QueuedVoiceIndex = static_cast<unsigned>(-1);
	unknown_4F4 = static_cast<unsigned>(-1);
	unknown_bool_4F8 = false;
	unknown_4FC = static_cast<unsigned>(frame);
	QueueUpToEnter = nullptr;
	EMPLockRemaining = 0;
	FiringRadBeam = nullptr;
	PlanningToken = nullptr;
	Disguise = nullptr;
	DisguisedAsHouse = nullptr;

	// Two DynamicVectorClass::AddItem calls, inlined in the original.
	Array.AddItem(this);
	NotifyInvalidHouse.AddItem(this);

	AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	InitialOwner = owner;
	FireParticleSystem = nullptr;
	SparkParticleSystem = nullptr;
	NaturalParticleSystem = nullptr;
	DamageParticleSystem = nullptr;
	RailgunParticleSystem = nullptr;
	unk1ParticleSystem = nullptr;
	unk2ParticleSystem = nullptr;
	FiringParticleSystem = nullptr;

	// The low word of a draw from the scenario's generator. The executable
	// never builds a techno without a scenario and reads through the
	// pointer untested; without one (tests) the word is 0 here and nothing
	// is drawn.
	unknown_short_3C8 = ScenarioClass::Instance != nullptr
		? static_cast<short>(ScenarioClass::Instance->Random.Random())
		: static_cast<short>(0);
}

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
			if constexpr (Library::Points) {
				// LIBRARY Delta6 EMPTY_RELOAD, VeteranEmptyReload= (Phobos 0.5).
				ReloadTimer.TimeLeft = Library::Delta6::Reload_Time(this, ReloadTimer.TimeLeft, true);
			}
			return;
		}
		int units = 1;
		if (GetTechnoType()->PipWrap != 0) {
			units = Ammo / GetTechnoType()->PipWrap;
		}
		ReloadTimer.StartTime = Unsorted::CurrentFrame;
		ReloadTimer.TimeLeft = GetTechnoType()->Reload + GetTechnoType()->ReloadIncrement * units * units;
		if constexpr (Library::Points) {
			// LIBRARY Delta6 RELOAD, VeteranReload= (Phobos 0.5).
			ReloadTimer.TimeLeft = Library::Delta6::Reload_Time(this, ReloadTimer.TimeLeft, false);
		}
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
	if constexpr (Library::Points) {
		// LIBRARY Delta3 ForceWeapon.Naval.Decloaked= (Phobos 0.3): an
		// uncloaked underwater target.
		int const forced = Library::Delta3::Naval_Decloaked(this, techno);
		if (forced >= 0) {
			return forced;
		}
	}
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
		// LIBRARY Delta6 (Phobos 0.5's fix): a NeedsEngineer= building of
		// a MultiplayPassive= house poses none.
		if (Library::Points && Library::Delta6::No_Threat(this)) {
			return 0;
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
		// LIBRARY Delta4 UseDisguiseMovementSpeed= (Phobos 0.4).
		return Library::Points ? Library::Delta4::Disguise_Speed(this, type->Speed) : type->Speed;
	}
	return 0;
}

// gamemd 0x7013A0 TechnoClass::Override_Mission(Mission, AbstractClass *, AbstractClass *)
void TechnoClass::Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination)
{
	LastTarget = Target;
	MissionClass::Override_Mission(mission, target, destination);
	SetTarget(target); // slot 242
}

// gamemd 0x7013E0 TechnoClass::Mission_Revert()
bool TechnoClass::Mission_Revert()
{
	if (MissionClass::Mission_Revert()) {
		SetTarget(LastTarget); // slot 242
		return true;
	}
	return false;
}

// gamemd 0x6F3280 TechnoClass::CanScatter() const
bool TechnoClass::CanScatter() const
{
	// The mission is asked for up to three times (slot 97), as written.
	if (GetCurrentMission() != Mission::Sleep
		&& GetCurrentMission() != Mission::Sticky
		&& GetCurrentMission() != Mission::Unload) {
		return !GetTechnoType()->IsTrain; // slot 33; not checked for null
	}
	return false;
}

// gamemd 0x6F9E10 TechnoClass::IsVoxel() const
bool TechnoClass::IsVoxel() const
{
	if (GetTechnoType()->MainVoxel.VXL == nullptr) { // slot 33
		return false;
	}
	// The first byte of the VoxLib: set when its file did not load.
	return *reinterpret_cast<char const *>(GetTechnoType()->MainVoxel.VXL) == 0;
}

// gamemd 0x4E0150 TechnoClass::TurretFacing(DirStruct *) const
// FacingClass::Current (0x4C93D0) of PrimaryFacing (+0x388) into a local;
// the dword copied to the caller's buffer.
DirStruct * TechnoClass::TurretFacing(DirStruct * buffer) const
{
	*buffer = PrimaryFacing.Current();
	return buffer;
}

// gamemd 0x708BC0 TechnoClass::GetStoragePercentage() const
double TechnoClass::GetStoragePercentage() const
{
	if (GetTechnoType()->Storage != 0) { // slot 33
		// The total is stored as a double, then divided by the integer
		// (fdivr) under the game's rounding.
		double const total = Tiberium.GetTotalAmount();
		return FPU::Chop_Divide(total, static_cast<double>(GetTechnoType()->Storage));
	}
	return 0.0; // the double at 0x7E2800
}

// gamemd 0x708C30 TechnoClass::GetPipFillLevel() const
int TechnoClass::GetPipFillLevel() const
{
	// The amount and the full amount the type's PipScale shows, as doubles.
	double amount = 0.0;
	double full = 0.0;
	switch (GetTechnoType()->PipScale) { // slot 33; +0x3D4
	case 1: // Ammo
		amount = Ammo;                       // +0x2FC
		full = GetTechnoType()->GetPipMax(); // type slot 29
		break;
	case 2: // Tiberium: against the type's Storage
		amount = Tiberium.GetTotalAmount();  // +0x33C; 0x6C9650
		full = GetTechnoType()->Storage;     // +0x800
		break;
	case 3: // Passengers
		amount = Passengers.NumPassengers;   // +0x114
		full = GetTechnoType()->GetPipMax();
		break;
	case 5: // MindControl
		if (CaptureManager == nullptr) {     // +0x2BC
			return 0;
		}
		amount = CaptureManager->GetControlledCount(); // 0x4722D0
		full = GetTechnoType()->GetPipMax();
		break;
	default: // None, Power
		return 0;
	}
	// The pips (slot 29 asked again) times the share, plus a half,
	// truncated (0x7C5F00); a share that rounds to no pip shows one while
	// anything is held. A full amount of 0 gives an infinity or a NaN,
	// which _ftol turns into 0.
	int const pips = GetTechnoType()->GetPipMax();
	int level = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(pips, FPU::Chop_Divide(amount, full)), 0.5)); // 0x7E1738
	if (level == 0 && amount > 0.0) { // 0x7E2800
		level = 1;
	}
	return level;
}

// gamemd 0x6F3950 TechnoClass::GetCrewCount() const
int TechnoClass::GetCrewCount() const
{
	return GetTechnoType()->Crewed ? 1 : 0; // slot 33
}

// gamemd 0x708D70 TechnoClass::GetRealFacing(DirStruct *) const
DirStruct * TechnoClass::GetRealFacing(DirStruct * buffer) const
{
	DirStruct facing;
	*buffer = *TurretFacing(&facing); // slot 170
	return buffer;
}

bool TechnoClass::MoveFeedback = true;

// gamemd 0x708D90 TechnoClass::QueueVoice(int)
void TechnoClass::QueueVoice(int index)
{
	if (MoveFeedback && index != -1 && Owner->IsControlledByCurrentPlayer()) {
		QueuedVoiceIndex = static_cast<unsigned>(index);
	}
}

// gamemd 0x70DD50 TechnoClass::IsAreaFire() const
bool TechnoClass::IsAreaFire() const
{
	WeaponStruct const * const weapon = GetDeployWeapon(); // slot 252
	if (weapon != nullptr && weapon->WeaponType != nullptr) {
		return weapon->WeaponType->AreaFire;
	}
	return false;
}

// gamemd 0x70DD70 TechnoClass::IsNotSprayAttack() const
int TechnoClass::IsNotSprayAttack() const
{
	return GetTechnoType()->SprayAttack ? 0 : 1; // slot 33
}

// gamemd 0x70DDA0 TechnoClass::IsNotSprayAttack2() const
int TechnoClass::IsNotSprayAttack2() const
{
	return GetTechnoType()->SprayAttack ? 0 : 1; // slot 33
}

// gamemd 0x70E120 TechnoClass::GetDeployWeapon() const
WeaponStruct * TechnoClass::GetDeployWeapon() const
{
	// Slot 254 is not const here; it changes nothing.
	return const_cast<TechnoClass *>(this)->GetWeapon(IsNotSprayAttack()); // slots 249, 254
}

// gamemd 0x70D190 TechnoClass::GetFlashingIntensity(int) const
int TechnoClass::GetFlashingIntensity(int currentIntensity) const
{
	if ((Flashing.DurationRemaining & 2) == 2) {
		return currentIntensity <= 1500 ? 2000 : 500;
	}
	return currentIntensity;
}

// gamemd 0x7099E0 TechnoClass::IsItTimeForIdleActionYet() const
bool TechnoClass::IsItTimeForIdleActionYet() const
{
	// The timer's time left, written out as in the executable.
	int left = IdleActionTimer.TimeLeft;
	if (IdleActionTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - IdleActionTimer.StartTime;
		if (elapsed < left) {
			left -= elapsed;
		} else {
			left = 0;
		}
	}
	return left == 0;
}

// gamemd 0x70F000 TechnoClass::RespondMegaEventMission(EventClass *)
Mission TechnoClass::RespondMegaEventMission(EventClass * respondTo)
{
	// movsx: the event keeps the mission in one byte, read signed.
	return static_cast<Mission>(static_cast<signed char>(respondTo->MegaMission.Mission));
}

// gamemd 0x70F050 TechnoClass::GetAttackMoveCoords(CoordStruct *) const
CoordStruct * TechnoClass::GetAttackMoveCoords(CoordStruct * result) const
{
	result->X = -1;
	result->Y = -1;
	result->Z = -1;
	return result;
}

// gamemd 0x70F070 TechnoClass::CanUseWaypoint() const
bool TechnoClass::CanUseWaypoint() const
{
	// LIBRARY Delta6 BuildingWaypoints= (Phobos 0.5): buildings too.
	if (Library::Points && Library::Delta6::Building_Waypoints(this)) {
		return true;
	}
	return GetTechnoType()->CanUseWaypoint(); // slot 33, then the type's slot 40
}

// gamemd 0x70F090 TechnoClass::CanAttackOnTheMove() const
bool TechnoClass::CanAttackOnTheMove() const
{
	return GetTechnoType()->CanAttackMove(); // slot 33, then the type's slot 41
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "radar/radarclass.h"

// gamemd 0x70CCF0 TechnoClass::RadarTrackingFlash()
// (Ghidra's FUN_0070CCF0; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::RadarTrackingFlash()
{
	RadarClass::Instance.RefreshCrd(&RadarPosition);
}

// gamemd 0x7091D0 TechnoClass::CanPassiveAcquireTargets() const
bool TechnoClass::CanPassiveAcquireTargets() const
{
	if (IsWarpingSomethingOut()) { // slot 119
		return false;
	}
	if (SlaveOwner != nullptr) {
		return false;
	}
	if (!GetTechnoType()->CanPassiveAquire) {
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 CanPassiveAquire.Guard=, .Cloak= (Ares 0.A).
		if (Library::Gamma7::Holds_Fire(this)) {
			return false;
		}
	}
	if (WhatAmI() == AbstractType::Building
	    && static_cast<BuildingClass const *>(this)->Type->CanBeOccupied
	    && GetOccupantCount() == 0) { // slot 258
		return false;
	}
	bool const controlBusy = CaptureManager != nullptr && CaptureManager->CannotControlAnyMore();
	// The engineer question is asked before the mind-control answer is
	// used.
	if (IsEngineer() && Owner->IsControlledByHuman()) { // slot 204
		return false;
	}
	return !controlBusy && IsArmed(); // slot 171
}

#include "foot/footclass.h"

// gamemd 0x70FEE0 TechnoClass::ReleaseLocomotor(bool)
void TechnoClass::ReleaseLocomotor(bool setTarget)
{
	if (LocomotorTarget == nullptr) {
		return;
	}
	LocomotorTarget->LocomotorSource = nullptr;
	FootClass * const target = LocomotorTarget;
	// The field is read again for every access below, as the original
	// does; nothing called here is known to change it.
	if (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		if (target->GetHeight() > 0) { // slot 114
			LocomotorTarget->IsCrashing = true;
			LocomotorTarget->IsBeingManipulated = true;
			LocomotorTarget->BeingManipulatedBy = this;
			LocomotorTarget->ChronoWarpedByHouse = Owner;
			LocomotorTarget->Stun();                        // slot 232
			LocomotorTarget->SetDestination(nullptr, true); // slot 288
			LocomotorTarget = nullptr;
			if (setTarget) {
				SetTarget(nullptr); // slot 242
			}
			return;
		}
		LocomotorTarget->SetDestination(nullptr, true);
		// The field is cast by its Foot flag once more and the flag written
		// through the result even when that is null (a write to address
		// 0x6AE, a fault), as in the original; it cannot be null unless
		// SetDestination changed the field.
		FootClass * const foot = LocomotorTarget != nullptr
			&& (LocomotorTarget->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			? LocomotorTarget : nullptr;
		bool reached = true;
		if constexpr (Fixes::Enabled) {
			// FIX ReleaseLocomotorNotFoot: the executable writes
			// IsLetGoByLocomotor through a failed Foot cast of the field
			// (address 0x6AE, a fault); this skips the rest then.
			reached = foot != nullptr;
		}
		if (reached) {
			foot->IsLetGoByLocomotor = true; // +0x6AE, unchecked
			// The destination is cleared a second time.
			foot->SetDestination(nullptr, true);
		}
	}
	LocomotorTarget = nullptr;
	if (setTarget) {
		SetTarget(nullptr);
	}
}

#include "cell/cellclass.h"
#include "graphics/matrix3dmath.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/randomizer.h"
#include "spawn/spawnmanagerclass.h"

namespace {

// A facing as one of 32 directions counted from east: the nearest of the
// 32, less 8 (the code reads the facing's whole dword; the padding word
// cannot reach the five bits kept).
int Direction32FromEast(DirStruct const & facing)
{
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F) - 8;
}

// An int stored as a float (fild, fstp DWORD) under the game's rounding.
float IntToFloat(int value)
{
	return FPU::Chop_To_Float(static_cast<double>(value));
}

} // namespace

// gamemd 0x6F3AD0 TechnoClass::GetFLH(CoordStruct *, int, CoordStruct) const
// (Ghidra's FUN_006F3AD0; the name is the slot's in YRpp's ObjectClass.h)
CoordStruct * TechnoClass::GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 AlternateFLH.ApplyVehicle= (Phobos 0.4): a
		// vehicle riding open topped fires from its place, as an infantry
		// (InfantryClass::GetFLH).
		int const place = Library::Delta4::Vehicle_Place(this);
		if (place != 0) {
			return Transporter->GetFLH(result, -place, CoordStruct{0, 0, 0}); // slot 44
		}
	}
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	int forward = 0;
	int lateral = 0;
	int height = 0;
	if (weaponIndex < 0) {
		// The original tests -weaponIndex <= 5 and reads AlternativeFLH
		// [-weaponIndex - 1]; for the one index whose negation is itself
		// (0x80000000) that is a read far outside the type. Nothing is
		// added for it here.
		if (weaponIndex >= -5) {
			CoordStruct const & flh = GetTechnoType()->AlternativeFLH[-weaponIndex - 1];
			forward = flh.X;
			lateral = flh.Y;
			height = flh.Z;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 AlternateFLH5= on (Phobos 0.4).
			CoordStruct more;
			if (Library::Delta4::Alternate_FLH(type, weaponIndex, &more)) {
				forward = more.X;
				lateral = more.Y;
				height = more.Z;
			}
		}
	} else {
		WeaponStruct const * const weapon = const_cast<TechnoClass *>(this)->GetWeapon(weaponIndex); // slot 254
		forward = weapon->FLH.X;
		lateral = weapon->FLH.Y;
		height = weapon->FLH.Z;
		if constexpr (Library::Points) {
			// LIBRARY Delta3 <weapon>FLH.BurstN= (Phobos 0.3): the shot's own;
			// else an infantry's Prone/Deployed<weapon>FireFLH= (mirrored as ever).
			CoordStruct shot;
			if (Library::Delta3::Burst_FLH(this, weaponIndex, &shot) || Library::Delta3::Stance_FLH(this, weaponIndex, &shot)) {
				forward = shot.X;
				lateral = shot.Y;
				height = shot.Z;
			}
			// LIBRARY Beta4 UseAlternateFLH= (NPatch Extended): plus the
			// shot's AlternateFLH.
			CoordStruct alternate;
			if (Library::Beta4::Alternate_FLH(this, weaponIndex, &alternate)) {
				forward += alternate.X;
				lateral += alternate.Y;
				height += alternate.Z;
			}
		}
	}
	forward += base.X;
	lateral += base.Y;
	height += base.Z;

	// The turn of the turret about Z: -pi/16 (the double at 0x7E4408) per
	// direction from east. On a locomotor's draw matrix, which already
	// carries the body's turn, the body's share is taken off again. The
	// products and the difference are formed on the x87 stack and the
	// result picks sine and cosine table entries, so they chop.
	Matrix3D matrix;
	double angle;
	DirStruct buffer;
	FootClass const * const foot = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		? static_cast<FootClass const *>(this) : nullptr;
	if (foot != nullptr && foot->Locomotor != nullptr) {
		matrix = foot->Locomotor->Draw_Matrix(nullptr);
		int const turret = Direction32FromEast(*TurretFacing(&buffer)); // slot 170
		int const body = Direction32FromEast(PrimaryFacing.Current());
		angle = FPU::Chop_Subtract(
			FPU::Chop_Multiply(static_cast<double>(turret), -0.19634954084936207),
			FPU::Chop_Multiply(static_cast<double>(body), -0.19634954084936207));
	} else {
		Matrix3D_MakeIdentity(&matrix);
		int const turret = Direction32FromEast(*TurretFacing(&buffer));
		angle = FPU::Chop_Multiply(static_cast<double>(turret), -0.19634954084936207);
	}
	// LIBRARY Delta2 TurretOffset=F,L,H (Phobos 0.2).
	Matrix3D_Translate(&matrix, IntToFloat(type->TurretOffset),
		Library::Points ? Library::Delta2::Turret_Lateral(type) : 0.0f,
		Library::Points ? Library::Delta2::Turret_Height(type) : 0.0f);
	Matrix3D_RotateZ(&matrix, FPU::Chop_To_Float(angle));
	// Every second shot of a burst leaves from the other side (LIBRARY
	// Delta3: not from a shot's own FLH.BurstN=; Delta4, Phobos 0.4: not
	// from a passenger's place).
	// Beta4 UseAlternateFLH= (NPatch Extended): not either.
	int const side = CurrentBurstIndex % 2 != 0 && !(Library::Points
		&& (Library::Delta3::Burst_FLH(this, weaponIndex, nullptr) || Library::Delta4::Passenger_Side(weaponIndex)
			|| Library::Beta4::Alternate_FLH(this, weaponIndex, nullptr)))
		? -1 : 1;
	Matrix3D_Translate(&matrix, IntToFloat(forward), IntToFloat(side * lateral), IntToFloat(height));

	Vector3D<float> const origin(0.0f, 0.0f, 0.0f);
	Vector3D<float> muzzle;
	Matrix3D_MatrixApply(&muzzle, &matrix, &origin);
	// The matrix's Y points the other way from the map's.
	int const x = FPU::Ftol(static_cast<double>(muzzle.X));
	int const y = FPU::Ftol(-static_cast<double>(muzzle.Y));
	int const z = FPU::Ftol(static_cast<double>(muzzle.Z));
	CoordStruct coordBuffer;
	CoordStruct const * const coords = GetRenderCoords(&coordBuffer); // slot 43
	int const cx = coords->X;
	int const cy = coords->Y;
	int const cz = coords->Z;
	result->X = cx + x;
	result->Y = cy + y;
	result->Z = cz + z;
	return result;
}

// gamemd 0x6F3D60 TechnoClass::vt_entry_300(CoordStruct *, DWORD) const
CoordStruct * TechnoClass::vt_entry_300(CoordStruct * result, int weaponIndex) const
{
	(void)weaponIndex; // not read
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	// GetFLH's turn without the FLH: the turret's facing about Z, on the
	// locomotor's draw matrix less the body's turn for a foot that has
	// one (the test of `this` against null is kept by the compiler, and
	// nothing reaches it here).
	Matrix3D matrix;
	double angle;
	DirStruct buffer;
	FootClass const * const foot = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
		? static_cast<FootClass const *>(this) : nullptr;
	if (foot != nullptr && foot->Locomotor != nullptr) { // +0x674
		matrix = foot->Locomotor->Draw_Matrix(nullptr); // ILocomotion slot 9; 0x5AE610
		int const turret = Direction32FromEast(*TurretFacing(&buffer)); // slot 170
		int const body = Direction32FromEast(PrimaryFacing.Current()); // +0x388; 0x4C93D0
		angle = FPU::Chop_Subtract(
			FPU::Chop_Multiply(static_cast<double>(turret), -0.19634954084936207), // 0x7E4408
			FPU::Chop_Multiply(static_cast<double>(body), -0.19634954084936207));
	} else {
		Matrix3D_MakeIdentity(&matrix); // 0x5AE860
		int const turret = Direction32FromEast(*TurretFacing(&buffer));
		angle = FPU::Chop_Multiply(static_cast<double>(turret), -0.19634954084936207);
	}
	// LIBRARY Delta2 TurretOffset=F,L,H (Phobos 0.2).
	Matrix3D_Translate(&matrix, IntToFloat(type->TurretOffset), // +0x720; 0x5AE890
		Library::Points ? Library::Delta2::Turret_Lateral(type) : 0.0f,
		Library::Points ? Library::Delta2::Turret_Height(type) : 0.0f);
	Matrix3D_RotateZ(&matrix, FPU::Chop_To_Float(angle)); // 0x5AF1A0
	Vector3D<float> const origin(0.0f, 0.0f, 0.0f);
	Vector3D<float> turret;
	Matrix3D_MatrixApply(&turret, &matrix, &origin); // 0x5AFB80
	// The matrix's Y points the other way from the map's.
	int const x = FPU::Ftol(static_cast<double>(turret.X)); // 0x7C5F00
	int const y = FPU::Ftol(-static_cast<double>(turret.Y));
	int const z = FPU::Ftol(static_cast<double>(turret.Z));
	CoordStruct coordBuffer;
	CoordStruct const * const coords = GetRenderCoords(&coordBuffer); // slot 43
	result->X = coords->X + x;
	result->Y = coords->Y + y;
	result->Z = coords->Z + z;
	return result;
}

// gamemd 0x70EF00 TechnoClass::CanDisguiseAs(AbstractClass *) const
bool TechnoClass::CanDisguiseAs(AbstractClass * target) const
{
	TechnoClass * const self = const_cast<TechnoClass *>(this);
	WeaponTypeClass const * const weapon = self->GetWeapon(SelectWeapon(target))->WeaponType; // slots 185, 254
	if (weapon == nullptr) {
		return false;
	}
	// The target's kind is asked without a null check.
	if (target->WhatAmI() == AbstractType::Terrain) { // slot 11
		// LIBRARY Beta6 warhead TreeTargeting= (NPSE 2.0).
		return (Library::Points ? Library::Beta4::Tree_Targeting(weapon, RulesClass::Instance->TreeTargeting)
								: RulesClass::Instance->TreeTargeting)
			|| weapon->TerrainFire; // 0x8871E0 +0x17E9; +0x138
	}
	if (!weapon->TerrainFire) {
		return false;
	}
	if (target->WhatAmI() == AbstractType::Cell) {
		int const overlay = static_cast<CellClass const *>(target)->OverlayTypeIndex; // +0x44
		if (overlay != -1 && OverlayTypeClass::ArrayItems[overlay]->IsARock) { // 0xA83D84; +0x2B5
			return true;
		}
	}
	if (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) {
		ObjectClass const * const object = static_cast<ObjectClass const *>(target);
		if (object->IsDisguised() && object->GetDisguiseHouse(true) == nullptr) { // slots 49, 52
			return true;
		}
	}
	return false;
}

// gamemd 0x6F9DB0 TechnoClass::GetOwningHouseIndex() const
// (Ghidra's FUN_006F9DB0; the name is the slot's in YRpp's AbstractClass.h)
int TechnoClass::GetOwningHouseIndex() const
{
	// The original reads through Owner unchecked; an ownerless techno (a
	// fault in the game) answers the base class's "no house" here.
	if (Owner == nullptr) {
		return -1;
	}
	return Owner->ArrayIndex;
}

// gamemd 0x710410 TechnoClass::AnimPointerExpired(AnimClass *)
// (Ghidra's FUN_00710410; the name is the slot's in YRpp's ObjectClass.h)
void TechnoClass::AnimPointerExpired(AnimClass * anim)
{
	if (BehindAnim == anim) {
		BehindAnim = nullptr;
	}
	if (DrainAnim == anim) {
		DrainAnim = nullptr;
	}
	if (MindControlRingAnim == anim) {
		MindControlRingAnim = nullptr;
	}
	if (DeployAnim == anim) {
		DeployAnim = nullptr;
	}
	ObjectClass::AnimPointerExpired(anim);
}

// gamemd 0x6F32D0 TechnoClass::IsSelectable() const
// (Ghidra's FUN_006F32D0; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::IsSelectable() const
{
	if (Health > 0 && !InLimbo && IsInPlayfield && WhatAmI() != AbstractType::Building
		&& DiscoveredByCurrentPlayer && GetTechnoType()->Selectable) {
		return Owner->IsControlledByCurrentPlayer();
	}
	return false;
}

// gamemd 0x708B30 TechnoClass::GetTypeOwners() const
// (Ghidra's FUN_00708B30; the name is the slot's in YRpp's ObjectClass.h)
unsigned TechnoClass::GetTypeOwners() const
{
	return GetTechnoType()->GetOwners(); // type slot 28
}

// gamemd 0x7010D0 TechnoClass::IsActive() const
// (Ghidra's FUN_007010D0; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::IsActive() const
{
	if (Deactivated || !Owner->IsControlledByCurrentPlayer()) {
		return false;
	}
	WeaponStruct const * const weapon = const_cast<TechnoClass *>(this)->GetTurretWeapon(); // slot 253
	if (weapon == nullptr || weapon->WeaponType == nullptr) {
		return false;
	}
	return !IsUnderEMP(); // slot 223
}

// gamemd 0x700C40 TechnoClass::IsControllable() const
// (Ghidra's FUN_00700C40; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::IsControllable() const
{
	if (!Owner->IsControlledByCurrentPlayer()) {
		return false;
	}
	if (IsUnderEMP()) { // slot 223
		return false;
	}
	if (BunkerLinkedItem != nullptr) {
		return false;
	}
	if (GetTechnoType()->Spawned) {
		return false;
	}
	if (IsParalyzed()) { // slot 224
		return false;
	}
	if (!IsNotWarping()) { // slot 120
		return false;
	}
	if (SlaveOwner != nullptr) {
		return false;
	}
	if (Deactivated) {
		return false;
	}
	// A carrier with spawns on their way out but fewer of them than the
	// type's SpawnsNumber takes no orders.
	if (SpawnManager != nullptr && SpawnManager->CountLaunchingSpawns() > 0) {
		TechnoTypeClass const * const type = GetTechnoType();
		if (SpawnManager->CountLaunchingSpawns() < type->SpawnsNumber) {
			return false;
		}
	}
	return true;
}

// gamemd 0x6F4A40 TechnoClass::Undiscover()
// (Ghidra's FUN_006F4A40; the name is the slot's in YRpp's ObjectClass.h)
void TechnoClass::Undiscover()
{
	if (DiscoveredByCurrentPlayer && !Owner->IsControlledByHuman()) {
		DiscoveredByCurrentPlayer = false;
	}
}

// gamemd 0x6FC030 TechnoClass::CanBeSelectedNow() const
// (Ghidra's FUN_006FC030; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::CanBeSelectedNow() const
{
	if (SlaveOwner != nullptr || Deactivated || BunkerLinkedItem != nullptr) {
		return false;
	}
	if (IsTether && GetCell()->GetBuilding() != nullptr) { // slot 111
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fixes 15, 24, 46 (NPatch Extended).
		if (Library::Beta4::Unselectable(this)) {
			return false;
		}
	}
	return ObjectClass::CanBeSelectedNow();
}

// gamemd 0x6F9DD0 TechnoClass::Flash(int)
// (Ghidra's FUN_006F9DD0; the name is the slot's in YRpp's ObjectClass.h)
void TechnoClass::Flash(int duration)
{
	if (IsDisguisedAs(HouseClass::CurrentPlayer)   // slot 50
		&& GetDisguiseHouse(true) == nullptr) {    // slot 52
		return;
	}
	Flashing.DurationRemaining = duration;
}

// gamemd 0x70E340 TechnoClass::StopAirstrikeTimer()
// (Ghidra's FUN_0070E340; the name is the slot's in YRpp's ObjectClass.h)
void TechnoClass::StopAirstrikeTimer()
{
	AirstrikeTimer.StartTime = Unsorted::CurrentFrame;
	AirstrikeTimer.TimeLeft = 0;
}

// gamemd 0x70E300 TechnoClass::StartAirstrikeTimer(int)
// (Ghidra's FUN_0070E300; the name is the slot's in YRpp's ObjectClass.h)
void TechnoClass::StartAirstrikeTimer(int duration)
{
	AirstrikeTintStage = 0;
	AirstrikeTimer.StartTime = Unsorted::CurrentFrame;
	AirstrikeTimer.TimeLeft = duration;
}

// gamemd 0x70C5F0 TechnoClass::IsNotWarping() const
// (Ghidra's FUN_0070C5F0; the name is the slot's in YRpp's ObjectClass.h)
bool TechnoClass::IsNotWarping() const
{
	return !BeingWarpedOut && !WarpingOut;
}

// gamemd 0x70BE80 TechnoClass::ShouldSelfHealOneStep() const
// (Ghidra's FUN_0070BE80; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::ShouldSelfHealOneStep() const
{
	TechnoTypeClass const * type = GetTechnoType();
	if (!type->SelfHealing) {
		// HasAbility(SELF_HEAL) written out: ability 9 of the lists.
		if (!Veterancy.IsVeteran() && !Veterancy.IsElite()) {
			return false;
		}
		type = GetTechnoType();
		bool const veteran = Veterancy.IsVeteran() && type->VeteranAbilities.Flags[9];
		if (!veteran) {
			if (!Veterancy.IsElite()
				|| (!type->VeteranAbilities.Flags[9] && !type->EliteAbilities.Flags[9])) {
				return false;
			}
		}
	}
	// One step every RepairRate minutes (900 frames each; the double at
	// 0x7E27F8). The count decides a remainder, so the product chops.
	// LIBRARY Gamma7 SelfHealing.Rate= (Ares 0.B).
	int const interval = FPU::Ftol(FPU::Chop_Multiply(Library::Points
		? Library::Gamma7::Self_Heal_Rate(this, RulesClass::Instance->RepairRate)
		: RulesClass::Instance->RepairRate, 900.0));
	if (interval == 0) {
		// The original divides by it: a divide fault. No step here.
		return false;
	}
	if (interval == -1) {
		// idiv by -1 leaves remainder 0 (and faults only for a frame
		// number the game never reaches).
	} else if (Unsorted::CurrentFrame % interval != 0) {
		return false;
	}
	int const health = Health;
	if (health != GetTechnoType()->Strength) {
		return health != 0;
	}
	return false;
}

// gamemd 0x70ADA0 TechnoClass::GetRefund() const
// (Ghidra's FUN_0070ADA0; the name is the slot's in YRpp's TechnoClass.h)
int TechnoClass::GetRefund() const
{
	return GetTechnoType()->GetRefund(Owner, false); // type slot 46
}

// gamemd 0x41BF00 TechnoClass::GetAntiAirValue() const
// (Ghidra's FUN_0041BF00; the name is the slot's in YRpp's TechnoClass.h.
// The three bodies lie in the lower range; they are this class's slots.)
int TechnoClass::GetAntiAirValue() const
{
	return 0;
}

// gamemd 0x41BF10 TechnoClass::GetAntiArmorValue() const
int TechnoClass::GetAntiArmorValue() const
{
	return 0;
}

// gamemd 0x41BF20 TechnoClass::GetAntiInfantryValue() const
int TechnoClass::GetAntiInfantryValue() const
{
	return 0;
}

// gamemd 0x70AD50 TechnoClass::vt_entry_2FC(CellStruct *, TechnoClass *, unsigned) const
// (Ghidra's FUN_0070AD50; YRpp gives the slot no name)
CellStruct * TechnoClass::vt_entry_2FC(CellStruct * result, TechnoClass * docker, unsigned unused) const
{
	(void)unused;
	CoordStruct buffer;
	CoordStruct const * const coords = GetDockCoords(&buffer, docker); // slot 42
	// Leptons to cells, toward zero.
	short const x = static_cast<short>(ShiftTowardZero(coords->X, 8));
	short const y = static_cast<short>(ShiftTowardZero(coords->Y, 8));
	result->X = x;
	result->Y = y;
	return result;
}

// gamemd 0x708C10 TechnoClass::vt_entry_304(ObjectClass *, CellStruct *)
// (Ghidra's FUN_00708C10; YRpp gives the slot no name)
int TechnoClass::vt_entry_304(ObjectClass * object, CellStruct * cell)
{
	(void)object;
	// The executable copies its empty cell at 0xB0EA50.
	*cell = CellStruct{0, 0};
	return 0;
}

// gamemd 0x70D420 TechnoClass::IsSensorVisibleToPlayer() const
// (Ghidra's FUN_0070D420; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::IsSensorVisibleToPlayer() const
{
	if (HouseClass::CurrentPlayer == nullptr) {
		return false;
	}
	CoordStruct buffer;
	CoordStruct const * const coords = GetCoords(&buffer); // slot 18
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{coords->X, coords->Y});
	return cell->IsSensedByHouse(HouseClass::CurrentPlayer->ArrayIndex);
}

// gamemd 0x70D460 TechnoClass::IsSensorVisibleToHouse(HouseClass *) const
// (Ghidra's FUN_0070D460; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::IsSensorVisibleToHouse(HouseClass * house) const
{
	if (house == nullptr) {
		return false;
	}
	CoordStruct buffer;
	CoordStruct const * const coords = GetCoords(&buffer);
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{coords->X, coords->Y});
	return cell->IsSensedByHouse(house->ArrayIndex);
}

// gamemd 0x709020 TechnoClass::VoiceEnter()
// (Ghidra's FUN_00709020; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceEnter()
{
	int const voice = GetTechnoType()->VoiceEnter;
	if (voice != -1) {
		QueueVoice(voice); // slot 213
	} else {
		VoiceMove(); // slot 218
	}
}

// gamemd 0x709060 TechnoClass::VoiceHarvest()
// (Ghidra's FUN_00709060; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceHarvest()
{
	int const voice = GetTechnoType()->VoiceHarvest;
	if (voice != -1) {
		QueueVoice(voice);
	} else {
		VoiceMove();
	}
}

namespace {

// One of a voice list at random; the original takes the generator's
// number as unsigned for the remainder.
int RandomVoice(DynamicVectorClass<int> const & voices)
{
	unsigned const number = static_cast<unsigned>(Randomizer::Global.Random());
	return voices.Items[number % static_cast<unsigned>(voices.Count)];
}

} // namespace

// gamemd 0x708EB0 TechnoClass::VoiceSelect()
// (Ghidra's FUN_00708EB0; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceSelect()
{
	TechnoTypeClass const * const type = GetTechnoType();
	DynamicVectorClass<int> const * voices = &type->VoiceSelect;
	if (SlaveOwner != nullptr) {
		voices = &type->VoiceSelectEnslaved;
	} else if (Deactivated) {
		voices = &type->VoiceSelectDeactivated;
	}
	if (voices->Count == 0) {
		return;
	}
	QueueVoice(RandomVoice(*voices));
}

// gamemd 0x708DC0 TechnoClass::VoiceCapture()
// (Ghidra's FUN_00708DC0; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceCapture()
{
	int const voice = GetTechnoType()->VoiceCapture;
	if (voice != -1) {
		QueueVoice(voice);
	} else {
		VoiceEnter(); // slot 214
	}
}

// gamemd 0x708FC0 TechnoClass::VoiceMove()
// (Ghidra's FUN_00708FC0; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceMove()
{
	TechnoTypeClass const * const type = GetTechnoType();
	if (type->VoiceMove.Count == 0) {
		return;
	}
	QueueVoice(RandomVoice(type->VoiceMove));
}

// gamemd 0x459E40 TechnoClass::IsParalyzed() const
// (Ghidra's FUN_00459E40; the name is the slot's in YRpp's TechnoClass.h.
// The body lies in the lower range; it is this class's slot 224.)
bool TechnoClass::IsParalyzed() const
{
	return false;
}

// gamemd 0x41BF80 TechnoClass::CanCheer() const
// (Ghidra's FUN_0041BF80; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::CanCheer() const
{
	return false;
}

// gamemd 0x41BFA0 TechnoClass::HasTurret() const
// (Ghidra's FUN_0041BFA0; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::HasTurret() const
{
	return GetTechnoType()->Turret;
}

// gamemd 0x6FB010 TechnoClass::Reload()
// (Ghidra's FUN_006FB010; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::Reload()
{
	TechnoTypeClass const * const type = GetTechnoType();
	if (type->Ammo == -1 || type->Ammo <= Ammo) {
		return;
	}
	if (FramesLeft(ReloadTimer) != 0) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 ReloadAmount=, EmptyReloadAmount= (Ares 0.B).
		Ammo = Library::Gamma7::Reloaded(this, Ammo + 1);
	} else {
		++Ammo;
	}
	Mark(MarkType::Change); // slot 73
	StartReloading();
}

// gamemd 0x705CA0 TechnoClass::GetAttackCoordinates(CoordStruct *) const
// (Ghidra's FUN_00705CA0; the name is the slot's in YRpp's TechnoClass.h)
CoordStruct * TechnoClass::GetAttackCoordinates(CoordStruct * result) const
{
	if (GetCurrentMission() == Mission::Attack && Target != nullptr) { // slot 97
		CoordStruct buffer;
		*result = *Target->GetCenterCoords(&buffer); // slot 22
		return result;
	}
	*result = Location;
	return result;
}

// gamemd 0x70ED80 TechnoClass::GetDisguiseFlags(unsigned) const
// (Ghidra's FUN_0070ED80; the name is the slot's in YRpp's TechnoClass.h)
unsigned TechnoClass::GetDisguiseFlags(unsigned existingFlags) const
{
	if (FramesLeft(DisguiseBlinkTimer) != 0 && !Owner->IsControlledByCurrentPlayer()) {
		return existingFlags;
	}
	// The place in a 256-frame cycle that began 64 frames before the
	// disguise was made (a signed remainder: negative before that).
	int const phase = (Unsorted::CurrentFrame - DisguiseCreationFrame + 0x40) % 256;
	if (phase < 0x40) {
		return existingFlags;
	}
	if (phase > 0x43) {
		if (phase < 0x4C) {
			return existingFlags | 4;
		}
		if (phase > 0x4F) {
			if (phase < 0x70) {
				return existingFlags;
			}
			if (phase > 0x73) {
				if (phase < 0x7C) {
					return existingFlags | 4;
				}
				if (phase > 0x7F) {
					return existingFlags;
				}
			}
		}
	}
	return existingFlags | 2;
}

// gamemd 0x70F6E0 TechnoClass::UpdateThreatInCell(CellClass*)
// The recorded amount is taken out first, the field is zeroed before slot
// 176 is asked (an override could read it), and the new amount goes in.
void TechnoClass::UpdateThreatInCell(CellClass * cell)
{
	if (cell == nullptr) {
		return;
	}
	int amount = -static_cast<int>(ThreatPosed);
	cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), amount);
	ThreatPosed = 0;
	amount = GetThreatValue();
	ThreatPosed = static_cast<unsigned>(amount);
	cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), amount);
}

// gamemd 0x700D10 TechnoClass::vt_entry_310() const
// The executable also answers true for a null `this`.
bool TechnoClass::vt_entry_310() const
{
	if (WhatAmI() != AbstractType::Unit) {
		return true;
	}
	// A unit is a FootClass: the tunnel index is FootClass's byte at +0x684
	// and CanDeployNow its slot 313.
	FootClass const * const foot = static_cast<FootClass const *>(this);
	if (foot->TubeIndex >= 0 && foot->CanDeployNow()) {
		return false;
	}
	if (IsUnderEMP()) {
		return false;
	}
	return true;
}

#include "team/teamclass.h"

// gamemd 0x707CB0 TechnoClass::KillPassengers(TechnoClass*)
void TechnoClass::KillPassengers(TechnoClass * source)
{
	while (Passengers.FirstPassenger != nullptr) {
		FootClass * const first = Passengers.GetFirstPassenger();
		if (first->Team != nullptr) {
			first->Team->LiberateMember(first, -1, false);
		}
		FootClass * const passenger = Passengers.RemoveFirstPassenger();
		if (passenger != nullptr) {
			// LIBRARY Delta3 (Phobos 0.3): the killer down every level.
			passenger->KillPassengers(Library::Points ? Library::Delta3::Nested_Killer(source, passenger) : passenger);
			passenger->RegisterDestruction(source);
			passenger->UnInit();
		}
	}
}

// gamemd 0x6F7970 TechnoClass::IsCloseEnough3D(CoordStruct const *, int) const
// The cell is looked up from the X and Y of the coordinates; a cell the
// map does not hold is whatever MapClass::GetTargetCell answers for it.
bool TechnoClass::IsCloseEnough3D(CoordStruct const * coords, int weaponIndex) const
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords->X, coords->Y});
	return IsCloseEnough(cell, weaponIndex);
}

#include "planning/planningtokenclass.h"

#include <cstring>

// gamemd 0x6385C0 TechnoClass::TryNextPlanningTokenNode()
bool TechnoClass::TryNextPlanningTokenNode()
{
	PlanningTokenClass * const token = GetPlanningToken();
	if (token == nullptr || token->PlanningNodes.Count < 1 || (token->field_8C != -1 && token->field_8C < 1)
		|| token->field_1C) {
		return false;
	}
	QueueMission(Mission::Wait, true); // slot 122

	// The order travels as an EventClass by value (0x6F bytes, copied
	// bytewise); the heap copy's constructor writes only the type byte
	// before the bytes land on it.
	unsigned char taken[sizeof(EventClass)];
	token->TakeNextPacket(reinterpret_cast<EventClass *>(taken));
	EventClass * const copy = static_cast<EventClass *>(::operator new(sizeof(EventClass)));
	std::memcpy(static_cast<void *>(copy), taken, sizeof(EventClass));
	if (copy->Type == EventType::MegaMission) {
		// MegaMission.IsPlanningEvent (+0x1D), set to 2: written as the
		// byte it is in the original, a bool cannot hold it.
		reinterpret_cast<unsigned char *>(copy)[0x1D] = 2;
	}
	// DynamicVectorClass::AddItem inlined; a full list that cannot grow
	// drops the copy (a leak, as in the original).
	PlanningTokenClass::TakenPackets.AddItem(copy);
	token->field_1C = true;
	return true;
}

// gamemd 0x6386E0 TechnoClass::ClearPlanningTokens(EventClass *)
void TechnoClass::ClearPlanningTokens(TechnoClass * techno, EventClass * event)
{
	if (techno == nullptr) {
		return;
	}
	PlanningTokenClass * const token = techno->GetPlanningToken();
	if (token == nullptr) {
		return;
	}
	// MegaMission.IsPlanningEvent (+0x1D) read as a byte: any value but 0
	// counts (TryNextPlanningTokenNode writes 2), whatever the event's type.
	if ((event == nullptr || reinterpret_cast<unsigned char const *>(event)[0x1D] == 0)
		&& token->PlanningNodes.Count > 0) {
		// The token is asked for a second time in the original.
		PlanningTokenClass * const path = techno->GetPlanningToken();
		if (path != nullptr) {
			int const count = path->PlanningNodes.Count;
			for (int i = 0; i < count; ++i) {
				PlanningNodeClass * const node = path->PlanningNodes.Items[i];
				int const index = node->FindMemberIndex(path->OwnerUnit);
				PlanningMemberClass * const member = index == -1 ? nullptr : node->PlanningMembers.Items[index];
				if (member != nullptr) {
					node->DetachMember(member);
					::operator delete(member->Packet);
					Planning::RemoveMember(node->PlanningMembers, member);
					::operator delete(member);
					if (node->PlanningMembers.Count == 0) {
						delete node; // the scalar deleting destructor 0x63D9C0
					}
				}
			}
			if (count != 0) {
				// TechnoClass::GetControllingHouse inlined.
				TechnoClass * const owner = path->OwnerUnit;
				int house = owner->Owner->ArrayIndex;
				if (owner->Owner->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) {
					house = HouseClass::CurrentPlayer->ArrayIndex;
				}
				Planning::DecrementPlannedCount(house);
				Planning::RemoveTechno(PlanningTokenClass::PlannedTechnos, owner);
			}
			path->PlanningNodes.Clear(); // slot 3
			path->field_8C = -1;
			path->ClosedLoopNodeCount = -1;
			path->StepsToClosedLoop = -1;
			path->field_98 = false;
			path->field_99 = false;
		}
	}
	token->field_1C = false;
}

// gamemd 0x709A40 TechnoClass::EnterIdleMode(bool, bool)
bool TechnoClass::EnterIdleMode(bool, bool)
{
	if (TemporalImUsing != nullptr && TemporalImUsing->Target != nullptr) {
		TemporalImUsing->LetGo();
	}
	if (!RefreshMegaMission()) { // slot 308
		if (IsNotWarpingIn()) { // slot 268
			TryNextPlanningTokenNode();
		}
	}
	// AL is cleared whatever the calls answered.
	return false;
}

#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/alpha3.h"
#include "library/beta2.h"
#include "library/beta3.h"
#include "library/alpha7.h"
#include "library/alpha8.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"

namespace {

// The cell `direction` (a FacingType) away from `cell`. MapClass::GetCellAt
// never answers null (a cell off the map is MapClass::InvalidCell), so the
// null checks of the original always pass and are dropped below.
CellClass * NeighbourOf(CellStruct const & cell, int direction)
{
	return MapClass::Instance.GetCellAt(cell + Unsorted::AdjacentCell[direction]);
}

// The cell flag 0x800 (YRpp BridgeDir); CellFlag does not name it.
constexpr unsigned BridgeDirFlag = 0x800;

// The test shared by 0x703B10 and 0x703CC0 for the flag `part`.
bool StandsAtBridgePart(TechnoClass const * techno, unsigned part)
{
	CellStruct temporary;
	CellStruct const cell = *techno->GetMapCoords(&temporary); // slot 110
	CellClass const * const here = MapClass::Instance.GetCellAt(cell);
	if (techno->OnBridge) {
		return false;
	}
	CellClass const * const south = NeighbourOf(cell, 4);
	CellClass const * const north = NeighbourOf(cell, 0);
	CellClass const * const east = NeighbourOf(cell, 2);
	CellClass const * const west = NeighbourOf(cell, 6);
	if ((here->Flags & part) != 0) {
		return true;
	}
	if ((south->Flags & part) != 0 && (south->Flags & BridgeDirFlag) != 0) {
		return true;
	}
	if ((west->Flags & part) != 0 && (west->Flags & BridgeDirFlag) == 0) {
		return true;
	}
	if ((east->Flags & part) != 0 && (east->Flags & BridgeDirFlag) == 0) {
		return true;
	}
	return (north->Flags & part) != 0 && (north->Flags & BridgeDirFlag) != 0;
}

// A tile index BridgeSet+6..BridgeSet+15; 0xFFFF and 0xFF (no tile) never
// count, whatever BridgeSet holds.
bool IsBridgeRampTile(int tile)
{
	if (tile == 0xFFFF || tile == 0xFF) {
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): one of the rail set's, as
		// the concrete set's (the wood set's do not count).
		int const rail = Library::Alpha2::Rail_Bridge_Set();
		if (rail != -1 && tile - rail + 1 > 6 && tile - rail + 1 < 0x11) {
			return true;
		}
	}
	int const offset = tile - IsometricTileTypeClass::BridgeSet + 1;
	return offset > 6 && offset < 0x11;
}

} // namespace

// gamemd 0x703B10 TechnoClass::IsAtBridgeHead() const (?)
bool TechnoClass::IsAtBridgeHead() const
{
	return StandsAtBridgePart(this, static_cast<unsigned>(CellFlag::BridgeHead));
}

// gamemd 0x703CC0 TechnoClass::IsAtBridgeBody() const (?)
bool TechnoClass::IsAtBridgeBody() const
{
	return StandsAtBridgePart(this, static_cast<unsigned>(CellFlag::BridgeBody));
}

// gamemd 0x703E70 TechnoClass::CountBridgeTilesBehind() const (?)
int TechnoClass::CountBridgeTilesBehind() const
{
	CellStruct temporary;
	CellStruct const cell = *GetMapCoords(&temporary); // slot 110
	if (!IsAtBridgeHead() && !IsAtBridgeBody()) {
		return 0;
	}
	int count = 0;
	// South and east share one point: both showing such a tile is still 1.
	if (IsBridgeRampTile(NeighbourOf(cell, 4)->IsoTileTypeIndex)) {
		count = 1;
	}
	if (IsBridgeRampTile(NeighbourOf(cell, 2)->IsoTileTypeIndex)) {
		count = 1;
	}
	if (IsBridgeRampTile(NeighbourOf(cell, 3)->IsoTileTypeIndex)) {
		++count;
	}
	return count;
}

// gamemd 0x704000 TechnoClass::IsAtTunnelMouth() const (?)
bool TechnoClass::IsAtTunnelMouth() const
{
	CellStruct temporary;
	CellStruct const cell = *GetMapCoords(&temporary); // slot 110
	if (OnBridge) {
		return false;
	}
	CellClass const * const north = NeighbourOf(cell, 0);
	CellClass const * const west = NeighbourOf(cell, 6);
	// The cell 0,0 (0xB0EA50) stands for "none": a tunnel tile there is
	// taken for no tunnel, as in the original.
	CellStruct const none{InitialValues::g_b0ea50, InitialValues::g_b0ea52};
	CellStruct found = none;
	CellClass const * const here = MapClass::Instance.GetCellAt(cell);
	if (here->Tile_Is_Tunnel()) {
		found = here->MapCoords;
	} else if (north->Tile_Is_Tunnel()) {
		found = north->MapCoords;
	} else if (west->Tile_Is_Tunnel()) {
		found = west->MapCoords;
	}
	if (found.X == none.X && found.Y == none.Y) {
		return false;
	}
	// Two steps from the found cell; the second step starts from the
	// neighbour's own MapCoords, which for a cell off the map are
	// InvalidCell's, not found + offset.
	CellClass const * const northOne = NeighbourOf(found, 0);
	CellClass const * const westOne = NeighbourOf(found, 6);
	CellClass const * const northTwo = NeighbourOf(northOne->MapCoords, 0);
	CellClass const * const westTwo = NeighbourOf(westOne->MapCoords, 6);
	return westTwo->Tile_Is_Tunnel() || northTwo->Tile_Is_Tunnel();
}

// gamemd 0x704240 TechnoClass::GetCliffBehind() const (?)
int TechnoClass::GetCliffBehind() const
{
	CellStruct temporary;
	CellClass const * const here = MapClass::Instance.GetCellAt(*GetMapCoords(&temporary)); // slot 110
	if (OnBridge) {
		return 0;
	}
	int result = 0;
	// Slot 110 is asked a second time in the original.
	CellClass const * const near = NeighbourOf(*GetMapCoords(&temporary), 3);
	if (static_cast<int>(near->Level) - static_cast<int>(here->Level) > 3) {
		result = 2;
	}
	CellClass const * const far = NeighbourOf(near->MapCoords, 3);
	if (static_cast<int>(far->Level) - static_cast<int>(here->Level) > 3) {
		return 1;
	}
	return result;
}

#include "overlaytype/overlaytypeclass.h"
#include "tactical/tacticalclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// (?) The three depth fudges of GetZAdjustment: plain ints nothing in the
// executable writes; named by behavior.
int TechnoClass::ZAdjustBehindRock = 3;  // 0x843124
int TechnoClass::ZAdjustNearSlope = -1;  // 0x843120
int TechnoClass::ZAdjustOnSlope = -1;    // 0x84311C

// gamemd 0x704350 TechnoClass::GetZAdjustment() const
int TechnoClass::GetZAdjustment() const
{
	int const base = -TacticalClass::AdjustForZ(GetZ()); // slot 116
	CellStruct temporary;
	CellStruct const cell = *GetMapCoords(&temporary); // slot 110
	CellClass const * const under = MapClass::Instance.GetCellAt(cell);
	if (WhatAmI() == AbstractType::Unit) {
		// A vehicle tethered to a building that is unloading (a harvester
		// in its refinery, a vehicle leaving the factory).
		if (IsTether) {
			// The original asks the contact without looking whether there
			// is one; none counts as "not a building" here.
			TechnoClass const * const contact = GetNthLink(0);
			if (contact != nullptr && contact->WhatAmI() == AbstractType::Building
			    && contact->GetCurrentMission() == Mission::Unload) { // slot 97
				return base - 3;
			}
		}
		// A harvester standing on a refinery's cell. The type is read from
		// the unit's own field (+0x6C4), not through slot 33.
		if (static_cast<UnitClass const *>(this)->Type->Harvester) {
			ObjectClass const * const building = GetCell()->GetBuilding(); // slot 111
			if (building != nullptr && static_cast<BuildingClass const *>(building)->Type->Refinery) {
				return base - 14;
			}
		}
	}
	// On a slope: a rock overlay south, east or south-east. Only the
	// first of the three cells holding any overlay is asked; when that
	// overlay is no rock the other cells are not looked at.
	if (under->SlopeIndex != 0) {
		CellClass const * const south = NeighbourOf(cell, 4);
		CellClass const * const east = NeighbourOf(cell, 2);
		CellClass const * const southEast = NeighbourOf(cell, 3);
		CellClass const * holder = nullptr;
		if (south->OverlayTypeIndex != -1) {
			holder = south;
		} else if (east->OverlayTypeIndex != -1) {
			holder = east;
		} else if (southEast->OverlayTypeIndex != -1) {
			holder = southEast;
		}
		if (holder != nullptr && OverlayTypeClass::ArrayItems[holder->OverlayTypeIndex]->IsARock) {
			return ZAdjustBehindRock - 1 + base;
		}
	}
	// The six cells around the way the body faces: three ahead, three
	// behind. The original asks the facing anew for each cell (and up to
	// four times more below); nothing changes it in between.
	unsigned const sixteenth = static_cast<unsigned>(PrimaryFacing.Current().Raw) >> 12;
	int const facing = static_cast<int>((sixteenth + 1) >> 1);
	CellClass const * const ahead[3] = {
		NeighbourOf(cell, (facing + 1) & 7),
		NeighbourOf(cell, (facing - 1) & 7),
		NeighbourOf(cell, facing & 7),
	};
	CellClass const * const behind[3] = {
		NeighbourOf(cell, (facing - 4) & 7),
		NeighbourOf(cell, (facing + 3) & 7),
		NeighbourOf(cell, (facing - 3) & 7),
	};
	for (CellClass const * const neighbour : ahead) {
		if (neighbour->SlopeIndex != 0) {
			return base + ZAdjustNearSlope;
		}
	}
	for (CellClass const * const neighbour : behind) {
		if (neighbour->SlopeIndex != 0) {
			return base + ZAdjustNearSlope;
		}
	}
	if (under->SlopeIndex != 0) {
		return ZAdjustOnSlope + base;
	}
	// Flat ground all around. Facing north or west the cells behind are
	// looked at, facing south or east the cells ahead; any diagonal is
	// done here.
	unsigned const compass = (sixteenth + 1) & 0xE;
	CellClass const * const * looked = nullptr;
	if (compass == 0xC || compass == 0) {
		looked = behind;
	} else if (compass == 8 || compass == 4) {
		looked = ahead;
	} else {
		return base - 1;
	}
	unsigned const darken = static_cast<unsigned>(CellFlag::DrawDarkenIfInAir); // 0x10000
	if ((under->Flags & darken) != 0) {
		return base - 1;
	}
	for (int index = 0; index < 3; ++index) {
		if ((looked[index]->Flags & darken) != 0) {
			return base - 1;
		}
	}
	// A tall tile picture among the three (a cliff face drawn over the
	// cell) moves the object one step further back. A cell without a
	// tile shows the theater's ClearTile, first cell.
	//
	// The height is not set when the tile has no file: the original then
	// compares what the previous cell answered, and for the first cell
	// whatever the stack held; 0 stands for that here. A tile index
	// outside the array (ClearTile is -1 before a theater is loaded)
	// reads through a wild pointer in the original and counts as a tile
	// without a file here.
	int width = 0;
	int height = 0;
	for (int index = 0; index < 3; ++index) {
		CellClass const * const neighbour = looked[index];
		int tile = neighbour->IsoTileTypeIndex;
		int subTile = static_cast<unsigned char>(neighbour->SubTileIndex); // +0x11A
		if (tile == 0xFFFF || tile == 0xFF) {
			tile = IsometricTileTypeClass::ClearTile;
			subTile = 0;
		}
		if (tile >= 0 && tile < IsometricTileTypeClass::Array.Count) {
			IsometricTileTypeClass::Array.Items[tile]->GetCellSize(subTile, &width, &height);
		}
		if (height > 0x24) {
			return base - 2;
		}
	}
	return base - 1;
}

#include "housetype/housetypeclass.h"

// gamemd 0x6FCD40 TechnoClass::Stun()
void TechnoClass::Stun()
{
	SetTarget(nullptr);                          // slot 242
	SetDestination(nullptr, true);               // slot 288
	SendToEachLink(RadioCommand::NotifyUnlink);  // slot 160, command 3
	// A FootClass in the grip of a locomotor weapon (magnetron, chaos
	// drone) keeps its spawns and stays on the map.
	bool const held = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<FootClass const *>(this)->IsAttackedByLocomotor;
	if (!held) {
		if (SpawnManager != nullptr) {
			SpawnManager->KillNodes();
			SpawnManager->ResetTarget();
		}
		Disappear(true);                         // slot 55
	}
	Deselect();                                  // slot 84
}

// gamemd 0x707D20 TechnoClass::GetCrew() const
InfantryTypeClass * TechnoClass::GetCrew() const
{
	if (!GetTechnoType()->Crewed) {
		return nullptr;
	}
	RulesClass const * const rules = RulesClass::Instance;
	int const side = Owner->SideIndex;
	InfantryTypeClass * crew;
	if (side == 0) {
		crew = rules->AlliedCrew;
	} else if (side == 1) {
		crew = rules->SovietCrew;
	} else if (side == 2) {
		crew = rules->ThirdCrew;
	} else {
		crew = rules->Technician;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 FourthCrew (1.06): the fourth side's crew
		// (gamemd's: the Technician); Beta3 (NPatch AE) and Gamma1 (Ares
		// 0.1) any side's own section's Crew=.
		if (InfantryTypeClass * const fourth = Library::Alpha3::Fourth_Crew(side)) {
			crew = fourth;
		}
		// LIBRARY Beta2 CrewType= (NPatch SE): the type's own crew for
		// every side.
		if (InfantryTypeClass * const own = Library::Beta2::Crew_Type(GetTechnoType())) {
			crew = own;
		}
	}
	if (Owner->Type->SideIndex == -1) {
		// A house whose type names no side: always the Technician, and
		// no number is drawn.
		crew = rules->Technician;
	} else if (IsArmed() && ScenarioClass::Instance->Random.RandomRanged(0, 99) < 15) {
		// 15 in 100 for anything armed (slot 171).
		return rules->Technician;
	}
	return crew;
}

#include "airstrike/airstrikeclass.h"
#include "infantry/infantryclass.h"
#include "particle/particlesystemclass.h"
#include "types/warheadtypeclass.h"

// gamemd 0x6F7780 TechnoClass::IsCloseEnoughToAttack(AbstractClass*) const
// (Ghidra's FUN_006f7780; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::IsCloseEnoughToAttack(AbstractClass * target) const
{
	// Slot 185, then slot 234 with its answer.
	int const weaponIndex = SelectWeapon(target);
	return IsCloseEnough(target, weaponIndex);
}

// gamemd 0x6FCDB0 TechnoClass::SetTarget(AbstractClass*)
void TechnoClass::SetTarget(AbstractClass * target)
{
	// Only the low byte of the field is cleared.
	ShouldLoseTargetNow &= ~0xFFu;
	if (target == Target) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): a firer other than a vehicle lets
		// go of the object its locomotor warhead holds.
		Library::Delta4::Firer_Lets_Go(this, target);
		// LIBRARY Delta3 (Phobos 0.3.0.1): the sync log's notes.
		if (Library::Delta3::Sync_Notes) {
			Library::Delta3::Note_Target(this, target, false);
		}
	}
	if (Airstrike != nullptr && Airstrike->Owner == this) {
		Airstrike->ClearTarget();
	}

	// An aircraft that is a spawn (not a missile) with ammunition left, in
	// the middle of its attack (status 5 to 9), gives up: no ammunition,
	// no target. A null target needs none of this.
	bool decide = true;
	if (WhatAmI() == AbstractType::Aircraft) {
		decide = false;
		// The type is asked for (slot 33) once per flag.
		if (target != nullptr) {
			if (!GetTechnoType()->Spawned || GetTechnoType()->MissileSpawn || Ammo == 0
				|| CurrentMission != Mission::Attack || MissionStatus < 5 || MissionStatus > 9) {
				decide = true;
			} else {
				Ammo = 0;
			}
		}
	}

	AbstractClass * newTarget = nullptr;
	if (decide && target != nullptr) {
		if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			TechnoClass * const bunker = static_cast<TechnoClass *>(target)->BunkerLinkedItem;
			if (bunker != nullptr && target->WhatAmI() != AbstractType::Building) {
				// The unit in a bunker is swapped for the bunker; each of
				// the three reasons is tested whatever the others said.
				// Weapon 0 comes through slot 254, which reads this
				// object's type without a null check.
				if (TemporalImUsing != nullptr) {
					target = bunker;
				}
				WeaponStruct const * const weapon = GetWeapon(0);
				if (weapon->WeaponType != nullptr && weapon->WeaponType->Warhead != nullptr
					&& weapon->WeaponType->Warhead->IsLocomotor) {
					target = bunker;
				}
				if (Airstrike != nullptr && Airstrike->Owner == this) {
					target = bunker;
				}
			}
		}
		if (target == this) {
			// Aiming at itself aims at the cell it stands in.
			newTarget = MapClass::Instance.GetTargetCell(Point2D(Location.X, Location.Y));
		} else if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) == 0) {
			newTarget = target;
		} else {
			ObjectClass * const object = static_cast<ObjectClass *>(target);
			if (object->IsAlive && object->Health != 0) {
				if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
					newTarget = target;
				} else {
					newTarget = static_cast<TechnoClass *>(target)->IsSinking ? nullptr : target;
					if (target->WhatAmI() == AbstractType::Infantry
						&& static_cast<InfantryClass *>(target)->IsDying()) {
						newTarget = nullptr;
					}
				}
			}
		}
	}

	Target = newTarget;
	if (SpawnManager != nullptr && newTarget == nullptr) {
		SpawnManager->SetTarget(nullptr);
	}
	// LIBRARY Gamma12 "Burst Abuse" (Ares 3.0): the burst goes on.
	if (Target == nullptr && (Library::Points ? !Library::Gamma12::Keeps_Burst() : true)) {
		CurrentBurstIndex = 0;
	}
	if (FireParticleSystem != nullptr && !IsCloseEnoughToAttack(newTarget)) { // slot 235
		FireParticleSystem->UnInit(); // slot 62
		FireParticleSystem = nullptr;
	}
}

namespace {

// What the two elevation helpers share: how many levels the cell under
// `self` lies above the cell under `target` (0 when it lies lower; the
// original asks both levels a second time for the difference), ...
int LevelsAbove(TechnoClass const * self, AbstractClass * target)
{
	CoordStruct buffer;
	CoordStruct const * const mine = self->GetCoords(&buffer); // slot 18
	// (Signed division by 256, toward zero.)
	CellStruct const myCell{static_cast<short>(mine->X / 256), static_cast<short>(mine->Y / 256)};
	CoordStruct otherBuffer;
	CoordStruct const * const theirs = target->GetCoords(&otherBuffer);
	CellStruct const theirCell{static_cast<short>(theirs->X / 256), static_cast<short>(theirs->Y / 256)};
	CellClass const * const here = MapClass::Instance.GetCellAt(myCell);
	CellClass const * const there = MapClass::Instance.GetCellAt(theirCell);
	int const difference = here->GetLevel() - there->GetLevel();
	return difference < 0 ? 0 : difference;
}

// ... and the whole cells of range those levels are worth: one
// ElevationIncrementBonus for every full ElevationIncrement, at most
// ElevationBonusCap (a bonus not below the cap is the cap), truncated.
int ElevationBonusCells(int levels)
{
	RulesClass const & rules = *RulesClass::Instance;
	// The original divides unchecked: an ElevationIncrement of 0 is a
	// division fault there; no bonus here.
	if (rules.ElevationIncrement == 0) { // +0x1838
		return 0;
	}
	int const steps = levels / rules.ElevationIncrement;
	double bonus = FPU::Chop_Multiply(static_cast<double>(steps), rules.ElevationIncrementBonus); // +0x1840
	if (bonus >= rules.ElevationBonusCap) { // +0x1848
		bonus = rules.ElevationBonusCap;
	}
	return FPU::Ftol(bonus);
}

} // namespace

// gamemd 0x7011A0 TechnoClass::GetElevationBonusDistance() const (?)
int TechnoClass::GetElevationBonusDistance() const
{
	if (IsInAir()) { // slot 21
		return 0;
	}
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	int const increment = rules.ElevationIncrement; // +0x1838
	if (increment == 0) {
		return 0;
	}
	double const step = rules.ElevationIncrementBonus; // +0x1840, read before the cell
	CoordStruct buffer;
	CoordStruct const * const coords = GetCoords(&buffer); // slot 18
	CellStruct const at{static_cast<short>(coords->X / 256), static_cast<short>(coords->Y / 256)};
	CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
	int const levels = (cell->Level - MapClass::Instance.LowestCellLevel()) / increment; // +0x11B; 0x588990
	double bonus = FPU::Chop_Multiply(static_cast<double>(levels), step);
	// fcompp sets C0 for "below" and for an unordered pair: the cap
	// replaces the bonus only when it is ordered and not below (a NaN
	// bonus, from an infinite ElevationIncrementBonus times zero levels,
	// is kept).
	if (bonus >= rules.ElevationBonusCap) { // +0x1848
		bonus = rules.ElevationBonusCap;
	}
	unsigned const height = static_cast<unsigned>(cell->Level * InitialValues::g_b0eb34); // 0xB0EB34
	unsigned const range = static_cast<unsigned>(FPU::Ftol(bonus)) << 8; // 0x7C5F00
	int const square = static_cast<int>(range * range + height * height);
	return FPU::Ftol(Math::sqrt(static_cast<double>(square))); // 0x4CAC40
}

// gamemd 0x6F70E0 TechnoClass::GetElevationRangeBonus(AbstractClass *) const (?)
int TechnoClass::GetElevationRangeBonus(AbstractClass * target) const
{
	if (!IsOnFloor() || !target->IsOnFloor()) { // slot 20
		return 0;
	}
	// (shl 8: bits above 32 are dropped.)
	return static_cast<int>(static_cast<unsigned>(ElevationBonusCells(LevelsAbove(this, target))) << 8);
}

// gamemd 0x6F6F60 TechnoClass::GetElevationReachBonus(AbstractClass *) const (?)
int TechnoClass::GetElevationReachBonus(AbstractClass * target) const
{
	if (!IsOnFloor() || !target->IsOnFloor()) {
		return 0;
	}
	int const levels = LevelsAbove(this, target);
	unsigned const flat = static_cast<unsigned>(ElevationBonusCells(levels)) << 8;
	// 0xB0EB34: the height of a level as this code's start-up works it out.
	unsigned const height = static_cast<unsigned>(InitialValues::g_b0eb34) * static_cast<unsigned>(levels);
	// The sum of the squares is a 32-bit integer (it wraps) before it
	// becomes the root's argument.
	int const sum = static_cast<int>(flat * flat + height * height);
	return FPU::Ftol(Math::sqrt(static_cast<double>(sum)));
}

// gamemd 0x6F7220 TechnoClass::InRange(CoordStruct *, AbstractClass *, WeaponTypeClass *) const (?)
bool TechnoClass::InRange(CoordStruct const * from, AbstractClass * target, WeaponTypeClass * weapon) const
{
	if (target == nullptr || weapon == nullptr) {
		return false;
	}
	RulesClass const & rules = *RulesClass::Instance;
	int range = weapon->Range; // +0xB4
	if (range == -512) {
		return true;
	}
	if (target->IsInAir()) { // slot 21
		range += GetTechnoType()->AirRangeBonus; // slot 33; +0x68C
	}
	if (CanOccupyFire()) { // slot 256
		// Replaces the weapon's range (and the air bonus).
		// LIBRARY Beta6 OccupyWeaponRange= (NPSE 2.0): the weapon's own.
		range = (GetOccupyRangeBonus()
					+ (Library::Points ? Library::Beta4::Occupy_Range(weapon, rules.OccupyWeaponRange) : rules.OccupyWeaponRange))
			* 256; // slot 257; +0xF48
	}
	if (BunkerLinkedItem != nullptr && WhatAmI() != AbstractType::Building) { // +0x2E4
		range += rules.BunkerWeaponRangeBonus * 256; // +0xF54
	}
	if (InOpenToppedTransport) { // +0x82
		// LIBRARY Delta3 OpenTopped.RangeBonus= (Phobos 0.3): the transport's.
		range += (Library::Points ? Library::Delta3::Open_Range_Bonus(this) : rules.OpenToppedRangeBonus) * 256; // +0xF5C
	}
	BulletTypeClass const * const bullet = weapon->Projectile; // +0xA0
	int reach = range;
	if (bullet->SubjectToElevation) { // +0x297
		reach = GetElevationReachBonus(target) + range;
	}

	// Where the target is: on the ground, the ground's height there (the
	// bridge's on a bridge head).
	CoordStruct buffer;
	CoordStruct aim = *target->GetCoords(&buffer); // slot 18
	if (target->IsOnFloor()) { // slot 20
		aim.Z = MapClass::Instance.GetZPos(aim);
		if ((MapClass::Instance.GetTargetCell(Point2D{aim.X, aim.Y})->Flags & 0x100u) != 0) {
			aim.Z += InitialValues::g_b0eb24; // 0xB0EB24: the height of a bridge
		}
	}

	int const minimum = weapon->MinimumRange; // +0xB8
	if (minimum != 0) {
		double const dx = from->X - aim.X;
		double const dy = from->Y - aim.Y;
		double const dz = from->Z - aim.Z;
		if (FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)) < minimum) {
			return false;
		}
	}

	if (bullet->Arcing) { // +0x29B
		// Measured flat, against the range and the flat elevation bonus;
		// the slant bonus above is not used.
		int const height = aim.Z - from->Z;
		double const dx = aim.X - from->X;
		double const dy = aim.Y - from->Y;
		int const distance = FPU::Ftol(Math::sqrt(dx * dx + dy * dy));
		int limit = range;
		if (bullet->SubjectToElevation) {
			limit = GetElevationRangeBonus(target) + range;
		}
		if (distance > limit) {
			return false;
		}
		// The arc: the speed the weapon would need for its full range,
		// and whether a throw at that speed gets there.
		double const stockGravity = weapon->Projectile->Floater // +0x295
			? Game::GetFloaterGravity()
			: static_cast<double>(rules.Gravity); // +0x16B8
		// LIBRARY Delta3 [Projectile] Gravity= (Phobos 0.3).
		double const gravity = Library::Points ? Library::Delta3::Bullet_Gravity(weapon->Projectile, stockGravity) : stockGravity;
		int const speed = Ballistics::SpeedForRange(limit, gravity);
		if (!Ballistics::CanReach(speed, distance, height, gravity)) {
			return false;
		}
		// A target on a bridge head three levels or more above is out.
		if ((MapClass::Instance.GetTargetCell(Point2D{aim.X, aim.Y})->Flags & 0x100u) != 0
			&& aim.Z - from->Z >= InitialValues::g_b0eb34 * 3) { // 0xB0EB34: the height of a level
			return false;
		}
		return TrajectoryHelper::FindFirstImpenetrableObstacle(*from, aim, weapon, Owner) == nullptr; // +0x21C
	}

	// A building is reached a quarter cell sooner for every cell of its
	// foundation's height and width.
	if (target->WhatAmI() == AbstractType::Building) { // slot 11
		BuildingTypeClass const * const type = static_cast<BuildingClass const *>(target)->Type; // +0x520
		int const foundationHeight = type->GetFoundationHeight(false);
		int const foundationWidth = type->GetFoundationWidth();
		reach += (foundationHeight + foundationWidth) * 64;
	}
	int distance;
	// Quirk: the flat distance is for an object whose kind is 3, which is
	// AircraftType in this executable: never a techno, so every object
	// measures in three dimensions.
	if (static_cast<int>(WhatAmI()) == 3) {
		double const dx = from->X - aim.X;
		double const dy = from->Y - aim.Y;
		distance = FPU::Ftol(Math::sqrt(dx * dx + dy * dy));
	} else {
		double const dx = from->X - aim.X;
		double const dy = from->Y - aim.Y;
		double const dz = from->Z - aim.Z;
		distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	}
	if (distance > reach) {
		return false;
	}
	// From under a bridge (a bridge head's cell, below the bridge) nothing
	// on or above the bridge is reached.
	if ((MapClass::Instance.GetTargetCell(Point2D{from->X, from->Y})->Flags & 0x100u) != 0) {
		int const deck = MapClass::Instance.GetZPos(*from) + InitialValues::g_b0eb24;
		if (from->Z < deck && aim.Z >= deck) {
			return false;
		}
	}
	return TrajectoryHelper::FindFirstImpenetrableObstacle(*from, aim, weapon, Owner) == nullptr;
}

// gamemd 0x6F77B0 TechnoClass::IsCloseEnough(AbstractClass *, int) const
bool TechnoClass::IsCloseEnough(AbstractClass * target, int weaponIndex) const
{
	if (target == nullptr) {
		return true;
	}
	CoordStruct buffer;
	CoordStruct from = *GetCoords(&buffer); // slot 18
	// The original reads the weapon through the slot's answer unchecked
	// (a fault for index -1, whose slot is null); no slot is no weapon
	// here, which InRange answers with false.
	WeaponStruct const * const slot = const_cast<TechnoClass *>(this)->GetWeapon(weaponIndex); // slot 254
	WeaponTypeClass * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
	if (weapon != nullptr && weapon->CellRangefinding) { // +0x134
		CoordStruct mine;
		GetCoords(&mine);
		CellStruct const cell{static_cast<short>(mine.X / 256), static_cast<short>(mine.Y / 256)};
		CoordStruct centre;
		from = *MapClass::Instance.GetCellAt(cell)->GetCoords(&centre); // the cell's slot 18
		if (OnBridge) { // +0x8C
			from.Z += InitialValues::g_b0eb24;
		}
	}
	// LIBRARY Delta6 CylinderRangefinding= (Phobos 0.5): on the ground too.
	if (IsInAir() || (Library::Points && Library::Delta6::Cylinder_Range(weapon))) { // slot 21
		CoordStruct theirs;
		from.Z = target->GetCoords(&theirs)->Z;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 Solid Buildings (Ares 0.A): not with an enemy's
		// solid building in the line.
		if (Library::Gamma7::Line_Blocked(this, from, target, weapon)) {
			return false;
		}
	}
	return InRange(&from, target, weapon);
}

// gamemd 0x637840 TechnoClass::SelectPlanningNodeMembers() (?)
void TechnoClass::SelectPlanningNodeMembers()
{
	if (PlanningNodeClass::SelectingMembers) {
		return;
	}
	PlanningNodeClass::SelectingMembers = true;
	if (PlanningNodeClass::PlanningModeActive) {
		PlanningTokenClass const * const token = GetPlanningToken();
		if (token != nullptr && token->PlanningNodes.Count - 1 >= 0) {
			PlanningNodeClass const * const node = token->PlanningNodes.Items[token->PlanningNodes.Count - 1];
			if (node != nullptr) {
				// The member count is read once; the members are not
				// checked for null.
				int const count = node->PlanningMembers.Count;
				for (int i = 0; i < count; ++i) {
					TechnoClass * const member = node->PlanningMembers.Items[i]->Owner;
					if (!member->IsSelected) {
						member->Select();
					}
				}
			}
		}
	}
	PlanningNodeClass::SelectingMembers = false;
}

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"

// gamemd 0x70D4A0 AbstractClass::BecomeUntargetable()
void TechnoClass::BecomeUntargetable(AbstractClass * object)
{
	// The object as a techno, when it is flagged as one.
	TechnoClass const * const asTechno =
		object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass const *>(object) : nullptr;
	for (int i = Array.Count - 1; i >= 0; --i) {
		TechnoClass * const techno = Array.Items[i];
		bool letGo = true;
		if (asTechno != nullptr && techno->Airstrike != nullptr && techno->Airstrike->Target == object
			&& asTechno->Health > 0 && asTechno->IsAlive) {
			letGo = false;
		}
		if (techno->Target == object && letGo) {
			techno->Mission_Revert();
			if (techno->WhatAmI() == AbstractType::Aircraft && techno->CurrentMission == Mission::Patrol) {
				techno->MissionStatus = 0;
				static_cast<AircraftClass *>(techno)->IsLocked = false;
			}
			if (techno->Target == object) {
				techno->SetTarget(nullptr);
			}
		}
	}
	for (int i = TeamClass::Array.Count - 1; i >= 0; --i) {
		TeamClass * const team = TeamClass::Array.Items[i];
		if (team->QueuedFocus == object) {
			team->QueuedFocus = nullptr;
		}
		if (team->Focus == object) {
			team->Focus = nullptr;
		}
	}
}

#include "anim/animclass.h"
#include "spawn/slavemanagerclass.h"

// gamemd 0x6F4500 TechnoClass::~TechnoClass()
// gamemd 0x7106E0 TechnoClass::~TechnoClass() (deleting)
TechnoClass::~TechnoClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 AttachEffect (Ares 0.4): the unit's effects go.
		Library::Gamma4::Forget_Effects(this);
		// LIBRARY Gamma5 (Ares 0.5): a sensor array's record and the heal
		// clock go.
		Library::Gamma5::Forget_Sensor(this);
		Library::Gamma5::Forget_Tiberium(this);
		// LIBRARY Gamma6 (Ares 0.6): its first passive owner is forgotten.
		Library::Gamma6::Forget_Techno(this);
		// LIBRARY Gamma6 (Ares 0.7): a hunter's weapon is forgotten.
		Library::Gamma6::Forget_Hunter(this);
		// LIBRARY Gamma6 (Ares 0.8): a pulse cannon's weapon is forgotten.
		Library::Gamma6::Forget_Pulse(this);
		// LIBRARY Gamma11 (Ares 2.0): when it was last hurt.
		Library::Gamma11::Forget_Techno(this);
		// LIBRARY Gamma12 (Ares 3.0p1): out of the aircraft tracker.
		Library::Gamma12::Forget_Techno(this);
		// LIBRARY Delta2 shields (Phobos 0.2).
		Library::Delta2::Forget_Shield(this);
		// LIBRARY Delta3 RadHasInvoker= (Phobos 0.3).
		Library::Delta2::Forget_Rad_Invoker(this);
		Library::Delta3::Forget_Ring(this);
		Library::Delta3::Forget_Deploy(this);
		Library::Delta3::Forget_Sensors(this);
		Library::Delta3::Forget_Transport(this);
		Library::Delta3::Forget_Warp(this);
		Library::Delta3::Forget_Trails(this);
		Library::Delta3::Forget_Invoker(this);
		Library::Delta3::Forget_Enhancer(this);
		// LIBRARY Delta4 (Phobos 0.4): an airfield's repair timer.
		Library::Delta4::Forget_Repaired(this);
		Library::Delta4::Forget_Trailers(this);
		Library::Delta4::Forget_Charge(this);
		Library::Delta4::Forget_Strafe(this);
		Library::Delta4::Forget_Attached(this);
		// LIBRARY Delta6 Bolt.FollowFLH= (Phobos 0.5).
		Library::Delta6::Drop_Followed(this);
	}
	if (PlanningToken != nullptr) {
		PlanningToken->Destroy();
		PlanningToken = nullptr;
	}
	// The managers are deleted through their own slot 8 (the capture,
	// spawn and slave managers' deleting destructors 0x4729C0, 0x6B8140
	// and 0x6B1390).
	if (CaptureManager != nullptr) {
		delete CaptureManager;
		CaptureManager = nullptr;
	}
	if (SpawnManager != nullptr) {
		delete SpawnManager;
		SpawnManager = nullptr;
	}
	if (SlaveManager != nullptr) {
		SlaveManager->Killed(nullptr, nullptr);
		// Tested again, as in the original.
		if (SlaveManager != nullptr) {
			delete SlaveManager;
		}
		SlaveManager = nullptr;
	}
	if (TemporalImUsing != nullptr) {
		delete TemporalImUsing;
		TemporalImUsing = nullptr;
	}
	// Only the air strike this object called is deleted; one it is merely
	// attached to stays, and so does the pointer.
	if (Airstrike != nullptr && Airstrike->Owner == this) {
		delete Airstrike;
		Airstrike = nullptr;
	}
	// The executable ends and destroys the first three sound controllers
	// and destroys the fourth, here and in this order. After End a
	// controller's destructor has nothing left to stop, and the fourth's
	// destructor stops its event as Stop does; the members' own
	// destructors (after this body) then only clear their index pointers.
	TurretRotateSoundController.End();
	GattlingSoundController.End();
	UnusedGattlingSoundController.End();
	QueuedVoiceSoundController.Stop();

	Owner = nullptr;
	IsOwnedByCurrentPlayer = false;

	TechnoClass * const self = this;
	int index = Array.FindItemIndex(self); // slot 4
	if (index != -1) {
		Array.RemoveItem(index);
	}
	AbstractClass * const asAbstract = this;
	index = NotifyInvalidHouse.FindItemIndex(asAbstract);
	if (index != -1) {
		NotifyInvalidHouse.RemoveItem(index);
	}
	if (BehindAnim != nullptr) {
		BehindAnim->UnInit();
		BehindAnim = nullptr;
	}
	if (DeployAnim != nullptr) {
		DeployAnim->UnInit();
		DeployAnim = nullptr;
	}
	// AttackedTargets, CurrentTargets and CurrentTargetThreatValues give
	// their storage back; the veterancy's destructor (0x74FF40) is empty;
	// RadioClass's part (its links) and MissionClass's are inlined in the
	// original and ObjectClass's destructor is called last: all of that is
	// the members' and bases' destruction here.
}

#include "bomb/bomblistclass.h"

// gamemd 0x70AF50 TechnoClass::UpdateSight(DWORD, DWORD, DWORD, DWORD, DWORD)
void TechnoClass::UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range)
{
	if (!IsInPlayfield) {
		return;
	}
	// Neither the owner nor its type is checked for null.
	if (Owner->Type->MultiplayPassive) {
		return;
	}
	if (GetTechnoType()->Sight == 0 && range == 0) {
		return;
	}
	RulesClass const & rules = *RulesClass::Instance;
	// LeptonsPerSightIncrease divides unchecked (an integer divide fault
	// when it is 0).
	int increase = 0;
	if constexpr (Fixes::Enabled) {
		// FIX UpdateSightZeroStep: the executable divides by a
		// LeptonsPerSightIncrease of 0 (an integer divide fault); this
		// counts no height then.
		increase = rules.LeptonsPerSightIncrease != 0 ? (Location.Z / rules.LeptonsPerSightIncrease) * 10 : 0;
	} else {
		increase = (Location.Z / rules.LeptonsPerSightIncrease) * 10; // idiv
	}
	if (increase > SightIncrease) {
		outerRingsOnly = false;
	}
	SightIncrease = static_cast<signed char>(increase);
	// fild Sight; fild SightIncrease; fmul 0.01; fadd 1.0; fmulp; _ftol.
	int sight = FPU::Ftol(FPU::Chop_Multiply(GetTechnoType()->Sight,
		FPU::Chop_Add(FPU::Chop_Multiply(SightIncrease, 0.01), 1.0)));
	if (Veterancy.IsVeteran() || Veterancy.IsElite()) {
		TechnoTypeClass const * const type = GetTechnoType();
		int const SightAbility = 5;
		if ((Veterancy.IsVeteran() && type->VeteranAbilities.Flags[SightAbility])
			|| (Veterancy.IsElite()
				&& (type->VeteranAbilities.Flags[SightAbility] || type->EliteAbilities.Flags[SightAbility]))) {
			if (rules.VeteranSight != 0.0) {
				sight = FPU::Ftol(FPU::Chop_Multiply(sight, rules.VeteranSight));
			}
		}
	}
	if (range != 0) {
		sight = range;
	}
	if (!unknown_bool_250) {
		unknown_bool_250 = true;
		LastSightCoords = Location;
		LastSightRange = sight;
		if (sight != 0) {
			CoordStruct const where = Location;
			if (forHouse && house != nullptr) {
				MapClass::Instance.RevealArea2(&where, sight, house, outerRingsOnly, unused, false, true, false);
			} else {
				MapClass::Instance.RevealArea2(&where, sight, Owner, outerRingsOnly, unused, false, true, false);
			}
		}
	} else if (forHouse && sight != 0 && house != nullptr) {
		CoordStruct const where = Location;
		MapClass::Instance.RevealArea2(&where, sight, house, outerRingsOnly, unused, false, true, false);
	}
}

// gamemd 0x70B1D0 TechnoClass::vt_entry_48C(DWORD, DWORD, DWORD, DWORD)
void TechnoClass::vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house)
{
	if (!IsInPlayfield) {
		return;
	}
	if (Owner->Type->MultiplayPassive) {
		return;
	}
	int const recorded = LastSightRange;
	HouseClass * who;
	if (!unknown_bool_250) {
		if (!forHouse || recorded == 0 || house == nullptr) {
			return;
		}
		who = house;
	} else {
		unknown_bool_250 = false;
		if (recorded == 0) {
			return;
		}
		who = forHouse && house != nullptr ? house : Owner;
	}
	MapClass::Instance.RevealArea2(&LastSightCoords, recorded, who, outerRingsOnly, unused, false, true, true);
}

// gamemd 0x6F6CA0 TechnoClass::Unlimbo(CoordStruct const &, DirType)
bool TechnoClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	if (!ObjectClass::Unlimbo(coords, facing)) {
		return false;
	}
	// Leptons to cells: by 256 toward zero, kept as 16 bits.
	auto const toCell = [](int leptons) {
		return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
	};
	CellStruct const cell{toCell(coords.X), toCell(coords.Y)};
	IsInPlayfield = MapClass::Instance.IsWithinUsableArea(cell, true);
	if (!IsAlive) {
		return true;
	}
	UpdateSight(false, false, false, nullptr, 0);
	{
		CoordStruct const where = Location;
		MapClass::Instance.RevealArea3(&where, 0, LastSightRange + 3, false);
	}
	if (GetTechnoType()->BombSight != 0) {
		BombListClass::Instance.AddDetector(this);
	}
	// The owner is not checked for null.
	Owner->RegisterGain(this, false);

	// The facing is built in the argument's own stack slot: its low byte
	// becomes the high byte of the direction, and the padding word is the
	// upper half of whatever the caller pushed (zero here).
	DirStruct direction{static_cast<unsigned short>(static_cast<unsigned>(facing) << 8), 0};
	PrimaryFacing.SetCurrent(direction);
	direction.Raw = 0x4000;
	BarrelFacing.SetCurrent(direction);
	direction.Raw = static_cast<unsigned short>(0x4000 - ((GetTechnoType()->FireAngle & 0xFF) << 8));
	BarrelFacing.SetDesired(direction);
	IsTurretRotateSoundPlaying = 1;
	TurretIsRotating = 0;

	if (WhatAmI() == AbstractType::Infantry) {
		UnlimboingInfantry = true;
	}
	EnterIdleMode(true, true);
	UnlimboingInfantry = false;
	if (ReadyToNextMission()) {
		NextMission();
	}
	// The division is unchecked in the original (a fault for 0); no
	// height counts here then. The quotient's low byte times 10, kept as
	// a byte (imul dl).
	int const perIncrease = RulesClass::Instance->LeptonsPerSightIncrease;
	SightIncrease = static_cast<signed char>(
		static_cast<signed char>(perIncrease != 0 ? coords.Z / perIncrease : 0) * 10);
	CellStruct const again{toCell(coords.X), toCell(coords.Y)};
	if (!MapClass::Instance.IsWithinUsableArea(again, true)) {
		DiscoveredByCurrentPlayer = false;
	}
	CellClass * const under = GetCell();
	if (under != nullptr) {
		int const threat = GetThreatValue();
		ThreatPosed = static_cast<unsigned>(threat);
		under->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), threat);
	}
	CoordStruct const where = Location;
	Point2D onRadar;
	RadarPosition = *RadarClass::Instance.GetCrdOnRadar(&onRadar, &where, true);
	return true;
}

#include "layer/logicclass.h"

// gamemd 0x70DCF0 TechnoClass::GetCurrentTurretNumber() const (?)
int TechnoClass::GetCurrentTurretNumber() const
{
	return CurrentTurretNumber;
}

// gamemd 0x70DCE0 TechnoClass::HasCurrentTurretNumber() const (?)
bool TechnoClass::HasCurrentTurretNumber() const
{
	return CurrentTurretNumber != -1;
}

// gamemd 0x70DDC0 TechnoClass::GetCurrentGattlingStage() const (?)
int TechnoClass::GetCurrentGattlingStage() const
{
	return CurrentGattlingStage;
}

// gamemd 0x70DDF0 TechnoClass::GetGattlingValue() const (?)
int TechnoClass::GetGattlingValue() const
{
	return GattlingValue;
}

// gamemd 0x70DD20 TechnoClass::GetMultiTurretWeaponNumber() const (?)
int TechnoClass::GetMultiTurretWeaponNumber() const
{
	if (GetTechnoType()->HasMultipleTurrets()) {
		return CurrentWeaponNumber;
	}
	return 0;
}

// gamemd 0x70FEB0 TechnoClass::IsDraining() const (?)
bool TechnoClass::IsDraining() const
{
	return DrainTarget != nullptr;
}

// gamemd 0x70DC50 TechnoClass::HasTurretTooltips() const (?)
bool TechnoClass::HasTurretTooltips() const
{
	return GetTechnoType()->HasTurretTooltips;
}

// gamemd 0x70DE40 TechnoClass::DecreaseGattlingValue(int) (?)
void TechnoClass::DecreaseGattlingValue(int amount)
{
	GattlingValue -= amount;
	if (GattlingValue < 0 || amount == 0) {
		GattlingValue = 0;
	}
}

// gamemd 0x70E240 TechnoClass::IsWeaponSlotFilled(WeaponStruct const *) (?)
bool TechnoClass::IsWeaponSlotFilled(WeaponStruct const * weapon)
{
	return weapon != nullptr && weapon->WeaponType != nullptr;
}

// gamemd 0x70F670 TechnoClass::AddThreatToCell(CellClass *) (?)
void TechnoClass::AddThreatToCell(CellClass * cell)
{
	if (cell != nullptr) {
		int const threat = GetThreatValue();
		ThreatPosed = static_cast<unsigned>(threat);
		cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), threat);
	}
}

// gamemd 0x70F6A0 TechnoClass::RemoveThreatFromCell(CellClass *) (?)
void TechnoClass::RemoveThreatFromCell(CellClass * cell)
{
	if (cell != nullptr) {
		int const threat = -static_cast<int>(ThreatPosed);
		cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), threat);
		ThreatPosed = 0;
	}
}

// gamemd 0x710600 TechnoClass::IsInorganicVehicle() const (?)
bool TechnoClass::IsInorganicVehicle() const
{
	return WhatAmI() == AbstractType::Unit && !GetTechnoType()->Organic;
}

// gamemd 0x710630 TechnoClass::IsOrganic() const (?)
bool TechnoClass::IsOrganic() const
{
	if (WhatAmI() == AbstractType::Infantry) {
		return true;
	}
	return WhatAmI() == AbstractType::Unit && GetTechnoType()->Organic;
}

// gamemd 0x70D7A0 TechnoClass::StopDamageSmokeWhenHealthy() (?)
void TechnoClass::StopDamageSmokeWhenHealthy()
{
	// The health fraction is compared on the x87 with the rules' double.
	if (GetHealthPercentage() <= RulesClass::Instance->ConditionYellow && GetHeight() > -11) {
		return;
	}
	if (DamageParticleSystem != nullptr) {
		DamageParticleSystem->UnInit();
	}
}

// gamemd 0x710550 TechnoClass::SetTargetForPassengers(AbstractClass*)
void TechnoClass::SetTargetForPassengers(AbstractClass * target)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 OpenTopped.ShareTransportTarget=no (Phobos 0.4): the
		// transport's target stays its own (clearing still reaches them).
		if (target != nullptr && Library::Delta3::Keeps_Target(this)) {
			return;
		}
	}
	ObjectClass * passenger = Passengers.GetFirstPassenger();
	if (passenger == nullptr) {
		return;
	}
	do {
		// Every object of the chain is used as a techno (slot 242).
		static_cast<TechnoClass *>(passenger)->SetTarget(target);
		passenger = passenger->NextObject;
	} while (passenger != nullptr
		&& (passenger->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0);
}

// gamemd 0x710470 TechnoClass::EnteredOpenTopped(TechnoClass*)
void TechnoClass::EnteredOpenTopped(TechnoClass * passenger) const
{
	if (passenger != nullptr) {
		passenger->InOpenToppedTransport = true;
		passenger->Guard();
		LogicClass::Instance.AddObject(passenger, false);
	}
}

// gamemd 0x7104C0 TechnoClass::MarkPassengersAsExited()
void TechnoClass::MarkPassengersAsExited()
{
	ObjectClass * passenger = Passengers.GetFirstPassenger();
	while (passenger != nullptr) {
		passenger->InOpenToppedTransport = false;
		passenger = passenger->NextObject;
		if (passenger == nullptr
			|| (passenger->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			break;
		}
	}
}

// gamemd 0x7104F0 FootClass::UpdatePassengerCoords()
void TechnoClass::UpdatePassengerCoords()
{
	ObjectClass * passenger = Passengers.GetFirstPassenger();
	CoordStruct const where = Location;
	if (passenger == nullptr) {
		return;
	}
	do {
		passenger->SetLocation(where);
		passenger = passenger->NextObject;
	} while (passenger != nullptr
		&& (passenger->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0);
}

// gamemd 0x6F3330 TechnoClass::SelectWeapon(AbstractClass *) const
int TechnoClass::SelectWeapon(AbstractClass * target) const
{
	// GetWeapon (slot 254) is not const here.
	TechnoClass * const self = const_cast<TechnoClass *>(this);
	if constexpr (Library::Points) {
		// LIBRARY Gamma8 NoAmmoWeapon= (Ares 0.C): out of ammo, only that
		// weapon (a unit's DeployFireWeapon comes first, UnitClass's).
		int const forced = Library::Gamma8::No_Ammo_Weapon(this);
		if (forced >= 0) {
			return forced;
		}
	}
	if (GetTechnoType()->HasMultipleTurrets() && !GetTechnoType()->IsGattling) {
		return CurrentWeaponNumber != -1 ? CurrentWeaponNumber : 0;
	}
	if (CanOccupyFire()) {
		return 0;
	}
	WeaponTypeClass const * const secondary = self->GetWeapon(1)->WeaponType;
	if (secondary == nullptr) {
		return 0;
	}
	WeaponTypeClass const * const primary = self->GetWeapon(0)->WeaponType;
	if (primary == nullptr || secondary->NeverUse || target == nullptr) {
		return 0;
	}
	if (InOpenToppedTransport && GetTechnoType()->OpenTransportWeapon != -1) {
		return GetTechnoType()->OpenTransportWeapon;
	}
	// The target as a techno, when it is flagged as one.
	TechnoClass * const techno = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(target) : nullptr;
	if (GetTechnoType()->IsGattling) {
		int const stage = CurrentGattlingStage;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the stage's own pair, an AA
			// first weapon kept against the air, the second when the first
			// cannot fire at the target.
			int const picked = Library::Delta4::Gattling_Weapon(self, target, stage);
			if (picked >= 0) {
				return picked;
			}
		}
		if (secondary->Projectile->AA && techno != nullptr && techno->IsInAir()) {
			return stage * 2 + 1;
		}
		return stage * 2;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 ForceWeapon.Cloaked=, ForceWeapon.Disguised=,
		// AAOnly=, AllowWeaponSelectAgainstWalls= (Phobos 0.4).
		int const forced = Library::Delta4::Select_Weapon(this, target, primary, secondary);
		if (forced >= 0) {
			return forced;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 CanTarget=, CanTargetHouses= (Phobos 0.3): the
		// one weapon allowed to fire at the target.
		int const allowed = Library::Delta3::Pick_Weapon(this, target, primary, secondary);
		if (allowed >= 0) {
			return allowed;
		}
	}
	if (secondary->Warhead->Airstrike) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 AirstrikeTargets=, AllowAirstrike= (Phobos 0.5).
			int const chosen = Library::Delta6::Airstrike_Weapon(secondary->Warhead, target);
			if (chosen >= 0) {
				return chosen;
			}
		}
		// LIBRARY Delta4 AllowAirstrike= (Phobos 0.4).
		if (target->WhatAmI() == AbstractType::Building
			&& (Library::Points ? Library::Delta4::Allows_Airstrike(static_cast<BuildingClass const *>(target)->Type)
								: static_cast<BuildingClass const *>(target)->Type->CanC4)) {
			TechnoTypeClass const * const type = static_cast<BuildingClass const *>(target)->GetTechnoType();
			if (!type->ResourceDestination) {
				return 1;
			}
			if (!static_cast<BuildingClass const *>(target)->GetTechnoType()->ResourceGatherer) {
				return 1;
			}
		}
		return 0;
	}
	// LIBRARY Delta6 (Phobos 0.5's fix): not for a secondary that is a
	// locomotor weapon too.
	if (primary->Warhead->IsLocomotor && techno != nullptr && techno->WhatAmI() == AbstractType::Building
		&& !(Library::Points && Library::Delta6::In_Series() && secondary->Warhead->IsLocomotor)) {
		return 1;
	}
	// The owner is not checked for null, here or below.
	if (secondary->DrainWeapon && techno != nullptr && techno->GetTechnoType()->Drainable
		&& DrainTarget == nullptr && !Owner->IsAlliedWith(techno)) {
		return 1;
	}
	if (secondary->AreaFire && GetCurrentMission() == Mission::Unload) {
		return 1;
	}
	if (WhatAmI() == AbstractType::Building && static_cast<BuildingClass const *>(this)->IsOverpowered) {
		return 1;
	}
	if (target->WhatAmI() == AbstractType::Building && Owner->CanOverpower(static_cast<ObjectClass *>(target))
		&& secondary->Warhead->ElectricAssault && static_cast<BuildingClass const *>(target)->Type->Overpowerable) {
		return 1;
	}
	if (WhatAmI() == AbstractType::Aircraft && static_cast<AircraftClass const *>(this)->IsKamikaze) {
		return 1;
	}
	if (target->WhatAmI() == AbstractType::Cell) {
		CellClass const * const cell = static_cast<CellClass const *>(target);
		if (((cell->Land != LandType::Water && cell->IsOnFloor())
				|| ((cell->Flags & 0x100) != 0 && GetTechnoType()->Naval))
			&& !cell->IsInAir() && GetTechnoType()->LandTargeting == 2) {
			return 1;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): LandTargeting=2 against a tree on
		// land, as against its cell.
		if (Library::Delta4::Terrain_Secondary(this, target)) {
			return 1;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
		// LIBRARY Delta2 shields (Phobos 0.2): the shield's armor.
		if (techno != nullptr && Library::Alpha8::Verse(secondary->Warhead,
				Library::Delta2::Armor_Of(techno, techno->GetTechnoType()->Armor, secondary->Warhead)) != 0.0) {
			if (Library::Alpha8::Verse(primary->Warhead,
					Library::Delta2::Armor_Of(techno, techno->GetTechnoType()->Armor, primary->Warhead)) == 0.0) {
				// LIBRARY Delta3 NoSecondaryWeaponFallback= (Phobos 0.3).
				return Library::Delta3::No_Secondary_Fallback(this) ? 0 : 1;
			}
			bool onWater = techno->GetCell()->Land == LandType::Water || techno->GetCell()->Land == LandType::Beach;
			if (techno->IsInAir()) {
				onWater = false;
			}
			if (!techno->OnBridge && onWater) {
				int const naval = SelectNavalTargeting(target);
				if (naval != -1) {
					return naval;
				}
			} else {
				if (!techno->IsInAir() && GetTechnoType()->LandTargeting == 2) {
					return 1;
				}
				if (secondary->Projectile->AA && techno->IsInAir()) {
					// LIBRARY Delta3 NoSecondaryWeaponFallback= (Phobos 0.3);
					// Delta4 an AA primary kept, NoSecondaryWeaponFallback.
					// AllowAA= (Phobos 0.4).
					return Library::Delta4::Air_Weapon(this, primary);
				}
			}
		}
	} else {
		if (techno != nullptr && secondary->Warhead->Verses[techno->GetTechnoType()->Armor] != 0.0) {
			if (primary->Warhead->Verses[techno->GetTechnoType()->Armor] == 0.0) {
				return 1;
			}
			bool onWater = techno->GetCell()->Land == LandType::Water || techno->GetCell()->Land == LandType::Beach;
			if (techno->IsInAir()) {
				onWater = false;
			}
			if (!techno->OnBridge && onWater) {
				int const naval = SelectNavalTargeting(target);
				if (naval != -1) {
					return naval;
				}
			} else {
				if (!techno->IsInAir() && GetTechnoType()->LandTargeting == 2) {
					return 1;
				}
				if (secondary->Projectile->AA && techno->IsInAir()) {
					return 1;
				}
			}
		}
	}
	return 0;
}

#include "audio/vocclass.h"

namespace {

// CDTimerClass::GetTimeLeft as the executable inlines it.
int TimeLeftOf(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// The cell of a position: each coordinate over 256 toward zero, cut to a
// word.
CellStruct CellOfCoords(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

} // namespace

// gamemd 0x6FBDC0 TechnoClass::IsReadyToCloak() const
bool TechnoClass::IsReadyToCloak() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 cloak (Ares 0.5): Cloakable.Allowed=, no cloak of
		// its own when switched off, driverless, undeployed or unpowered.
		if (Library::Gamma5::Ready_Verdict(this) == 0) {
			return false;
		}
	}
	if (!IsCloakable()) { // slot 162
		bool byRank = false;
		if (Veterancy.IsVeteran() || Veterancy.IsElite()) { // +0x150
			TechnoTypeClass const * const type = GetTechnoType(); // slot 33
			if (Veterancy.IsVeteran() && type->VeteranAbilities.Flags[6]) { // CLOAK, +0x2A2
				byRank = true;
			} else if (Veterancy.IsElite() && (type->VeteranAbilities.Flags[6] || type->EliteAbilities.Flags[6])) { // +0x2B4
				byRank = true;
			}
		}
		if (!byRank) {
			CoordStruct where;
			GetCoords(&where); // slot 18
			CellStruct const at = CellOfCoords(where);
			// The owner is read unchecked.
			if (!MapClass::Instance.GetCellAt(at)->CloakGen_InclHouse(static_cast<unsigned>(Owner->ArrayIndex)) // +0x21C, +0x30
				&& !Cloakable) { // +0x3D2
				return false;
			}
		}
	}
	if (CloakState == 2) { // +0x220
		return false;
	}
	// LIBRARY Delta4 (Phobos 0.4): not with a DecloakToFire=no weapon,
	// here and below.
	if (TimeLeftOf(RearmTimer) != 0 && !(Library::Points && Library::Delta4::Cloaked_Fire(this))) { // +0x2EC
		return false;
	}
	if (Target != nullptr && IsCloseEnoughToAttack(Target) // +0x2B4; slot 235
		&& !(Library::Points && Library::Delta4::Cloaked_Fire(this))) {
		return false;
	}
	if (WhatAmI() != AbstractType::Building && CloakProgress.Value != 0) { // +0x224
		return false;
	}
	if (TimeLeftOf(CloakDelayTimer) != 0) { // +0x240
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Type=SonarPulse (Ares 0.1): held uncloaked;
		// Gamma10 Sonar.Duration= (Ares 0.E) too.
		// Delta4 ForceDecloak= (Phobos 0.4) as well.
		if (Library::Gamma1::Sonar_Holds(this) || Library::Gamma10::Sonar_Holds(this)
			|| Library::Delta4::Attached_Decloaks(this)) {
			return false;
		}
	}
	if (LocomotorSource != nullptr // +0x2B0
		&& (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
		&& static_cast<FootClass const *>(this)->IsAttackedByLocomotor) { // +0x6AD
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 [General] CloakHeight= (Ares 0.5): a self-cloak at
		// any height, a generator's up to CloakHeight.
		if (Library::Gamma5::In_Series()) {
			return Library::Gamma5::Height_Allows(this);
		}
	}
	return GetHeight() <= 0; // slot 114
}

// gamemd 0x7036C0 TechnoClass::Uncloak(bool)
void TechnoClass::Uncloak(bool silent)
{
	if (CloakState != 2 && CloakState != 1) { // +0x220
		return;
	}
	CloakState = 3;
	CloakProgress.Value = RulesClass::Instance->CloakingStages - 1; // +0x224; rules +0x628
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 Cloakable.Stages= (Ares 0.5): the type's stages.
		CloakProgress.Value = Library::Gamma5::Cloak_Stages(this, RulesClass::Instance->CloakingStages) - 1;
	}
	int const rate = GetTechnoType()->CloakingSpeed; // slot 33; +0x310
	CloakProgress.Rate = rate;                               // +0x238
	CloakProgress.Timer.StartTime = Unsorted::CurrentFrame;  // +0x22C
	// (+0x230, the timer's clock word, takes an uninitialized stack word
	// in the original; left alone here.)
	CloakProgress.Timer.TimeLeft = rate;                     // +0x234
	CloakProgress.Step = -1;                                 // +0x23C
	if (!silent) {
		CoordStruct const where = Location; // +0x9C
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 DecloakSound= (Ares 0.5): the type's or the
			// global decloak sound.
			// LIBRARY Beta4 DecloakSound= (NPExt 14): the same keys.
			VocClass::PlayAt(Library::Beta4::Cloak_Sound(this, false,
				Library::Gamma5::Cloak_Sound(this, false, RulesClass::Instance->CloakSound)), where, nullptr);
		} else {
			VocClass::PlayAt(RulesClass::Instance->CloakSound, where, nullptr); // rules +0x6A0
		}
	}
}

// gamemd 0x703770 TechnoClass::Cloak(bool)
void TechnoClass::Cloak(bool silent)
{
	if (CloakState != 0 && CloakState != 3) { // +0x220
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 (Ares 0.5): a parasite stays in the victim.
		Library::Gamma5::Cloak_Disappearing(this);
	}
	Disappear(false); // slot 55
	if constexpr (Library::Points) {
		Library::Gamma5::Cloak_Disappearing(nullptr);
	}
	CloakState = 1;
	CloakProgress.Value = 0; // +0x224
	int const rate = GetTechnoType()->CloakingSpeed; // slot 33; +0x310
	CloakProgress.Rate = rate;                               // +0x238
	CloakProgress.Timer.StartTime = Unsorted::CurrentFrame;  // +0x22C
	// (The clock word +0x230 as in Uncloak.)
	CloakProgress.Timer.TimeLeft = rate;                     // +0x234
	CloakProgress.Step = 1;                                  // +0x23C
	if (!silent) {
		CoordStruct const where = Location; // +0x9C
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 CloakSound= (Ares 0.5): the type's sound.
			// LIBRARY Beta4 CloakSound= (NPExt 14): the same key.
			VocClass::PlayAt(Library::Beta4::Cloak_Sound(this, true,
				Library::Gamma5::Cloak_Sound(this, true, RulesClass::Instance->CloakSound)), where, nullptr);
		} else {
			VocClass::PlayAt(RulesClass::Instance->CloakSound, where, nullptr); // rules +0x6A0
		}
	}
	if (Owner != HouseClass::CurrentPlayer && IsSelected) { // +0x21C, 0xA83D4C; +0x83
		Deselect(); // slot 84
	}
}

// gamemd 0x6F4EB0 TechnoClass::Sensed()
void TechnoClass::Sensed()
{
	CoordStruct where;
	GetCoords(&where); // slot 18
	CellClass * const cell = MapClass::Instance.GetCellAt(CellOfCoords(where));
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (CloakState == 2 && player != nullptr && Owner != player // +0x220, +0x21C
		&& !cell->IsSensedByHouse(player->ArrayIndex)) { // +0x30
		Deselect(); // slot 84
	}
	// The owner's index is read unchecked. Since wave 15b every arrival in
	// a cell (UpdatePosition 2) comes here.
	if constexpr (Fixes::Enabled) {
		// FIX SensedNoOwner: the executable reads the owner's index
		// unchecked (through null for a techno without an owner); this
		// lets such a techno not cloak.
		if (Owner == nullptr) {
			return;
		}
	}
	if (!cell->CloakGen_InclHouse(static_cast<unsigned>(Owner->ArrayIndex)) || !IsReadyToCloak()) { // +0x21C, +0x30; slot 168
		return;
	}
	DynamicVectorClass<TechnoClass *> aimers; // no storage, a step of 10
	for (int i = Array.Count - 1; i >= 0; --i) { // 0xA8EC88, 0xA8EC7C
		TechnoClass * const techno = Array.Items[i];
		if (techno->Target != this) { // +0x2B4
			continue;
		}
		// The aimer's owner is read unchecked.
		int const index = techno->Owner->ArrayIndex;
		CoordStruct here;
		GetCoords(&here);
		if (MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y})->IsSensedByHouse(index) || techno->Owner == Owner) { // 0x565730
			aimers.AddItem(techno); // inlined
		}
	}
	Cloak(false); // slot 280
	for (int i = aimers.Count - 1; i >= 0; --i) {
		aimers.Items[i]->SetTarget(this); // slot 242
	}
}

#include "airstrike/airstrikeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "parasite/parasiteclass.h"
#include "planning/planningtokenclass.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "temporal/temporalclass.h"

#include <new>

// gamemd 0x638A80 TechnoClass::CreatePlanningToken() (?)
void TechnoClass::CreatePlanningToken()
{
	// The token's constructor (0x635F20) inlined; a failed allocation
	// gives a null token, which is listed and stored all the same.
	PlanningTokenClass * const token = new (std::nothrow) PlanningTokenClass(this);
	PlanningTokenClass::Array.AddItem(token); // 0xAC4C78, inlined
	SetPlanningToken(token); // 0x705D10
}

// gamemd 0x6F3F40 TechnoClass::Init()
void TechnoClass::Init()
{
	if (Owner != nullptr) { // +0x21C
		IsOwnedByCurrentPlayer = HouseClass::CurrentPlayer == Owner; // +0x41A; 0xA83D4C
	}
	if (GetTechnoType() == nullptr) { // slot 33, asked again for every field below
		return;
	}
	if (PlanningToken == nullptr) { // +0x514
		CreatePlanningToken();
	}
	if (GetTechnoType()->Spawns != nullptr) { // +0xD58
		TechnoTypeClass const * const type = GetTechnoType();
		SpawnManager = new (std::nothrow) SpawnManagerClass(this, type->Spawns, type->SpawnsNumber, // +0x2D0; +0xD5C
			type->SpawnRegenRate, type->SpawnReloadRate); // +0xD60, +0xD64
	}
	if (GetTechnoType()->Enslaves != nullptr) { // +0xD40
		TechnoTypeClass const * const type = GetTechnoType();
		SlaveManager = new (std::nothrow) SlaveManagerClass(this, type->Enslaves, type->SlavesNumber, // +0x2D8; +0xD44
			type->SlaveRegenRate, type->SlaveReloadRate); // +0xD48, +0xD4C
	}
	// Weapon 0 (slot 254) is asked for again at every step; its warhead
	// is not checked for null.
	if (GetWeapon(0)->WeaponType != nullptr && GetWeapon(0)->WeaponType->Warhead->MindControl) { // +0xAC, +0x155
		bool const infinite = GetWeapon(0)->WeaponType->InfiniteMindControl; // +0x140
		int const victims = GetWeapon(0)->WeaponType->Damage; // +0xA4
		CaptureManager = new (std::nothrow) CaptureManagerClass(this, victims, infinite); // +0x2BC
	}
	if (WhatAmI() != AbstractType::Building) {
		if (GetWeapon(0)->WeaponType != nullptr && GetWeapon(0)->WeaponType->Warhead->Parasite) { // +0x159
			// Everything but a building is a foot.
			FootClass * const foot = static_cast<FootClass *>(this);
			foot->ParasiteImUsing = new (std::nothrow) ParasiteClass(foot); // +0x69C
		}
	}
	if (GetWeapon(0)->WeaponType != nullptr && GetWeapon(0)->WeaponType->Warhead->Temporal) { // +0x15A
		TemporalImUsing = new (std::nothrow) TemporalClass(this); // +0x274
		// Written through the null pointer when the allocation fails, as
		// in the original.
		bool made = true;
		if constexpr (Fixes::Enabled) {
			// FIX TemporalAllocFailed: the executable writes WarpPerStep
			// through a failed allocation of the temporal (address 0x4C, a
			// fault); this stores nothing then.
			made = TemporalImUsing != nullptr;
		}
		if (made) {
			TemporalImUsing->WarpPerStep = GetWeapon(0)->WeaponType->Damage; // +0x4C
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the secondary weapon's too.
		Library::Gamma1::Special_Secondary(this);
	}
	if (GetTechnoType()->AirstrikeTeam > 0) { // +0x61C
		Airstrike = new (std::nothrow) AirstrikeClass(this); // +0x294
	}
	if (GetTechnoType()->CanDisguise && GetTechnoType()->PermaDisguise) { // +0xD2F, +0xD30
		Disguised = true;         // +0x1D8
		DisguisedAsHouse = Owner; // +0x51C; the owner is read unchecked
		int const side = Owner->SideIndex; // +0x1E8
		RulesClass const * const rules = RulesClass::Instance;
		if (side == 0) {
			Disguise = rules->AlliedDisguise; // +0x518; rules +0xD58
		} else if (side == 1) {
			Disguise = rules->SovietDisguise; // +0xD5C
		} else {
			Disguise = rules->ThirdDisguise; // +0xD60
			if constexpr (Library::Points) {
				// LIBRARY Alpha7 FourthDisguise (CE): the fourth side's.
				if (InfantryTypeClass * const fourth = Library::Alpha7::Fourth_Disguise(side)) {
					Disguise = fourth;
				}
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta3 side Disguise= (NPatch AE): any side's own.
			if (InfantryTypeClass * const own = Library::Beta3::Disguise(side)) {
				Disguise = own;
			}
			// LIBRARY Gamma1 side DefaultDisguise= (Ares 0.1): the same.
			if (InfantryTypeClass * const own = Library::Gamma1::Default_Disguise(side)) {
				Disguise = own;
			}
			// LIBRARY Delta3 DefaultDisguise= per InfantryType (Phobos 0.3): over all.
			if (InfantryTypeClass * const own = Library::Delta3::Default_Disguise(GetTechnoType())) {
				Disguise = own;
			}
		}
	}
	TurretControl const & turret = GetTechnoType()->TurretAnimData; // +0xCA4
	TurretRecoil.Travel = turret.Travel;                 // +0x3D8
	TurretRecoil.CompressFrames = turret.CompressFrames; // +0x3DC
	TurretRecoil.RecoverFrames = turret.RecoverFrames;   // +0x3E0
	TurretRecoil.HoldFrames = turret.HoldFrames;         // +0x3E4
	TurretControl const & barrel = GetTechnoType()->BarrelAnimData; // +0xCB8
	BarrelRecoil.Travel = barrel.Travel;                 // +0x3F8
	BarrelRecoil.CompressFrames = barrel.CompressFrames; // +0x3FC
	BarrelRecoil.RecoverFrames = barrel.RecoverFrames;   // +0x400
	BarrelRecoil.HoldFrames = barrel.HoldFrames;         // +0x404
	IsTurretRotateSoundPlaying = 1; // +0x49C
	TurretIsRotating = 0;           // +0x4A0
}

// gamemd 0x70DC70 TechnoClass::SetCurrentWeaponNumber(int) (?)
void TechnoClass::SetCurrentWeaponNumber(int index)
{
	if (GetTechnoType()->IsChargeTurret) { // slot 33; +0x810
		return;
	}
	// LIBRARY Gamma10 (Ares 0.E): any weapon of the type's.
	if (index >= 0 && index < (Library::Points ? Library::Gamma10::Weapon_Limit(GetTechnoType()) : 18)) {
		int const turret = GetTechnoType()->GetTurretWeapon(index); // 0x7178B0
		CurrentWeaponNumber = index;  // +0x138
		CurrentTurretNumber = turret; // +0x124
		return;
	}
	CurrentTurretNumber = GetTechnoType()->GetTurretWeapon(0);
	CurrentWeaponNumber = 0;
}

// gamemd 0x638840 TechnoClass::ForgetPlannedPath() (?)
void TechnoClass::ForgetPlannedPath()
{
	PlanningTokenClass * const path = GetPlanningToken(); // 0x705D20
	if (path == nullptr) {
		return;
	}
	int const count = path->PlanningNodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const node = path->PlanningNodes.Items[i];
		int const index = node->FindMemberIndex(path->OwnerUnit);
		PlanningMemberClass * const member = index == -1 ? nullptr : node->PlanningMembers.Items[index];
		if (member == nullptr) {
			continue;
		}
		// PlanningNodeClass::DetachMember's steps, made here through the
		// three functions of their own.
		if (member->Selected) {
			node->DeselectMember(member);
		}
		if (member->Branch != -1) {
			PlanningBranchClass * const branch = node->PlanningBranches.Items[member->Branch];
			branch->unknown_74 = -1;
			node->ResetCurrent(false);
			if (--branch->MemberCount == 0) {
				node->MarkPending();
			}
		}
		member->Branch = -1;
		::operator delete(member->Packet);
		PlanningMemberClass * const key = member;
		int const at = node->PlanningMembers.FindItemIndex(key); // slot 4
		if (at != -1) {
			node->PlanningMembers.RemoveItem(at);
		}
		::operator delete(member);
		if (node->PlanningMembers.Count == 0) {
			delete node; // the destructor 0x633D30, then the block
		}
	}
	if (count != 0) {
		// TechnoClass::GetControllingHouse inlined.
		TechnoClass * const owner = path->OwnerUnit;
		int house = owner->Owner->ArrayIndex; // +0x21C, +0x30
		if (owner->Owner->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
			house = HouseClass::CurrentPlayer->ArrayIndex;
		}
		// Planning::DecrementPlannedCount and the removal from the planned
		// technos, both inlined.
		if (house >= 0 && house < 24) {
			int const lowered = PlanningTokenClass::PlannedCount[house] - 1; // 0xAC4B84
			PlanningTokenClass::PlannedCount[house] = lowered < 0 ? 0 : lowered;
		}
		DynamicVectorClass<TechnoClass *> & planned = PlanningTokenClass::PlannedTechnos; // 0xAC4C40
		int const at = planned.FindItemIndex(owner); // slot 4
		if (at != -1 && at < planned.Count) {
			planned.RemoveItem(at);
		}
	}
	path->PlanningNodes.Clear(); // slot 3
	path->field_8C = -1;
	path->ClosedLoopNodeCount = -1;
	path->StepsToClosedLoop = -1;
	path->field_98 = false;
	path->field_99 = false;
}

#include "trigger/tagclass.h"

// gamemd 0x6FBFA0 TechnoClass::Select()
// (Ghidra's FUN_006FBFA0; slot 83 of TechnoClass's vtable.)
bool TechnoClass::Select()
{
	// The owner and its country are read without a null test in the
	// original; a techno without an owner counts as not the player's, and
	// an owner without a country as not passive, here.
	if (!DiscoveredByCurrentPlayer && !(Owner != nullptr && Owner->IsControlledByCurrentPlayer()) // +0x41B, +0x21C
		&& Game::hWnd != nullptr) { // 0xB73550
		return false;
	}
	if (!ObjectClass::Select()) {
		return false;
	}
	if (AttachedTag != nullptr) { // +0x34
		// The zero cell at 0xB0EA50.
		AttachedTag->RaiseEvent(0x21, this, CellStruct{InitialValues::g_b0ea50, InitialValues::g_b0ea52}, false, nullptr);
	}
	if (Owner != nullptr
		&& (Owner->IsControlledByCurrentPlayer() || (Owner->Type != nullptr && Owner->Type->MultiplayPassive)) // +0x34, +0x1A6
		&& MoveFeedback) { // 0x822CF2
		VoiceSelect(); // slot 216
	}
	SelectPlanningNodeMembers();
	if constexpr (Library::Points) {
		// LIBRARY Delta4 SelectionFlashDuration= (Phobos 0.4).
		Library::Delta4::Selection_Flash(this);
	}
	return true;
}

#include "radar/radarclass.h"

namespace {

// (Not a game function.) The cell a gap generator at `location` is centred
// on: each coordinate moved by a cell for every 30 pixels its height lifts
// it on the screen (TacticalClass::AdjustForZ over -30, toward zero; asked
// once per axis), then divided by 256 toward zero.
CellStruct Gap_Centre(CoordStruct const & location)
{
	int const x = location.X + (TacticalClass::AdjustForZ(location.Z) / -30) * 256;
	int const y = location.Y + (TacticalClass::AdjustForZ(location.Z) / -30) * 256;
	return CellStruct{static_cast<short>(x / 256), static_cast<short>(y / 256)};
}

} // namespace

// gamemd 0x6FB170 TechnoClass::CreateGap()
// (Ghidra's FUN_006FB170; slot 261 of TechnoClass's vtable, YRpp's name.)
void TechnoClass::CreateGap()
{
	if (HouseClass::CurrentPlayer == nullptr || GeneratingGap || !IsPowerOnline()) { // 0xA83D4C; +0x269; slot 212
		return;
	}
	if (GapRadius == 0) { // +0x26C
		// LIBRARY Gamma12 "Gap Generator Radius above 127 cells" (Ares
		// 3.0), here and in DestroyGap.
		GapRadius = Library::Points
			? Library::Gamma12::Gap_Radius(GetTechnoType(), static_cast<signed char>(GetTechnoType()->GapRadiusInCells), false)
			: static_cast<signed char>(GetTechnoType()->GapRadiusInCells); // slot 33; +0xCD2
	}
	GeneratingGap = true;
	CellStruct const centre = Gap_Centre(Location); // +0x9C
	int const radius = GapRadius;
	for (int dx = -2 - radius; dx < radius + 2; ++dx) {
		for (int dy = -2 - radius; dy < radius + 2; ++dy) {
			if (dy * dy + dx * dx >= (radius + 1) * (radius + 1)) {
				continue;
			}
			CellStruct const at{static_cast<short>(dx + centre.X), static_cast<short>(dy + centre.Y)};
			MapClass & map = MapClass::Instance;
			// The owner is asked through slot 15 for "the player's" and
			// read from the field for "allied"; both tests are made twice.
			if (!GetOwningHouse()->IsControlledByCurrentPlayer() && !Owner->IsAlliedWith(HouseClass::CurrentPlayer) // +0x21C
				&& !HouseClass::CurrentPlayer->Defeated) { // +0x1F5
				// The cell is looked up afresh for every access.
				if (map.GetCellAt(at)->ShroudCounter != 1 && map.GetCellAt(at)->ShroudCounter >= 0) { // +0x130
					++map.GetCellAt(at)->ShroudCounter;
				}
				++map.GetCellAt(at)->GapsCoveringThisCell; // +0x134
				if (map.GetCellAt(at)->ShroudCounter > 0) {
					map.GetCellAt(at)->AltFlags &= ~static_cast<unsigned>(AltCellFlag::NoFog);  // +0x12C, 0x10
					map.GetCellAt(at)->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped); // 0x8
				}
			}
			if (GetOwningHouse()->IsControlledByCurrentPlayer() || Owner->IsAlliedWith(HouseClass::CurrentPlayer)
				|| HouseClass::CurrentPlayer->Defeated) {
				++map.GetCellAt(at)->unknown_13C; // +0x13C
			}
		}
	}
	if (HouseClass::CurrentPlayer != nullptr) {
		HouseClass::CurrentPlayer->Visionary = 0; // +0x240
	}
	RadarClass::Instance.sub_657CE0();
	MapClass::Instance.RedrawSidebar(2);
}

// gamemd 0x6FB470 TechnoClass::DestroyGap()
// (Ghidra's FUN_006FB470; slot 262 of TechnoClass's vtable, YRpp's name.)
void TechnoClass::DestroyGap()
{
	if (HouseClass::CurrentPlayer == nullptr || !GeneratingGap) {
		return;
	}
	if (GapRadius == 0) {
		GapRadius = Library::Points
			? Library::Gamma12::Gap_Radius(GetTechnoType(), static_cast<signed char>(GetTechnoType()->GapRadiusInCells), false)
			: static_cast<signed char>(GetTechnoType()->GapRadiusInCells);
	}
	GeneratingGap = false;
	CellStruct const centre = Gap_Centre(Location);
	int const radius = GapRadius;
	for (int dx = -2 - radius; dx < radius + 2; ++dx) {
		for (int dy = -2 - radius; dy < radius + 2; ++dy) {
			if (dy * dy + dx * dx >= (radius + 1) * (radius + 1)) {
				continue;
			}
			CellStruct const at{static_cast<short>(dx + centre.X), static_cast<short>(dy + centre.Y)};
			MapClass & map = MapClass::Instance;
			if (!GetOwningHouse()->IsControlledByCurrentPlayer() && !Owner->IsAlliedWith(HouseClass::CurrentPlayer)
				&& !HouseClass::CurrentPlayer->Defeated) {
				--map.GetCellAt(at)->GapsCoveringThisCell;
				// Only a player with a spy satellite gets the cell back
				// here.
				if (HouseClass::CurrentPlayer->SpySatActive && map.GetCellAt(at)->GapsCoveringThisCell < 1) { // +0x577A
					--map.GetCellAt(at)->ShroudCounter;
					if (map.GetCellAt(at)->ShroudCounter < 1) {
						map.GetCellAt(at)->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
						map.GetCellAt(at)->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);
					}
				}
			}
			if (GetOwningHouse()->IsControlledByCurrentPlayer() || Owner->IsAlliedWith(HouseClass::CurrentPlayer)
				|| HouseClass::CurrentPlayer->Defeated) {
				--map.GetCellAt(at)->unknown_13C;
			}
		}
	}
	if (HouseClass::CurrentPlayer != nullptr) {
		HouseClass::CurrentPlayer->Visionary = 0;
	}
	RadarClass::Instance.sub_657CE0();
	MapClass::Instance.RedrawSidebar(2);
}

// gamemd 0x6F47A0 TechnoClass::TimeToBuild()
// (From the disassembly: the pseudocode drops the x87 part.)
int TechnoClass::TimeToBuild() const
{
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	int const speed = GetType()->GetBuildSpeed(); // slot 34; type slot 34
	int time = FPU::Ftol(FPU::Chop_Multiply(Owner->GetCountryBuildTimeMultiplier(GetTechnoType()), speed)); // +0x21C; slot 33
	time = FPU::Ftol(FPU::Chop_Multiply(time, GetTechnoType()->BuildTimeMultiplier)); // +0x608, a float

	// The power fraction is stored to a float first.
	float const power = FPU::Chop_To_Float(Owner->GetPowerPercentage());
	// LIBRARY Gamma11 BuildTime.LowPowerPenalty=, .MinLowPower=,
	// .MaxLowPower=, .MultipleFactory= (Ares 2.0): the type's own.
	double factor = FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, power),
		Library::Points ? Library::Gamma11::Low_Power_Penalty(GetTechnoType(), rules->LowPowerPenaltyModifier)
						: rules->LowPowerPenaltyModifier)); // +0x578
	if (!(factor > (Library::Points ? Library::Gamma11::Min_Low_Power(GetTechnoType(), rules->MinLowPowerProductionSpeed)
									: rules->MinLowPowerProductionSpeed))) { // +0x570
		factor = Library::Points ? Library::Gamma11::Min_Low_Power(GetTechnoType(), rules->MinLowPowerProductionSpeed)
								 : rules->MinLowPowerProductionSpeed;
	}
	if (!(power >= 1.0f) && factor >= (Library::Points ? Library::Gamma11::Max_Low_Power(GetTechnoType(), rules->MaxLowPowerProductionSpeed)
													   : rules->MaxLowPowerProductionSpeed)) { // +0x574
		factor = Library::Points ? Library::Gamma11::Max_Low_Power(GetTechnoType(), rules->MaxLowPowerProductionSpeed)
								 : rules->MaxLowPowerProductionSpeed;
	}
	if (!(factor < 0.0) && !(factor > 0.0)) {
		factor = 0.01f; // 0x7F4E34
	}
	time = FPU::Ftol(FPU::Chop_Divide(time, factor));

	bool naval = false;
	if (WhatAmI() == AbstractType::Unit) { // slot 11
		TechnoTypeClass const * const type = GetTechnoType();
		if (type != nullptr) {
			naval = type->Naval; // +0xCCE
		}
	}
	// LIBRARY Delta4 ExcludeFromMultipleFactoryBonus= (Phobos 0.4).
	int const factories = Library::Points ? Library::Delta4::Factory_Count(Owner, static_cast<int>(WhatAmI()), naval)
										  : Owner->GetFactoryCount(WhatAmI(), naval);
	float const multiple = Library::Points ? Library::Gamma11::Multiple_Factory(GetTechnoType(), rules->MultipleFactory)
										   : rules->MultipleFactory; // +0x57C
	if (multiple > 0.0f) {
		for (int extra = factories - 1; extra > 0; --extra) {
			time = FPU::Ftol(FPU::Chop_Multiply(time, multiple));
		}
	}
	if (WhatAmI() == AbstractType::Building && static_cast<BuildingClass const *>(this)->Type->Wall // +0x520; +0x1571
		// LIBRARY Gamma11 BuildTime.Speed= (Ares 2.0): final.
		&& (Library::Points ? !Library::Gamma11::Build_Time_Final(GetTechnoType()) : true)) {
		return FPU::Ftol(FPU::Chop_Multiply(time, rules->WallBuildSpeedCoefficient)); // +0x758
	}
	return time;
}

// gamemd 0x7014A0 TechnoClass::SetOwningHouse(HouseClass *, bool)
// (Ghidra's FUN_007014A0; slot 245.)
bool TechnoClass::SetOwningHouse(HouseClass * house, bool announce)
{
	(void)announce; // not read
	if (house == Owner) { // +0x21C
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): a slave master's slaves change hands
		// with it.
		Library::Gamma2::Slaves_Follow(this, house);
		// LIBRARY Delta6 AutoDeath.OnOwnerChange= (Phobos 0.5).
		Library::Delta6::Owner_Changing(this, Owner, house);
	}
	// LIBRARY Delta4 (Phobos 0.4, listed again in 0.5): a building in its
	// buildup keeps its Construction mission (no Guard, no idle mode), so
	// BuildingClass::SetOwningHouse finds it mid-buildup and the buildup
	// places it; gamemd's Guard, started at once (a building is always
	// ready for its next mission), ends the buildup here.
	bool const buildup = Library::Points && WhatAmI() == AbstractType::Building // slot 11
		&& Library::Delta4::Mid_Buildup(static_cast<BuildingClass *>(this));
	if (Owner == HouseClass::CurrentPlayer && IsSelected) { // 0xA83D4C; +0x83
		Deselect(); // slot 84
	}
	SetTarget(nullptr);            // slot 242
	SetDestination(nullptr, true); // slot 288
	if (WhatAmI() != AbstractType::Unit || !static_cast<UnitClass const *>(this)->IsDeployingOrUndeploying()) { // slot 11, asked twice
		ArchiveTarget = nullptr; // +0x218
	}
	if (CurrentMission != Mission::Selling && !buildup // +0xAC, 0x13
		&& !(WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->Type->IsSimpleDeployer // +0x6C4; +0xE13
			&& CurrentMission == Mission::Unload)) { // 0x10
		QueueMission(Mission::Guard, true); // slot 122 with 5, 1
	}
	if (SpawnManager != nullptr) { // +0x2D0
		SpawnManager->KillNodes();
	}
	ForgetPlannedPath(); // 0x638840
	if (!InLimbo) { // +0x81
		Owner->RegisterLoss(this, false);
	}
	RegisterDestruction(nullptr); // slot 56
	house->PointTotal += GetTechnoType()->GetActualCost(Owner); // +0x54E8; slot 33, type slot 33
	Owner->RemoveTracking(this);
	house->AddTracking(this);
	// The score-screen counts, by the old owner's index (slot 14; the
	// owner has not changed yet), unchecked: an index outside the twenty
	// counted houses writes past the array, into the fields behind it.
	// FIX OwnerChangeScoreIndex: the executable counts at any index (past
	// the twenty counted houses into the fields behind the arrays); this
	// counts only the twenty.
	switch (WhatAmI()) {
	case AbstractType::Unit:
	case AbstractType::Aircraft:
	case AbstractType::Infantry:
		if (!GetTechnoType()->DontScore) { // +0xC9F
			int const index = GetOwningHouseIndex();
			bool count = true;
			if constexpr (Fixes::Enabled) {
				count = index >= 0 && index < 20; // FIX OwnerChangeScoreIndex
			}
			if (count) {
				++(&house->KilledUnitsOfHouses[0])[index]; // +0x53E4, unchecked
			}
		}
		break;
	case AbstractType::Building:
		if (!GetTechnoType()->DontScore) {
			int const index = GetOwningHouseIndex();
			if (index >= 0 && index < 20) {
				++house->KilledBuildingsOfHouses[index]; // +0x5438
			}
		}
		break;
	default:
		break;
	}
	Owner->WhoLastHurtMe = house->Type->ArrayIndex; // +0x548C; house +0x34, +0xB8
	if (!InLimbo) {
		Mark(MarkType::Up); // slot 73
	}
	BecomeUntargetable(this); // 0x70D4A0
	if (!InLimbo) {
		Mark(MarkType::ChangeRedraw); // 3
	}
	CellClass * cell = nullptr;
	if (!InLimbo) {
		if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14, bit 2
			cell = MapClass::Instance.GetCellAt(static_cast<FootClass const *>(this)->LastMapCoords); // +0x55C
		} else {
			CoordStruct const coords = Location; // +0x9C
			cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
		}
		if (cell != nullptr) {
			cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), -static_cast<int>(ThreatPosed)); // +0x508
			ThreatPosed = 0;
		}
		vt_entry_48C(false, false, false, nullptr); // slot 291
	}
	Owner = house;
	IsOwnedByCurrentPlayer = house == HouseClass::CurrentPlayer && HouseClass::CurrentPlayer != nullptr; // +0x41A
	if (!InLimbo) {
		if (cell != nullptr) {
			ThreatPosed = static_cast<unsigned>(GetThreatValue()); // slot 176
			cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), static_cast<int>(ThreatPosed));
		}
		Owner->RegisterGain(this, true);
	}
	OriginallyOwnedByHouse = nullptr; // +0x2E0
	if constexpr (Library::Points) {
		// LIBRARY Delta3 Passengers.SyncOwner= (Phobos 0.3): the
		// passengers change hands with it.
		Library::Delta3::Sync_Passengers(this);
	}
	if (CurrentMission == Mission::Rescue || QueuedMission == Mission::Rescue) { // 0x15; +0xB4
		ForceMission(Mission::Guard); // slot 124
	}
	if (InLimbo) {
		return true;
	}
	// A war factory in the middle of delivering, or an object linked to
	// one, keeps its orders.
	bool keepOrders = WhatAmI() == AbstractType::Building && CurrentMission == Mission::Unload
		&& static_cast<BuildingClass const *>(this)->Type->WeaponsFactory; // +0x520; +0x16BD
	if (!keepOrders && GetNthLink(0) != nullptr) {
		TechnoClass const * const link = GetNthLink(0); // asked twice
		keepOrders = link->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(link)->Type->WeaponsFactory;
	}
	if (!keepOrders) {
		SetDestination(nullptr, true);
		SetTarget(nullptr);
		if (!buildup) {
			EnterIdleMode(false, true); // slot 289
		}
	}
	if (IsRadarTracked) { // +0x423
		RadarTrackingStop();  // slot 294
		RadarTrackingStart(); // slot 293
	}
	UpdateSight(false, false, false, nullptr, 0); // slot 290
	return true;
}

#include "bomb/bomblistclass.h"

// gamemd 0x6F6AC0 TechnoClass::Limbo()
bool TechnoClass::Limbo()
{
	if (!InLimbo && GetTechnoType() != nullptr) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 AttachEffect.DiscardOnEntry= (Ares 0.5).
			Library::Gamma4::Discard_On_Entry(this);
			// LIBRARY Delta4 DiscardOn=entry (Phobos 0.4).
			Library::Delta4::Attached_Entered(this);
		}
		if (GetTechnoType()->RevealToAll) { // +0x5EE
			vt_entry_48C(false, false, true, HouseClass::CurrentPlayer);
		} else {
			vt_entry_48C(false, false, false, nullptr);
		}
		{
			CoordStruct const where = Location;
			MapClass::Instance.RevealArea3(&where, LastSightRange - 3, LastSightRange + 3, false);
		}
		if (GetTechnoType()->GapGenerator) { // +0xCD1
			DestroyGap(); // slot 262
		}
		if (GetTechnoType()->BombSight != 0) { // +0x5F8
			BombListClass::Instance.RemoveDetector(this);
		}
		if (GetTechnoType()->OpenTopped) { // +0x5E4
			// The passengers drop their targets, one by one along NextObject
			// while it is a foot.
			ObjectClass * passenger = Passengers.GetFirstPassenger();
			while (passenger != nullptr) {
				static_cast<TechnoClass *>(passenger)->SetTarget(nullptr); // slot 242
				passenger = passenger->NextObject; // +0x30
				if (passenger == nullptr
					|| (passenger->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
					break;
				}
			}
		}
		// The owner is not checked for null.
		Owner->RegisterLoss(this, false);
		if (GetThreatValue() > 0) { // slot 176
			CellClass * cell;
			if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
				cell = MapClass::Instance.GetCellAt(static_cast<FootClass *>(this)->LastMapCoords); // +0x55C
			} else {
				cell = GetCell(); // slot 111
			}
			if (cell != nullptr) {
				int const delta = -static_cast<int>(ThreatPosed); // +0x508, negated before the house index
				cell->UpdateThreat(static_cast<unsigned>(GetOwningHouseIndex()), delta);
				ThreatPosed = 0;
			}
		}
		if (IsRadarTracked) { // +0x423
			RadarTrackingStop(); // slot 294
		}
		TurretRotateSoundController.EndLooping(); // +0x488
		IsTurretRotateSoundPlaying = 1;
		TurretIsRotating = 0;
		GattlingSoundController.EndLooping(); // +0x4A4
		IsGattlingSoundPlaying = false;
		unknown_4BC = 0;
		UnusedGattlingSoundController.EndLooping(); // +0x4C0
		IsUnusedGattlingSoundPlaying = false;
		unknown_4D8 = 0;
	}
	return RadioClass::Limbo(); // 0x65AA80
}

// gamemd 0x6F4AB0 TechnoClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
// The switch (a byte table at 0x6F4E88 over commands 3..31, then a jump
// table at 0x6F4E5C) as the cases below; everything else is RadioClass's.
// The sender is read unchecked by NotifyUnlink when this object is
// tethered; a null sender faults, as in the original. Modelling: in
// RequestRepair the parasite's timer gets an uninitialized stack word in
// its clock slot (+0x04), which carries no data and nothing reads; it is
// left alone here.
RadioCommand TechnoClass::ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
{
	switch (static_cast<int>(command)) {
	case static_cast<int>(RadioCommand::NotifyUnlink): {
		bool senderTethered;
		if constexpr (Fixes::Enabled) {
			// FIX ReceiveUnlinkNoSender: the executable reads a null
			// sender's IsTether when this object is tethered (a fault);
			// this counts it as not tethered.
			senderTethered = IsTether && from != nullptr && from->IsTether;
		} else {
			senderTethered = IsTether && from->IsTether; // +0x418, unchecked
		}
		if (senderTethered) {
			SendCommand(RadioCommand::RequestUntether, from); // slot 158
		}
		RadioClass::ReceiveCommand(from, command, data); // 0x65A820; the answer is dropped
		return RadioCommand::AnswerPositive;
	}

	case static_cast<int>(RadioCommand::NotifyBeginLoad):
	case static_cast<int>(RadioCommand::RequestUnload):
	case static_cast<int>(RadioCommand::RequestDockRefinery):
		SendCommand(RadioCommand::RequestTether, from);
		RadioClass::ReceiveCommand(from, command, data);
		return RadioCommand::AnswerPositive;

	case static_cast<int>(RadioCommand::NotifyUnloaded):
		SendCommand(RadioCommand::RequestUntether, from);
		return SendCommand(RadioCommand::NotifyUnlink, from);

	case static_cast<int>(RadioCommand::RequestTether):
		// An aircraft of an AirportBound type (+0x6C4; +0xE0D) leaves it
		// to RadioClass.
		if (WhatAmI() == AbstractType::Aircraft // slot 11
			&& static_cast<AircraftClass *>(this)->Type->AirportBound) {
			break;
		}
		if (!IsTether) {
			IsTether = true;
			SendCommand(RadioCommand::RequestTether, from);
			return RadioCommand::AnswerPositive;
		}
		break;

	case static_cast<int>(RadioCommand::RequestUntether):
		if (IsTether) {
			IsTether = false;
			SendCommand(RadioCommand::RequestUntether, from);
			return RadioCommand::AnswerPositive;
		}
		break;

	case static_cast<int>(RadioCommand::RequestAlternativeTether):
		if (!IsAlternativeTether) { // +0x419
			IsAlternativeTether = true;
			SendCommand(RadioCommand::RequestAlternativeTether, from);
			return RadioCommand::AnswerPositive;
		}
		break;

	case static_cast<int>(RadioCommand::RequestAlternativeUntether):
		if (IsAlternativeTether) {
			IsAlternativeTether = false;
			SendCommand(RadioCommand::RequestAlternativeUntether, from);
			return RadioCommand::AnswerPositive;
		}
		break;

	case static_cast<int>(RadioCommand::RequestRepair): {
		// The health fraction (0x5F5C60) against the rules' double at
		// +0x16F8: at or above it (an unordered compare is below), there
		// is nothing to repair.
		RulesClass const * const rules = RulesClass::Instance;
		if (GetHealthPercentage() >= rules->unknown_double_16F8) {
			return RadioCommand::AnswerNegative;
		}
		// LIBRARY Delta4 Units.RepairStep=, .RepairPercent=,
		// .UseRepairCost= (Phobos 0.4): the repairing building's.
		int const cost = Library::Points ? Library::Delta4::Repair_Cost(this, from, GetTechnoType()->GetRepairStepCost())
										 : GetTechnoType()->GetRepairStepCost(); // slot 33; slot 44
		int step = Library::Points ? Library::Delta4::Repair_Step(from, GetTechnoType()->GetRepairStep())
								   : GetTechnoType()->GetRepairStep(); // slot 45
		if (step <= 1) {
			step = 1;
		}
		if (static_cast<int>(Owner->Available_Money()) < cost) { // +0x21C; IHouse slot 6
			return RadioCommand::AnswerBlocked;
		}
		if (cost != 0) {
			Owner->TakeMoney(cost); // 0x4F9790
		}
		Health += step; // +0x6C
		EstimatedHealth += step; // +0x70
		if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
			FootClass * const eater = static_cast<FootClass *>(this)->ParasiteEatingMe; // +0x694
			if (eater != nullptr) {
				// The parasite is shaken out: 50 frames of suppression.
				ParasiteClass * const parasite = eater->ParasiteImUsing; // +0x69C
				parasite->SuppressionTimer.StartTime = Unsorted::CurrentFrame; // +0x2C
				parasite->SuppressionTimer.TimeLeft = 50;
				static_cast<FootClass *>(this)->ParasiteEatingMe->ParasiteImUsing->ExitUnit(); // 0x62A4A0
			}
		}
		// Above ConditionYellow (strictly; an unordered compare is not),
		// or more than 10 leptons under the ground (slot 114), the damage
		// smoke goes (slot 62).
		if (GetHealthPercentage() > rules->ConditionYellow || GetHeight() < -10) { // +0x1700
			if (DamageParticleSystem != nullptr) { // +0x310
				DamageParticleSystem->UnInit();
			}
		}
		if (GetHealthPercentage() >= rules->unknown_double_16F8) {
			// Done: the type's Strength (+0xA0) in both.
			int const strength = GetTechnoType()->Strength;
			Health = strength;
			EstimatedHealth = strength;
			return RadioCommand::AnswerDone;
		}
		return RadioCommand::AnswerPositive;
	}

	case static_cast<int>(RadioCommand::RequestAttack): {
		// With a turret weapon (slot 253) of a type: the target is `data`
		// (slot 242) and Attack (1) is queued (slot 122) without starting.
		WeaponStruct const * const weapon = GetTurretWeapon();
		if (weapon != nullptr && weapon->WeaponType != nullptr) {
			SetTarget(data);
			QueueMission(Mission::Attack, false);
			return RadioCommand::AnswerPositive;
		}
		break;
	}

	case static_cast<int>(RadioCommand::RequestReload): {
		// One more round (+0x2FC) up to the type's Ammo (+0x684), which
		// answers negative.
		int const ammo = Ammo;
		if (ammo == GetTechnoType()->Ammo) {
			return RadioCommand::AnswerNegative;
		}
		Ammo = ammo + 1;
		return RadioCommand::AnswerPositive;
	}

	default:
		break;
	}
	return RadioClass::ReceiveCommand(from, command, data); // 0x65A820
}

#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"

// gamemd 0x70ADC0 TechnoClass::See(unsigned, unsigned)
void TechnoClass::See(unsigned unknown1, unsigned unknown2)
{
	if (!IsInPlayfield) { // +0x3D5
		return;
	}
	if (Owner->Type->MultiplayPassive && SessionClass::Instance.GameMode != 0) { // +0x21C; +0x34; +0x1A6; 0xA8B238
		return;
	}
	CoordStruct const coords = Location; // +0x9C
	int const steps = RulesClass::Instance->LeptonsPerSightIncrease; // +0x16BC
	int increase = 0;
	if constexpr (Fixes::Enabled) {
		// FIX SeeZeroSightStep: the executable divides by a
		// LeptonsPerSightIncrease of 0 (an integer divide fault); this
		// counts it as no height step.
		increase = steps != 0 ? Location.Z / steps * 10 : 0;
	} else {
		increase = Location.Z / steps * 10; // idiv
	}
	if (increase > SightIncrease) { // +0x420, sign-extended
		unknown1 &= ~0xFFu; // only the low byte is cleared
	}
	SightIncrease = static_cast<signed char>(increase);
	// Sight * (SightIncrease * 0.01 + 1.0) (0x7E3808, 0x7E1718), then
	// _ftol (0x7C5F00).
	int range = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetTechnoType()->Sight), // slot 33; +0x5E8
		FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(SightIncrease), 0.01), 1.0)));
	if (Veterancy.IsVeteran() || Veterancy.IsElite()) { // +0x150; 0x74FF90; 0x750010
		TechnoTypeClass const * const type = GetTechnoType();
		bool const veteranSight = type->VeteranAbilities.Flags[5]; // SIGHT, +0x2A1
		bool const eliteSight = type->EliteAbilities.Flags[5];     // +0x2B3
		if ((Veterancy.IsVeteran() && veteranSight) || (Veterancy.IsElite() && (veteranSight || eliteSight))) {
			double const factor = RulesClass::Instance->VeteranSight; // +0x680
			// fcomp against 0.0 (0x7E2800): skipped when equal (or NaN).
			if (factor < 0.0 || factor > 0.0) {
				range = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(range), factor));
			}
		}
	}
	if (range != 0) {
		MapClass::Instance.RevealArea1(&coords, range, Owner, (unknown1 & 0xFFu) != 0, (unknown2 & 0xFFu) != 0,
			false, true, true); // 0x87F7E8; 0x5673A0
	}
}
