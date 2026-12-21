#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tube/tubeclass.h"

CellStruct Jumpjet_NoCell = {0, 0};

// gamemd 0x4D3160 FootClass::Array initializer (?)
// gamemd 0x4D31A0 FootClass::Array exit routine (?)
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
	unknown_5DC = nullptr;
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
	IonRippleBump = 0;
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
	if constexpr (Fixes::Enabled) {
		// FIX FootMoveNoLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER) for a foot without a locomotor; this
		// takes such a foot as not moving.
		if (Locomotor == nullptr) {
			return false;
		}
	}
	if (Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	Locomotor->Move_To(to);          // ILocomotion slot 17
	return Locomotor->Is_Moving();   // ILocomotion slot 4
}

// gamemd 0x4D55C0 FootClass::StopMoving()
void FootClass::StopMoving()
{
	bool stop = true;
	if constexpr (Fixes::Enabled) {
		// FIX FootStopNoLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER) for a foot without a locomotor; this
		// does nothing.
		stop = Locomotor != nullptr;
	}
	if (stop) {
		if (Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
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

namespace {

// The distance from `from` to `to` as EnterGrinder and EnterBioReactor
// inline it: the int differences (from `from`, wrapping) squared and added
// as doubles (dx, dz, then dy), Math::sqrt (0x4CAC40), truncated (_ftol).
int EnterDistance(CoordStruct const & from, CoordStruct const & to)
{
	double const dx = static_cast<int>(static_cast<unsigned>(from.X) - static_cast<unsigned>(to.X));
	double const dy = static_cast<int>(static_cast<unsigned>(from.Y) - static_cast<unsigned>(to.Y));
	double const dz = static_cast<int>(static_cast<unsigned>(from.Z) - static_cast<unsigned>(to.Z));
	return FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x7C5F00
}

} // namespace

// The owner's grinders (House +0x98), walked from the last: the nearest
// (a later one wins only when strictly nearer; a distance of 0x7FFFFFFF
// or more never counts) becomes the destination (slot 288, with true) and
// the mission Eaten is queued (slot 122). False with no grinder.
// gamemd 0x4DFA70 FootClass::EnterGrinder()
bool FootClass::EnterGrinder()
{
	BuildingClass * nearest = nullptr;
	int best = 0x7FFFFFFF;
	auto const & grinders = Owner->Grinders; // +0x21C; +0x98 (Items +0x9C, Count +0xA8)
	for (int i = grinders.Count - 1; i >= 0; --i) {
		BuildingClass * const grinder = grinders.Items[i];
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): one that takes it.
			if (!Library::Delta3::Grinder_Takes(grinder->Type, this)) {
				continue;
			}
			// LIBRARY Delta4 (Phobos 0.4): one it can reach.
			if (Library::Delta4::Unreachable(this, grinder)) {
				continue;
			}
		}
		CoordStruct there;
		CoordStruct here;
		grinder->GetCoords(&there); // slot 18
		GetCoords(&here);           // slot 18
		int const distance = EnterDistance(here, there);
		if (distance < best) {
			best = distance;
			nearest = grinder;
		}
	}
	if (nearest == nullptr) {
		return false;
	}
	SetDestination(nearest, true);         // slot 288
	QueueMission(Mission::Eaten, false);   // slot 122
	return true;
}

// The owner's bio reactors (House +0xB0) that answer QueryCanEnter with
// AnswerPositive (slot 158; each asked, from the last), the nearest
// counting as in EnterGrinder. With one, ShouldEnterAbsorber is raised
// and, unless it is the first radio contact already or the one the
// object queues up to enter (+0x500), Enter is queued (slot 122) and it
// becomes the destination (slot 288, with true); true either way.
// Without one, ShouldEnterAbsorber is cleared and the answer is false.
// gamemd 0x4DFB70 FootClass::EnterBioReactor()
bool FootClass::EnterBioReactor()
{
	BuildingClass * nearest = nullptr;
	int best = 0x7FFFFFFF;
	auto const & absorbers = Owner->Absorbers; // +0x21C; +0xB0 (Items +0xB4, Count +0xC0)
	for (int i = absorbers.Count - 1; i >= 0; --i) {
		BuildingClass * const absorber = absorbers.Items[i];
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): one it can reach.
			if (Library::Delta4::Unreachable(this, absorber)) {
				continue;
			}
		}
		if (SendCommand(RadioCommand::QueryCanEnter, absorber) != RadioCommand::AnswerPositive) { // slot 158
			continue;
		}
		CoordStruct there;
		CoordStruct here;
		absorber->GetCoords(&there); // slot 18
		GetCoords(&here);            // slot 18
		int const distance = EnterDistance(here, there);
		if (distance < best) {
			best = distance;
			nearest = absorber;
		}
	}
	if (nearest == nullptr) {
		ShouldEnterAbsorber = false; // +0x68F
		return false;
	}
	ShouldEnterAbsorber = true; // +0x68F
	TechnoClass const * const first = static_cast<FootClass const *>(this)->GetNthLink(0); // 0x65AD30
	if (first != nearest && QueueUpToEnter != nearest) { // +0x500
		QueueMission(Mission::Enter, false); // slot 122
		SetDestination(nearest, true);       // slot 288
	}
	return true;
}

namespace {

// The same distance with the squares added in the other order (dx, dy,
// then dz), as EnterBattleBunker inlines it.
int EnterDistanceXYZ(CoordStruct const & from, CoordStruct const & to)
{
	double const dx = static_cast<int>(static_cast<unsigned>(from.X) - static_cast<unsigned>(to.X));
	double const dy = static_cast<int>(static_cast<unsigned>(from.Y) - static_cast<unsigned>(to.Y));
	double const dz = static_cast<int>(static_cast<unsigned>(from.Z) - static_cast<unsigned>(to.Z));
	return FPU::Ftol(Math::sqrt(dx * dx + dy * dy + dz * dz)); // 0x7C5F00
}

} // namespace

// gamemd 0x4DFF40 FootClass::EnterTankBunker()
bool FootClass::EnterTankBunker()
{
	if (!CanEnterBunker()) { // 0x70FB50
		return false;
	}
	BuildingClass * nearest = nullptr;
	int best = 0x7FFFFFFF;
	auto const & bunkers = Owner->Bunkers; // +0x21C; +0xC8 (Items +0xCC, Count +0xD8)
	for (int i = bunkers.Count - 1; i >= 0; --i) {
		BuildingClass * const bunker = bunkers.Items[i];
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): one it can reach.
			if (Library::Delta4::Unreachable(this, bunker)) {
				continue;
			}
		}
		CoordStruct there;
		CoordStruct here;
		bunker->GetCoords(&there); // slot 18
		GetCoords(&here);          // slot 18
		int const distance = EnterDistance(here, there);
		// Only a bunker with no radio contact and nobody inside.
		if (distance < best && static_cast<TechnoClass const *>(bunker)->GetNthLink(0) == nullptr // 0x65AD30
			&& bunker->BunkerLinkedItem == nullptr) { // +0x2E4
			best = distance;
			nearest = bunker;
		}
	}
	if (nearest == nullptr) {
		return false;
	}
	SetDestination(nearest, true);                     // slot 288
	SendCommand(RadioCommand::RequestLink, nearest);   // slot 158; the answer is not read
	QueueMission(Mission::Enter, true);                // slot 122
	return true;
}

// gamemd 0x4DFCB0 FootClass::EnterBattleBunker()
bool FootClass::EnterBattleBunker()
{
	BuildingClass * nearest = nullptr;
	int best = 0x7FFFFFFF;
	auto const & occupiables = Owner->Occupiables; // +0x21C; +0xE0 (Items +0xE4, Count +0xF0)
	for (int i = occupiables.Count - 1; i >= 0; --i) {
		BuildingClass * const building = occupiables.Items[i];
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): one it can reach.
			if (Library::Delta4::Unreachable(this, building)) {
				continue;
			}
		}
		CoordStruct there;
		CoordStruct here;
		building->GetCoords(&there); // slot 18
		GetCoords(&here);            // slot 18
		int const distance = EnterDistanceXYZ(here, there);
		if (distance >= best) {
			continue;
		}
		// Asked for this object as infantry, or for nobody (slot 11).
		InfantryClass const * const soldier =
			WhatAmI() == AbstractType::Infantry ? static_cast<InfantryClass const *>(this) : nullptr;
		if (building->CanBeOccupiedBy(soldier)) { // 0x457CE0
			best = distance;
			nearest = building;
		}
	}
	if (nearest == nullptr) {
		ShouldEnterOccupiable = false; // +0x690
		return false;
	}
	ShouldEnterOccupiable = true;
	if (Destination != nearest || CurrentMission != Mission::Capture) { // +0x5A4, +0xAC
		SetDestination(nearest, true);        // slot 288
		QueueMission(Mission::Capture, true); // slot 122
	}
	return true;
}

// gamemd 0x4DFE00 FootClass::GarrisonStructure()
bool FootClass::GarrisonStructure()
{
	BuildingClass * nearest = nullptr;
	int best = 0x7FFFFFFF;
	DynamicVectorClass<BuildingClass *> const & buildings = BuildingClass::Array; // 0xA8EB40
	for (int i = buildings.Count - 1; i >= 0; --i) {
		BuildingClass * const building = buildings.Items[i];
		// Asked first here, for this object as infantry or for nobody.
		InfantryClass const * const soldier =
			WhatAmI() == AbstractType::Infantry ? static_cast<InfantryClass const *>(this) : nullptr;
		if (!building->CanBeOccupiedBy(soldier)) { // 0x457CE0
			continue;
		}
		CoordStruct there;
		CoordStruct here;
		building->GetCoords(&there); // slot 18
		GetCoords(&here);            // slot 18
		int const distance = EnterDistance(here, there);
		if (distance < best) {
			best = distance;
			nearest = building;
		}
	}
	if (nearest == nullptr) {
		ShouldGarrisonStructure = false; // +0x691
		return false;
	}
	ShouldGarrisonStructure = true;
	if (Destination != nearest || CurrentMission != Mission::Capture) { // +0x5A4, +0xAC
		SetDestination(nearest, true);        // slot 288
		QueueMission(Mission::Capture, true); // slot 122
	}
	return true;
}

// gamemd 0x4DEE80 FootClass::FindCloserDockBuilding(BuildingTypeClass *, int, int, int *) const
BuildingClass * FootClass::FindCloserDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3, int * distance) const
{
	(void)unknown2; // not read
	if (Owner->OwnedBuildingTypes.GetItemCount(type->ArrayIndex) == 0) { // +0x21C; +0x5500; 0x49FAE0; +0xDF8
		return nullptr;
	}
	BuildingClass * found = nullptr;
	int const count = Owner->Buildings.Count; // +0x68 (Items +0x6C, Count +0x78), read once
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Owner->Buildings.Items[i];
		if (building == nullptr || building->InLimbo || building->Type != type) { // +0x81, +0x520
			continue;
		}
		if (unknown3 != 1 && !building->HasFreeLink(this)) { // 0x65ADF0
			continue;
		}
		// LIBRARY Delta6 (Phobos 0.5's fix): a MovementZone=Subterannean
		// mover reaches any dock underground; gamemd asks its zones, which
		// water and cliffs part, so such a miner walled in finds none.
		bool const tunnels = Library::Points && Library::Delta6::In_Series()
			&& GetTechnoType()->MovementZone == static_cast<int>(MovementZone::Subterrannean);
		if (WhatAmI() != AbstractType::Aircraft && !tunnels) { // slot 11
			// Reachable: the cell this object is heading for (slot 19, no
			// docker) and the dock's cell in one zone for its movement
			// zone (from the techno type, slot 33), from a bridge when it
			// will be on one (slot 47, no docker).
			CoordStruct there;
			building->GetCoords(&there); // slot 18
			CellStruct const to{static_cast<short>(there.X / 256), static_cast<short>(there.Y / 256)};
			CoordStruct here;
			GetDestination(&here, nullptr); // slot 19
			CellStruct const from{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
			bool const onBridge = IsOnBridge(nullptr); // slot 47
			if (!MapClass::Instance.AreCellsInSameZone(&from, &to, GetTechnoType()->MovementZone, onBridge, false, false)) { // +0x5B4; 0x56D100
				continue;
			}
		}
		if (const_cast<FootClass *>(this)->SendCommand(RadioCommand::QueryCanEnter, building) != RadioCommand::AnswerPositive) { // slot 158
			continue;
		}
		// LIBRARY Gamma9 distance overflow (Ares 0.D): saturated.
		int const squared = Library::Points ? Library::Gamma9::Dock_Distance(this, building, DistanceFromSquared(building))
											: DistanceFromSquared(building); // 0x5F6500
		// The first one found, a nearer one, or a primary factory (the
		// last of those wins).
		if (*distance == -1 || squared < *distance || building->IsPrimaryFactory) { // +0x3D3
			found = building;
			*distance = squared;
		}
	}
	return found;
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

// gamemd 0x4D9C60 FootClass::vt_entry_1B0(CellClass *, FacingType, int *, bool *, CellClass *) const
int FootClass::vt_entry_1B0(CellClass * destination, FacingType facing, int * level, bool * flag, CellClass * source) const
{
	if constexpr (Fixes::Enabled) {
		// FIX FootStepNoCell: the executable reads a null destination's
		// coordinates (for a null source) or its flags and level through
		// null (it answers 0 only for facing -1 with a level given and a
		// source); this answers 0.
		if (destination == nullptr) {
			return 0;
		}
	}
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);   // 0x100
	unsigned const extra = static_cast<unsigned>(CellFlag::Unknown_200); // 0x200
	if (source == nullptr) {
		// The cell behind the destination, against the facing (asked for
		// facing -1 as well: (-1 - 4) & 7 is 3).
		CellStruct const & step = Unsorted::AdjacentCell[(static_cast<int>(facing) - 4) & 7]; // 0x89F688
		CellStruct const behind{static_cast<short>(step.X + destination->MapCoords.X),
			static_cast<short>(step.Y + destination->MapCoords.Y)}; // +0x24
		source = MapClass::Instance.GetCellAt(behind); // 0x5657A0
	}
	if (static_cast<int>(facing) == -1) {
		if (*level == -1 && (destination->Flags & head) != 0) { // +0x140
			*level = destination->Level + 4; // +0x11B
		}
		return 0;
	}
	if (source == nullptr) {
		return 0;
	}
	if (*level == -1 && (source->Flags & head) != 0) {
		*level = source->Level + 4;
		if ((destination->Flags & extra) == 0) {
			return 7;
		}
	}
	unsigned const sourceHead = source->Flags & head;
	int const destinationLevel = destination->Level;
	int const diff = (sourceHead != 0 ? static_cast<int>(source->Level) : *level) - destinationLevel;
	int const size = diff < 0 ? -diff : diff;
	if (size == 0) {
		if ((destination->Flags & head) != 0 && (destination->Flags & extra) != 0 && sourceHead != 0) {
			return 0;
		}
		if (*level != -1 && *level != destinationLevel) {
			return 7;
		}
		return 0;
	}
	if (size == 1) {
		// One level: the lower cell must be a slope (the destination going
		// down, the source going up).
		CellClass const * const lower = diff > 0 ? destination : source;
		return lower->SlopeIndex != 0 ? 0 : 7; // +0x11C
	}
	if (size != 4) {
		return 7;
	}
	if (source->Level == destinationLevel - 4) {
		if (*level != destinationLevel || sourceHead == 0) {
			return 7;
		}
	}
	if (destinationLevel != source->Level - 4) {
		return 0;
	}
	if ((destination->Flags & head) == 0 || (destination->Flags & extra) == 0) {
		return 7;
	}
	*flag = true;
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
	if constexpr (Fixes::Enabled) {
		// FIX FootLayerNoLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER) for a missing locomotor; this puts the
		// object in the ground layer.
		if (Locomotor == nullptr) {
			return Layer::Ground;
		}
	}
	if (Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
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

// gamemd 0x4DF280 FootClass::Mega_Target_To_Cell() (?)
void FootClass::Mega_Target_To_Cell()
{
	if (MegaTarget != nullptr) { // +0x5CC
		CoordStruct coords;
		MegaTarget->GetCoords(&coords); // slot 18 (+0x48)
		CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
		MegaDestination = MapClass::Instance.GetCellAt(cell); // +0x5C8; 0x5657A0
		MegaTarget = nullptr;
		return;
	}
	MegaDestination = nullptr;
	MegaTarget = nullptr;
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

#include "event/eventclass.h"
#include "target/targetclass.h"

namespace {

// The object an event's target names (TargetClass::As_Abstract on the
// five bytes in the event).
AbstractClass * Event_Object(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held.As_Abstract(); // 0x6E6E20
}

} // namespace

// gamemd 0x4DF0E0 FootClass::RespondMegaEventMission(EventClass *)
Mission FootClass::RespondMegaEventMission(EventClass * respondTo)
{
	EventClass::MEGAMISSION const & mega = respondTo->MegaMission;
	Mission const mission = static_cast<Mission>(static_cast<signed char>(mega.Mission)); // +0x0C
	if (mission != Mission::AttackMove) {
		ClearMegaMissionData(); // slot 298
		return mission;
	}
	bool const toDestination = mega.Destination.RTTI != 0; // +0x17
	bool const atTarget = mega.Target.RTTI != 0;           // +0x12
	if (!CanAttackOnTheMove()) { // slot 304
		return atTarget ? Mission::Attack : Mission::Move;
	}
	AttackMoveTargetHeld = false;     // +0x5D1
	MegaMission = Mission::AttackMove; // +0x5C4
	if (toDestination) {
		MegaDestination = Event_Object(mega.Destination); // +0x5C8; the event's +0x13
		return Mission::Move;
	}
	if (atTarget) {
		MegaTarget = Event_Object(mega.Target); // +0x5CC; the event's +0x0E
		return Mission::Attack;
	}
	ClearMegaMissionData(); // slot 298
	return mission;
}

// gamemd 0x4DF3A0 FootClass::UpdateAttackMove()
void FootClass::UpdateAttackMove()
{
	// Slot 237 is the same body (0x6F78D0) in every techno's vtable.
	if (MegaDestination == nullptr) {
		if (MegaTarget != nullptr && IsCloseEnoughAuto(MegaTarget)) {
			return;
		}
		if (AttackMoveTargetHeld && IsCloseEnoughAuto(Target)) { // +0x2B4
			return;
		}
		Target = nullptr;
		CoordStruct here = Location; // +0x9C
		if (!TargetAndEstimateDamage(&here, 1)) { // slot 231
			Target = MegaTarget;
			return;
		}
	} else {
		if (AttackMoveTargetHeld) {
			if (IsCloseEnoughAuto(Target)) {
				return;
			}
			Target = nullptr;
		}
		CoordStruct here = Location;
		if (!TargetAndEstimateDamage(&here, 1)) {
			return;
		}
	}
	QueueMission(Mission::Attack, true); // slot 122
	AttackMoveTargetHeld = true;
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 AttachEffect.SpeedMultiplier= (Ares 0.4).
		double const effect = Library::Gamma4::Effect_Speed(this);
		if (effect != 1.0) {
			speed = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(
				FPU::Chop_Multiply(static_cast<double>(GetDefaultSpeed()), country), SpeedMultiplier), effect));
		}
	}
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
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): not a crashing or sinking unit.
		if (Library::Delta6::Recruit_Refused(this)) {
			return false;
		}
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

// gamemd 0x4D8F40 FootClass::Override_Mission(Mission, AbstractClass *, AbstractClass *)
void FootClass::Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination)
{
	LastDestination = Destination; // +0x5A8, +0x5A4
	TechnoClass::Override_Mission(mission, target, destination); // 0x7013A0
	SetDestination(destination, true); // slot 288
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
		// read through a null pointer.
		if constexpr (Fixes::Enabled) {
			// FIX PlanningPathMissing: the executable reads the player's
			// planning path `pathIndex` and its waypoint with no check of
			// the index, the path or the waypoint (a missing one is read
			// through a null pointer: a fault); this gives the cell (0, 0)
			// then.
			WaypointPathClass const * path = nullptr;
			if (HouseClass::CurrentPlayer != nullptr && pathIndex >= 0 && pathIndex < 12) {
				path = HouseClass::CurrentPlayer->PlanningPaths[pathIndex];
			}
			WaypointClass const * const waypoint = path != nullptr ? path->GetWaypoint(waypointIndex) : nullptr;
			if (waypoint == nullptr) {
				WaypointCell = CellStruct{0, 0};
				WaypointNearbyAccessibleCellDelta = CellStruct{0, 0};
				return;
			}
		}
		WaypointPathClass const * const path = HouseClass::CurrentPlayer->PlanningPaths[pathIndex]; // 0xA83D4C; +0x210
		WaypointClass const * const waypoint = path->GetWaypoint(waypointIndex); // 0x763980
		// Leptons to cells, rounding toward zero (the cdq / and 0xFF /
		// add / sar 8 sequence).
		WaypointCell.X = static_cast<short>(waypoint->X / 256);
		WaypointCell.Y = static_cast<short>(waypoint->Y / 256);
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

// gamemd 0x4DB8A0 FootClass::RideDropPod() (?)
void FootClass::RideDropPod()
{
	long constexpr NoInterface = static_cast<long>(0x80004002u); // E_NOINTERFACE
	ILocomotion * const old = Locomotor; // +0x674, a holder copy
	if (old != nullptr) {
		old->AddRef(); // slot 1
	}
	ILocomotion * made = nullptr;
	long const created = LocomotionClass::CreateInstance(&made, &ClassIds::DropPodLocomotion, nullptr, 7); // 0x41C250
	if (static_cast<int>(created) < 0 && created != NoInterface) {
		ComSupport::Issue_Error(created); // 0x7DC720
	}
	if (made == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // the holder's operator->
	}
	made->Link_To_Object(this); // ILocomotion slot 3
	IPiggyback * piggy = nullptr;
	// (The executable tests the holder again first; it holds the locomotor.)
	long const asked = LocomotionClass::TryPiggyback(&piggy, &made); // 0x45AF20
	if (static_cast<int>(asked) < 0 && asked != NoInterface) {
		ComSupport::Issue_Error(asked);
	}
	if (piggy == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	piggy->Begin_Piggyback(old); // IPiggyback slot 3
	ILocomotion * const current = Locomotor;
	if (current != made) {
		Locomotor = made; // the holder's assignment in line
		if (made != nullptr) {
			made->AddRef();
		}
		if (current != nullptr) {
			current->Release(); // slot 2
		}
	}
	// The three holders let go.
	piggy->Release();
	made->Release();
	if (old != nullptr) {
		old->Release();
	}
	// Modelling: a COM error above leaves the references taken so far
	// unreleased; the executable's unwinding releases them, and the game
	// ends there either way.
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

// gamemd 0x4DF7F0 FootClass::ChronoWarpTo(CoordStruct)
bool FootClass::ChronoWarpTo(CoordStruct coords)
{
	if (IsInAir() || IsIronCurtained() || IsImmobilized || IsBeingWarpedOut() || IsWarpingIn()) { // slots 21, 88; +0x27C; slots 117, 118
		return false;
	}
	// A teleport locomotor (CLSCTX 7) and its IPiggyback.
	ILocomotion * teleport = nullptr;
	long const created = LocomotionClass::CreateInstance(&teleport, &ClassIds::TeleportLocomotion, nullptr, 7); // 0x41C250
	if constexpr (!Fixes::Enabled) {
		if (static_cast<int>(created) < 0 && created != static_cast<long>(0x80004002u)) { // E_NOINTERFACE
			ComSupport::Issue_Error(created);
		}
	}
	IPiggyback * piggy = nullptr;
	if (teleport != nullptr) {
		long const asked = LocomotionClass::TryPiggyback(&piggy, &teleport); // 0x45AF20
		if constexpr (!Fixes::Enabled) {
			if (static_cast<int>(asked) < 0 && asked != static_cast<long>(0x80004002u)) {
				ComSupport::Issue_Error(asked);
			}
		}
	}
	// The game registers the teleport locomotor, which has IPiggyback, so
	// none of the raises below happens there.
	if constexpr (Fixes::Enabled) {
		// FIX FootWarpNoTeleport: the executable raises a COM error
		// (0x7DC720) at once for a failed creation or piggyback query other
		// than E_NOINTERFACE (0x80004002), and with E_POINTER further on
		// for a missing teleport locomotor or IPiggyback or a unit without
		// a locomotor; this refuses the warp before anything changed:
		// false, whatever was made released.
		if (teleport == nullptr || piggy == nullptr || (WhatAmI() == AbstractType::Unit && Locomotor == nullptr)) {
			if (piggy != nullptr) {
				piggy->Release();
			}
			if (teleport != nullptr) {
				teleport->Release();
			}
			return false;
		}
	}
	if ((MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead))
		!= 0) { // 0x565730; +0x140
		// The foot code's copy of the bridge height (0x8B3DF4), one
		// variable here.
		coords.Z += Unsorted::BridgeHeight;
	}
	if (WhatAmI() == AbstractType::Unit) { // slot 11
		// A unit's old locomotor lets go of its cells and is stopped on no
		// track at the destination (the raised coordinates).
		if (Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // +0x674; ILocomotion slot 39 with 0
		Locomotor->Force_Track(-1, coords);                // ILocomotion slot 28
		UnmarkAllOccupationBits(coords);                   // slot 61
		FrozenStill = true;                                // +0x6B6
	}
	// Quirk kept: the destination is set and at once cleared again; the
	// cell is set once more below.
	SetDestination(MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), true); // slot 288
	SetDestination(nullptr, true);
	if (teleport == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	teleport->Link_To_Object(static_cast<ObjectClass *>(this)); // ILocomotion slot 3
	if (piggy == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	piggy->Begin_Piggyback(Locomotor);                           // IPiggyback slot 3, the old locomotor
	ILocomotion * const old = Locomotor;
	if (old != teleport) {
		Locomotor = teleport;
		teleport->AddRef();
		if (old != nullptr) {
			old->Release();
		}
	}
	IsImmobilized = true;     // +0x27C
	ChronoDestCoords = coords; // +0x288
	SetDestination(MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), true); // slot 288
	piggy->Release();
	teleport->Release();
	return true;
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
	if constexpr (Fixes::Enabled) {
		// FIX FootUnlimboNoLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER) for a foot without a locomotor; this
		// skips the locomotor's calls (it counts as not ion sensitive).
		if (Locomotor != nullptr) { // +0x674
			Locomotor->Unlimbo(); // ILocomotion slot 20
		}
		if (Owner->IonSensitivesShouldBeOffline() && Locomotor != nullptr && Locomotor->Is_Ion_Sensitive()) { // +0x21C; slot 25
			Locomotor->Power_Off(); // slot 23
		} else if (Locomotor != nullptr) {
			Locomotor->Power_On(); // slot 22
		}
	} else {
		// The holder is checked before each call through it.
		auto held = [this]() {
			if (Locomotor == nullptr) { // +0x674
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			return Locomotor;
		};
		held()->Unlimbo(); // ILocomotion slot 20
		if (Owner->IonSensitivesShouldBeOffline() && held()->Is_Ion_Sensitive()) { // +0x21C; slot 25
			held()->Power_Off(); // slot 23
		} else {
			held()->Power_On(); // slot 22
		}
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): HasSpotlight= on a unit.
		Library::Gamma1::Light_Up(this);
		// LIBRARY Gamma7 InitialPayload.Types= (Ares 0.A).
		Library::Gamma7::Fill_Payload(this);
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
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): where they go on, kept.
		Library::Delta4::Sensors_On(this, &cell);
	}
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
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): off where they went on.
		Library::Delta4::Sensors_Off(this, &cell);
	}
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

// gamemd 0x4DB260 FootClass::Limbo()
bool FootClass::Limbo()
{
	if (!InLimbo && GetTechnoType() != nullptr) {
		CellStruct const last = LastMapCoords; // +0x55C
		for (int i = 0; i < 8; ++i) {
			CellStruct const around = last + Unsorted::AdjacentCell[i & 7];
			--MapClass::Instance.GetCellAt(around)->BlockedNeighbours; // +0x122, a byte that wraps
		}
		if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
			StopMoving(); // slot 320
		}
		if (Locomotor != nullptr) { // +0x674; the E_POINTER raises after it are dead
			Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39
			Locomotor->Limbo(); // slot 44
		}
		MoveSoundAudioController.End(); // +0x544
		if (GetTechnoType()->SensorsSight != 0) { // +0x5F0
			RemoveSensorsAt(Jumpjet_NoCell); // slot 315 with the "no cell" value (0x8B3D88)
		}
		if constexpr (Library::Points) {
			Library::Delta3::Forget_Sensors(this);
		}
		CellStruct flight;
		CellStruct const * const lastFlight = GetLastFlightMapCoords(&flight); // slot 189
		if (lastFlight->X != Jumpjet_NoCell.X || lastFlight->Y != Jumpjet_NoCell.Y) {
			AircraftTrackerClass::Instance.Remove(this); // 0x887888
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): a unit's spotlight goes with it.
		Library::Gamma1::Light_Out(this);
	}
	return TechnoClass::Limbo(); // 0x6F6AC0
}

#include "audio/vocclass.h"

// gamemd 0x4DE630 FootClass::AddPassenger(FootClass *)
void FootClass::AddPassenger(FootClass * passenger)
{
	TechnoClass::AddPassenger(passenger); // 0x710670
	if (GetTechnoType()->Gunner && Passengers.NumPassengers == 1) { // slot 33; +0x805; +0x114
		ReceiveGunner(passenger); // slot 309
	}
}

// gamemd 0x4DE670 FootClass::RemovePassenger(FootClass *)
void FootClass::RemovePassenger(FootClass * passenger)
{
	Passengers.RemovePassenger(passenger); // +0x114; 0x4734B0
	if (passenger != nullptr && GetTechnoType()->LeaveTransportSound != -1) { // slot 33; +0x568
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAtPos(GetTechnoType()->LeaveTransportSound, where, 0); // 0x750E20
	}
	if (GetTechnoType()->Gunner && Passengers.NumPassengers == 0) { // +0x805
		RemoveGunner(passenger); // slot 310
	}
}

#include "anim/animclass.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "trigger/tagclass.h"

#include <bit>
#include <cstdint>

// gamemd 0x4DEBB0 FootClass::Crash(ObjectClass *)
bool FootClass::Crash(ObjectClass * killer)
{
	if (GetHeight() <= 0) { // slot 114
		return false;
	}
	if (Health > 0) { // +0x6C
		CellStruct const none = Jumpjet_NoCell; // 0x8B3D88
		if (killer != nullptr && AttachedTag != nullptr) { // +0x34
			AttachedTag->RaiseEvent(0x26, this, none, false, nullptr); // 0x6E53A0
		}
		if (AttachedTag != nullptr && IsAlive) { // +0x90
			AttachedTag->RaiseEvent(0x29, this, none, false, nullptr);
		}
		if (AttachedTag != nullptr) {
			if (!IsAlive) {
				return true;
			}
			if (killer != nullptr) {
				// Quirk kept: event 0x29 a second time, now naming the
				// killer (read as a techno, as the executable passes it).
				AttachedTag->RaiseEvent(0x29, this, none, false, static_cast<TechnoClass *>(killer));
			}
		}
		if (!IsAlive) {
			return true;
		}
		RegisterDestruction(static_cast<TechnoClass *>(killer)); // slot 56
		if (!IsAlive) {
			return true;
		}
		if (!IsAttackedByLocomotor) { // +0x6AD
			Health = 0;
		}
	}
	IsCrashing = true;                            // +0x425
	SendToFirstLink(RadioCommand::NotifyUnlink);  // slot 157
	Stun();                                       // slot 232
	KillPassengers(static_cast<TechnoClass *>(killer)); // 0x707CB0
	if (WhatAmI() != AbstractType::Infantry && Unsorted::ScenarioInit == 0) { // slot 11; 0xA8E7AC
		// A random tumble: sideways 0.1..0.25 of the way (either side),
		// forwards up to 0.1; the fraction is the number over 0x7FFFFFFE
		// (the double at 0x7E3570).
		double const perUnit = std::bit_cast<double>(std::uint64_t{0x3E00000000400000}); // 0x7E3570
		Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230; +0x218
		int const sideways = random.RandomRanged(0, 0x7FFFFFFE);
		RockingSidewaysPerFrame = FPU::Chop_To_Float(FPU::Chop_Add(
			FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(sideways), perUnit), 0.15), 0.1)); // +0x330; 0x7E9280, 0x7E3860
		if (random.RandomRanged(0, 1) == 0) {
			RockingSidewaysPerFrame = -RockingSidewaysPerFrame;
		}
		int const forwards = random.RandomRanged(0, 0x7FFFFFFE);
		RockingForwardsPerFrame = FPU::Chop_To_Float(
			FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(forwards), perUnit), 0.1)); // +0x334
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 CrashSpin=no (Ares 0.6): the aircraft glides
			// down (the draws are made all the same).
			if (Library::Gamma6::No_Crash_Spin(this)) {
				RockingSidewaysPerFrame = 0.0f;
				RockingForwardsPerFrame = 0.0f;
			}
			// LIBRARY Delta6 CrashSpin.Multiplier= (Phobos 0.5).
			Library::Delta6::Crash_Spin(this);
		}
	}
	AbstractClass::AnnounceExpiredPointer(this, false); // 0x7258D0
	return true;
}

#include "scenario/scenarioclass.h"

// gamemd 0x629E90 FootClass::CreateWakes(CoordStruct)
void FootClass::CreateWakes(CoordStruct coords)
{
	DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	// The facing less a quarter turn, times the double at 0x7E2810
	// (-2 pi / 65534, a hair more than a step of 65536), negated.
	double const angle =
		-FPU::Chop_Multiply(static_cast<double>(static_cast<short>(facing.Raw) - 0x3FFF), -9.587672516830327e-05);
	double const cosine = Math::cos(angle); // 0x4CAD00
	double const sine = Math::sin(angle); // 0x4CACB0
	for (int i = 0; i < 3; ++i) {
		double const along = static_cast<double>(ScenarioClass::Instance->Random.RandomRanged(-180, 180)); // 0xA8B230 +0x218; 0x65C7E0
		double const across = static_cast<double>(ScenarioClass::Instance->Random.RandomRanged(-64, 64));
		int const dx = FPU::Ftol(FPU::Chop_Subtract(FPU::Chop_Multiply(along, cosine), FPU::Chop_Multiply(across, sine)));
		int const dy = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(along, sine), FPU::Chop_Multiply(across, cosine)));
		CoordStruct const where{coords.X + dx, coords.Y + dy, coords.Z};
		// operator new(0x1C8); the animation lists itself.
		// LIBRARY Delta4 Wake.Grapple= (Phobos 0.4).
		new AnimClass(Library::Points
				? Library::Delta4::Wake_Of(this, RulesClass::Instance->Wake, Library::Delta4::WakeGrapple)
				: RulesClass::Instance->Wake,
			where, 0, 1, 0x600, 0, false); // +0x94; 0x421EA0
	}
}

// gamemd 0x4DBDF0 FootClass::GetDestination(CoordStruct *, TechnoClass *) const
CoordStruct * FootClass::GetDestination(CoordStruct * result, TechnoClass * docker) const
{
	(void)docker;
	if (TubeIndex >= 0) { // +0x684, a signed byte
		CellStruct const exit = TubeClass::Array.Items[TubeIndex]->ExitCell; // 0x8B413C; +0x28
		result->X = exit.X * 0x100 + 0x80;
		result->Y = exit.Y * 0x100 + 0x80;
		result->Z = 0;
		return result;
	}
	if constexpr (Fixes::Enabled) {
		// FIX FootHeadNoLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER) for a foot without a locomotor; this
		// answers the foot's own position (slot 18).
		if (Locomotor == nullptr) { // +0x674
			return GetCoords(result); // slot 18
		}
	}
	if (Locomotor == nullptr) { // +0x674
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	CoordStruct const heading = Locomotor->Head_To_Coord(); // ILocomotion slot 6 (+0x18)
	if (heading.X == InitialValues::g_8b3da8 && heading.Y == InitialValues::g_8b3dac
		&& heading.Z == InitialValues::g_8b3db0) {
		CoordStruct own{};
		GetCoords(&own); // slot 18
		*result = own;
		return result;
	}
	*result = heading;
	return result;
}

// gamemd 0x4DA020 FootClass::sub_4DA020(CellStruct *, CellStruct const *)
CellStruct * FootClass::sub_4DA020(CellStruct * result, CellStruct const * cell) const
{
	*result = *cell;
	return result;
}

// gamemd 0x4E0080 FootClass::sub_4E0080()
bool FootClass::sub_4E0080() const
{
	return ShouldEnterAbsorber || ShouldEnterOccupiable || ShouldGarrisonStructure; // +0x68F, +0x690, +0x691
}

// gamemd 0x4CBC40 FootClass::FindCellPast(CellStruct *, CellStruct const *, CellStruct const *, int, int) (?)
CellStruct * FootClass::FindCellPast(CellStruct * result, CellStruct const * from, CellStruct const * to, int nearest,
	int farthest) const
{
	// atan2(from.Y - to.Y, to.X - from.X) as a facing's 16 bits: less
	// pi / 2 (0x7E2820), times -65536 / (2 pi) (0x7E2818), truncated
	// (0x7C5F00). The integer differences are exact in double.
	double const angle = Math::atan2(static_cast<double>(from->Y) - static_cast<double>(to->Y),
		static_cast<double>(to->X) - static_cast<double>(from->X)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	unsigned const raw = static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
	// The eighth (rounded, 8 wrapping to 0), plus four, less one. (The
	// original stores the 16 bits over the low half of the `from` argument
	// and reads the whole dword back; the high half cannot reach the three
	// bits kept.)
	unsigned const start = (((((raw >> 12) + 1) >> 1) ^ 0xFFFFFFFCu) - 1) & 7;

	auto const step = [](CellStruct & spot, unsigned direction) {
		CellStruct const & offset = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		spot.X = static_cast<short>(spot.X + offset.X);
		spot.Y = static_cast<short>(spot.Y + offset.Y);
	};
	for (int ring = nearest; ring < farthest; ++ring) {
		CellStruct spot = *to;
		for (int i = 0; i < ring; ++i) {
			step(spot, start);
		}
		auto const walk = [&](unsigned direction, int count) {
			for (int i = 0; i < count; ++i) {
				step(spot, direction);
				CellClass * const cell = MapClass::Instance.GetCellAt(spot); // 0x87F7E8; 0x5657A0
				if (IsCellOccupied(cell, static_cast<FacingType>(direction), -1, nullptr, true) == 0) { // slot 107
					return true;
				}
			}
			return false;
		};
		bool found;
		if ((start & 1) != 0) {
			found = walk((start + 3) & 7, ring * 2);
		} else {
			found = walk((start + 2) & 7, ring) || walk((start - 4) & 7, ring);
		}
		if (found) {
			*result = spot;
			return result;
		}
	}
	*result = CellStruct{InitialValues::g_8b3b48, InitialValues::g_8b3b4a}; // 0x8B3B48
	return result;
}

#include "team/teamclass.h"
#include "team/teamtypeclass.h"

// gamemd 0x4D97A0 FootClass::ValueAgainst(TechnoClass *) (?)
int FootClass::ValueAgainst(TechnoClass * attacker) const
{
	if (attacker == nullptr) {
		return 0;
	}
	if (Target == attacker) { // +0x2B4
		return -GetThreatValue(); // slot 176
	}
	if (Target != nullptr && (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
		&& static_cast<TechnoClass *>(Target)->IsArmed()) { // slot 171
		return 0;
	}
	bool const baseDefense = Team != nullptr && Team->Type->IsBaseDefense; // +0x5D4, +0x24, +0xF6
	if (Team != nullptr && !baseDefense) {
		return 0;
	}
	if (GetCurrentMission() == Mission::Harvest) { // slot 97
		return 0;
	}
	if (GetThreatValue() == 0) {
		return 0;
	}
	int const gap = DistanceFrom3D(attacker) - GetWeaponRange(0); // 0x5F6360; slot 90
	int const threat = GetThreatValue() << 10;
	if (gap <= 0) {
		return threat;
	}
	// The first Speed is compared unsigned: a negative one passes, is read
	// again and then counts as 1.
	int time = 1;
	if (static_cast<unsigned>(GetDefaultSpeed()) <= 1) { // slot 227
		time = gap;
	} else {
		int const speed = GetDefaultSpeed();
		if (speed > 0) {
			time = gap / speed;
		}
	}
	if (time <= 1) {
		time = 1;
	}
	int const value = threat / time;
	return value <= 1 ? 1 : value;
}

// gamemd 0x4D4FC0 FootClass::Adjacent_Overpowerable_Building() const (?)
BuildingClass * FootClass::Adjacent_Overpowerable_Building() const
{
	for (unsigned direction = 0; direction < 8; ++direction) {
		CellStruct here{};
		CellStruct const * const where = GetMapCoords(&here); // slot 110 (+0x1B8)
		CellStruct const offset = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct cell{};
		cell.X = static_cast<short>(where->X + offset.X);
		cell.Y = static_cast<short>(where->Y + offset.Y);
		BuildingClass * const building = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding()); // 0x87F7E8, 0x5657A0; 0x47C520
		if (building != nullptr && building->Type->Overpowerable // +0x520, +0x1575
			&& building->GetOwningHouse() == GetOwningHouse()) { // slot 15 (+0x3C)
			return building;
		}
	}
	return nullptr;
}
