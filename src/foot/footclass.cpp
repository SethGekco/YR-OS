#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "locomotion/locomotionclass.h"

CellStruct Jumpjet_NoCell = {0, 0};

// gamemd 0x4DF0D0 FootClass::AbortMotion()
void FootClass::AbortMotion()
{
	unknown_5A0 = nullptr;
	Destination = nullptr;
}

// gamemd 0x4DA1C0 FootClass::ClearNavigationList()
void FootClass::ClearNavigationList()
{
	NavQueue.Clear(); // through the vector's vtable (slot 3)
}

// gamemd 0x4D3710 FootClass::SetSpeedPercentage(double)
// From the disassembly (the pseudocode drops the x87 compares): two
// compares, against 1.0 (0x7E1718) and 0.0 (0x7E2800).
void FootClass::SetSpeedPercentage(double percentage)
{
	// Not below 1.0 (an ordered compare): the full speed.
	if (percentage >= 1.0) {
		SpeedPercentage = 1.0;
		return;
	}
	// Neither below nor equal to zero, and not a NaN: the value itself.
	if (percentage > 0.0) {
		SpeedPercentage = percentage;
		return;
	}
	// Zero, negative or a NaN (the first compare is unordered for a NaN and
	// falls through to here).
	SpeedPercentage = 0.0;
}

// gamemd 0x4135A0 FootClass::Jumpjet_LocationClear()
bool FootClass::Jumpjet_LocationClear() const
{
	FootClass const * const occupant = GetCell()->Jumpjet; // slot 111
	return occupant != nullptr && occupant != this;
}

// gamemd 0x4E00B0 FootClass::Jumpjet_OccupyCell(CellStruct)
void FootClass::Jumpjet_OccupyCell(CellStruct cell)
{
	CellStruct const none = Jumpjet_NoCell;
	if (CurrentJumpjetMapCoords.X == none.X && CurrentJumpjetMapCoords.Y == none.Y) {
		CurrentJumpjetMapCoords = cell;
		return;
	}
	if (cell.X != none.X || cell.Y != none.Y) {
		// The old cell forgets this jumpjet (the cell is looked up twice in
		// the original, once per access).
		if (MapClass::Instance.GetCellAt(CurrentJumpjetMapCoords)->Jumpjet == this) {
			MapClass::Instance.GetCellAt(CurrentJumpjetMapCoords)->Jumpjet = nullptr;
		}
	}
	CurrentJumpjetMapCoords = cell;
}

// gamemd 0x4DE710 FootClass::RemoveFirstPassenger()
FootClass * FootClass::RemoveFirstPassenger()
{
	FootClass * const passenger = Passengers.RemoveFirstPassenger();
	if (GetTechnoType()->Gunner && Passengers.NumPassengers == 0) {
		RemoveGunner(passenger); // through the vtable (slot 310)
	}
	return passenger;
}

// gamemd 0x4DA0E0 FootClass::QueueNavigationList(AbstractClass*)
void FootClass::QueueNavigationList(AbstractClass * target)
{
	if (target == nullptr) {
		return;
	}
	if (target == this && NavQueue.Count > 0) {
		NavQueueLoops = true;
	} else {
		if (NavQueue.Count == 0) {
			NavQueueLoops = false;
		}
		NavQueue.AddItem(target); // inlined in the original
	}
	// An idle guard enters idle mode, unless it is inside a weapons factory
	// (its first radio link is one).
	if (Destination == nullptr && GetCurrentMission() == Mission::Guard) { // slot 97
		TechnoClass const * const link = GetNthLink(0);
		if (link == nullptr || link->WhatAmI() != AbstractType::Building
			|| !static_cast<BuildingClass const *>(link)->Type->WeaponsFactory) {
			EnterIdleMode(false, true); // slot 289
		}
	}
}

// gamemd 0x4DCFE0 FootClass::MoveToTiberium(int, bool)
bool FootClass::MoveToTiberium(int range, bool unknown)
{
	// From the disassembly for the answer: the pseudocode shows the result
	// register masked. A foot with a destination answers false.
	if (Destination != nullptr) {
		return false;
	}
	CellStruct cell;
	ScanForTiberium(&cell, range, unknown); // slot 206
	if (cell.X == Jumpjet_NoCell.X && cell.Y == Jumpjet_NoCell.Y) {
		return false;
	}
	// Already on that cell (the position divided by 256 toward zero).
	CoordStruct coords;
	GetCoords(&coords); // slot 18
	if (cell.X == static_cast<short>(coords.X / 256) && cell.Y == static_cast<short>(coords.Y / 256)) {
		return true;
	}
	SetDestination(MapClass::Instance.GetCellAt(cell), true); // slot 288
	return false;
}

// gamemd 0x4DC030 FootClass::vt_entry_4F4()
void FootClass::vt_entry_4F4()
{
	if (GetCurrentMission() == Mission::Hunt) { // slot 97
		SetTarget(nullptr);              // slot 242
		SetDestination(nullptr, true);   // slot 288
	}
}

// gamemd 0x4D55F0 FootClass::MoveTo(CoordStruct *)
bool FootClass::MoveTo(CoordStruct const * coords)
{
	CoordStruct const to = *coords;
	// Deliberate change: the original raises a COM error (E_POINTER) for a
	// foot without a locomotor; here such a foot is not moving.
	if (Locomotor == nullptr) {
		return false;
	}
	Locomotor->Move_To(to);          // ILocomotion slot 17
	return Locomotor->Is_Moving();   // ILocomotion slot 4
}

// gamemd 0x4D55C0 FootClass::StopMoving()
void FootClass::StopMoving()
{
	// The same deliberate change for a missing locomotor.
	if (Locomotor != nullptr) {
		Locomotor->Stop_Moving(); // ILocomotion slot 18
	}
}

// gamemd 0x4DEE50 FootClass::FindNearestDockBuilding(BuildingTypeClass *, int, int) const
BuildingClass * FootClass::FindNearestDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3) const
{
	int distance = -1;
	return FindCloserDockBuilding(type, unknown2, unknown3, &distance); // slot 331
}

// gamemd 0x4D9C10 FootClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int FootClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
{
	(void)facing;
	(void)level;
	(void)source;
	if (Locomotor != nullptr && alt) {
		return Locomotor->Can_Enter_Cell(destination->MapCoords); // ILocomotion slot 7
	}
	return 0;
}

// gamemd 0x4DB0A0 FootClass::GetZGradient() const
int FootClass::GetZGradient() const
{
	if (Locomotor != nullptr) {
		return Locomotor->Z_Gradient(); // ILocomotion slot 15
	}
	return 2; // YRpp ZGradient::Ground
}

// gamemd 0x4DB7E0 FootClass::InWhichLayer() const
Layer FootClass::InWhichLayer() const
{
	// Deliberate change: the original raises a COM error (E_POINTER) for a
	// missing locomotor; here the object is in the ground layer.
	if (Locomotor == nullptr) {
		return Layer::Ground;
	}
	return Locomotor->In_Which_Layer(); // ILocomotion slot 29
}

// gamemd 0x4DE770 FootClass::IsParalyzed() const
bool FootClass::IsParalyzed() const
{
	// CDTimerClass::GetTimeLeft inlined: the frames left, none once the
	// started timer has run its course.
	int left = ParalysisTimer.TimeLeft;
	if (ParalysisTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - ParalysisTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	return left != 0;
}

// gamemd 0x4DF1A0 FootClass::ClearMegaMissionData()
void FootClass::ClearMegaMissionData()
{
	MegaMission = Mission::None;
	MegaDestination = nullptr;
	MegaTarget = nullptr;
	AttackMoveTargetHeld = false;
}

// gamemd 0x4DF1C0 FootClass::HaveMegaMission() const
bool FootClass::HaveMegaMission() const
{
	return MegaMission != Mission::None;
}

// gamemd 0x4DF1D0 FootClass::HaveAttackMoveTarget() const
bool FootClass::HaveAttackMoveTarget() const
{
	return AttackMoveTargetHeld;
}

// gamemd 0x4DF1E0 FootClass::GetMegaMission() const
Mission FootClass::GetMegaMission() const
{
	return MegaMission;
}

// gamemd 0x4DF1F0 FootClass::GetAttackMoveCoords(CoordStruct *)
CoordStruct * FootClass::GetAttackMoveCoords(CoordStruct * result) const
{
	if (MegaDestination != nullptr) {
		CoordStruct coords;
		MegaDestination->GetCoords(&coords); // slot 18
		*result = coords;
		return result;
	}
	if (MegaTarget != nullptr) {
		CoordStruct coords;
		MegaTarget->GetCoords(&coords);
		*result = coords;
		return result;
	}
	*result = CoordStruct{-1, -1, -1};
	return result;
}

// gamemd 0x4DF310 FootClass::MegaMissionIsAttackMove() const
bool FootClass::MegaMissionIsAttackMove() const
{
	return MegaMission == Mission::AttackMove;
}

// gamemd 0x4DF320 FootClass::ContinueMegaMission()
bool FootClass::ContinueMegaMission()
{
	AttackMoveTargetHeld = false;
	if (MegaDestination != nullptr) {
		QueueMission(Mission::Move, true);     // slot 122
		SetDestination(MegaDestination, true); // slot 288
		return true;
	}
	if (MegaTarget != nullptr) {
		QueueMission(Mission::Attack, true);
		SetTarget(MegaTarget);                 // slot 242
		return true;
	}
	ClearMegaMissionData(); // slot 298
	return false;
}

// gamemd 0x4DF4B0 FootClass::RefreshMegaMission()
bool FootClass::RefreshMegaMission()
{
	// From the pseudocode: the answer for a foot without an attack-move
	// is the caller's register with its low byte cleared, so false.
	if (MegaMission != Mission::AttackMove) {
		return false;
	}
	if (AttackMoveTargetHeld) {
		AttackMoveTargetHeld = false;
	} else if (GetCurrentMission() != Mission::Guard && GetCurrentMission() != Mission::Guard) { // slot 97, asked twice
		ClearMegaMissionData(); // slot 298
		return false;
	}
	return ContinueMegaMission(); // slot 306
}

#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "unit/unitclass.h"

// gamemd 0x4DB1A0 FootClass::GetCurrentSpeed() const
// (from the disassembly; the pseudocode drops the x87 arithmetic)
int FootClass::GetCurrentSpeed() const
{
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	// The country multiplier (0x50C050) is kept as a double. The original
	// reads a null owner's country (a fault); no owner multiplies by 1 here.
	double const country = Owner != nullptr ? Owner->GetCountrySpeedMultiplier(type) : 1.0;
	int speed = FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Multiply(static_cast<double>(GetDefaultSpeed()), country), SpeedMultiplier)); // slot 227
	if (HasAbility(0)) { // FASTER
		speed = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(speed), RulesClass::Instance->VeteranSpeed));
	}
	speed = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(speed), SpeedPercentage));
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->FlagHouseIndex != -1) {
		speed /= 2; // cdq / sub / sar: toward zero
	}
	return speed;
}

// gamemd 0x4D3780 FootClass::Mark(MarkType)
bool FootClass::Mark(MarkType mark)
{
	if (mark == MarkType::Change) {
		return true;
	}
	if (!TechnoClass::Mark(mark)) {
		return false;
	}
	if (InWhichLayer() == Layer::Ground) { // slot 30
		CellStruct cell;
		GetMapCoords(&cell); // slot 110
		if (mark == MarkType::Up) {
			MapClass::Instance.RemoveContentAt(&cell, this);
		} else if (mark == MarkType::Down || mark == MarkType::ChangeRedraw) {
			MapClass::Instance.AddContentAt(&cell, this);
		}
	}
	return true;
}

// gamemd 0x4DFA50 FootClass::CanBeSelected() const
bool FootClass::CanBeSelected() const
{
	if (IsAttackedByLocomotor) {
		return false;
	}
	return ObjectClass::CanBeSelected();
}

// gamemd 0x4D9FF0 FootClass::vt_entry_4F0(CoordStruct *) (?)
CoordStruct * FootClass::vt_entry_4F0(CoordStruct * result)
{
	CoordStruct coords;
	*result = *GetTargetCoords(&coords); // slot 41
	return result;
}

// gamemd 0x4DA230 FootClass::CanBeRecruited(HouseClass*)
bool FootClass::CanBeRecruited(HouseClass const * house) const
{
	if (house == nullptr || house != Owner) {
		return false;
	}
	if (InLimbo || Team != nullptr) {
		return false;
	}
	if (!MissionClass::IsRecruitableMission(GetCurrentMission())) { // slot 97
		return false;
	}
	return RecruitableA;
}

// gamemd 0x4DDC40 FootClass::IsOnBridge(TechnoClass *) const
bool FootClass::IsOnBridge(TechnoClass * docker) const
{
	// A signed test of the byte: any tunnel index from 0 up.
	if (TubeIndex >= 0) {
		return false;
	}
	return ObjectClass::IsOnBridge(docker);
}

// gamemd 0x4D8F80 FootClass::Mission_Revert()
bool FootClass::Mission_Revert()
{
	if (TechnoClass::Mission_Revert()) {
		SetDestination(LastDestination, true);  // slot 288
		return true;
	}
	return false;
}
