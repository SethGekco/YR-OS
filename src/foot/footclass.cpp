#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "object/pointerexpirednotification.h"

CellStruct Jumpjet_NoCell = {0, 0};

DynamicVectorClass<FootClass *> FootClass::Array;
DynamicVectorClass<AbstractClass *> & FootClass::NotifyInvalidTeam = PointerExpiredNotification::NotifyInvalidTeam.Array; // 0xB0F5D8

// gamemd 0x4D31E0 FootClass::FootClass(HouseClass*)
FootClass::FootClass(HouseClass * owner)
	: TechnoClass(owner)
{
	// The field stores in the order of the original. The words at +0x52C,
	// +0x574 and +0x5D0 and all of PathDirections but its first entry are
	// not written (they keep what the allocation held; zero here).
	int const frame = Unsorted::CurrentFrame;
	PlanningPathIdx = -1;
	WaypointNearbyAccessibleCellDelta = CellStruct{0, 0};
	WaypointCell = CellStruct{0, 0};
	ThreatAvoidanceCoefficient = 0.0; // +0x530 and +0x534, two zero words
	WalkedFramesSoFar = 0;
	IsMoveSoundPlaying = false;
	MoveSoundDelay = 0;
	CurrentMapCoords = CellStruct{0, 0};
	LastMapCoords = CellStruct{0, 0};
	LastFlightMapCoords = CellStruct{0, 0};
	CurrentJumpjetMapCoords = CellStruct{0, 0};
	CurrentTunnelCoords = CoordStruct{0, 0, 0};
	SpeedPercentage = 0.0;
	SpeedMultiplier = 1.0;
	// The two vectors are built in place: VectorClass<AbstractClass *>'s
	// constructor (0x4E0E80) with no capacity, then DynamicVectorClass's
	// vtable (0x7E91EC), no count and a growth step of 10. The member
	// constructors have done that here.
	unknown_5A0 = nullptr;
	Destination = nullptr;
	LastDestination = nullptr;
	MegaMission = Mission::None;
	MegaDestination = nullptr;
	MegaTarget = nullptr;
	AttackMoveTargetHeld = false;
	Team = nullptr;
	NextTeamMember = nullptr;
	unknown_5DC = 0;
	PathDelayTimer.StartTime = frame;
	PathDelayTimer.TimeLeft = 0;
	PathWaitTimes = 10;
	unknown_timer_650.StartTime = frame;
	unknown_timer_650.TimeLeft = 0;
	SightTimer.TimeLeft = 0;
	SightTimer.StartTime = frame;
	BlockagePathTimer.StartTime = frame;
	BlockagePathTimer.TimeLeft = 0;
	Locomotor = nullptr;
	// Copied from the CoordStruct at 0x8B3DA8, which its initializer
	// (0x4D3100) zeroes and nothing converted writes.
	unknown_point3d_678 = CoordStruct{InitialValues::g_8b3da8, InitialValues::g_8b3dac, InitialValues::g_8b3db0};
	TubeIndex = -1;
	TubeFaceIndex = 0;
	WaypointIndex = 0;
	ShouldScatterInNextIdle = false;
	IsScanLimited = false;
	IsInitiated = false;
	ShouldScanForTarget = false;
	unknown_bool_68B = false;
	IsDeploying = false;
	IsFiring = false;
	unknown_bool_68E = false;
	ShouldEnterAbsorber = false;
	ShouldEnterOccupiable = false;
	ShouldGarrisonStructure = false;
	ParasiteEatingMe = nullptr;
	LastBeParasitedStartFrame = 0;
	ParasiteImUsing = nullptr;
	ParalysisTimer.StartTime = frame;
	ParalysisTimer.TimeLeft = 0;
	unknown_bool_6AC = false;
	IsAttackedByLocomotor = false;
	IsLetGoByLocomotor = false;
	unknown_bool_6AF = false;
	unknown_bool_6B0 = false;
	NavQueueLoops = false;
	unknown_bool_6B2 = false;
	unknown_bool_6B3 = false;
	unknown_bool_6B4 = false;
	IsCrushingSomething = false;
	FrozenStill = true;
	IsWaitingBlockagePath = false;
	unknown_bool_6B8 = false;
	// After the vtables are stored: no path direction yet, and the move
	// sound's handle is constructed (AudioController's constructor,
	// 0x405BE0; the member constructor has run here).
	PathDirections[0] = -1;
	// DynamicVectorClass::AddItem, inlined twice in the original; a vector
	// that cannot grow drops the object without a word.
	Array.AddItem(this);
	AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot);
	// The list at 0xB0F5D8.
	NotifyInvalidTeam.AddItem(this);
}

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

// gamemd 0x4D5660 FootClass::Stun()
void FootClass::Stun()
{
	SetDestination(nullptr, true); // slot 288
	PathDirections[0] = -1;
	StopMoving();                  // slot 320
	TechnoClass::Stun();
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

// gamemd 0x4DAFC0 FootClass::GetZAdjustment() const
int FootClass::GetZAdjustment() const
{
	int locomotor = 0;
	if (Locomotor != nullptr) {
		locomotor = Locomotor->Z_Adjust(); // ILocomotion slot 14
	}
	// The type is asked anew (slot 33) for each value.
	int const column = GetTechnoType()->ZFudgeColumn * CountBridgeTilesBehind();
	int const tunnel = GetTechnoType()->ZFudgeTunnel * (IsAtTunnelMouth() ? 1 : 0);
	int const cliff = GetTechnoType()->ZFudgeCliff * GetCliffBehind();
	// The bridge value starts as 0, so the largest is never negative.
	int const bridge = IsAtBridgeHead() ? GetTechnoType()->ZFudgeBridge : 0;
	int fudge = column;
	if (fudge <= tunnel) {
		fudge = tunnel;
	}
	if (fudge <= cliff) {
		fudge = cliff;
	}
	if (fudge <= bridge) {
		fudge = bridge;
	}
	return TechnoClass::GetZAdjustment() + fudge + locomotor;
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

// gamemd 0x4DC810 FootClass::AssignPlanningPath(int, signed char)
void FootClass::AssignPlanningPath(int pathIndex, signed char waypointIndex)
{
	if (pathIndex == -1) {
		PlanningPathIdx = -1;
		WaypointIndex = 0;
		WaypointCell = CellStruct{0, 0};
	} else {
		PlanningPathIdx = pathIndex;
		WaypointIndex = waypointIndex;
		// The path is read from the player's house without a check of the
		// index or of the path, and the waypoint without a check of what
		// GetWaypoint answered: a path or waypoint that does not exist is
		// read through a null pointer in the original. Here it gives the
		// cell (0, 0).
		WaypointPathClass const * path = nullptr;
		if (HouseClass::CurrentPlayer != nullptr && pathIndex >= 0 && pathIndex < 12) {
			path = HouseClass::CurrentPlayer->PlanningPaths[pathIndex];
		}
		WaypointClass const * const waypoint = path != nullptr ? path->GetWaypoint(waypointIndex) : nullptr;
		if (waypoint != nullptr) {
			// Leptons to cells, rounding toward zero (the cdq / and 0xFF /
			// add / sar 8 sequence).
			WaypointCell.X = static_cast<short>(waypoint->X / 256);
			WaypointCell.Y = static_cast<short>(waypoint->Y / 256);
		} else {
			WaypointCell = CellStruct{0, 0};
		}
	}
	WaypointNearbyAccessibleCellDelta = CellStruct{0, 0};
}

// gamemd 0x4DBDA0 FootClass::IsCloakable() const
bool FootClass::IsCloakable() const
{
	if (!TechnoClass::IsCloakable()) {
		return false;
	}
	if (GetTechnoType()->CloakStop) {
		// The original raises a COM error (0x7DC720 with E_POINTER) for a
		// foot without a locomotor; here such a foot is not moving.
		if (Locomotor != nullptr && Locomotor->Is_Moving_Now()) {
			return false;
		}
	}
	return true;
}

// gamemd 0x4DBA50 FootClass::IsInSameZoneAs(AbstractClass *)
bool FootClass::IsInSameZoneAs(AbstractClass * target)
{
	CoordStruct buffer{};
	CoordStruct const * const destination = target->GetDestination(&buffer, this);
	// The centre of the destination's cell at height 0. The cell numbers
	// are leptons over 256 rounded toward zero, kept as 16 bits.
	CoordStruct centre{};
	centre.X = static_cast<short>(destination->X / 256) * 256 + 128;
	centre.Y = static_cast<short>(destination->Y / 256) * 256 + 128;
	centre.Z = 0;
	return IsInSameZoneAsCoords(centre);
}

// gamemd 0x4DBFD0 FootClass::vt_entry_4E0() const
bool FootClass::vt_entry_4E0() const
{
	// GetWeapon (slot 254) is not const in this tree.
	if (const_cast<FootClass *>(this)->GetWeapon(0) == nullptr) {
		return true;
	}
	if (GetTechnoType()->TechLevel == -1) {
		return true;
	}
	if (GetTechnoType()->DeploysInto != nullptr) {
		return true;
	}
	return GetTechnoType()->Speed <= 13;
}

// gamemd 0x4DB9B0 FootClass::TryEnterIdle()
bool FootClass::TryEnterIdle()
{
	if (Destination != nullptr || Target != nullptr) {
		return false;
	}
	TechnoClass * const contact = static_cast<RadioClass const *>(this)->GetNthLink(0);
	BuildingClass * building = nullptr;
	if (contact != nullptr && contact->WhatAmI() == AbstractType::Building) {
		building = static_cast<BuildingClass *>(contact);
	}
	bool const atRepairDock = CurrentMission == Mission::Enter && building != nullptr && building->Type->UnitRepair;
	return EnterIdleMode(false, !atRepairDock);
}

// gamemd 0x4D3810 FootClass::IsInSameZoneAsCoords(CoordStruct const &)
bool FootClass::IsInSameZoneAsCoords(CoordStruct const & coords)
{
	int const zone = GetTechnoType()->MovementZone; // slot 33; +0x5B4
	if (zone == -1) {
		return true;
	}
	// (Signed division by 256, toward zero.)
	CellStruct const there{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	if (there.X == Jumpjet_NoCell.X && there.Y == Jumpjet_NoCell.Y) { // 0x8B3D88
		return false;
	}
	CoordStruct buffer;
	CoordStruct const * const mine = GetDestination(&buffer, nullptr); // slot 19
	CellStruct const here{static_cast<short>(mine->X / 256), static_cast<short>(mine->Y / 256)};
	bool const mayLeave = vt_entry_320(); // slot 200
	bool const thereOnBridge = (MapClass::Instance.GetCellAt(there)->Flags & 0x100u) != 0; // +0x140: a bridge head
	bool const hereOnBridge = IsOnBridge(nullptr); // slot 47
	return MapClass::Instance.AreCellsInSameZone(&here, &there, zone, hereOnBridge, thereOnBridge, mayLeave);
}

// gamemd 0x4DA2A0 FootClass::IsEntering() const (?)
bool FootClass::IsEntering() const
{
	return GetCurrentMission() == Mission::Enter; // slot 97
}

#include "team/teamclass.h"

// gamemd 0x4DA1D0 FootClass::vt_entry_320() const
bool FootClass::vt_entry_320() const
{
	if (!IsInPlayfield) { // +0x3D5
		return false;
	}
	// The type (slot 33) is read without a null check.
	if (GetTechnoType()->IsTrain || Spawned || GetCurrentMission() == Mission::Retreat) { // +0xC94, +0x3D4, slot 97
		return true;
	}
	return Team != nullptr && Team->IsMovingOffMap(); // +0x5D4
}

#include "parasite/parasiteclass.h"

// Slot 8 (+0x20) is the second address: this body, and the memory freed
// under the flag.
// gamemd 0x4D3590 FootClass::~FootClass()
// gamemd 0x4E0170 FootClass::~FootClass() (deleting)
FootClass::~FootClass()
{
	// (By now the object is a FootClass and no more, here as in the
	// executable: the team asks its type, slot 34, and gets null, so no
	// task force entry is counted down and no threat taken off.)
	if (Team != nullptr && Game::IsActive) { // +0x5D4, 0xA8E9A0
		Team->LiberateMember(this, -1, false);
	}
	FootClass * const self = this;
	int index = Array.FindItemIndex(self); // slot 4
	if (index != -1) {
		Array.RemoveItem(index);
	}
	AbstractClass * const asAbstract = this;
	index = NotifyInvalidTeam.FindItemIndex(asAbstract);
	if (index != -1) {
		NotifyInvalidTeam.RemoveItem(index);
	}
	if (ParasiteImUsing != nullptr) { // +0x69C
		delete ParasiteImUsing; // slot 8
		ParasiteImUsing = nullptr;
	}
	// A jumpjet's cell forgets it.
	if (CurrentJumpjetMapCoords.X != Jumpjet_NoCell.X || CurrentJumpjetMapCoords.Y != Jumpjet_NoCell.Y) { // +0x564, 0x8B3D88
		CellClass * const cell = MapClass::Instance.GetCellAt(CurrentJumpjetMapCoords);
		if (cell->Jumpjet == this) { // +0xE0
			cell->Jumpjet = nullptr;
		}
	}
	// The move sound stops looping; its handle's destructor (0x405C00)
	// follows at once in the executable, here with the members after this
	// body (nothing in between touches the sound).
	MoveSoundAudioController.EndLooping(); // +0x544
	if (Locomotor != nullptr) { // +0x674
		Locomotor->Release();
	}
	// NavQueue (+0x5AC) and unknown_abstract_array_588 give their storage
	// back and TechnoClass's destructor (0x6F4500) follows: the members'
	// and the base's destruction here.
}

#include "aircraft/aircrafttrackerclass.h"

// gamemd 0x4D7170 FootClass::Unlimbo(CoordStruct const &, DirType)
bool FootClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	if (!TechnoClass::Unlimbo(coords, facing)) {
		return false;
	}
	// See the header for the missing locomotor.
	if (Locomotor != nullptr) { // +0x674
		Locomotor->Unlimbo(); // ILocomotion slot 20
	}
	if (Owner->IonSensitivesShouldBeOffline() && Locomotor != nullptr && Locomotor->Is_Ion_Sensitive()) { // +0x21C; slot 25
		Locomotor->Power_Off(); // slot 23
	} else if (Locomotor != nullptr) {
		Locomotor->Power_On(); // slot 22
	}
	DiscoveredBy(Owner); // slot 102
	PathDirections[0] = -1; // +0x5E0
	CellStruct cell;
	GetMapCoords(&cell); // slot 110
	for (int i = 0; i < 8; ++i) {
		CellStruct const around = cell + Unsorted::AdjacentCell[i];
		++MapClass::Instance.GetCellAt(around)->BlockedNeighbours; // +0x122, a byte that wraps
	}
	if (!IsInAir()) { // slot 21
		LastMapCoords = cell; // +0x55C
	} else if (GetTechnoType()->ConsideredAircraft) { // slot 33, +0xD96
		AircraftTrackerClass::Instance.Add(this);
	}
	ThreatAvoidanceCoefficient = GetTechnoType()->ThreatAvoidanceCoefficient; // +0x530 from +0x2F0
	if (GetTechnoType()->SensorsSight != 0) { // +0x5F0
		AddSensorsAt(Jumpjet_NoCell); // slot 314 with the "no cell" value (0x8B3D88)
	}
	return true;
}

#include "building/buildingclass.h"

namespace {

// What both sensor slots share: the walk over the circle of `range` cells
// around `cell` (the foot's own cell for the zero cell at 0x8B3D88).
template<class Visit>
void AroundFoot(FootClass const * foot, CellStruct cell, int range, Visit visit)
{
	if (cell.X == InitialValues::g_8b3d88 && cell.Y == InitialValues::g_8b3d8a) {
		CoordStruct where;
		foot->GetCoords(&where); // slot 18
		cell.X = static_cast<short>((where.X + ((where.X >> 31) & 0xFF)) >> 8);
		cell.Y = static_cast<short>((where.Y + ((where.Y >> 31) & 0xFF)) >> 8);
	}
	for (int dy = -range; dy < range; ++dy) {
		for (int dx = -range; dx < range; ++dx) {
			if (dx * dx + dy * dy < range * range) {
				// 16-bit sums.
				CellStruct const at{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
				visit(MapClass::Instance.GetCellAt(at));
			}
		}
	}
}

// Every foot standing on the cell hears of the change, and a building
// there that is not the player's and is not drawn the normal way is
// redrawn.
void TellSensed(CellClass * under)
{
	for (ObjectClass * object = under->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
		AbstractType const kind = object->WhatAmI();
		if (kind == AbstractType::Unit || kind == AbstractType::Infantry || kind == AbstractType::Aircraft) {
			static_cast<TechnoClass *>(object)->Sensed(); // slot 264
		}
	}
	BuildingClass * const building = static_cast<BuildingClass *>(under->GetBuilding());
	if (building != nullptr && building->Owner != HouseClass::CurrentPlayer // +0x21C; 0xA83D4C
		&& building->VisualCharacter(0, nullptr) != 0) { // slot 26
		building->NeedsRedraw = true; // +0x80
	}
}

} // namespace

// gamemd 0x4DE7B0 FootClass::AddSensorsAt(CellStruct)
void FootClass::AddSensorsAt(CellStruct cell)
{
	int const range = GetTechnoType()->SensorsSight;                 // slot 33; +0x5F0
	unsigned const owner = static_cast<unsigned>(Owner->ArrayIndex); // +0x21C, +0x30
	AroundFoot(this, cell, range, [owner](CellClass * under) {
		under->Sensors_AddOfHouse(owner);
		TellSensed(under);
	});
}

// gamemd 0x4DE940 FootClass::RemoveSensorsAt(CellStruct)
void FootClass::RemoveSensorsAt(CellStruct cell)
{
	int const range = GetTechnoType()->SensorsSight;
	unsigned const owner = static_cast<unsigned>(Owner->ArrayIndex);
	AroundFoot(this, cell, range, [owner](CellClass * under) {
		if (under->IsSensedByHouse(static_cast<int>(owner))) {
			under->Sensors_RemOfHouse(owner);
			TellSensed(under);
		}
	});
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for FootClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4E0CE0 VectorClass<FootClass *>::~VectorClass() (deleting)
// gamemd 0x4E0D30 DynamicVectorClass<FootClass *>::~DynamicVectorClass() (deleting)
template VectorClass<FootClass *>::~VectorClass();
// gamemd 0x4E0580 VectorClass<FootClass *>::operator==(VectorClass<FootClass *> const &) const
template bool VectorClass<FootClass *>::operator==(VectorClass<FootClass *> const &) const;
// gamemd 0x4E05C0 VectorClass<FootClass *>::SetCapacity(int, FootClass * *)
template bool VectorClass<FootClass *>::SetCapacity(int, FootClass * *);
// gamemd 0x4E0700 DynamicVectorClass<FootClass *>::SetCapacity(int, FootClass * *)
template bool DynamicVectorClass<FootClass *>::SetCapacity(int, FootClass * *);
// gamemd 0x4E0670 VectorClass<FootClass *>::Clear()
template void VectorClass<FootClass *>::Clear();
// gamemd 0x4E01F0 DynamicVectorClass<FootClass *>::Clear()
template void DynamicVectorClass<FootClass *>::Clear();
// gamemd 0x4E06A0 VectorClass<FootClass *>::FindItemIndex(FootClass * const &) const
template int VectorClass<FootClass *>::FindItemIndex(FootClass * const &) const;
// gamemd 0x4E07B0 DynamicVectorClass<FootClass *>::FindItemIndex(FootClass * const &) const
template int DynamicVectorClass<FootClass *>::FindItemIndex(FootClass * const &) const;
// gamemd 0x4E06E0 VectorClass<FootClass *>::GetItemIndex(FootClass * const *) const
// gamemd 0x4E0220 VectorClass<FootClass *>::GetItemIndex(FootClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<FootClass *>::GetItemIndex(FootClass * const *) const;
// gamemd 0x4E0240 VectorClass<FootClass *>::GetItem(int) const
template FootClass * VectorClass<FootClass *>::GetItem(int) const;
