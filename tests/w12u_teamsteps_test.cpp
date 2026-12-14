// TeamClass: the script steps of wave 12b (upper range) and the quarry
// table.
// VERIFIES 0x645BB0
// VERIFIES 0x6ED090
// VERIFIES 0x6ECCE0
// VERIFIES 0x6ED7E0
// VERIFIES 0x6EFC70
// VERIFIES 0x6EFE60
// VERIFIES 0x6F0130
// VERIFIES 0x6EE800
// VERIFIES 0x6EF700
// VERIFIES 0x6EFA10
// VERIFIES 0x6EE1B0
// VERIFIES 0x6EE1D0
// VERIFIES 0x6ED4D0
// VERIFIES 0x6EA0D0
//
// Expected values by hand from the pseudocode and the disassembly. The
// members are recorders (tests/fakes.h): SetTarget and SetDestination record
// and leave the fields alone; GreatestThreat (slot 241) is answered by the
// test's member. Fire_SW and SuperClass::ClickFire are the real ones (the
// latter since wave 13b): what they launch goes to SuperClass::Launch
// (0x6CC390, converted in wave 15a), seen by its effects (see
// TestSuperSteps). A weapon a step
// fires is charged (Charge: ready, its recharge timer run out) and the
// chronowarp is PostClick with the chronosphere as its PreDependent, as in
// the game's rules, so ClickFire launches both. The places the
// scout, gather and regroup steps move to are the real NearByLocation's
// answer for the cell worked out by hand (a model); which scout node and
// which random direction are the scenario's random numbers drawn again
// from a copy (a model).
#include "library/library.h"
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w15a_launchprobe.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "runtime/math.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/quarry.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

World * theWorld = nullptr;

// A team member whose greatest threat (slot 241) the test answers.
class Member : public FakeUnit
{
public:
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		++ThreatsAsked;
		LastThreat = threat;
		LastThreatCoords = *coords;
		LastOnlyEnemy = onlyTargetHouseEnemy;
		return Threat;
	}
	int ThreatsAsked = 0;
	unsigned LastThreat = 0xFFFFFFFFu;
	CoordStruct LastThreatCoords{-1, -1, -1};
	bool LastOnlyEnemy = false;
	AbstractClass * Threat = nullptr;
};

CoordStruct Center(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// The objects every test shares: never deleted.
struct Fixture
{
	Fixture()
	{
		me.ArrayIndex = 0;
		enemy.ArrayIndex = 1;
		me.Type = &country;
		enemy.Type = &country;
		follower->SpeedType = 2;
		follower->LeadershipRating = 1;
		leader->SpeedType = 2;
		leader->LeadershipRating = 5;
		force.CountEntries = 1;
		force.Entries[0] = TaskForceEntryStruct{2, follower};
		teamType.TaskForce = &force;
		script.Type = scriptType;
		script.CurrentMission = -1;
		for (int kind = 0; kind < 5; ++kind) {
			kinds[kind].Type = kind;
			kinds[kind].RechargeTime = 100;
			supers[kind].Type = &kinds[kind];
			supers[kind].Owner = &me;
			supers[kind].CustomChargeTime = -1;
			supers[kind].IsPresent = true;
		}
		// The chronowarp is aimed after the chronosphere (PostClick, its
		// PreDependent the sphere's place in me.Supers).
		kinds[4].PostClick = true;
		kinds[4].PreDependent = 3;
	}

	HouseTypeClass country;
	HouseClass me;
	HouseClass enemy;
	UnitTypeClass * follower = new UnitTypeClass;
	UnitTypeClass * leader = new UnitTypeClass;
	TaskForceClass force;
	TeamTypeClass teamType;
	ScriptTypeClass * scriptType = new ScriptTypeClass;
	ScriptClass script;
	SuperWeaponTypeClass kinds[5];
	SuperClass supers[5]{};
};

Fixture * fx = nullptr;

// A live, initiated member of `fx->me` at the centre of cell (x, y) that
// takes queued missions without starting them.
void Ready(Member & member, int x, int y, UnitTypeClass * type)
{
	member.Type = type;
	member.Owner = &fx->me;
	member.IsAlive = true;
	member.Health = 100;
	member.InLimbo = false;
	member.IsInitiated = true;
	member.Location = Center(x, y);
	member.Ready = false;
	member.CurrentMission = Mission::Guard;
	member.QueuedMission = Mission::None;
}

void Setup(TeamClass & team)
{
	team.Type = &fx->teamType;
	team.Owner = &fx->me;
	team.CurrentScript = &fx->script;
	team.StepCompleted = false;
}

void Link(TeamClass & team, std::initializer_list<Member *> members)
{
	FootClass ** next = &team.FirstUnit;
	team.TotalObjects = 0;
	for (Member * member : members) {
		*next = member;
		member->Team = &team;
		next = &member->NextTeamMember;
		++team.TotalObjects;
	}
	*next = nullptr;
}

void Unlink(TeamClass & team)
{
	for (FootClass * member = team.FirstUnit; member != nullptr;) {
		FootClass * const next = member->NextTeamMember;
		member->NextTeamMember = nullptr;
		member->Team = nullptr;
		member = next;
	}
	team.FirstUnit = nullptr;
}

ScriptActionNode Node(int action, int argument)
{
	ScriptActionNode node;
	node.Action = action;
	node.Argument = argument;
	return node;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// --- 0x645BB0 ---------------------------------------------------------------

void TestQuarry()
{
	unsigned const expected[13] = {0, 0, 0x20, 0x40, 0x8, 0x10, 0x1000, 0x2000, 0, 0x800, 0x8000, 0x10000, 0};
	bool all = true;
	for (int quarry = 0; quarry < 13; ++quarry) {
		all = all && QuarryToThreat(quarry) == expected[quarry];
	}
	Check("quarry: the table, 1 and 8 and past 11 none", all);
	Check("quarry: a negative quarry, none", QuarryToThreat(-1) == 0);
}

// --- 0x6ED090 ---------------------------------------------------------------

void TestAttackQuarry()
{
	World & world = *theWorld;
	Member a;
	Member b;
	CellClass * const cell = &world.At(8, 8);
	ScriptActionNode node = Node(0, 5);
	fx->teamType.OnlyTargetHouseEnemy = true;
	{
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.Threat = cell;
		Link(team, {&a, &b});
		team.Step_AttackQuarry(&node, true);
		Check("attack quarry: the leader asked once, vehicles (0x10), from where it stands, the enemy only",
			b.ThreatsAsked == 1 && a.ThreatsAsked == 0 && b.LastThreat == 0x10 && Same(b.LastThreatCoords, b.Location)
				&& b.LastOnlyEnemy);
		Check("attack quarry: the threat is the target", team.QueuedFocus == cell && team.Focus == cell);
		Check("attack quarry: members needing no ammunition: not done", !team.StepCompleted);
		Check("attack quarry: the team attacks", a.LastTargetSet == cell && b.LastTargetSet == cell
			&& a.QueuedMission == Mission::Attack);
		Unlink(team);
	}
	{
		// A queued focus already: nobody is asked.
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.ThreatsAsked = 0;
		Link(team, {&a, &b});
		team.QueuedFocus = cell;
		team.Step_AttackQuarry(&node, false);
		Check("attack quarry: with a queued focus nobody is asked, not done", b.ThreatsAsked == 0 && !team.StepCompleted);
		Unlink(team);
	}
	{
		// No threat: done.
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.Threat = nullptr;
		Link(team, {&a, &b});
		team.Step_AttackQuarry(&node, true);
		Check("attack quarry: no threat: done", team.QueuedFocus == nullptr && team.StepCompleted);
		Unlink(team);
	}
	{
		// Members that need ammunition and have none: done.
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.Threat = cell;
		fx->follower->Ammo = 1;
		fx->leader->Ammo = 1;
		a.Ammo = 0;
		b.Ammo = 0;
		Link(team, {&a, &b});
		team.Step_AttackQuarry(&node, true);
		Check("attack quarry: nobody with ammunition: target taken, done", team.QueuedFocus == cell && team.StepCompleted);
		b.Ammo = 2;
		team.StepCompleted = false;
		team.Step_AttackQuarry(&node, false);
		Check("attack quarry: one with ammunition: not done", !team.StepCompleted);
		fx->follower->Ammo = 0;
		fx->leader->Ammo = 0;
		Unlink(team);
	}
	{
		// No members: done.
		TeamClass team;
		Setup(team);
		team.Step_AttackQuarry(&node, true);
		Check("attack quarry: no members: done", team.StepCompleted);
	}
	fx->teamType.OnlyTargetHouseEnemy = false;
}

// --- 0x6ECCE0 ---------------------------------------------------------------

void TestPatrol()
{
	World & world = *theWorld;
	CellStruct const savedWaypoint = world.Scenario.Waypoints[3];
	world.Scenario.Waypoints[3] = CellStruct{9, 9};
	CellClass * const waypoint = &world.At(9, 9);
	ScriptActionNode node = Node(16, 3);
	Member a;
	Member b;
	Member enemy;
	Ready(enemy, 10, 9, fx->follower);
	enemy.Owner = &fx->enemy;
	int const savedFrame = Unsorted::CurrentFrame;

	// Frame 101: no scan (PatrolScan 0.016: Ftol(14.4) = 14 frames). The
	// waypoint is the target, a cell: the team moves.
	world.Rules.PatrolScan = 0.016;
	Unsorted::CurrentFrame = 101;
	{
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.Threat = &enemy;
		Link(team, {&a, &b});
		team.Step_PatrolToWaypoint(&node, true);
		Check("patrol: the waypoint is the target", team.QueuedFocus == waypoint && team.Focus == waypoint);
		Check("patrol: no scan off the period", b.ThreatsAsked == 0);
		Check("patrol: moving to it", a.LastDestinationSet == waypoint && b.LastDestinationSet == waypoint
			&& a.TargetsSet == 0);

		// Frame 112: the leader scans for any threat (1) from where it
		// stands, not only the enemy's; the threat, an object, is attacked.
		Unsorted::CurrentFrame = 112;
		team.Step_PatrolToWaypoint(&node, false);
		Check("patrol: the leader scans on the period", b.ThreatsAsked == 1 && a.ThreatsAsked == 0 && b.LastThreat == 1
			&& Same(b.LastThreatCoords, b.Location) && !b.LastOnlyEnemy);
		Check("patrol: the threat is the target", team.QueuedFocus == &enemy && team.Focus == &enemy);
		Check("patrol: attacking it", a.LastTargetSet == &enemy && b.LastTargetSet == &enemy);
		Unlink(team);
	}
	{
		// A scan without a threat: the waypoint focus stays.
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.Threat = nullptr;
		b.ThreatsAsked = 0;
		Link(team, {&a, &b});
		Unsorted::CurrentFrame = 112;
		team.Step_PatrolToWaypoint(&node, true);
		Check("patrol: no threat, the waypoint stays", b.ThreatsAsked == 1 && team.QueuedFocus == waypoint
			&& team.Focus == waypoint);
		// Another focus: the target goes.
		team.Focus = &world.At(8, 8);
		team.Step_PatrolToWaypoint(&node, false);
		Check("patrol: no threat, another focus: no target", b.ThreatsAsked == 2 && team.QueuedFocus == nullptr);
		Unlink(team);
	}
	{
		// Without a focus the waypoint is the target again, unless the
		// step's argument is 702 or more.
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Link(team, {&a});
		Unsorted::CurrentFrame = 101;
		team.Step_PatrolToWaypoint(&node, false);
		Check("patrol: no focus, a step argument of 0: the waypoint", team.QueuedFocus == waypoint);
		ScriptTypeClass * const type = fx->scriptType;
		ScriptActionNode const savedAction = type->ScriptActions[0];
		int const savedCount = type->ActionsCount;
		type->ScriptActions[0] = Node(16, 702);
		type->ActionsCount = 1;
		fx->script.CurrentMission = 0;
		TeamClass other;
		Setup(other);
		Link(other, {&a});
		other.Step_PatrolToWaypoint(&node, false);
		Check("patrol: no focus, a step argument of 702: no target", other.QueuedFocus == nullptr);
		fx->script.CurrentMission = -1;
		type->ScriptActions[0] = savedAction;
		type->ActionsCount = savedCount;
		Unlink(other);
	}
	world.Rules.PatrolScan = 0.0;
	Unsorted::CurrentFrame = savedFrame;
	world.Scenario.Waypoints[3] = savedWaypoint;
}

// --- 0x6ED7E0 ---------------------------------------------------------------

void TestDoMission()
{
	World & world = *theWorld;
	world.Rules.Stray = 512;
	CellClass * const spawn = &world.At(6, 6);
	ScriptActionNode hunt = Node(11, static_cast<int>(Mission::Hunt));
	{
		Member a;
		Member b;
		// An idle member takes the mission; one already on it is left.
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->follower);
		b.CurrentMission = Mission::Hunt;
		a.ArchiveTarget = &world.At(1, 1);
		Link(team, {&a, &b});
		team.Step_DoMission(&hunt, true);
		Check("do mission: queued", a.QueuedMission == Mission::Hunt);
		Check("do mission: target, destination and archive target dropped", a.TargetsSet == 1 && a.LastTargetSet == nullptr
			&& a.DestinationsSet == 1 && a.LastDestinationSet == nullptr && a.ArchiveTarget == nullptr);
		Check("do mission: one on it is left alone", b.QueuedMission == Mission::None && b.TargetsSet == 0
			&& b.DestinationsSet == 0);
		Check("do mission: never done", !team.StepCompleted);
		Unlink(team);
	}
	{
		Member a;
		Member b;
		// A Guard step leaves an unloading member alone; a member with a
		// target or a destination is left too.
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->follower);
		a.CurrentMission = Mission::Unload;
		b.Target = &world.At(2, 9);
		Link(team, {&a, &b});
		ScriptActionNode guard = Node(11, static_cast<int>(Mission::Guard));
		team.Step_DoMission(&guard, true);
		Check("do mission: guard leaves an unloading member", a.QueuedMission == Mission::None && a.TargetsSet == 0);
		Check("do mission: a member with a target is left", b.QueuedMission == Mission::None && b.TargetsSet == 0);
		b.Target = nullptr;
		b.Destination = &world.At(2, 9);
		team.Step_DoMission(&hunt, true);
		Check("do mission: a member with a destination is left", b.QueuedMission == Mission::None && b.DestinationsSet == 0);
		Check("do mission: the unloading one takes another mission", a.QueuedMission == Mission::Hunt);
		b.Destination = nullptr;
		Unlink(team);
	}
	{
		Member a;
		Member b;
		// Farther than twice the stray distance (1,024): back to the spawn
		// cell, then to the cell sub_4DA020 gives for it (the same cell).
		// Not for Area_Guard.
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 11, 6, fx->follower);  // 1,280 away
		Ready(b, 9, 6, fx->follower);   // 768 away
		Link(team, {&a, &b});
		team.Step_DoMission(&hunt, true);
		Check("do mission: far: sent back twice, moving", a.QueuedMission == Mission::Move && a.DestinationsSet == 2
			&& a.LastDestinationSet == spawn && a.TargetsSet == 0);
		Check("do mission: near enough: the mission", b.QueuedMission == Mission::Hunt);
		Ready(a, 11, 6, fx->follower);
		a.DestinationsSet = 0;
		ScriptActionNode area = Node(11, static_cast<int>(Mission::Area_Guard));
		team.Step_DoMission(&area, true);
		Check("do mission: far, Area_Guard: the mission", a.QueuedMission == Mission::Area_Guard && a.DestinationsSet == 1
			&& a.LastDestinationSet == nullptr);
		Unlink(team);
	}
	{
		Member a;
		Member b;
		// Stragglers: one within the stray distance is initiated and takes
		// the mission; one beyond it is sent to the spawn cell.
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 7, 6, fx->follower);   // 256 away
		Ready(b, 9, 6, fx->follower);   // 768 away
		a.IsInitiated = false;
		b.IsInitiated = false;
		a.DestinationsSet = 0;
		b.DestinationsSet = 0;
		Link(team, {&a, &b});
		team.Step_DoMission(&hunt, true);
		Check("do mission: a near straggler joins and takes the mission", a.IsInitiated && a.QueuedMission == Mission::Hunt);
		Check("do mission: a far straggler gathers", !b.IsInitiated && b.QueuedMission == Mission::Move
			&& b.DestinationsSet == 1 && b.LastDestinationSet == spawn);
		Unlink(team);
	}
	world.Rules.Stray = 0;
}

// --- 0x6EFC70, 0x6EFE60, 0x6F0130 -------------------------------------------

// What the steps launch is read off the launches' effects: the curtain
// (kind 1) and the warp (kind 4) leave radar events of kind 13 at their
// cells (the warp's first one at the sphere's cell, which Fire_SW copies to
// it from the sphere: so a warp event there means the sphere went first),
// the storm (kind 2) books a storm at its cell, the sphere (kind 3) notes
// its cell in ChronoMapCoords. The house is not the player at this
// computer (Unsorted::CurrentSWType, 99 here, is left alone). The members
// stand in no cell, so the curtain and the warp find nobody to act on.
bool SphereAt(SuperClass const & super, int x, int y)
{
	return super.ChronoMapCoords.X == x && super.ChronoMapCoords.Y == y;
}

// The cells of the radar events made since `radar` was cleared, in order.
bool EventsAre(W15aLaunch::Radar const & radar, std::initializer_list<CellStruct> cells)
{
	std::vector<CellStruct> const events = radar.Cells();
	if (events.size() != cells.size()) {
		return false;
	}
	std::size_t i = 0;
	for (CellStruct const & cell : cells) {
		if (events[i].X != cell.X || events[i].Y != cell.Y) {
			return false;
		}
		++i;
	}
	return true;
}

// Nothing launched since the weapons were reset and `radar` cleared.
bool NothingFired(W15aLaunch::Radar const & radar)
{
	return radar.Cells().empty() && SphereAt(fx->supers[3], -9, -9) && SphereAt(fx->supers[4], -9, -9)
		&& W15aLaunch::Storm::At(-9, -9, nullptr) && Unsorted::CurrentSWType == 99;
}

void ResetSupers()
{
	for (SuperClass & super : fx->supers) {
		super.IsPresent = true;
		super.IsReady = false;
		super.RechargeTimer.StartTime = -1;
		super.RechargeTimer.TimeLeft = 0;
		super.ChronoMapCoords = CellStruct{-9, -9}; // no sphere launched
	}
	W15aLaunch::Storm::Reset();
	fx->me.PowerOutput = 0;
	fx->me.PowerDrain = 0;
}

// Ready and charged (the recharge timer running, StartTime not -1, and
// run out), as ClickFire wants a weapon it launches.
void Charge(SuperClass & super)
{
	super.IsReady = true;
	super.RechargeTimer.StartTime = 0;
	super.RechargeTimer.TimeLeft = 0;
}

void TestSuperSteps()
{
	World & world = *theWorld;
	W15aLaunch::Anims anims;
	W15aLaunch::Storm storm;
	W15aLaunch::Radar radar;
	Unsorted::CurrentSWType = 99; // no weapon aimed by the player
	HouseClass & me = fx->me;
	for (SuperClass & super : fx->supers) {
		me.Supers.AddItem(&super);
	}
	float const savedPercent = world.Rules.AIMinorSuperReadyPercent;
	world.Rules.AIMinorSuperReadyPercent = 0.25f;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 101;
	ScriptActionNode node = Node(0, 0);
	Member a;
	Member b;
	CellClass * const spawn = &world.At(6, 7);

	// Iron curtain: ready, full power: fired at the spawn cell, by its
	// kind (1) as the index, which here is its place too.
	ResetSupers();
	{
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 6, 6, fx->follower);
		Link(team, {&a});
		Charge(fx->supers[1]);
		team.Step_IronCurtainMe(&node, true);
		Check("curtain: fired at the spawn cell, done", EventsAre(radar, {{6, 7}}) && !fx->supers[1].IsReady
			&& Unsorted::CurrentSWType == 99 && team.StepCompleted);

		// Quirk: the kind is the index. The curtain's place taken by
		// another weapon fires that one.
		radar.Clear();
		team.StepCompleted = false;
		std::swap(me.Supers.Items[1], me.Supers.Items[2]);
		Charge(fx->supers[1]); // the curtain ready again (the launch above used it up)
		Charge(fx->supers[2]);
		team.Step_IronCurtainMe(&node, true);
		Check("curtain: the kind as the index fires what is there", W15aLaunch::Storm::At(6, 7, &me)
			&& radar.Cells().empty() && fx->supers[1].IsReady && !fx->supers[2].IsReady);
		std::swap(me.Supers.Items[1], me.Supers.Items[2]);
		fx->supers[2].IsReady = false;
		W15aLaunch::Storm::Reset();

		// Low power: not fired; 30 of 100 frames left (0.3 > 0.75? no):
		// waiting.
		radar.Clear();
		team.StepCompleted = false;
		me.PowerOutput = 50;
		me.PowerDrain = 100;
		fx->supers[1].RechargeTimer.StartTime = 100;
		fx->supers[1].RechargeTimer.TimeLeft = 31; // 31 - 1 frame = 30 left
		team.Step_IronCurtainMe(&node, false);
		Check("curtain: low power: not fired, waiting", NothingFired(radar) && !team.StepCompleted);
		// 80 left: 0.8 > 0.75: done.
		fx->supers[1].RechargeTimer.TimeLeft = 81;
		team.Step_IronCurtainMe(&node, false);
		Check("curtain: 80 of 100 left: done", NothingFired(radar) && team.StepCompleted);
		// Exactly 0.75 left is still waiting.
		team.StepCompleted = false;
		fx->supers[1].RechargeTimer.TimeLeft = 76;
		team.Step_IronCurtainMe(&node, false);
		Check("curtain: 75 of 100 left: waiting", !team.StepCompleted);
		// Not ready and not present: done.
		fx->supers[1].IsReady = false;
		fx->supers[1].IsPresent = false;
		me.PowerOutput = 0;
		me.PowerDrain = 0;
		team.Step_IronCurtainMe(&node, false);
		Check("curtain: not present: done", NothingFired(radar) && team.StepCompleted);
		Unlink(team);
	}
	{
		// No curtain among the weapons, or no members: done.
		ResetSupers();
		TeamClass team;
		Setup(team);
		team.Step_IronCurtainMe(&node, true);
		Check("curtain: no members: done", team.StepCompleted);
		team.StepCompleted = false;
		Ready(a, 6, 6, fx->follower);
		Link(team, {&a});
		fx->kinds[1].Type = 9;
		team.Step_IronCurtainMe(&node, true);
		Check("curtain: no curtain: done", team.StepCompleted && NothingFired(radar));
		fx->kinds[1].Type = 1;
		Unlink(team);
	}

	// Chronoshift to the leader's threat (quarry 5, the enemy only): the
	// sphere (kind 3) at the spawn cell, the warp (kind 4) at the threat.
	ResetSupers();
	radar.Clear();
	Member target;
	Ready(target, 10, 4, fx->follower);
	target.Owner = &fx->enemy;
	fx->teamType.OnlyTargetHouseEnemy = true;
	{
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		b.Threat = &target;
		b.ThreatsAsked = 0;
		Link(team, {&a, &b});
		Charge(fx->supers[3]);
		ScriptActionNode quarry = Node(0, 5);
		team.Step_ChronoshiftToTarget(&quarry, true);
		Check("chrono target: the leader asked for vehicles, the enemy only", b.ThreatsAsked == 1 && b.LastThreat == 0x10
			&& b.LastOnlyEnemy && Same(b.LastThreatCoords, b.Location));
		Check("chrono target: sphere at the spawn cell, warp at the target", SphereAt(fx->supers[3], 6, 7)
			&& SphereAt(fx->supers[4], 6, 7) && EventsAre(radar, {{6, 7}, {10, 4}}));
		Check("chrono target: the target is the team's, done", team.QueuedFocus == &target && team.StepCompleted);

		// No threat: nothing fired, done all the same (the sphere charged
		// again: the launch above used it up).
		radar.Clear();
		fx->supers[3].ChronoMapCoords = CellStruct{-9, -9};
		fx->supers[4].ChronoMapCoords = CellStruct{-9, -9};
		Charge(fx->supers[3]);
		team.StepCompleted = false;
		b.Threat = nullptr;
		team.QueuedFocus = nullptr;
		team.Step_ChronoshiftToTarget(&quarry, true);
		Check("chrono target: no threat: nothing fired, done", NothingFired(radar) && team.StepCompleted);

		// Without a warp: done at once.
		team.StepCompleted = false;
		fx->kinds[4].Type = 9;
		b.ThreatsAsked = 0;
		team.Step_ChronoshiftToTarget(&quarry, true);
		Check("chrono target: no warp: done, nobody asked", team.StepCompleted && b.ThreatsAsked == 0);
		fx->kinds[4].Type = 4;

		// The sphere charging, 10 of 100 left: waiting.
		team.StepCompleted = false;
		fx->supers[3].IsReady = false;
		fx->supers[3].RechargeTimer.StartTime = -1;
		fx->supers[3].RechargeTimer.TimeLeft = 10;
		team.Step_ChronoshiftToTarget(&quarry, true);
		Check("chrono target: charging: waiting", !team.StepCompleted && NothingFired(radar));
		Unlink(team);
	}

	// Chronoshift to a building: BuildingType 0, mode 2 (nearest), of the
	// leader's enemy (EnemyHouseIndex 1).
	ResetSupers();
	radar.Clear();
	{
		static BuildingTypeClass * yardType = new BuildingTypeClass;
		BuildingTypeClass * types[1] = {yardType};
		LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, types, 1);
		HouseClass * houses[2] = {&fx->me, &fx->enemy};
		HouseClass ** const savedHouses = HouseClass::ArrayItems;
		int const savedHouseCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 2;
		static FakeBuilding * yard = new FakeBuilding;
		yard->Type = yardType;
		yard->Owner = &fx->enemy;
		yard->IsAlive = true;
		yard->Health = 100;
		yard->InLimbo = false;
		yard->Location = Center(12, 9);
		BuildingClass * buildings[1] = {yard};
		LentArray<BuildingClass *> lentBuildings(BuildingClass::Array, buildings, 1);
		fx->me.EnemyHouseIndex = 1;
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		Link(team, {&a, &b});
		Charge(fx->supers[3]);
		ScriptActionNode building = Node(0, 0x20000);
		team.Step_ChronoshiftToBuilding(&building, true);
		Check("chrono building: sphere at the spawn cell, warp at the building", SphereAt(fx->supers[3], 6, 7)
			&& SphereAt(fx->supers[4], 6, 7) && EventsAre(radar, {{6, 7}, {12, 9}}));
		Check("chrono building: the building is the target, done", team.QueuedFocus == yard && team.StepCompleted);

		// No building of the type: nothing fired, done (the sphere charged
		// again).
		radar.Clear();
		fx->supers[3].ChronoMapCoords = CellStruct{-9, -9};
		fx->supers[4].ChronoMapCoords = CellStruct{-9, -9};
		Charge(fx->supers[3]);
		team.StepCompleted = false;
		team.QueuedFocus = nullptr;
		yard->Type = nullptr;
		team.Step_ChronoshiftToBuilding(&building, true);
		Check("chrono building: none found: nothing fired, done", NothingFired(radar) && team.StepCompleted);
		yard->Type = yardType;
		fx->me.EnemyHouseIndex = -1;
		HouseClass::ArrayItems = savedHouses;
		HouseClass::ArrayCount = savedHouseCount;
		Unlink(team);
	}

	fx->teamType.OnlyTargetHouseEnemy = false;
	me.Supers.Clear();
	for (SuperClass & super : fx->supers) {
		W15aLaunch::Anims::Forget(super);
	}
	Unsorted::CurrentSWType = -1;
	world.Rules.AIMinorSuperReadyPercent = savedPercent;
	Unsorted::CurrentFrame = savedFrame;
}

// --- 0x6EE800, 0x6EF700, 0x6EFA10 -------------------------------------------

// The cell the real NearByLocation gives near `cell` for SpeedType 2 with
// `space` cells of room (the scout step asks for 1, gather and regroup
// for 3).
CellClass * Place_Near(CellStruct cell, int space)
{
	CellStruct result;
	CellStruct const place = *MapClass::Instance.NearByLocation(result, cell, 2, -1, static_cast<MovementZone>(0), false,
		space, space, false, false, false, true, CellStruct{0, 0}, false, false);
	return MapClass::Instance.GetCellAt(place);
}

// Whether `cell` is within two cells of `hand` (so a place the steps and
// the model agree on is not the zero cell of a failed search).
bool Close_To(AbstractClass * focus, CellStruct hand)
{
	if (focus == nullptr || focus->WhatAmI() != AbstractType::Cell) {
		return false;
	}
	CellStruct const at = static_cast<CellClass *>(focus)->MapCoords;
	return std::abs(at.X - hand.X) <= 2 && std::abs(at.Y - hand.Y) <= 2;
}

FakeBuilding * Building_Of(HouseClass * owner, int x, int y)
{
	FakeBuilding * const building = new FakeBuilding;
	building->Owner = owner;
	building->IsAlive = true;
	building->Health = 100;
	building->InLimbo = false;
	building->Location = Center(x, y);
	return building;
}

void TestScout()
{
	World & world = *theWorld;
	HouseClass & me = fx->me;
	HouseClass third;
	third.Type = &fx->country;
	third.ArrayIndex = 2;
	static FakeBuilding * theirs = Building_Of(&third, 12, 9);
	BuildingClass * buildings[1] = {theirs};
	LentArray<BuildingClass *> lent(BuildingClass::Array, buildings, 1);
	me.ScoutNodes.AddItem(ScoutStruct{&fx->enemy, true});
	me.ScoutNodes.AddItem(ScoutStruct{&third, false});
	ScriptActionNode node = Node(48, 0);
	Member a;
	Member b;
	TeamClass team;
	Setup(team);
	Ready(a, 6, 6, fx->follower);
	Ready(b, 7, 6, fx->leader);
	Link(team, {&a, &b});

	// The one node not preferred: its house is the target; the team moves
	// next to its one building.
	CellClass * const near = Place_Near(CellStruct{12, 9}, 1);
	team.Step_Scout(&node, true);
	Check("scout: the open node's house is the target", team.Target == &third);
	Check("scout: next to its building", near != nullptr && team.QueuedFocus == near && team.Focus == near
		&& a.LastDestinationSet == near);
	Check("scout: not done", !team.StepCompleted);
	Check("scout: the place is by the building", Close_To(team.QueuedFocus, CellStruct{12, 9}));

	// With a target: kept while the leader moves (now or next) ...
	b.CurrentMission = Mission::Guard;
	b.QueuedMission = Mission::Move;
	team.Step_Scout(&node, false);
	Check("scout: leader about to move: the target stays", team.Target == &third && !me.ScoutNodes.Items[1].IsPreferred);
	b.CurrentMission = Mission::Move;
	b.QueuedMission = Mission::None;
	team.Step_Scout(&node, false);
	Check("scout: leader moving: the target stays", team.Target == &third && !me.ScoutNodes.Items[1].IsPreferred);
	// ... and preferred and dropped once it does not.
	b.CurrentMission = Mission::Guard;
	team.Step_Scout(&node, false);
	Check("scout: leader idle: the house preferred, no target, not done", team.Target == nullptr
		&& me.ScoutNodes.Items[1].IsPreferred && !team.StepCompleted);

	// Every node preferred: done.
	team.Step_Scout(&node, false);
	Check("scout: no node left: done, no target", team.StepCompleted && team.Target == nullptr);

	// A house without buildings: preferred at once, not done.
	me.ScoutNodes.Items[0].IsPreferred = false;
	team.StepCompleted = true;
	team.Step_Scout(&node, true);
	Check("scout: no buildings: preferred, no target, not done", me.ScoutNodes.Items[0].IsPreferred
		&& team.Target == nullptr && !team.StepCompleted);

	// Two open nodes: the pick is RandomRanged(0, 1) (a model draws it).
	static FakeBuilding * enemys = Building_Of(&fx->enemy, 3, 9);
	BuildingClass * both[2] = {theirs, enemys};
	LentArray<BuildingClass *> lentBoth(BuildingClass::Array, both, 2);
	me.ScoutNodes.Items[0].IsPreferred = false;
	me.ScoutNodes.Items[1].IsPreferred = false;
	Randomizer model = world.Scenario.Random;
	int const pick = model.RandomRanged(0, 1);
	HouseClass * const expected = pick == 0 ? &fx->enemy : &third;
	team.Step_Scout(&node, true);
	Check("scout: two open nodes: the random one", team.Target == expected
		&& team.QueuedFocus == Place_Near(pick == 0 ? CellStruct{3, 9} : CellStruct{12, 9}, 1));

	Unlink(team);
	me.ScoutNodes.Clear();
}

void TestGatherRegroup()
{
	World & world = *theWorld;
	HouseClass & me = fx->me;
	HouseClass & enemy = fx->enemy;
	HouseClass * houses[2] = {&me, &enemy};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	world.Rules.AISafeDistance = 3;
	me.EnemyHouseIndex = 1;
	me.BaseCenter = CellStruct{4, 4};
	enemy.BaseCenter = CellStruct{10, 4};
	ScriptActionNode node = Node(53, 0);
	Member a;
	Member b;
	{
		// Three cells from the enemy's base centre (10, 4) toward ours
		// (4, 4): (7, 4).
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		Link(team, {&a, &b});
		CellClass * const place = Place_Near(CellStruct{7, 4}, 3);
		team.Step_GatherAtEnemyBase(&node, true);
		Check("gather: near (7, 4)", place != nullptr && team.QueuedFocus == place && team.Focus == place
			&& b.LastDestinationSet == place && !team.StepCompleted && Close_To(place, CellStruct{7, 4}));

		// Not the first pass: only the move.
		team.AssignMissionTarget(nullptr);
		team.Step_GatherAtEnemyBase(&node, false);
		Check("gather: later passes pick nothing", team.QueuedFocus == nullptr && !team.StepCompleted);

		// Without a base of our own: toward the leader, standing at (10, 8)
		// south of theirs: (10, 7).
		me.BaseCenter = CellStruct{0, 0};
		Ready(b, 10, 8, fx->leader);
		team.Step_GatherAtEnemyBase(&node, true);
		Check("gather: no base: toward the leader, near (10, 7)", team.QueuedFocus == Place_Near(CellStruct{10, 7}, 3)
			&& Close_To(team.QueuedFocus, CellStruct{10, 7}) && team.QueuedFocus != Place_Near(CellStruct{7, 4}, 3));
		me.BaseCenter = CellStruct{4, 4};

		// No enemy base: done.
		team.AssignMissionTarget(nullptr);
		enemy.BaseCenter = CellStruct{0, 0};
		team.Step_GatherAtEnemyBase(&node, true);
		Check("gather: no enemy base: done", team.StepCompleted && team.QueuedFocus == nullptr);
		enemy.BaseCenter = CellStruct{10, 4};

		// No enemy: done.
		team.StepCompleted = false;
		me.EnemyHouseIndex = -1;
		team.Step_GatherAtEnemyBase(&node, true);
		Check("gather: no enemy: done", team.StepCompleted && team.QueuedFocus == nullptr);
		me.EnemyHouseIndex = 1;
		Unlink(team);

		// No members: done.
		TeamClass empty;
		Setup(empty);
		empty.Step_GatherAtEnemyBase(&node, true);
		Check("gather: no members: done", empty.StepCompleted);
	}
	{
		// Regroup: three cells from our base centre (6, 6) toward the
		// enemy's (12, 6): (9, 6).
		me.BaseCenter = CellStruct{6, 6};
		enemy.BaseCenter = CellStruct{12, 6};
		ScriptActionNode regroup = Node(54, 0);
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		Link(team, {&a, &b});
		team.Step_RegroupAtBase(&regroup, true);
		CellClass * const place = Place_Near(CellStruct{9, 6}, 3);
		Check("regroup: near (9, 6)", team.QueuedFocus == place && team.Focus == place && !team.StepCompleted
			&& Close_To(place, CellStruct{9, 6}));
		team.AssignMissionTarget(nullptr);
		team.Step_RegroupAtBase(&regroup, false);
		Check("regroup: later passes pick nothing", team.QueuedFocus == nullptr && !team.StepCompleted);

		// No enemy: a random byte is the high byte of the facing (a model
		// draws it; the cell by hand with the C library's sine and cosine).
		me.EnemyHouseIndex = -1;
		Randomizer model = world.Scenario.Random;
		int const byte = model.RandomRanged(0, 255) & 0xFF;
		short const facing = static_cast<short>(static_cast<unsigned short>(byte << 8));
		double const angle = (facing - 0x3FFF) * -0x1.9222d989f5e57p-14;
		double const x = 6 * 256 + 128 + std::cos(angle) * 768;
		double const y = 6 * 256 + 128 - std::sin(angle) * 768;
		CellStruct const hand{static_cast<short>(static_cast<int>(x) / 256), static_cast<short>(static_cast<int>(y) / 256)};
		team.Step_RegroupAtBase(&regroup, true);
		Check("regroup: no enemy: a random direction", team.QueuedFocus == Place_Near(hand, 3) && Close_To(team.QueuedFocus, hand));
		Unlink(team);

		// No members: nothing, not done.
		TeamClass empty;
		Setup(empty);
		empty.Step_RegroupAtBase(&regroup, true);
		Check("regroup: no members: nothing, not done", empty.QueuedFocus == nullptr && !empty.StepCompleted);
	}
	me.EnemyHouseIndex = -1;
	me.BaseCenter = CellStruct{0, 0};
	enemy.BaseCenter = CellStruct{0, 0};
	world.Rules.AISafeDistance = 0;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
}

// --- 0x6EE1B0, 0x6EE1D0 -----------------------------------------------------

void TestShroudSteps()
{
	World & world = *theWorld;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &fx->me;
	ScriptActionNode node = Node(35, 0);
	CellClass & cell = world.At(5, 5);
	// The display's MapCellVisibility (slot 39, converted in wave 13a) maps
	// each cell ClearShroud walks: (5, 5) among them.
	cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	TeamClass team;
	Setup(team);
	fx->me.Visionary = 0;
	team.Step_RevealMap(&node, true);
	Check("reveal: the player sees all, the cells mapped, done", fx->me.Visionary == 1
		&& (cell.AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0 && team.StepCompleted);
	team.StepCompleted = false;
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	cell.Flags |= static_cast<unsigned>(CellFlag::CenterRevealed);
	team.Step_Reshroud(&node, false);
	Check("reshroud: the cells covered again, the player no visionary, done",
		(cell.AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0
			&& (cell.Flags & static_cast<unsigned>(CellFlag::CenterRevealed)) == 0 && fx->me.Visionary == 0
			&& team.StepCompleted);
	HouseClass::CurrentPlayer = savedPlayer;
}

// --- 0x6ED4D0 ---------------------------------------------------------------

// A building type whose CanPlaceHere (slot 42) the test answers.
class Placement : public BuildingTypeClass
{
public:
	bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const override
	{
		++Asked;
		LastCell = *cell;
		LastOwner = owner;
		if (Room.X >= 0) {
			return cell->X == Room.X && cell->Y == Room.Y;
		}
		return Answer;
	}
	CellStruct Room{-1, -1}; // when set, the only corner with room
	mutable int Asked = 0;
	mutable CellStruct LastCell{-1, -1};
	mutable HouseClass * LastOwner = reinterpret_cast<HouseClass *>(1);
	bool Answer = true;
};

// A member whose Mark (slot 73) is only recorded.
class Deployer : public Member
{
public:
	bool Mark(MarkType mark) override
	{
		MarksDone.push_back(mark);
		return true;
	}
	// The destination kept as a vehicle's is (the fakes only record it).
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Member::SetDestination(destination, unknown);
		Destination = destination;
	}
	std::vector<MarkType> MarksDone;
};

// A vehicle in the way of the building: records being scattered (slot 93).
class Bystander : public Member
{
public:
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatteredRight = coords.X == 0 && coords.Y == 0 && coords.Z == 0 && ignoreMission && ignoreDestination;
	}
	int Scatters = 0;
	bool ScatteredRight = false;
};

void TestDeploy()
{
	World & world = *theWorld;
	world.Rules.Stray = 512;
	// The building covers its own cell only, so the room it is given
	// (BuildingTypeClass::FlushForPlacement, converted in wave 13a) is
	// that cell's: a bystander stands in (6, 6).
	static CellStruct oneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	static Placement * into = new Placement;
	into->FoundationData = oneCell;
	static UnitTypeClass * mcvType = new UnitTypeClass;
	static UnitTypeClass * simpleType = new UnitTypeClass;
	static UnitTypeClass * plainType = new UnitTypeClass;
	mcvType->DeploysInto = into;
	simpleType->IsSimpleDeployer = true;
	static InfantryTypeClass * giType = new InfantryTypeClass;
	giType->Deployer = true;
	CellClass * const spawn = &world.At(6, 6);
	ScriptActionNode node = Node(9, 0);
	std::vector<MarkType> const upDown{MarkType::Up, MarkType::Down};
	{
		// The vehicle that unpacks is deployed where the building may
		// stand; the simple deployer unloads; another vehicle is left.
		Deployer mcv;
		Member simple;
		Member plain;
		Bystander bystander;
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(mcv, 6, 6, mcvType);
		Ready(simple, 7, 6, simpleType);
		Ready(plain, 8, 6, plainType);
		Ready(bystander, 6, 6, plainType);
		world.At(6, 6).FirstObject = &bystander;
		Link(team, {&mcv, &simple, &plain});
		team.Step_Deploy(&node, true);
		Check("deploy: the building asked at the vehicle's cell, no owner", into->Asked == 1 && into->LastCell.X == 6
			&& into->LastCell.Y == 6 && into->LastOwner == nullptr);
		Check("deploy: taken off and put back", mcv.MarksDone == upDown);
		Check("deploy: no destination, no target, unloading", mcv.DestinationsSet == 1 && mcv.LastDestinationSet == nullptr
			&& mcv.TargetsSet == 1 && mcv.LastTargetSet == nullptr && mcv.QueuedMission == Mission::Unload);
		Check("deploy: the simple deployer unloads, the other is left", simple.QueuedMission == Mission::Unload
			&& plain.QueuedMission == Mission::None && plain.TargetsSet == 0);
		Check("deploy: not done while one unpacks", !team.StepCompleted && bystander.Scatters == 0);

		// No room: what stands there is scattered (an ally's vehicle, toward
		// the zero coordinate, ignoring missions and destinations), nothing
		// more.
		into->Answer = false;
		mcv.QueuedMission = Mission::None;
		mcv.MarksDone.clear();
		mcv.DestinationsSet = 0;
		team.Step_Deploy(&node, false);
		Check("deploy: no room: the cell flushed for the owner", bystander.Scatters == 1 && bystander.ScatteredRight);
		Check("deploy: no room: off and on, not unloading", mcv.MarksDone == upDown && mcv.QueuedMission == Mission::None
			&& mcv.DestinationsSet == 0 && !team.StepCompleted);
		// LIBRARY Delta3 (Phobos 0.3): no room at its cell, it looks for
		// some nearby as a deploy order does (UnitClass::GotoClearSpot):
		// room with the building centred on it, it unpacks; room two cells
		// north (the spiral's second spot), it heads there.
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		into->Room = CellStruct{5, 5}; // the corner one up and left of (6, 6)
		mcv.QueuedMission = Mission::None;
		team.Step_Deploy(&node, false);
		Check("delta3 deploy: room centred on it, unloading", mcv.QueuedMission == Mission::Unload
			&& mcv.Destination == nullptr && !team.StepCompleted);
		into->Room = CellStruct{5, 3}; // the spot (6, 4)
		mcv.QueuedMission = Mission::None;
		team.Step_Deploy(&node, false);
		Check("delta3 deploy: room two cells north, moving there", mcv.Destination == &world.At(6, 4)
			&& mcv.QueuedMission == Mission::Move);
		Library::Clear();
		Library::Select(Library::Id::Delta2);
		mcv.Destination = nullptr;
		mcv.QueuedMission = Mission::None;
		team.Step_Deploy(&node, false);
		Check("delta2 deploy: no room at its cell, it stays", mcv.Destination == nullptr
			&& mcv.QueuedMission == Mission::None);
		Library::Clear();
		into->Room = CellStruct{-1, -1};
		mcv.DestinationsSet = 0;
		into->Answer = true;

		// Unloading already: left alone, still not done.
		mcv.CurrentMission = Mission::Unload;
		simple.CurrentMission = Mission::Unload;
		simple.QueuedMission = Mission::None;
		mcv.MarksDone.clear();
		into->Asked = 0;
		team.Step_Deploy(&node, false);
		Check("deploy: unloading already: left alone, not done", mcv.MarksDone.empty() && into->Asked == 0
			&& simple.QueuedMission == Mission::None && !team.StepCompleted);
		Unlink(team);
		world.At(6, 6).FirstObject = nullptr;
	}
	{
		// Only a simple deployer and a deploying infantryman: both unload,
		// the step is done.
		Member simple;
		FakeInfantry gi;
		gi.Type = giType;
		gi.Owner = &fx->me;
		gi.IsAlive = true;
		gi.Health = 100;
		gi.InLimbo = false;
		gi.IsInitiated = true;
		gi.Location = Center(7, 7);
		gi.CurrentMission = Mission::Guard;
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(simple, 7, 6, simpleType);
		team.FirstUnit = &simple;
		simple.NextTeamMember = &gi;
		gi.NextTeamMember = nullptr;
		team.Step_Deploy(&node, true);
		Check("deploy: simple deployer and infantry unload, done", simple.QueuedMission == Mission::Unload
			&& gi.QueuedMission == Mission::Unload && team.StepCompleted);
		simple.NextTeamMember = nullptr;
		team.FirstUnit = nullptr;
	}
	{
		// A straggler that unpacks, beyond the stray distance: sent to the
		// spawn cell, not deployed, and the step is done all the same.
		Deployer mcv;
		TeamClass team;
		Setup(team);
		team.SpawnCell = spawn;
		Ready(mcv, 9, 6, mcvType); // 768 away
		mcv.IsInitiated = false;
		Link(team, {&mcv});
		into->Asked = 0;
		team.Step_Deploy(&node, true);
		Check("deploy: a far straggler gathers, done", mcv.QueuedMission == Mission::Move && mcv.LastDestinationSet == spawn
			&& into->Asked == 0 && team.StepCompleted);
		// Near enough: initiated and deployed.
		team.StepCompleted = false;
		Ready(mcv, 7, 6, mcvType);
		mcv.IsInitiated = false;
		team.Step_Deploy(&node, true);
		Check("deploy: a near straggler joins and deploys", mcv.IsInitiated && into->Asked == 1
			&& mcv.QueuedMission == Mission::Unload && !team.StepCompleted);
		Unlink(team);
	}
	{
		TeamClass team;
		Setup(team);
		team.Step_Deploy(&node, true);
		Check("deploy: no members: done", team.StepCompleted);
	}
	world.Rules.Stray = 0;
}

// --- 0x6EA0D0 ---------------------------------------------------------------

// The leader: the cells it is asked whether it could enter with a facing
// (slot 107, by FootClass::FindCellPast 0x4CBC40, converted in wave 13a)
// are recorded with the facing given; it could enter only the cells listed
// in Free. A question without a facing (another caller's) gets the fake's
// own answer.
class Seeker : public Member
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		if (facing == FacingType::None) {
			return Member::IsCellOccupied(destination, facing, level, source, alt);
		}
		Asked.push_back(destination->MapCoords);
		Facings.push_back(static_cast<int>(facing));
		bool const right = level == -1 && source == nullptr && alt;
		AllRight = AllRight && right;
		for (CellStruct const & cell : Free) {
			if (cell.X == destination->MapCoords.X && cell.Y == destination->MapCoords.Y) {
				return 0;
			}
		}
		return 1;
	}
	mutable std::vector<CellStruct> Asked;
	mutable std::vector<int> Facings;
	mutable bool AllRight = true;
	std::vector<CellStruct> Free;
};

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

CellStruct Cell_At(AbstractClass * object)
{
	CoordStruct where;
	return Coord2Cell(*object->GetCoords(&where));
}

void TestRegroupNearBase()
{
	World & world = *theWorld;
	HouseClass & me = fx->me;
	static BuildingTypeClass * plainType = new BuildingTypeClass;
	static BuildingTypeClass * depotType = new BuildingTypeClass;
	static BuildingTypeClass * armedType = new BuildingTypeClass;
	static WeaponTypeClass * gun = new WeaponTypeClass;
	depotType->UnitRepair = true;
	armedType->Weapon[0].WeaponType = gun;
	static FakeBuilding * armed = Building_Of(&me, 8, 6);
	static FakeBuilding * near = Building_Of(&me, 10, 6);
	static FakeBuilding * depot = Building_Of(&me, 12, 6);
	static FakeBuilding * gone = Building_Of(&me, 9, 6);
	armed->Type = armedType;
	near->Type = plainType;
	depot->Type = plainType;
	gone->Type = plainType;
	gone->InLimbo = true;
	BuildingClass * owned[4] = {armed, gone, near, depot};
	LentArray<BuildingClass *> lent(me.Buildings, owned, 4);
	Check("regroup near base: no threat in the test world (a premise)",
		MapClass::Instance.GetThreatPosed(CellStruct{10, 6}, &me) == 0
			&& MapClass::Instance.GetThreatPosed(CellStruct{12, 6}, &me) == 0);
	ScriptActionNode const unused = Node(0, 0);
	(void)unused;
	Member a;
	Seeker b;
	{
		// The unarmed building on the map nearest the centre is tried
		// first (its distance less than INT_MAX), the leader searching 2
		// to 4 cells past it; its place is taken. The farther one, not a
		// depot, is not better and not tried. The centre, (6, 6) or
		// (7, 6), is due west of (10, 6): east rounds to eighth 2, so the
		// search starts at eighth 5 (south-west), two steps out at (8, 8),
		// and being diagonal walks north (eighth 0) four steps: (8, 7),
		// (8, 6), (8, 5) taken.
		TeamClass team;
		Setup(team);
		Ready(a, 6, 6, fx->follower);
		Ready(b, 7, 6, fx->leader);
		// In the playfield, so CalcCenter (0x6EAEE0) counts them.
		a.IsInPlayfield = true;
		b.IsInPlayfield = true;
		Link(team, {&a, &b});
		team.IsMoving = true;
		fx->script.CurrentMission = 0;
		b.Free = {CellStruct{8, 5}};
		team.RegroupNearBase();
		Check("regroup near base: no longer moving, the script's mission cleared", !team.IsMoving
			&& fx->script.CurrentMission == -1);
		Check("regroup near base: the centre is the spawn cell", team.SpawnCell != nullptr);
		Check("regroup near base: one search, by the leader past the near building",
			b.Asked.size() == 3 && Is(b.Asked[0], 8, 7) && Is(b.Asked[1], 8, 6) && Is(b.Asked[2], 8, 5)
				&& b.Facings == std::vector<int>({0, 0, 0}) && b.AllRight && team.SpawnCell != nullptr
				&& Cell_At(team.SpawnCell).Y == 6);
		Check("regroup near base: the place is the focus, the team moves there", team.Focus == &world.At(8, 5)
			&& a.LastDestinationSet == &world.At(8, 5));

		// The farther one a repair depot: half its distance is less, it is
		// tried after; its place (when found) wins. Past (12, 6) the walk
		// starts at (10, 8): (10, 7), (10, 6), (10, 5) taken.
		b.Asked.clear();
		b.Facings.clear();
		depot->Type = depotType;
		b.Free = {CellStruct{8, 5}, CellStruct{10, 5}};
		team.RegroupNearBase();
		Check("regroup near base: the depot at half its distance is tried and wins", b.Asked.size() == 6
			&& Is(b.Asked[3], 10, 7) && Is(b.Asked[5], 10, 5) && team.Focus == &world.At(10, 5));

		// Searches that find nothing (two rings each, of 4 and 6 cells;
		// the third ring is not searched): the centre's own cell, the
		// zero cell found.
		b.Asked.clear();
		b.Facings.clear();
		b.Free.clear();
		team.RegroupNearBase();
		CellStruct const centre = team.SpawnCell != nullptr ? Cell_At(team.SpawnCell) : CellStruct{-1, -1};
		Check("regroup near base: nothing found: the centre's cell", b.Asked.size() == 20 && Is(b.Asked[4], 7, 8)
			&& Is(b.Asked[9], 7, 3) && team.SpawnCell != nullptr && team.Focus == &world.At(centre.X, centre.Y));
		depot->Type = plainType;
		a.IsInPlayfield = false;
		b.IsInPlayfield = false;
		Unlink(team);

		// Without members: the spawn cell goes, nothing else.
		TeamClass empty;
		Setup(empty);
		empty.SpawnCell = &world.At(3, 3);
		empty.IsMoving = true;
		b.Asked.clear();
		empty.RegroupNearBase();
		Check("regroup near base: no members: no spawn cell, no search", empty.SpawnCell == nullptr && b.Asked.empty()
			&& !empty.IsMoving && empty.Focus == nullptr);
	}
	fx->script.CurrentMission = -1;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	theWorld = &world;
	Unsorted::CurrentFrame = 101;
	static Fixture fixture;
	fx = &fixture;
	TestQuarry();
	TestAttackQuarry();
	TestPatrol();
	TestDoMission();
	TestSuperSteps();
	TestScout();
	TestGatherRegroup();
	TestShroudSteps();
	TestDeploy();
	TestRegroupNearBase();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
