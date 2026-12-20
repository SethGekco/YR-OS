#include "techno/technoclass.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "anim/animclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x70FC90 TechnoClass::Deactivate()
void TechnoClass::Deactivate()
{
	if (IsTether && GetNthLink(0) != nullptr) { // +0x418; 0x65AD30
		// A unit docked on the building under it stays as it is.
		ObjectClass const * const building = GetCell()->GetBuilding(); // slot 111; 0x47C520
		if (building == GetNthLink(0)) {
			return;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): a link to a building (a dock
		// it was heading for) is broken; gamemd keeps it, and the building
		// waits on it.
		TechnoClass const * const link = static_cast<RadioClass const *>(this)->GetNthLink(0);
		if (Library::Delta6::In_Series() && link != nullptr && link->WhatAmI() == AbstractType::Building) {
			SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		}
	}
	Guard();    // slot 244
	Deselect(); // slot 84
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		// The original raises E_POINTER (a COM error) for a foot without
		// a locomotor; skipped here.
		FootClass * const foot = static_cast<FootClass *>(this);
		if (foot->Locomotor != nullptr) { // +0x674
			foot->Locomotor->Power_Off(); // ILocomotion slot 23
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 robot tank sounds on the loading screen (Ares
		// 0.4): no sound while a scenario is cleared or read.
		if (Library::Gamma4::Deactivate_Quiet()) {
			Deactivated = true;
			return;
		}
	}
	if (!Deactivated && GetTechnoType()->DeactivateSound != -1) { // +0x1C8; slot 33; type +0x5AC
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAt(GetTechnoType()->DeactivateSound, where, nullptr);
	}
	Deactivated = true;
}

// gamemd 0x70FBE0 TechnoClass::Reactivate()
void TechnoClass::Reactivate()
{
	Guard(); // slot 244
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		// E_POINTER in the original for a missing locomotor, as above.
		FootClass * const foot = static_cast<FootClass *>(this);
		if (foot->Locomotor != nullptr) { // +0x674
			foot->Locomotor->Power_On(); // ILocomotion slot 22
		}
	}
	if (Deactivated && GetTechnoType()->ActivateSound != -1) { // +0x1C8; type +0x5A8
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAt(GetTechnoType()->ActivateSound, where, nullptr);
	}
	Deactivated = false;
}

// gamemd 0x70C620 TechnoClass::vt_entry_2B0() const
bool TechnoClass::vt_entry_2B0() const
{
	// See the header for the missing view.
	if (TacticalClass::Instance == nullptr) { // 0x887324
		return false;
	}
	CoordStruct const where = Location; // +0x9C
	CellStruct covering;
	TacticalClass::Instance->GetCoveringCell(&covering, &where); // 0x6D6410
	CellStruct own;
	GetMapCoords(&own); // slot 110
	return !(covering.X == own.X && covering.Y == own.Y);
}

// gamemd 0x6F78D0 TechnoClass::IsCloseEnoughAuto(AbstractClass *) const (?)
bool TechnoClass::IsCloseEnoughAuto(AbstractClass * target) const
{
	int const index = GetSecondaryWeaponIndex(); // slot 250
	WeaponStruct const * const weapon = const_cast<TechnoClass *>(this)->GetWeapon(index); // slot 254
	if (weapon != nullptr && weapon->WeaponType != nullptr && weapon->WeaponType->NeverUse) { // weapon +0x136
		return IsCloseEnough(target, index); // slot 234
	}
	return IsCloseEnoughToAttack(target); // slot 235
}

// gamemd 0x6F7930 TechnoClass::IsCloseEnoughToAttackCoords(CoordStruct const *) const (?)
bool TechnoClass::IsCloseEnoughToAttackCoords(CoordStruct const * coords) const
{
	// The coordinates are read as a Point2D (X and Y).
	Point2D const leptons{coords->X, coords->Y};
	AbstractClass * const cell = MapClass::Instance.GetTargetCell(leptons); // 0x565730
	int const weapon = SelectWeapon(cell);  // slot 185
	return IsCloseEnough(cell, weapon);     // slot 234
}

// gamemd 0x70E1E0 TechnoClass::IsValidWeaponIndex(int) const (?)
bool TechnoClass::IsValidWeaponIndex(int index) const
{
	bool extra = false;
	if (GetTechnoType()->HasMultipleTurrets() && index < GetTechnoType()->WeaponCount) { // 0x717880; type +0x80C
		extra = true;
	}
	return index > -2 && (index < 2 || extra);
}

// gamemd 0x70F770 TechnoClass::HurryTargetingTimer() (?)
void TechnoClass::HurryTargetingTimer()
{
	int left = TargetingTimer.TimeLeft; // +0x188
	if (TargetingTimer.StartTime != -1) { // +0x180
		int const elapsed = Unsorted::CurrentFrame - TargetingTimer.StartTime;
		if (left <= elapsed) {
			return;
		}
		left -= elapsed;
	}
	if (left > 10 && Unsorted::ScenarioInit == 0) {
		int const frames = ScenarioClass::Instance->Random.RandomRanged(4, 8); // 0x65C7E0
		TargetingTimer.StartTime = Unsorted::CurrentFrame;
		// (+0x184, the timer's clock word, takes an uninitialized stack
		// word in the original; left alone here.)
		TargetingTimer.TimeLeft = frames;
	}
}

// gamemd 0x70FB50 TechnoClass::CanEnterBunker() const (?)
bool TechnoClass::CanEnterBunker() const
{
	if (!GetTechnoType()->Bunkerable) { // type +0xD2E
		return false;
	}
	// LIBRARY Delta6 BunkerableAnyway= (Phobos 0.5): the next three skipped.
	if (!(Library::Points && Library::Delta6::Bunkerable_Anyway(this))) {
		if (!GetTechnoType()->Turret) { // type +0xCA1
			return false;
		}
		WeaponStruct const * const weapon = const_cast<TechnoClass *>(this)->GetTurretWeapon(); // slot 253
		if (weapon == nullptr || weapon->WeaponType == nullptr) {
			return false;
		}
		if (GetTechnoType()->SpeedType == 3) { // type +0x67C
			return false;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 (1.05): a PoweredUnit stays out (1.06 let it in
		// again).
		if (Library::Alpha_Series() == 2 && GetTechnoType()->PoweredUnit) { // type +0x410
			return false;
		}
	}
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<FootClass const *>(this)->ParasiteEatingMe != nullptr) { // +0x694
		return false;
	}
	return true;
}

// gamemd 0x70FE50 TechnoClass::StopDraining() (?)
void TechnoClass::StopDraining()
{
	if (DrainAnim != nullptr) { // +0x1D4
		DrainAnim->UnInit(); // slot 62
		DrainAnim = nullptr;
	}
	if (DrainTarget != nullptr) { // +0x1CC
		DrainTarget->DrainingMe = nullptr; // +0x1D0
		HouseClass * const owner = DrainTarget->Owner; // +0x21C
		if (owner != nullptr) {
			owner->RecheckPower = true; // +0x5778
		}
		DrainTarget = nullptr;
	}
}

// gamemd 0x710670 TechnoClass::AddPassenger(FootClass *) (?)
void TechnoClass::AddPassenger(FootClass * passenger)
{
	Passengers.AddPassenger(passenger); // +0x114; 0x4733A0
	if (passenger != nullptr && GetTechnoType()->EnterTransportSound != -1) { // type +0x564
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAtPos(GetTechnoType()->EnterTransportSound, where, 0); // 0x750E20
	}
}

// gamemd 0x70BE50 TechnoClass::GetWarpPhase() const (?)
int TechnoClass::GetWarpPhase() const
{
	int const id = Fetch_ID(); // the interface at +0x04, slot 4
	return (FPU::Ftol(static_cast<double>(WarpFactor)) + id) % 400; // +0x24C
}

// gamemd 0x6F2AB0 TechnoClass::Timer_B0EA80 initializer (?)
// gamemd 0x6F2AD0 TechnoClass::Timer_B0EA80 exit routine (?)
// The timer started on the frame clock (Unsorted::CurrentFrame, 0 then)
// with no time left; the clock word is not written. Its exit routine
// (0x6F2AD0) only sets a guard bit.
CDTimerClass TechnoClass::Timer_B0EA80{Unsorted::CurrentFrame, 0, 0}; // 0xB0EA80
bool TechnoClass::Flag_843108 = true;   // 0x843108

// gamemd 0x70D150 TechnoClass::StartTimer_B0EA80() (?)
void TechnoClass::StartTimer_B0EA80()
{
	Timer_B0EA80.StartTime = Unsorted::CurrentFrame;
	// (0xB0EA84, the timer's clock word, takes an uninitialized stack
	// word in the original; left alone here.)
	Timer_B0EA80.TimeLeft = 0x19;
}

// gamemd 0x70D180 TechnoClass::Set_843108(bool) (?)
void TechnoClass::Set_843108(bool value)
{
	Flag_843108 = value;
}

#include "radar/radarclass.h"

// gamemd 0x70CC90 TechnoClass::RadarTrackingStart()
void TechnoClass::RadarTrackingStart()
{
	RadarClass::Instance.TrackObject(this, RadarPosition.X, RadarPosition.Y); // 0x655560; +0x208, +0x20C
	IsRadarTracked = true; // +0x423
}

// gamemd 0x70CCC0 TechnoClass::RadarTrackingStop()
void TechnoClass::RadarTrackingStop()
{
	RadarClass::Instance.UntrackObject(this, RadarPosition.X, RadarPosition.Y); // 0x655740
	IsRadarTracked = false; // +0x423
}

// gamemd 0x703590 TechnoClass::NearbyLocation(CellStruct*, AbstractClass*)
CellStruct * TechnoClass::NearbyLocation(CellStruct * result, AbstractClass * near) const
{
	int speedType = GetTechnoType()->SpeedType; // slot 33; +0x67C
	if (speedType == 4) {
		speedType = 1;
	}
	CoordStruct coords;
	CoordStruct const * const at = near != nullptr ? near->GetCoords(&coords) : GetCoords(&coords); // slot 18
	CellStruct const cell{static_cast<short>(at->X / 256), static_cast<short>(at->Y / 256)}; // cdq / and 0xFF / sar 8
	int const movementZone = GetTechnoType()->MovementZone; // slot 33 again; +0x5B4
	int const zone = movementZone == -1 ? -1
		: MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(movementZone), OnBridge); // 0x56D230 on 0x87F7E8; +0x8C
	CellStruct const noCell{0, 0};
	CellStruct found;
	MapClass::Instance.NearByLocation(found, cell, speedType, zone, static_cast<MovementZone>(movementZone), OnBridge, 1, 1,
		false, false, false, true, noCell, false, false); // 0x56DC20
	*result = found;
	return result;
}

// gamemd 0x6FBC90 TechnoClass::ShouldNotBeCloaked() const
bool TechnoClass::ShouldNotBeCloaked() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 cloak (Ares 0.5): as Ready_Verdict, and above
		// CloakHeight a generator's cloak ends.
		int const verdict = Library::Gamma5::Uncloak_Verdict(this);
		if (verdict != -1) {
			return verdict == 1;
		}
	}
	// LIBRARY Beta6 CloakStop= (NPSE 2.0): the flag too only standing still.
	if ((IsCloakable() || (Cloakable && !(Library::Points && Library::Beta4::Cloak_Stopped(this)))) // slot 162; +0x3D2
		&& !IsUnderEMP() && !IsParalyzed() && !IsBeingWarpedOut() && !IsWarpingIn()) { // slots 223, 224, 117, 118
		return false;
	}
	int const cloak = 6; // the CLOAK ability
	if (Veterancy.IsVeteran() || Veterancy.IsElite()) { // +0x150; 0x74FF90, 0x750010
		TechnoTypeClass const * const type = GetTechnoType(); // slot 33
		if (Veterancy.IsVeteran() && type->VeteranAbilities.Flags[cloak]) { // +0x2A2
			return false;
		}
		if (Veterancy.IsElite() && (type->VeteranAbilities.Flags[cloak] || type->EliteAbilities.Flags[cloak])) { // +0x2B4
			return false;
		}
	}
	CoordStruct coords;
	GetCoords(&coords); // slot 18
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	// The owner is read unchecked.
	return !MapClass::Instance.GetCellAt(cell)->CloakGen_InclHouse(static_cast<unsigned>(Owner->ArrayIndex)); // 0x5657A0; +0x21C, +0x30; 0x4870B0
}

// gamemd 0x53C450 TechnoClass::CanBePermaMindControlled() const
bool TechnoClass::CanBePermaMindControlled() const
{
	if (WhatAmI() == AbstractType::Building) { // slot 11
		return false;
	}
	// LIBRARY Gamma10 PSIONICSIMMUNE (Ares 0.E).
	if (Library::Points ? Library::Gamma10::Immune(this, Library::Gamma10::PsionicsImmune, GetTechnoType()->ImmuneToPsionics)
						: GetTechnoType()->ImmuneToPsionics) { // slot 33; +0xD35
		return false;
	}
	if (IsIronCurtained()) { // slot 88
		return false;
	}
	if (GetTechnoType()->BalloonHover) { // +0xD6A
		return false;
	}
	return !IsInAir(); // slot 21
}
