// FootClass::ClickWaypoint (wave 15b, lower range).
// VERIFIES 0x4DC8C0
// Expected values worked out by hand from the pseudocode and the
// disassembly. The foot's mouse slots (MouseOverObject, MouseOverCell,
// ObjectClickedAction, CellClickedAction), GetDestination, IsOnBridge and
// IsCellOccupied are recorders; the map (zones, NearByLocation), the path
// finder's estimate (AStarClass::AttemptPath) and the house's planning
// paths are the real ones on the small world of w10a_world.h. The one
// non-zero NearByLocation answer relies on the ring order and frame pick
// w11u_nearby_test and w10m_base_test pin: a blocked start at frame 100
// gives the fifth cell of ring 1, one east and one north.
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "map/waypointpathclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// A foot whose mouse slots record what they are asked and answer what the
// test sets.
class Clicker : public FakeFoot
{
public:
	explicit Clicker(AbstractType kind = AbstractType::Unit) : FakeFoot(kind) {}

	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override
	{
		++ObjectQuestions;
		LastObjectAsked = object;
		LastObjectIgnoreForce = ignoreForce;
		return ObjectAction;
	}
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override
	{
		++CellQuestions;
		LastCellCheckFog = checkFog;
		LastCellIgnoreForce = ignoreForce;
		return Same(*cell, OtherActionCell.X, OtherActionCell.Y) ? OtherAction : CellAction;
	}
	bool ObjectClickedAction(int action, ObjectClass * target, bool unknown) override
	{
		++ObjectClicks;
		LastObjectAction = action;
		LastObjectTarget = target;
		LastObjectUnknown = unknown;
		FeedbackDuringClick = TechnoClass::MoveFeedback;
		PlanningDuringClick = unknown_bool_43A;
		return ClickResult;
	}
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown) override
	{
		++CellClicks;
		LastCellAction = action;
		LastCell = *cell;
		LastCell2 = *cell2;
		LastCellUnknown = unknown;
		FeedbackDuringClick = TechnoClass::MoveFeedback;
		PlanningDuringClick = unknown_bool_43A;
		return ClickResult;
	}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		LastDestinationDocker = docker;
		*result = Location;
		return result;
	}
	bool IsOnBridge(TechnoClass *) const override { return false; }
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass *, bool alt) const override
	{
		LastOccupiedCell = destination;
		LastOccupiedFacing = facing;
		LastOccupiedLevel = level;
		LastOccupiedAlt = alt;
		return Occupied;
	}

	void Forget()
	{
		ObjectQuestions = CellQuestions = ObjectClicks = CellClicks = 0;
		LastObjectAsked = nullptr;
		LastObjectTarget = nullptr;
		LastCell = LastCell2 = CellStruct{-9, -9};
		LastCellAction = LastObjectAction = -9;
		LastOccupiedCell = nullptr;
	}

	int ObjectAction = 5;
	int CellAction = 3;
	int OtherAction = 3;
	CellStruct OtherActionCell{-1, -1};
	bool ClickResult = true;
	int Occupied = 0;

	mutable int ObjectQuestions = 0;
	mutable ObjectClass const * LastObjectAsked = nullptr;
	mutable bool LastObjectIgnoreForce = false;
	mutable int CellQuestions = 0;
	mutable bool LastCellCheckFog = true;
	mutable bool LastCellIgnoreForce = false;
	int ObjectClicks = 0;
	int LastObjectAction = -9;
	ObjectClass * LastObjectTarget = nullptr;
	bool LastObjectUnknown = false;
	int CellClicks = 0;
	int LastCellAction = -9;
	CellStruct LastCell{-9, -9};
	CellStruct LastCell2{-9, -9};
	bool LastCellUnknown = false;
	bool FeedbackDuringClick = true;
	bool PlanningDuringClick = false;
	mutable TechnoClass * LastDestinationDocker = reinterpret_cast<TechnoClass *>(1);
	mutable CellClass * LastOccupiedCell = nullptr;
	mutable FacingType LastOccupiedFacing = FacingType(0);
	mutable int LastOccupiedLevel = -9;
	mutable bool LastOccupiedAlt = false;
};

struct Scene
{
	Scene()
	{
		AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
		AStarClass::Instance.AllocateLevelTables();
		// Each subzone's parent, the subzone a level up its cells are in
		// (the link the game's MapClass::RecalculateSubZones makes, which
		// the world's numbering leaves at 0), as w11l_findpath_test does:
		// the zone-level search keeps to the path a level up.
		for (int y = 1; y < World::Side - 1; ++y) {
			for (int x = 1; x < World::Side - 1; ++x) {
				LevelAndPassabilityStruct2 const & entry = world.SubEntry(x, y);
				for (int level = 0; level < 2; ++level) {
					MapClass::Instance.SubzoneTracking[level].Items[entry.word_0[level]].unknown_word_18 =
						static_cast<unsigned short>(entry.word_0[level + 1]);
				}
			}
		}
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 0;
		enemy = new HouseClass;
		enemy->ArrayIndex = 1;
		HouseClass::CurrentPlayer = player;
		player->PlanningPaths[4] = new WaypointPathClass(4);
		player->PlanningPaths[4]->Waypoints.AddItem(WaypointClass{3 * 256, 3 * 256, 0});
		player->PlanningPaths[4]->Waypoints.AddItem(WaypointClass{5 * 256 + 128, 5 * 256 + 200, 0});
		waypoint = &player->PlanningPaths[4]->Waypoints.Items[1];
		type.SpeedType = 2; // walks the world's clear ground
		type.MovementZone = 0;
		type.Strength = 100;
		type.Ammo = 5;
		foot.TypePtr = &type;
		foot.Location = CoordStruct{5 * 256 + 128, 8 * 256 + 128, 0};
	}

	// The foot as each case starts it: on a path it is about to forget,
	// the old delta given.
	void Start(int dx, int dy)
	{
		world.At(5, 5).FirstObject = nullptr;
		world.At(5, 5).OccupationFlags = 0;
		foot.Forget();
		foot.Kind = AbstractType::Unit;
		foot.ObjectAction = 5;
		foot.CellAction = 3;
		foot.OtherAction = 3;
		foot.OtherActionCell = CellStruct{-1, -1};
		foot.ClickResult = true;
		foot.Occupied = 0;
		foot.Health = 100;
		foot.Ammo = 5;
		foot.unknown_bool_430 = false;
		foot.unknown_bool_43A = false;
		foot.PlanningPathIdx = 7;
		foot.WaypointIndex = 9;
		foot.WaypointNearbyAccessibleCellDelta = CellStruct{static_cast<short>(dx), static_cast<short>(dy)};
		foot.WaypointCell = CellStruct{1, 1};
		TechnoClass::MoveFeedback = true;
	}

	bool Followed() const { return foot.PlanningPathIdx == 4 && foot.WaypointIndex == 1; }

	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	WaypointClass * waypoint = nullptr;
	UnitTypeClass type;
	Clicker foot;
};

void TestNoWaypoint(Scene & scene)
{
	Clicker & foot = scene.foot;
	scene.Start(1, 1);
	foot.unknown_bool_430 = true;
	Check("none: false", !foot.ClickWaypoint(nullptr));
	Check("none: nothing asked or clicked", foot.ObjectQuestions == 0 && foot.CellQuestions == 0 && foot.CellClicks == 0
		&& foot.ObjectClicks == 0);
	Check("none: the path forgotten", foot.PlanningPathIdx == -1 && foot.WaypointIndex == 0
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0) && Same(foot.WaypointCell, 0, 0));
	Check("none: the planning flag cleared", !foot.unknown_bool_43A);
	Check("none: the feedback switch untouched", TechnoClass::MoveFeedback);
}

void TestCells(Scene & scene)
{
	Clicker & foot = scene.foot;

	// No techno there, no delta: the waypoint's cell (rounded toward zero
	// from 5*256+128, 5*256+200).
	scene.Start(0, 0);
	foot.unknown_bool_430 = true;
	Check("cell: the click's answer", foot.ClickWaypoint(scene.waypoint));
	Check("cell: one click at the waypoint", foot.CellClicks == 1 && foot.ObjectClicks == 0 && Same(foot.LastCell, 5, 5)
		&& Same(foot.LastCell2, -1, -1) && foot.LastCellAction == 3 && foot.LastCellUnknown);
	Check("cell: asked twice, fog off, force ignored", foot.CellQuestions == 2 && !foot.LastCellCheckFog && foot.LastCellIgnoreForce
		&& foot.ObjectQuestions == 0);
	Check("cell: the path followed", scene.Followed() && Same(foot.WaypointCell, 5, 5)
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0));
	Check("cell: feedback off during the click, back on after", !foot.FeedbackDuringClick && TechnoClass::MoveFeedback);
	Check("cell: the planning flag set during the click, cleared after", foot.PlanningDuringClick && !foot.unknown_bool_43A);
	Check("cell: the occupation question", foot.LastOccupiedCell == &world.At(5, 5) && foot.LastOccupiedFacing == FacingType(-1)
		&& foot.LastOccupiedLevel == 0 && foot.LastOccupiedAlt);
	Check("cell: the destination asked with no docker", foot.LastDestinationDocker == nullptr);

	// Without +0x430 the planning flag is not set.
	scene.Start(0, 0);
	foot.ClickWaypoint(scene.waypoint);
	Check("cell: no planning flag without +0x430", !foot.PlanningDuringClick && !foot.unknown_bool_43A);

	// An old delta of one cell east: the same action there, free, one
	// zone, a path estimate of at most min(1 + 3, 5): the cell beside.
	scene.Start(1, 0);
	Check("old delta: true", foot.ClickWaypoint(scene.waypoint));
	Check("old delta: the click beside the waypoint", foot.CellClicks == 1 && Same(foot.LastCell, 6, 5) && foot.LastCellAction == 3);
	Check("old delta: the waypoint's cell is the one beside, the delta kept", Same(foot.WaypointCell, 6, 5)
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 1, 0) && scene.Followed());
	Check("old delta: the target's occupation asked", foot.LastOccupiedCell == &world.At(6, 5));

	// Another action there: the waypoint itself, the delta cleared.
	scene.Start(1, 0);
	foot.OtherActionCell = CellStruct{6, 5};
	foot.OtherAction = 4;
	Check("old delta, other action: true", foot.ClickWaypoint(scene.waypoint));
	Check("old delta, other action: the waypoint, with its own action", Same(foot.LastCell, 5, 5) && foot.LastCellAction == 3
		&& Same(foot.WaypointCell, 5, 5) && Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0));

	// Occupied there: the same.
	scene.Start(1, 0);
	foot.Occupied = 1;
	foot.ClickWaypoint(scene.waypoint);
	Check("old delta, occupied: the waypoint", Same(foot.LastCell, 5, 5) && Same(foot.WaypointCell, 5, 5)
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0));

	// Six cells east: the estimate is at least the straight distance, 6,
	// over the limit min(6 + 3, 5) = 5.
	scene.Start(6, 0);
	foot.ClickWaypoint(scene.waypoint);
	Check("old delta, far: the waypoint", foot.CellClicks == 1 && Same(foot.LastCell, 5, 5)
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0));

	// A click that fails forgets the path.
	scene.Start(1, 0);
	foot.ClickResult = false;
	Check("failed click: false", !foot.ClickWaypoint(scene.waypoint));
	Check("failed click: the path forgotten", foot.PlanningPathIdx == -1 && foot.WaypointIndex == 0
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0) && Same(foot.WaypointCell, 0, 0));

	// Feedback that was off stays off.
	scene.Start(0, 0);
	TechnoClass::MoveFeedback = false;
	foot.ClickWaypoint(scene.waypoint);
	Check("feedback off: stays off", !foot.FeedbackDuringClick && !TechnoClass::MoveFeedback);
	TechnoClass::MoveFeedback = true;
}

void TestTechnos(Scene & scene)
{
	Clicker & foot = scene.foot;
	BuildingTypeClass * const depotType = new BuildingTypeClass; // kept
	FakeBuilding building;
	building.Type = depotType;

	// An enemy's building: an attack-like action clicks the object.
	scene.Start(1, 0);
	building.Owner = scene.enemy;
	world.At(5, 5).FirstObject = &building;
	foot.ObjectAction = 5;
	Check("enemy: the object click's answer", foot.ClickWaypoint(scene.waypoint));
	Check("enemy: the object clicked with its action", foot.ObjectClicks == 1 && foot.CellClicks == 0
		&& foot.LastObjectTarget == &building && foot.LastObjectAction == 5 && foot.LastObjectUnknown);
	Check("enemy: asked twice, force ignored", foot.ObjectQuestions == 2 && foot.LastObjectAsked == &building
		&& foot.LastObjectIgnoreForce && foot.CellQuestions == 0);
	Check("enemy: the delta cleared, the waypoint's cell kept", Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0)
		&& Same(foot.WaypointCell, 5, 5) && scene.Followed());
	Check("enemy: feedback off during the click", !foot.FeedbackDuringClick && TechnoClass::MoveFeedback);

	// Actions 1, 2, 7 and 8 do not click an enemy: the nearest free cell
	// (the waypoint's own, free to move) replaces the old delta.
	for (int action : {1, 2, 7, 8}) {
		scene.Start(2, 0);
		world.At(5, 5).FirstObject = &building;
		foot.ObjectAction = action;
		foot.ClickWaypoint(scene.waypoint);
		Check("enemy, move-like action: a cell click at the waypoint", foot.ObjectClicks == 0 && foot.CellClicks == 1
			&& Same(foot.LastCell, 5, 5) && Same(foot.WaypointCell, 5, 5) && Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0));
	}

	// The waypoint's cell blocked: the search's place (one east, one
	// north) is the new delta, taken without the action or the path
	// estimate being compared.
	scene.Start(0, 0);
	world.At(5, 5).FirstObject = &building;
	world.At(5, 5).OccupationFlags = 1;
	foot.ObjectAction = 1;
	foot.OtherActionCell = CellStruct{6, 4};
	foot.OtherAction = 4;
	foot.ClickWaypoint(scene.waypoint);
	Check("blocked: the search's cell", foot.CellClicks == 1 && Same(foot.LastCell, 6, 4) && foot.LastCellAction == 3
		&& Same(foot.WaypointCell, 6, 4) && Same(foot.WaypointNearbyAccessibleCellDelta, 1, -1));

	// An ally's repair depot: a damaged vehicle clicks it.
	building.Owner = scene.player;
	depotType->UnitRepair = true;
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.Health = 50;
	foot.ClickWaypoint(scene.waypoint);
	Check("depot: a damaged vehicle clicks it", foot.ObjectClicks == 1 && foot.CellClicks == 0
		&& Same(foot.WaypointNearbyAccessibleCellDelta, 0, 0));

	// Not with actions 7 and 8.
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.Health = 50;
	foot.ObjectAction = 7;
	foot.ClickWaypoint(scene.waypoint);
	Check("depot, action 7: a cell click", foot.ObjectClicks == 0 && foot.CellClicks == 1 && Same(foot.LastCell, 5, 5));

	// Not at full health.
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.ClickWaypoint(scene.waypoint);
	Check("depot, healthy: a cell click", foot.ObjectClicks == 0 && foot.CellClicks == 1 && Same(foot.LastCell, 5, 5));

	// Not for infantry.
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.Kind = AbstractType::Infantry;
	foot.Health = 50;
	foot.ClickWaypoint(scene.waypoint);
	Check("depot, infantry: a cell click", foot.ObjectClicks == 0 && foot.CellClicks == 1);
	depotType->UnitRepair = false;

	// A reloading pad: short of ammunition clicks it, -1 does not.
	depotType->UnitReload = true;
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.Ammo = 2;
	foot.ClickWaypoint(scene.waypoint);
	Check("pad: short of ammunition clicks it", foot.ObjectClicks == 1 && foot.CellClicks == 0);
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.Ammo = -1;
	foot.ClickWaypoint(scene.waypoint);
	Check("pad: ammunition -1 does not", foot.ObjectClicks == 0 && foot.CellClicks == 1);
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &building;
	foot.ClickWaypoint(scene.waypoint);
	Check("pad: full ammunition does not", foot.ObjectClicks == 0 && foot.CellClicks == 1);
	depotType->UnitReload = false;

	// An ally's vehicle is never clicked.
	FakeFoot friendly(AbstractType::Unit);
	friendly.Owner = scene.player;
	scene.Start(1, 0);
	world.At(5, 5).FirstObject = &friendly;
	foot.Health = 50;
	foot.ClickWaypoint(scene.waypoint);
	Check("ally's vehicle: a cell click", foot.ObjectClicks == 0 && foot.CellClicks == 1 && Same(foot.LastCell, 5, 5)
		&& foot.ObjectQuestions == 1);

	world.At(5, 5).FirstObject = nullptr;
	world.At(5, 5).OccupationFlags = 0;
	Retire(building);
	friendly.Owner = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Scene scene;

	TestNoWaypoint(scene);
	TestCells(scene);
	TestTechnos(scene);

	HouseClass::CurrentPlayer = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
