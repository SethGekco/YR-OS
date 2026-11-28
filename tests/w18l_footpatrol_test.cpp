// FootClass::Mission_Patrol (wave 18, lower range), on the small world of
// w10a_world.h. Expected values by hand from the disassembly of 0x4D4280.
// The foot's slots the mission asks (the guard range, the threat search,
// the target and destination, IsOnBridge, GetDestination, IsEngineer,
// ApproachTarget, EnterIdleMode, IsCloseEnough) are the test's doubles;
// the cells, GetCellAgain, NearByLocation and the path finder's estimate
// (AStarClass::AttemptPath) are the real ones. The estimate is never
// below the straight distance between the cells (the larger axis), so a
// threat nine cells off is out of a reach of 6 (guard range 0); with a
// guard range of 100 cells (reach 106) any path the world has is in
// reach. A bridge-head patrol point refused by NearByLocation (no
// bridges allowed) moves to a cell of the first ring around it; for a
// floating type no cell of the dry world will do, so the mission answers
// 60. Delays: Rate 0.25 for Patrol, 225 plus 0 to 2 from a copy of the
// scenario's generator.
// VERIFIES 0x4D4280
#include "w12n_common.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>

using namespace W12n;

namespace {

World * worldPointer = nullptr;

CellClass & At(int x, int y)
{
	return worldPointer->At(x, y);
}

CoordStruct CentreOf(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

int Delay()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return FPU::Ftol(FPU::Chop_Multiply(0.25, 900.0)) + copy.RandomRanged(0, 2);
}

// A foot whose slots the mission asks answer what the test sets and
// record what they are told.
class Patroller : public FakeFoot
{
public:
	explicit Patroller(AbstractType kind = AbstractType::Unit) : FakeFoot(kind) {}

	int GetGuardRange(int mode) const override
	{
		LastRangeMode = mode;
		return Range;
	}
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyEnemy) override
	{
		++ThreatsAsked;
		LastThreatKind = threat;
		LastThreatCoords = *coords;
		LastThreatOnlyEnemy = onlyEnemy;
		return Threat;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++DestinationsSet;
		LastDestinationSet = destination;
		LastDestinationUnknown = unknown;
		Destination = destination;
	}
	void SetTarget(AbstractClass * target) override
	{
		++TargetsSet;
		LastTargetSet = target;
		Target = target;
	}
	bool IsOnBridge(TechnoClass *) const override
	{
		++BridgeAsked;
		return OnBridge;
	}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = Location;
		return result;
	}
	bool IsEngineer() const override { return Engineer; }
	AbstractClass * ApproachTarget(bool unknown) override
	{
		++Approaches;
		LastApproachUnknown = unknown;
		if (DropOnApproach) {
			Target = nullptr;
		}
		return nullptr;
	}

	// The foot as each case starts it.
	void Reset(int x, int y, int status)
	{
		Location = CentreOf(x, y);
		MissionStatus = status;
		Target = nullptr;
		ArchiveTarget = nullptr;
		Destination = nullptr;
		unknown_5DC = nullptr;
		unknown_bool_430 = false;
		unknown_abstract_array_588.Clear();
		Locomotor = nullptr;
		Threat = nullptr;
		Range = 0;
		OnBridge = false;
		Engineer = false;
		DropOnApproach = false;
		CloseEnough = false;
		CloseEnoughAsked = 0;
		LastCloseEnoughTarget = nullptr;
		ThreatsAsked = 0;
		LastThreatKind = 0;
		LastThreatCoords = CoordStruct{-1, -1, -1};
		LastThreatOnlyEnemy = true;
		DestinationsSet = 0;
		LastDestinationSet = nullptr;
		LastDestinationUnknown = false;
		TargetsSet = 0;
		LastTargetSet = nullptr;
		EnterIdles = 0;
		LastEnterIdleInitial = true;
		LastEnterIdleUnused = false;
		Approaches = 0;
		LastApproachUnknown = true;
		LastRangeMode = -1;
		BridgeAsked = 0;
	}

	int Range = 0;
	AbstractClass * Threat = nullptr;
	bool OnBridge = false;
	bool Engineer = false;
	bool DropOnApproach = false;
	mutable int LastRangeMode = -1;
	mutable int BridgeAsked = 0;
	int ThreatsAsked = 0;
	unsigned LastThreatKind = 0;
	CoordStruct LastThreatCoords{};
	bool LastThreatOnlyEnemy = true;
	bool LastDestinationUnknown = false;
};

struct Scene
{
	Scene()
	{
		// The path finder's tables and each subzone's parent, as
		// w15l_clickwaypoint_test sets them up.
		AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
		AStarClass::Instance.AllocateLevelTables();
		for (int y = 1; y < World::Side - 1; ++y) {
			for (int x = 1; x < World::Side - 1; ++x) {
				LevelAndPassabilityStruct2 const & entry = worldPointer->SubEntry(x, y);
				for (int level = 0; level < 2; ++level) {
					MapClass::Instance.SubzoneTracking[level].Items[entry.word_0[level]].unknown_word_18 =
						static_cast<unsigned short>(entry.word_0[level + 1]);
				}
			}
		}
		house = new HouseClass; // kept: the executable's houses live on
		house->ArrayIndex = 0;
		enemy = new HouseClass;
		enemy->ArrayIndex = 1;
		type.SpeedType = 2; // walks the world's clear ground
		type.MovementZone = 0;
		type.Strength = 100;
		foot.TypePtr = &type;
		foot.Owner = house;
		foot.CurrentMission = Mission::Patrol;
		other.TypePtr = &type;
		other.Owner = enemy;
		other.Location = CentreOf(12, 12);
		buildingType.Strength = 100;
		building.TypePtr = &buildingType;
		savedRate = MissionControlClass::Array[static_cast<int>(Mission::Patrol)].Rate;
		MissionControlClass::Array[static_cast<int>(Mission::Patrol)].Rate = 0.25;
		savedRed = RulesClass::Instance->ConditionRed;
		RulesClass::Instance->ConditionRed = 0.25;
	}
	~Scene()
	{
		MissionControlClass::Array[static_cast<int>(Mission::Patrol)].Rate = savedRate;
		RulesClass::Instance->ConditionRed = savedRed;
	}

	HouseClass * house = nullptr;
	HouseClass * enemy = nullptr;
	UnitTypeClass type;
	UnitTypeClass buildingType;
	Patroller foot;
	Patroller other;
	Patroller building{AbstractType::Building};
	Motor motor;
	double savedRate = 0.0;
	double savedRed = 0.0;
};

void TestStepZero(Scene & s)
{
	Patroller & foot = s.foot;

	// No threat, no destination: idle, step 3.
	foot.Reset(3, 3, 0);
	CheckIs("0, no threat: 1", foot.Mission_Patrol(), 1);
	Check("0, no threat: the flag, the range asked with 2", foot.unknown_bool_430 && foot.LastRangeMode == 2);
	Check("0, no threat: the search around the foot", foot.ThreatsAsked == 1 && foot.LastThreatKind == 2
		&& foot.LastThreatCoords.X == 3 * 256 + 128 && foot.LastThreatCoords.Y == 3 * 256 + 128
		&& !foot.LastThreatOnlyEnemy);
	Check("0, no threat: idle, step 3", foot.EnterIdles == 1 && !foot.LastEnterIdleInitial && foot.LastEnterIdleUnused
		&& foot.MissionStatus == 3 && foot.TargetsSet == 0 && foot.DestinationsSet == 0);

	// Still on its way: it waits.
	foot.Reset(3, 3, 0);
	foot.Destination = &At(9, 9);
	s.motor.Moving = true;
	foot.Locomotor = &s.motor;
	int const delay = Delay();
	CheckIs("0, no threat, moving: the delay", foot.Mission_Patrol(), delay);
	Check("0, no threat, moving: no idle, step 0", foot.EnterIdles == 0 && foot.MissionStatus == 0);
	// Arrived (not moving), or no locomotor: idle.
	s.motor.Moving = false;
	CheckIs("0, no threat, stopped: 1", foot.Mission_Patrol(), 1);
	Check("0, no threat, stopped: idle", foot.EnterIdles == 1 && foot.MissionStatus == 3);
	if constexpr (Fixes::Enabled) {
		// FIX FootPatrolNoLocomotor: the executable raises E_POINTER.
		foot.Reset(3, 3, 0);
		foot.Destination = &At(9, 9);
		CheckIs("0, no locomotor: 1", foot.Mission_Patrol(), 1);
		Check("0, no locomotor: idle", foot.EnterIdles == 1 && foot.MissionStatus == 3);
	}

	// A threat nine cells off, out of the reach of 6.
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	CheckIs("0, far threat: 1", foot.Mission_Patrol(), 1);
	Check("0, far threat: asked if close enough, idle", foot.CloseEnoughAsked == 1
		&& foot.LastCloseEnoughTarget == &s.other && foot.EnterIdles == 1 && foot.TargetsSet == 0);

	// Close enough: the patrol begins.
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	int const begin = Delay();
	CheckIs("0, close: the delay", foot.Mission_Patrol(), begin);
	Check("0, close: the patrol point is the foot's cell", foot.unknown_5DC == &At(3, 3));
	Check("0, close: the archive target is the patrol point", foot.ArchiveTarget == &At(3, 3));
	Check("0, close: the destination cleared, the threat targeted, step 1", foot.DestinationsSet == 1
		&& foot.LastDestinationSet == nullptr && foot.LastDestinationUnknown && foot.Target == &s.other
		&& foot.MissionStatus == 1 && foot.EnterIdles == 0);

	// The archive target: the last queued entry, else the destination; a
	// set one is kept.
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	foot.unknown_abstract_array_588.AddItem(&At(5, 5));
	foot.unknown_abstract_array_588.AddItem(&At(6, 6));
	foot.Destination = &At(7, 7);
	foot.Mission_Patrol();
	Check("0, a queue: its last entry archived", foot.ArchiveTarget == &At(6, 6) && foot.Destination == nullptr);
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	foot.Destination = &At(7, 7);
	foot.Mission_Patrol();
	Check("0, a destination: archived", foot.ArchiveTarget == &At(7, 7));
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	foot.ArchiveTarget = &At(8, 8);
	foot.Mission_Patrol();
	Check("0, an archive target: kept", foot.ArchiveTarget == &At(8, 8));

	// Not close enough, but a path within the reach of 106.
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.Range = 100 * 256;
	foot.Mission_Patrol();
	Check("0, a path in reach: the patrol begins", foot.CloseEnoughAsked == 1 && foot.Target == &s.other
		&& foot.MissionStatus == 1);

	// A bridge head under a foot off the bridge: a cell of the first ring.
	At(3, 3).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	foot.Mission_Patrol();
	CellClass const * const moved = static_cast<CellClass *>(foot.unknown_5DC);
	Check("0, a bridge head: a cell beside", moved != nullptr && moved != &At(3, 3)
		&& std::abs(moved->MapCoords.X - 3) <= 1 && std::abs(moved->MapCoords.Y - 3) <= 1
		&& foot.ArchiveTarget == moved && foot.MissionStatus == 1);
	// On the bridge: the cell itself.
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	foot.OnBridge = true;
	foot.Mission_Patrol();
	Check("0, on the bridge: the foot's cell", foot.unknown_5DC == &At(3, 3) && foot.MissionStatus == 1);
	// A floating type finds no cell: 60, nothing else.
	s.type.SpeedType = 5;
	foot.Reset(3, 3, 0);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	CheckIs("0, no cell: 60", foot.Mission_Patrol(), 60);
	Check("0, no cell: no patrol point, nothing set", foot.unknown_5DC == nullptr && foot.ArchiveTarget == nullptr
		&& foot.TargetsSet == 0 && foot.DestinationsSet == 0 && foot.MissionStatus == 0);
	s.type.SpeedType = 2;
	At(3, 3).Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
}

// A foot in step 1, patrolling around (3, 3), standing at (x, y).
void Patrolling(Patroller & foot, int x, int y)
{
	foot.Reset(x, y, 1);
	foot.unknown_5DC = &At(3, 3);
}

void TestStepOne(Scene & s)
{
	Patroller & foot = s.foot;

	// A target close enough: approached.
	Patrolling(foot, 4, 4);
	foot.Target = &s.other;
	foot.CloseEnough = true;
	int const delay = Delay();
	CheckIs("1, a target: the delay", foot.Mission_Patrol(), delay);
	Check("1, a target: approached, step 1", foot.Approaches == 1 && !foot.LastApproachUnknown
		&& foot.MissionStatus == 1 && foot.ThreatsAsked == 0);
	// The approach leaves it without a target: back to the archive target.
	Patrolling(foot, 4, 4);
	foot.Target = &s.other;
	foot.CloseEnough = true;
	foot.DropOnApproach = true;
	foot.ArchiveTarget = &At(9, 9);
	CheckIs("1, target gone: 45", foot.Mission_Patrol(), 45);
	Check("1, target gone: to the archive target, step 0", foot.LastDestinationSet == &At(9, 9)
		&& foot.LastDestinationUnknown && foot.ArchiveTarget == nullptr && foot.unknown_5DC == nullptr
		&& foot.MissionStatus == 0);

	// An engineer leaves a friendly building above red (80 of 100 > 0.25),
	// finds nothing new and heads for the nearer place: the patrol point.
	Patrolling(foot, 4, 4);
	foot.Engineer = true;
	s.building.Owner = s.house;
	s.building.Health = 80;
	foot.Target = &s.building;
	foot.CloseEnough = true;
	foot.ArchiveTarget = &At(12, 12);
	CheckIs("1, engineer, healthy friend: 1", foot.Mission_Patrol(), 1);
	Check("1, engineer, healthy friend: dropped, not approached", foot.Approaches == 0 && foot.Target == nullptr
		&& foot.CloseEnoughAsked == 0);
	Check("1, engineer, healthy friend: a new search around the patrol point", foot.ThreatsAsked == 1
		&& foot.LastThreatKind == 2 && foot.LastThreatCoords.X == 3 * 256 + 128
		&& foot.LastThreatCoords.Y == 3 * 256 + 128);
	Check("1, engineer: step 2, to the nearer patrol point", foot.MissionStatus == 2
		&& foot.LastDestinationSet == &At(3, 3) && foot.ArchiveTarget == &At(12, 12));
	// At or below red, or an enemy's: approached.
	Patrolling(foot, 4, 4);
	foot.Engineer = true;
	s.building.Health = 25;
	foot.Target = &s.building;
	foot.CloseEnough = true;
	foot.Mission_Patrol();
	Check("1, engineer, red friend: approached", foot.Approaches == 1 && foot.Target == &s.building);
	Patrolling(foot, 4, 4);
	foot.Engineer = true;
	s.building.Health = 80;
	s.building.Owner = s.enemy;
	foot.Target = &s.building;
	foot.CloseEnough = true;
	foot.Mission_Patrol();
	Check("1, engineer, enemy: approached", foot.Approaches == 1 && foot.Target == &s.building);

	// A target out of reach: dropped, step 2; nearer the archive target
	// (12, 12) than the patrol point: there.
	Patrolling(foot, 11, 11);
	foot.Target = &s.other;
	foot.ArchiveTarget = &At(12, 12);
	CheckIs("1, out of reach: 1", foot.Mission_Patrol(), 1);
	Check("1, out of reach: asked, dropped, no new search", foot.CloseEnoughAsked == 1 && foot.Target == nullptr
		&& foot.LastTargetSet == nullptr && foot.ThreatsAsked == 0 && foot.Approaches == 0);
	Check("1, out of reach: step 2, to the nearer archive target", foot.MissionStatus == 2
		&& foot.LastDestinationSet == &At(12, 12) && foot.LastDestinationUnknown);
	// No archive target: idle in step 3.
	Patrolling(foot, 11, 11);
	foot.Target = &s.other;
	CheckIs("1, no archive target: 1", foot.Mission_Patrol(), 1);
	Check("1, no archive target: idle, step 3", foot.EnterIdles == 1 && foot.MissionStatus == 3
		&& foot.DestinationsSet == 0);

	// No target: a new threat close enough is taken on.
	Patrolling(foot, 4, 4);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	CheckIs("1, a new threat: 1", foot.Mission_Patrol(), 1);
	Check("1, a new threat: targeted, the destination cleared, step 1", foot.Target == &s.other
		&& foot.DestinationsSet == 1 && foot.LastDestinationSet == nullptr && foot.MissionStatus == 1);
	// Within the path's reach from the patrol point.
	Patrolling(foot, 4, 4);
	foot.Threat = &s.other;
	foot.Range = 100 * 256;
	foot.Mission_Patrol();
	Check("1, a new threat by path: targeted", foot.Target == &s.other && foot.MissionStatus == 1);
}

void TestStepsTwoThree(Scene & s)
{
	Patroller & foot = s.foot;

	// A threat around the patrol point: taken on, step 1.
	foot.Reset(8, 8, 2);
	foot.unknown_5DC = &At(3, 3);
	foot.Threat = &s.other;
	foot.CloseEnough = true;
	foot.Destination = &At(3, 3);
	int delay = Delay();
	CheckIs("2, a threat: the delay", foot.Mission_Patrol(), delay);
	Check("2, a threat: targeted, the destination cleared, step 1", foot.Target == &s.other
		&& foot.Destination == nullptr && foot.MissionStatus == 1 && foot.LastThreatCoords.X == 3 * 256 + 128);
	// None, still going: it waits.
	foot.Reset(8, 8, 2);
	foot.unknown_5DC = &At(3, 3);
	foot.Destination = &At(3, 3);
	foot.Threat = &s.other; // far, not close enough
	delay = Delay();
	CheckIs("2, on the way: the delay", foot.Mission_Patrol(), delay);
	Check("2, on the way: nothing changed", foot.MissionStatus == 2 && foot.TargetsSet == 0
		&& foot.DestinationsSet == 0);
	// Arrived: back to the archive target.
	foot.Reset(3, 3, 2);
	foot.unknown_5DC = &At(3, 3);
	foot.ArchiveTarget = &At(10, 10);
	delay = Delay();
	CheckIs("2, arrived: the delay", foot.Mission_Patrol(), delay);
	Check("2, arrived: the target cleared, to the archive target, step 0", foot.TargetsSet == 1
		&& foot.LastTargetSet == nullptr && foot.LastDestinationSet == &At(10, 10) && foot.ArchiveTarget == nullptr
		&& foot.unknown_5DC == nullptr && foot.MissionStatus == 0);
	// Arrived with no archive target: idle.
	foot.Reset(3, 3, 2);
	foot.unknown_5DC = &At(3, 3);
	CheckIs("2, arrived, no archive: 1", foot.Mission_Patrol(), 1);
	Check("2, arrived, no archive: idle, step 3", foot.EnterIdles == 1 && foot.MissionStatus == 3);

	// Step 3: a new destination restarts the patrol.
	foot.Reset(3, 3, 3);
	foot.Destination = &At(6, 6);
	CheckIs("3, a destination: 1", foot.Mission_Patrol(), 1);
	Check("3, a destination: step 0", foot.MissionStatus == 0 && foot.ThreatsAsked == 0);
	foot.Reset(3, 3, 3);
	delay = Delay();
	CheckIs("3, none: the delay", foot.Mission_Patrol(), delay);
	Check("3, none: step 3", foot.MissionStatus == 3);
	// Another step: the delay only.
	foot.Reset(3, 3, 7);
	delay = Delay();
	CheckIs("7: the delay", foot.Mission_Patrol(), delay);
	Check("7: nothing asked", foot.ThreatsAsked == 0 && foot.MissionStatus == 7 && foot.unknown_bool_430);
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	RulesClass::Instance = &theWorld.Rules;
	{
		Scene scene;
		TestStepZero(scene);
		TestStepOne(scene);
		TestStepsTwoThree(scene);
		scene.foot.Locomotor = nullptr;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_footpatrol: all passed\n");
	return 0;
}
