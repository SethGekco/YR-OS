// VERIFIES 0x4D31E0 (FootClass::FootClass(HouseClass*)),
// VERIFIES 0x4DC810 (FootClass::AssignPlanningPath),
// VERIFIES 0x4DBDA0 (FootClass::IsCloakable),
// VERIFIES 0x4DBA50 (FootClass::IsInSameZoneAs),
// VERIFIES 0x4DBFD0 (FootClass::vt_entry_4E0),
// VERIFIES 0x4DB9B0 (FootClass::TryEnterIdle),
// VERIFIES 0x522CB0 (InfantryClass::IsDying).
// Expected values worked out by hand from the pseudocode and the
// disassembly (the constructor's stores, the cdq / and 0xFF / add / sar 8
// lepton-to-cell sequence, the jump table of 0x522CB0).
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A foot built with an owner (FakeFoot's constructor takes the kind).
class OwnedFoot : public Concrete<FootClass>
{
public:
	explicit OwnedFoot(HouseClass * owner) : Concrete<FootClass>(owner) {}
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// A locomotor whose slot 32 answers what the test says.
class Mover : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override
	{
		++Asked;
		return Moving;
	}
	bool Moving = false;
	int Asked = 0;
};

// A foot whose slot 254 answers no weapon at all when told to.
class Armed : public FakeFoot
{
public:
	Armed() : FakeFoot(AbstractType::Unit) {}
	WeaponStruct * GetWeapon(int index) override
	{
		LastWeaponAsked = index;
		return NoWeapon ? nullptr : FakeFoot::GetWeapon(index);
	}
	bool NoWeapon = false;
	int LastWeaponAsked = -2;
};

// Something whose slot 19 answers a position and records who asked.
class Place : public FakeObject
{
public:
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		LastDocker = docker;
		*result = Where;
		return result;
	}
	CoordStruct Where{};
	mutable TechnoClass * LastDocker = nullptr;
};

// The vectors every constructed foot joins are cut back when a block ends.
// (Since wave 8b the destructor, 0x4D3590, takes a foot out of them itself;
// the trimming then finds nothing left to do.)
struct Trim
{
	int const Technos = TechnoClass::Array.Count;
	int const Feet = FootClass::Array.Count;
	int const Team = FootClass::NotifyInvalidTeam.Count;
	~Trim()
	{
		while (TechnoClass::Array.Count > Technos) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
		while (FootClass::Array.Count > Feet) {
			FootClass::Array.RemoveItem(FootClass::Array.Count - 1);
		}
		while (FootClass::NotifyInvalidTeam.Count > Team) {
			FootClass::NotifyInvalidTeam.RemoveItem(FootClass::NotifyInvalidTeam.Count - 1);
		}
	}
};

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	int const savedFrame = Unsorted::CurrentFrame;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;

	// The constructor
	{
		Trim const trim;
		Unsorted::CurrentFrame = 777;
		int const feet = FootClass::Array.Count;
		int const technos = TechnoClass::Array.Count;
		int const team = FootClass::NotifyInvalidTeam.Count;
		HouseClass * const owner = reinterpret_cast<HouseClass *>(0x4560);
		OwnedFoot foot(owner);

		Check("the owner goes to the techno layer", foot.Owner == owner && foot.InitialOwner == owner);
		Check("the Foot flag is set beside the lower layers' flags",
			(foot.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			&& (foot.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0);
		Check("joined FootClass::Array", FootClass::Array.Count == feet + 1 && FootClass::Array.Items[feet] == &foot);
		Check("joined TechnoClass::Array once", TechnoClass::Array.Count == technos + 1);
		Check("joined the team notification list",
			FootClass::NotifyInvalidTeam.Count == team + 1 && FootClass::NotifyInvalidTeam.Items[team] == &foot);

		Check("no planning path", foot.PlanningPathIdx == -1 && foot.WaypointIndex == 0
			&& foot.WaypointCell.X == 0 && foot.WaypointCell.Y == 0
			&& foot.WaypointNearbyAccessibleCellDelta.X == 0 && foot.WaypointNearbyAccessibleCellDelta.Y == 0);
		Check("no move sound", !foot.IsMoveSoundPlaying && foot.MoveSoundDelay == 0 && foot.WalkedFramesSoFar == 0);
		Check("the cells are (0, 0)", foot.CurrentMapCoords.X == 0 && foot.CurrentMapCoords.Y == 0
			&& foot.LastMapCoords.X == 0 && foot.LastMapCoords.Y == 0
			&& foot.LastFlightMapCoords.X == 0 && foot.LastFlightMapCoords.Y == 0
			&& foot.CurrentJumpjetMapCoords.X == 0 && foot.CurrentJumpjetMapCoords.Y == 0
			&& foot.CurrentTunnelCoords.X == 0 && foot.CurrentTunnelCoords.Y == 0 && foot.CurrentTunnelCoords.Z == 0);
		Check("speed: no percentage, a multiplier of one", foot.SpeedPercentage == 0.0 && foot.SpeedMultiplier == 1.0);
		Check("the two vectors are empty and grow by ten",
			foot.unknown_abstract_array_588.Count == 0 && foot.unknown_abstract_array_588.Capacity == 0
			&& foot.unknown_abstract_array_588.CapacityIncrement == 10
			&& foot.NavQueue.Count == 0 && foot.NavQueue.Capacity == 0 && foot.NavQueue.CapacityIncrement == 10);
		Check("nowhere to go", foot.Destination == nullptr && foot.LastDestination == nullptr && foot.unknown_5A0 == nullptr
			&& foot.MegaMission == Mission::None && foot.MegaDestination == nullptr && foot.MegaTarget == nullptr
			&& !foot.AttackMoveTargetHeld);
		Check("no team", foot.Team == nullptr && foot.NextTeamMember == nullptr && foot.unknown_5DC == 0);
		Check("no path: the first direction is -1, ten waits allowed", foot.PathDirections[0] == -1 && foot.PathWaitTimes == 10);
		Check("the four timers start now with nothing left",
			foot.PathDelayTimer.StartTime == 777 && foot.PathDelayTimer.TimeLeft == 0
			&& foot.unknown_timer_650.StartTime == 777 && foot.unknown_timer_650.TimeLeft == 0
			&& foot.SightTimer.StartTime == 777 && foot.SightTimer.TimeLeft == 0
			&& foot.BlockagePathTimer.StartTime == 777 && foot.BlockagePathTimer.TimeLeft == 0);
		Check("the paralysis timer as well", foot.ParalysisTimer.StartTime == 777 && foot.ParalysisTimer.TimeLeft == 0);
		Check("no locomotor, no tube", foot.Locomotor == nullptr && foot.TubeIndex == -1 && foot.TubeFaceIndex == 0);
		Check("the point at +0x678 is the zero position",
			foot.unknown_point3d_678.X == 0 && foot.unknown_point3d_678.Y == 0 && foot.unknown_point3d_678.Z == 0);
		Check("the idle flags are clear", !foot.ShouldScatterInNextIdle && !foot.IsScanLimited && !foot.IsInitiated
			&& !foot.ShouldScanForTarget && !foot.IsDeploying && !foot.IsFiring
			&& !foot.ShouldEnterAbsorber && !foot.ShouldEnterOccupiable && !foot.ShouldGarrisonStructure);
		Check("no parasite", foot.ParasiteEatingMe == nullptr && foot.ParasiteImUsing == nullptr
			&& foot.LastBeParasitedStartFrame == 0);
		Check("the locomotor flags are clear", !foot.IsAttackedByLocomotor && !foot.IsLetGoByLocomotor
			&& !foot.NavQueueLoops && !foot.IsCrushingSomething && !foot.IsWaitingBlockagePath && !foot.unknown_bool_6B8);
		Check("a new foot is frozen still", foot.FrozenStill);

		// A second one goes after the first, with no owner by default.
		Unsorted::CurrentFrame = 900;
		FakeFoot second(AbstractType::Infantry);
		Check("a default-built foot has no owner", second.Owner == nullptr
			&& (second.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0);
		Check("appended after the first", FootClass::Array.Count == feet + 2 && FootClass::Array.Items[feet + 1] == &second
			&& FootClass::NotifyInvalidTeam.Count == team + 2);
		Check("its timers start at its own frame", second.PathDelayTimer.StartTime == 900 && foot.PathDelayTimer.StartTime == 777);
	}
	Unsorted::CurrentFrame = savedFrame;

	// AssignPlanningPath
	{
		Trim const trim;
		static HouseClass player;
		static WaypointPathClass path(-1); // belongs to no slot
		WaypointClass points[3] = {
			{5 * 256 + 17, 9 * 256 + 255, 0},
			{-300, -1, 0},      // toward zero: -300 / 256 is -1, -1 / 256 is 0
			{-256, 70000, 0},   // -1 and 273
		};
		for (WaypointClass const & point : points) {
			path.Waypoints.AddItem(point);
		}
		WaypointPathClass * const savedPath = player.PlanningPaths[4];
		player.PlanningPaths[4] = &path;
		HouseClass::CurrentPlayer = &player;

		FakeFoot foot(AbstractType::Unit);
		foot.WaypointNearbyAccessibleCellDelta = CellStruct{3, 4};
		foot.AssignPlanningPath(4, 0);
		Check("the path and waypoint are remembered", foot.PlanningPathIdx == 4 && foot.WaypointIndex == 0);
		Check("the waypoint's cell", foot.WaypointCell.X == 5 && foot.WaypointCell.Y == 9);
		Check("the delta is cleared", foot.WaypointNearbyAccessibleCellDelta.X == 0 && foot.WaypointNearbyAccessibleCellDelta.Y == 0);

		foot.AssignPlanningPath(4, 1);
		Check("negative leptons round toward zero", foot.WaypointIndex == 1 && foot.WaypointCell.X == -1 && foot.WaypointCell.Y == 0);
		foot.AssignPlanningPath(4, 2);
		Check("a far waypoint", foot.WaypointIndex == 2 && foot.WaypointCell.X == -1 && foot.WaypointCell.Y == 273);

		foot.WaypointNearbyAccessibleCellDelta = CellStruct{1, 1};
		foot.AssignPlanningPath(-1, 2);
		Check("-1 forgets the path, the waypoint and the cell", foot.PlanningPathIdx == -1 && foot.WaypointIndex == 0
			&& foot.WaypointCell.X == 0 && foot.WaypointCell.Y == 0);
		Check("and clears the delta too", foot.WaypointNearbyAccessibleCellDelta.X == 0 && foot.WaypointNearbyAccessibleCellDelta.Y == 0);

		// Reached through the object slot (105).
		ObjectClass * const object = &foot;
		object->AssignPlanningPath(4, 0);
		Check("the override is in slot 105", foot.PlanningPathIdx == 4 && foot.WaypointCell.X == 5 && foot.WaypointCell.Y == 9);

		player.PlanningPaths[4] = savedPath;
		HouseClass::CurrentPlayer = savedPlayer;
	}

	// IsCloakable
	{
		Trim const trim;
		static UnitTypeClass type;
		FakeFoot foot(AbstractType::Unit);
		foot.TypePtr = &type;
		Mover mover;

		foot.Cloakable = false;
		type.CloakStop = true;
		foot.Locomotor = &mover;
		Check("not cloakable at all", !foot.FootClass::IsCloakable() && mover.Asked == 0);

		foot.Cloakable = true;
		type.CloakStop = false;
		mover.Moving = true;
		Check("without CloakStop the locomotor is not asked", foot.FootClass::IsCloakable() && mover.Asked == 0);

		type.CloakStop = true;
		Check("CloakStop: not while moving", !foot.FootClass::IsCloakable() && mover.Asked == 1);
		mover.Moving = false;
		Check("CloakStop: cloakable at rest", foot.FootClass::IsCloakable() && mover.Asked == 2);

		TechnoClass const * const techno = &foot;
		mover.Moving = true;
		Check("the override is in slot 162", !techno->IsCloakable());
		foot.Locomotor = nullptr;
		type.CloakStop = false;
	}

	// IsInSameZoneAs
	{
		Trim const trim;
		FakeFoot foot(AbstractType::Unit);
		Place place;

		place.Where = CoordStruct{5 * 256 + 17, 9 * 256 + 255, 444};
		foot.SameZone = true;
		Check("answers what the coordinate slot answers", foot.IsInSameZoneAs(&place) && foot.SameZoneAsked == 1);
		Check("asked with itself as the docker", place.LastDocker == &foot);
		Check("the centre of the cell at height 0", foot.LastSameZoneCoords.X == 5 * 256 + 128
			&& foot.LastSameZoneCoords.Y == 9 * 256 + 128 && foot.LastSameZoneCoords.Z == 0);

		foot.SameZone = false;
		place.Where = CoordStruct{-300, -1, 0};
		Check("a no is passed on", !foot.IsInSameZoneAs(&place) && foot.SameZoneAsked == 2);
		// -300 / 256 is -1 (toward zero): -256 + 128; -1 / 256 is 0: 128.
		Check("negative leptons round toward zero", foot.LastSameZoneCoords.X == -128 && foot.LastSameZoneCoords.Y == 128);
	}

	// vt_entry_4E0
	{
		Trim const trim;
		static UnitTypeClass type;
		static BuildingTypeClass deployed;
		Armed foot;
		foot.TypePtr = &type;

		type.TechLevel = 5;
		type.DeploysInto = nullptr;
		type.Speed = 14;
		Check("armed, buildable, fast: false", !foot.vt_entry_4E0() && foot.LastWeaponAsked == 0);
		type.Speed = 13;
		Check("a speed of 13 or less: true", foot.vt_entry_4E0());
		type.Speed = 14;
		type.DeploysInto = &deployed;
		Check("something that deploys: true", foot.vt_entry_4E0());
		type.DeploysInto = nullptr;
		type.TechLevel = -1;
		Check("a tech level of -1: true", foot.vt_entry_4E0());
		type.TechLevel = 5;
		foot.NoWeapon = true;
		Check("no first weapon: true", foot.vt_entry_4E0());
		foot.NoWeapon = false;
		Check("and false again", !foot.vt_entry_4E0());
	}

	// TryEnterIdle
	{
		Trim const trim;
		static BuildingTypeClass depotType;
		FakeFoot foot(AbstractType::Unit);
		FakeFoot other(AbstractType::Unit);
		FakeBuilding depot;
		depot.Type = &depotType;

		foot.EnterIdleResult = true;
		foot.Destination = &other;
		Check("a foot with a destination is not idle", !foot.TryEnterIdle() && foot.EnterIdles == 0);
		foot.Destination = nullptr;
		foot.Target = &other;
		Check("a foot with a target is not idle", !foot.TryEnterIdle() && foot.EnterIdles == 0);
		foot.Target = nullptr;

		foot.CurrentMission = Mission::Guard;
		Check("idle: the slot's answer comes back", foot.TryEnterIdle() && foot.EnterIdles == 1);
		Check("asked as (false, true)", !foot.LastEnterIdleInitial && foot.LastEnterIdleUnused);
		foot.EnterIdleResult = false;
		Check("a no comes back too", !foot.TryEnterIdle() && foot.EnterIdles == 2);

		// Entering a repair depot it is linked to: the second argument is false.
		foot.CurrentMission = Mission::Enter;
		Check("entering with no contact", !foot.TryEnterIdle() && foot.LastEnterIdleUnused);
		foot.RadioLinks.Items[0] = &other;
		Check("entering something that is no building", !foot.TryEnterIdle() && foot.LastEnterIdleUnused);
		foot.RadioLinks.Items[0] = &depot;
		depotType.UnitRepair = false;
		Check("entering a building that repairs nothing", !foot.TryEnterIdle() && foot.LastEnterIdleUnused);
		depotType.UnitRepair = true;
		Check("entering a repair depot", !foot.TryEnterIdle() && !foot.LastEnterIdleUnused && !foot.LastEnterIdleInitial);
		foot.CurrentMission = Mission::Guard;
		Check("at a repair depot on another mission", !foot.TryEnterIdle() && foot.LastEnterIdleUnused);
		Check("five more askings", foot.EnterIdles == 7);
		foot.RadioLinks.Items[0] = nullptr;
	}

	// InfantryClass::IsDying
	{
		Trim const trim;
		FakeInfantry infantry;
		// The sequences that count as dying, from the jump table: 11..15
		// (Die1..Die5), 20 and 21 (WetDie1, WetDie2), 34..36 (the three
		// AirDeath ones).
		bool allRight = true;
		for (int value = -1; value <= 45; ++value) {
			bool const expected = (value >= 11 && value <= 15) || value == 20 || value == 21 || (value >= 34 && value <= 36);
			infantry.SequenceAnim = static_cast<Sequence>(value);
			if (infantry.IsDying() != expected) {
				std::printf("FAIL IsDying for sequence %d\n", value);
				allRight = false;
			}
		}
		Check("IsDying over every sequence", allRight);
		infantry.SequenceAnim = Sequence::Die3;
		Check("Die3 by name", infantry.IsDying());
		infantry.SequenceAnim = Sequence::Ready;
		Check("Ready by name", !infantry.IsDying());
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
