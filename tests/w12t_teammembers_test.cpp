// TeamClass: joining, recruiting, the centre and the coordination of the
// members (wave 12a, team range).
// VERIFIES 0x6EA080
// VERIFIES 0x6EA3E0
// VERIFIES 0x6EA4F0
// VERIFIES 0x6EA500
// VERIFIES 0x6EA610
// VERIFIES 0x6EAA90
// VERIFIES 0x6EAEE0
// VERIFIES 0x6EB380
// VERIFIES 0x6EB490
// VERIFIES 0x6EB870
// VERIFIES 0x6EBAD0
// VERIFIES 0x6EBF50
// VERIFIES 0x6EC250
// VERIFIES 0x6EC3D0
// VERIFIES 0x6EC450
//
// Expected values by hand from the pseudocode and the disassembly. The
// members are recorders (tests/fakes.h): SetTarget and SetDestination
// record and leave Target and Destination alone, so what the functions
// read back from those fields is what the test put there. Positions are
// cell centres (x * 256 + 128); the stray distance is 512 leptons.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tagclass.h"
#include "tube/tubeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

World * theWorld = nullptr;

World & World_()
{
	return *theWorld;
}

// A member that records the slots the team functions reach.
class Member : public FakeUnit
{
public:
	int IsCellOccupied(CellClass * destination, FacingType, int, CellClass *, bool) const override
	{
		++OccupiedAsked;
		LastOccupiedCell = destination;
		return Occupied;
	}
	bool vt_entry_4E0() const override { return Slow; }
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		++FireErrorsAsked;
		LastFireErrorTarget = target;
		(void)weaponIndex;
		(void)checkRange;
		return FireError;
	}
	bool CanDeployNow() const override { return Deployable; }

	int Occupied = 0;
	mutable int OccupiedAsked = 0;
	mutable CellClass * LastOccupiedCell = nullptr;
	bool Slow = false;
	int FireError = 0;
	int FireErrorsAsked = 0;
	AbstractClass * LastFireErrorTarget = nullptr;
	bool Deployable = false;
};

class Loco : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool Moving = false;
};

CoordStruct Center(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

struct Fixture
{
	Fixture()
	{
		me.ArrayIndex = 0;
		enemy.ArrayIndex = 1;
		ally.ArrayIndex = 2;
		me.Allies = 1u << 2;
		ally.Allies = 1u << 0;
		unitType->SpeedType = 2;
		unitType->ThreatPosed = 25;
		transportType->Passengers = 2;
		transportType->ThreatPosed = 40;
		force.CountEntries = 2;
		force.Entries[0] = TaskForceEntryStruct{1, transportType};
		force.Entries[1] = TaskForceEntryStruct{3, unitType};
		teamType.TaskForce = &force;
		teamType.Priority = 5;
		script.Type = scriptType;
		script.CurrentMission = -1;
		scriptType->ActionsCount = 2;
	}

	HouseClass me;
	HouseClass enemy;
	HouseClass ally;
	UnitTypeClass * unitType = new UnitTypeClass;
	UnitTypeClass * transportType = new UnitTypeClass;
	UnitTypeClass * otherType = new UnitTypeClass;
	TaskForceClass force;
	TeamTypeClass teamType;
	ScriptTypeClass * scriptType = new ScriptTypeClass;
	ScriptClass script;
	WeaponTypeClass * gun = new WeaponTypeClass;
};

Fixture * fx = nullptr;

template<class Foot>
void Ready(Foot & member, int x, int y)
{
	member.Owner = &fx->me;
	member.IsAlive = true;
	member.Health = 100;
	member.InLimbo = false;
	member.IsInitiated = true;
	member.Location = Center(x, y);
	member.Ready = false;
	member.CurrentMission = Mission::Guard;
	member.RecruitableA = true;
}

void Ready(Member & member, int x, int y, UnitTypeClass * type = nullptr)
{
	Ready<Member>(member, x, y);
	member.Type = type != nullptr ? type : fx->unitType;
}

void Setup(TeamClass & team)
{
	team.Type = &fx->teamType;
	team.Owner = &fx->me;
	team.CurrentScript = &fx->script;
	team.StepCompleted = false;
}

void Link(TeamClass & team, std::initializer_list<FootClass *> members)
{
	FootClass ** next = &team.FirstUnit;
	team.TotalObjects = 0;
	for (FootClass * member : members) {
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

// --- 0x6EC3D0 ---------------------------------------------------------------

void TestFetchLeader()
{
	static UnitTypeClass * two = new UnitTypeClass;
	static UnitTypeClass * three = new UnitTypeClass;
	static UnitTypeClass * five = new UnitTypeClass;
	two->LeadershipRating = 2;
	three->LeadershipRating = 3;
	five->LeadershipRating = 5;
	TeamClass team;
	Setup(team);
	Check("leader: no members: none", team.FetchLeader() == nullptr);
	Member a;
	Member b;
	Member c;
	Member d;
	Member e;
	Ready(a, 5, 5, two);
	Ready(b, 5, 6, five);
	Ready(c, 5, 7, five);
	Ready(d, 5, 8, three);
	Ready(e, 5, 9, five);
	b.InLimbo = true;
	Link(team, {&a, &b, &c, &d, &e});
	Check("leader: the first active one of the highest rating", team.FetchLeader() == &c);
	Link(team, {&b});
	Check("leader: nobody active: the first member", team.FetchLeader() == &b);
	Unlink(team);
}

// --- 0x6EA080 ---------------------------------------------------------------

void TestBeginMoving()
{
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Ready(a, 5, 5);
	Ready(b, 5, 6);
	a.IsInitiated = false;
	b.IsInitiated = false;
	Link(team, {&a, &b});
	team.IsUnderStrength = true;
	fx->script.CurrentMission = 1;
	team.BeginMoving();
	Check("begin: moving, has been, not under strength, done", team.IsMoving && team.IsHasBeen && !team.IsUnderStrength
		&& team.StepCompleted);
	Check("begin: the script back on no step", fx->script.CurrentMission == -1);
	Check("begin: not reforming: the members stay as they were", !a.IsInitiated && !b.IsInitiated);
	team.IsForcedActive = true;
	team.BeginMoving();
	Check("begin: forced active: every member initiated", a.IsInitiated && b.IsInitiated);
	Unlink(team);
}

// --- 0x6EA3E0 ---------------------------------------------------------------

void TestRecalculate()
{
	TeamClass team;
	Setup(team);
	team.IsUnderStrength = true;
	team.TotalObjects = 4; // the force's total: 1 + 3
	team.JustDisappeared = true;
	team.NeedsToDisappear = true;
	Check("recalc full: kept", team.Recalculate());
	Check("recalc full: full strength, has been, not under strength", team.IsFullStrength && team.IsHasBeen && !team.IsUnderStrength);
	Check("recalc full: the change starts a reform; the disappear flags cleared", team.IsReforming && !team.JustDisappeared
		&& !team.NeedsToDisappear);

	fx->teamType.Reinforce = true;
	team.IsReforming = false;
	team.TotalObjects = 1;
	team.Recalculate();
	Check("recalc reinforce: 1 of 4 is a third or less: under strength", team.IsUnderStrength && !team.IsFullStrength
		&& team.IsReforming);
	team.IsReforming = false;
	team.TotalObjects = 2;
	fx->teamType.GuardSlower = true;
	team.Recalculate();
	Check("recalc reinforce: 2 of 4 is more", !team.IsUnderStrength && team.IsReforming && team.GuardSlowerIsNotUnderStrength);
	team.IsReforming = false;
	team.Recalculate();
	Check("recalc: no change, no reform", !team.IsReforming);

	// A force of two: below the total.
	TaskForceClass pair;
	pair.CountEntries = 1;
	pair.Entries[0] = TaskForceEntryStruct{2, fx->unitType};
	fx->teamType.TaskForce = &pair;
	team.TotalObjects = 1;
	team.Recalculate();
	Check("recalc reinforce: 1 of 2 is fewer: under strength", team.IsUnderStrength && !team.GuardSlowerIsNotUnderStrength);
	fx->teamType.TaskForce = &fx->force;
	fx->teamType.Reinforce = false;
	fx->teamType.GuardSlower = false;

	// Not reinforcing: under strength until it has been at full strength.
	team.IsHasBeen = false;
	team.TotalObjects = 1;
	team.Recalculate();
	Check("recalc: not yet at full strength", team.IsUnderStrength);

	// Empty and never at full strength: kept, the spawn cell dropped.
	team.TotalObjects = 0;
	team.SpawnCell = &World_().At(5, 5);
	team.GuardSlowerIsNotUnderStrength = true;
	team.IsFullStrength = true;
	Check("recalc empty: kept", team.Recalculate());
	Check("recalc empty: under strength, no spawn cell", team.IsUnderStrength && !team.IsFullStrength && team.SpawnCell == nullptr
		&& !team.GuardSlowerIsNotUnderStrength);

	// Empty after having been at full strength: the team deletes itself.
	World_().Scenario.Waypoints[0] = CellStruct{0, 0};
	int const teams = TeamClass::Array.Count;
	TeamClass * const doomed = new TeamClass(&fx->teamType, &fx->me, 0);
	ScriptClass * const script = doomed->CurrentScript;
	Check("recalc: the new team is listed", TeamClass::Array.Count == teams + 1);
	doomed->IsHasBeen = true;
	Check("recalc empty after full strength: gone", !doomed->Recalculate() && TeamClass::Array.Count == teams);
	--fx->teamType.cntInstances;
	delete script;
}

// --- 0x6EA610, 0x6EA500, 0x6EA4F0 -------------------------------------------

void TestCanAddMember()
{
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	MissionControlClass & harvest = MissionControlClass::Array[static_cast<int>(Mission::Harvest)];
	bool const guardRecruitable = guard.Recruitable;
	bool const harvestRecruitable = harvest.Recruitable;
	guard.Recruitable = true;
	harvest.Recruitable = false;

	TeamClass team;
	Setup(team);
	Member f;
	Ready(f, 6, 6);
	int entry = -5;
	Check("can add: null: no", !team.AddMember(nullptr, false));
	Check("can add: a free vehicle of the force", team.CanAddMember(&f, &entry, false) && entry == 1);

	f.Team = &team;
	Check("can add: a member already: no", !team.CanAddMember(&f, &entry, false));
	f.Team = nullptr;
	f.IsAlive = false;
	Check("can add: dead: no", !team.CanAddMember(&f, &entry, false));
	f.IsAlive = true;
	f.Health = 0;
	Check("can add: no health: no", !team.CanAddMember(&f, &entry, false));
	f.Health = 100;
	// LIBRARY Delta6 (Phobos 0.6): not while crashing or sinking.
	f.IsSinking = true;
	Check("can add: sinking, before Delta 6: yes", team.CanAddMember(&f, &entry, false));
	Library::Select(Library::Id::Delta6);
	Check("delta6 can add: sinking: no", !team.CanAddMember(&f, &entry, false));
	f.IsSinking = false;
	f.IsCrashing = true;
	Check("delta6 can add: crashing: no", !team.CanAddMember(&f, &entry, false));
	f.IsCrashing = false;
	Check("delta6 can add: neither: yes", team.CanAddMember(&f, &entry, false));
	Library::Clear();
	f.InLimbo = true;
	Check("can add: in limbo: no", !team.CanAddMember(&f, &entry, false));
	Unsorted::ScenarioInit = 1;
	Check("can add: in limbo while the scenario is set up: yes", team.CanAddMember(&f, &entry, false));
	Unsorted::ScenarioInit = 0;
	f.InLimbo = false;
	f.Owner = &fx->enemy;
	Check("can add: another house's: no", !team.CanAddMember(&f, &entry, false));
	f.Owner = &fx->me;

	Member partner;
	Ready(partner, 6, 7);
	f.RadioLinks.SetCapacity(1);
	f.RadioLinks.Items[0] = &partner;
	Check("can add: a vehicle in radio contact: no", !team.CanAddMember(&f, &entry, false));
	f.RadioLinks.Items[0] = nullptr;

	f.Type = fx->otherType;
	Check("can add: a type the force does not list: no", !team.CanAddMember(&f, &entry, false) && entry == 2);
	Check("can add: forced: yes", team.CanAddMember(&f, &entry, true) && entry == 2);
	f.Type = fx->unitType;

	f.CurrentMission = Mission::Harvest;
	Check("can add: on a mission that is not recruitable: no", !team.CanAddMember(&f, &entry, false));
	f.CurrentMission = Mission::None;
	Check("can add: no mission: yes", team.CanAddMember(&f, &entry, false));
	f.CurrentMission = Mission::Guard;

	f.RecruitableA = false;
	Check("can add: not RecruitableA, no Autocreate: no", !team.CanAddMember(&f, &entry, false));
	fx->teamType.Autocreate = true;
	f.RecruitableB = false; // the TechnoClass constructor sets it
	Check("can add: Autocreate without RecruitableB: no", !team.CanAddMember(&f, &entry, false));
	static ScriptTypeClass * gather = new ScriptTypeClass;
	gather->ActionsCount = 1;
	ScriptActionNode eight;
	eight.Action = 8;
	eight.Argument = 0;
	gather->ScriptActions[0] = eight;
	ScriptClass onEight;
	onEight.Type = gather;
	onEight.CurrentMission = 0;
	team.CurrentScript = &onEight;
	Check("can add: Autocreate, the script on action 8: yes", team.CanAddMember(&f, &entry, false));
	team.CurrentScript = &fx->script;
	f.RecruitableB = true;
	Check("can add: Autocreate with RecruitableB: yes", team.CanAddMember(&f, &entry, false));
	fx->teamType.Autocreate = false;
	f.RecruitableA = true;

	// FootClass::sub_4E0080 (0x4E0080): ordered into a bio reactor, a
	// battle bunker or a neutral building.
	f.ShouldEnterAbsorber = true;
	Check("can add: bound for a reactor: no", !team.CanAddMember(&f, &entry, false));
	f.ShouldEnterAbsorber = false;
	f.ShouldEnterOccupiable = true;
	Check("can add: bound for a bunker: no", !team.CanAddMember(&f, &entry, false));
	f.ShouldEnterOccupiable = false;
	f.ShouldGarrisonStructure = true;
	Check("can add: bound for a neutral building: no", !team.CanAddMember(&f, &entry, false));
	f.ShouldGarrisonStructure = false;
	f.DrainTarget = &partner;
	Check("can add: draining: no", !team.CanAddMember(&f, &entry, false));
	f.DrainTarget = nullptr;
	f.BunkerLinkedItem = &partner;
	Check("can add: in a bunker: no", !team.CanAddMember(&f, &entry, false));
	f.BunkerLinkedItem = nullptr;

	TeamTypeClass equalType;
	equalType.Priority = 5;
	TeamClass equal;
	equal.Type = &equalType;
	f.Team = &equal;
	Check("can add: in a team of the same priority: no", !team.CanAddMember(&f, &entry, false));
	equalType.Priority = 4;
	Check("can add: in a team of lower priority: yes", team.CanAddMember(&f, &entry, false));
	f.Team = nullptr;

	team.CountObjects[1] = 3;
	Check("can add: the entry full: no", !team.CanAddMember(&f, &entry, false));
	Check("can add: the entry full, forced: yes", team.CanAddMember(&f, &entry, true));
	team.CountObjects[1] = 0;
	f.LocomotorSource = &partner;
	Check("can add: held by a magnetron: no", !team.CanAddMember(&f, &entry, false));
	f.LocomotorSource = nullptr;

	// An aircraft: in radio contact only when AirportBound; armed, it needs
	// ammunition; exempt from RecruitableB.
	static AircraftTypeClass * planeType = new AircraftTypeClass;
	FakeAircraft plane;
	Ready<FakeAircraft>(plane, 7, 7);
	plane.Type = planeType;
	plane.RadioLinks.SetCapacity(1);
	plane.RadioLinks.Items[0] = &partner;
	Check("can add: an aircraft in contact, not airport bound: no", !team.CanAddMember(&plane, &entry, true));
	planeType->AirportBound = true;
	Check("can add: an airport-bound aircraft in contact: yes", team.CanAddMember(&plane, &entry, true) && entry == 2);
	plane.RadioLinks.Items[0] = nullptr;
	planeType->Weapon[0].WeaponType = fx->gun;
	plane.Ammo = 0;
	Check("can add: an armed aircraft without ammunition: no", !team.CanAddMember(&plane, &entry, true));
	plane.Ammo = 2;
	plane.RecruitableB = false;
	fx->teamType.Autocreate = true;
	Check("can add: an armed aircraft with ammunition, Autocreate without RecruitableB: yes",
		team.CanAddMember(&plane, &entry, true));
	fx->teamType.Autocreate = false;

	guard.Recruitable = guardRecruitable;
	harvest.Recruitable = harvestRecruitable;
}

void TestAddMember()
{
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	bool const guardRecruitable = guard.Recruitable;
	guard.Recruitable = true;
	World & world = World_();
	world.Reset();
	TagClass tag;
	Member f;
	Member g;
	Member t;
	Member stranger;
	Ready(f, 6, 6);
	Ready(g, 7, 6);
	Ready(t, 6, 7, fx->transportType);
	Ready(stranger, 7, 7, fx->otherType);
	f.IsInPlayfield = true;
	fx->teamType.Group = 7;
	fx->teamType.AreTeamMembersRecruitable = true;
	TeamClass team;
	Setup(team);
	team.Tag = &tag;
	f.RecruitableB = false;
	stranger.RecruitableB = true;

	Check("add: the first", team.AddMember(&f, false));
	Check("add: counted on its entry, the team's totals", team.CountObjects[1] == 1 && team.TotalObjects == 1
		&& team.TotalThreatValue == 25);
	Check("add: the head, initiated, in the team's group", team.FirstUnit == &f && f.Team == &team && f.IsInitiated
		&& f.NextTeamMember == nullptr && f.Group == 7);
	Check("add: the team's tag attached", f.AttachedTag == &tag && tag.InstanceCount == 1);
	// No spawn cell: CalcCenter puts it at the member's own cell (free for
	// it), the member the closest.
	Check("add: the centre computed", team.SpawnCell == &world.At(6, 6) && team.ClosestMember == &f && f.OccupiedAsked == 1);
	Check("add: the flags, RecruitableB from the type", team.JustDisappeared && team.NeedsToDisappear && f.RecruitableB);

	// From a team of lower priority: let go there first.
	TeamTypeClass lowType;
	lowType.Priority = 1;
	TeamClass low;
	low.Type = &lowType;
	low.Owner = &fx->me;
	Link(low, {&g});
	team.JustDisappeared = false;
	Check("add: the second, from another team", team.AddMember(&g, false));
	Check("add: out of the other team", low.FirstUnit == nullptr && low.TotalObjects == 0 && g.Team == &team);
	Check("add: in front, not initiated, the centre kept", team.FirstUnit == &g && g.NextTeamMember == &f && !g.IsInitiated
		&& team.SpawnCell == &world.At(6, 6) && g.OccupiedAsked == 0);
	Check("add: counted", team.CountObjects[1] == 2 && team.TotalObjects == 2 && team.TotalThreatValue == 50 && team.JustDisappeared);

	// OnTransOnly: only a member that carries passengers gets the tag.
	fx->teamType.OnTransOnly = true;
	Check("add: a transport", team.AddMember(&t, false) && team.CountObjects[0] == 1 && team.TotalThreatValue == 90);
	Check("add OnTransOnly: the transport is tagged", t.AttachedTag == &tag && tag.InstanceCount == 3);
	fx->teamType.OnTransOnly = false;

	// Forced (0x6EA4F0): a type the force does not list, not counted.
	Check("add forced: a stranger", team.AddMemberForced(&stranger) && stranger.Team == &team && team.TotalObjects == 4
		&& team.CountObjects[0] == 1 && team.CountObjects[1] == 2 && team.CountObjects[2] == 0);
	Check("add: refused when the gate says no", !team.AddMember(&stranger, false));
	fx->teamType.AreTeamMembersRecruitable = false;
	Unsorted::ScenarioInit = 0;
	Member last;
	Ready(last, 8, 6);
	Check("add: RecruitableB follows the type's flag", team.AddMember(&last, false) && !last.RecruitableB);
	last.AttachTrigger(nullptr);

	for (Member * member : {&f, &g, &t, &stranger}) {
		member->AttachTrigger(nullptr);
	}
	Check("add: the tag's count back to none", tag.InstanceCount == 0);
	Unlink(team);
	fx->teamType.Group = 0;
	fx->teamType.AreTeamMembersRecruitable = false;
	guard.Recruitable = guardRecruitable;
}

// --- 0x6EAA90 ---------------------------------------------------------------

void TestRecruit()
{
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	bool const guardRecruitable = guard.Recruitable;
	guard.Recruitable = true;
	World & world = World_();
	world.Scenario.Waypoints[0] = CellStruct{0, 0}; // the type's waypoint: none
	Member u1;
	Member u2;
	Member u3;
	Member u4;
	Member p;
	Member q;
	Ready(u1, 12, 12);
	Ready(u2, 5, 5);
	Ready(u3, 4, 4);
	Ready(u4, 4, 5, fx->otherType);
	Ready(p, 5, 5);
	Ready(q, 5, 5);
	u3.Owner = &fx->enemy;
	// Two passengers in u2, chained through NextObject.
	u2.Passengers.FirstPassenger = &p;
	u2.Passengers.NumPassengers = 2;
	p.NextObject = &q;
	UnitClass * units[4] = {&u1, &u2, &u3, &u4};
	LentArray<UnitClass *> lent(UnitClass::Array, units, 4);
	{
		TeamClass team;
		Setup(team);
		team.SpawnCell = &world.At(4, 4);
		fx->teamType.Group = -2;
		Check("recruit vehicle: one found", team.Recruit(1));
		Check("recruit vehicle: the nearest of the owner's of the type (u2), its target dropped", u2.Team == &team
			&& u2.TargetsSet == 1 && u2.LastTargetSet == nullptr && u1.Team == nullptr);
		Check("recruit vehicle: its passengers join", p.Team == &team && q.Team == &team && team.TotalObjects == 3
			&& team.CountObjects[1] == 3);
		Check("recruit: the entry full: none", !team.Recruit(1));
		Unlink(team);
	}
	u2.Passengers.FirstPassenger = nullptr;
	u2.Passengers.NumPassengers = 0;
	p.NextObject = nullptr;
	{
		// Only the type's group, unless the type is a recruiter, which takes
		// any foot and adds 0x3200 to those of other groups.
		TeamClass team;
		Setup(team);
		team.SpawnCell = &world.At(4, 4);
		fx->teamType.Group = 3;
		u1.Group = 3;
		u2.Group = 5;
		Check("recruit group: the one of the group, though farther (u1)", team.Recruit(1) && u1.Team == &team && u2.Team == nullptr);
		Unlink(team);
		team.CountObjects[1] = 0;
		team.TotalObjects = 0;
		Member u5;
		Ready(u5, 5, 4);
		u5.Group = 3;
		u2.Location = Center(4, 5);
		UnitClass * near[2] = {&u2, &u5};
		LentArray<UnitClass *> lentNear(UnitClass::Array, near, 2);
		fx->teamType.Recruiter = true;
		// Both a cell from (4, 4): 65536 for u5, 65536 + 0x3200 for u2.
		Check("recruiter: the same group wins the tie (u5)", team.Recruit(1) && u5.Team == &team && u2.Team == nullptr);
		fx->teamType.Recruiter = false;
		Unlink(team);
		u2.Location = Center(5, 5);
	}
	u1.Group = 0;
	u2.Group = 0;
	{
		// Infantry: any soldier of the house that may join, the nearest.
		static InfantryTypeClass * rifleType = new InfantryTypeClass;
		TaskForceClass rifles;
		rifles.CountEntries = 1;
		rifles.Entries[0] = TaskForceEntryStruct{2, rifleType};
		TeamTypeClass type;
		type.TaskForce = &rifles;
		type.Group = -2;
		TeamClass team;
		Setup(team);
		team.Type = &type;
		team.SpawnCell = &world.At(4, 4);
		FakeInfantry far;
		FakeInfantry nearer;
		Ready<FakeInfantry>(far, 10, 10);
		Ready<FakeInfantry>(nearer, 6, 6);
		far.Type = rifleType;
		nearer.Type = rifleType;
		InfantryClass * soldiers[2] = {&far, &nearer};
		LentArray<InfantryClass *> lentSoldiers(InitialValues::InfantryClass_Array, soldiers, 2);
		Check("recruit infantry: the nearer", team.Recruit(0) && nearer.Team == &team && far.Team == nullptr
			&& nearer.TargetsSet == 1);
		Check("recruit infantry: then the other", team.Recruit(0) && far.Team == &team);
		Check("recruit infantry: full", !team.Recruit(0));
		Unlink(team);
		type.TaskForce = nullptr;
	}
	fx->teamType.Group = 0;
	guard.Recruitable = guardRecruitable;
}

// LIBRARY Delta6 TeamMember.ConsideredAs= (Phobos 0.5): a vehicle of a type
// listing the entry's type is recruited for it; its count comes back when
// it leaves; its own type's entry first.
void TestDelta6ConsideredAs()
{
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	bool const guardRecruitable = guard.Recruitable;
	guard.Recruitable = true;
	World & world = World_();
	world.Scenario.Waypoints[0] = CellStruct{0, 0};
	std::strcpy(fx->unitType->ID, "D6TANK");
	std::strcpy(fx->transportType->ID, "D6APC");
	std::strcpy(fx->otherType->ID, "D6OTHER");
	CCINIClass rules;
	rules.WriteString("D6OTHER", "TeamMember.ConsideredAs", "D6APC, D6TANK");
	auto select = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		for (UnitTypeClass * type : {fx->unitType, fx->transportType, fx->otherType}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	Member other;
	Ready(other, 4, 5, fx->otherType);
	Member tank;
	Ready(tank, 5, 5);
	// A second listing vehicle, farther, after the first: the nearer joins
	// under the entry searched for.
	Member far;
	Ready(far, 9, 9, fx->otherType);
	UnitClass * units[2] = {&other, &far};
	fx->teamType.Group = -2;
	{
		LentArray<UnitClass *> lent(UnitClass::Array, units, 2);
		TeamClass team;
		Setup(team);
		team.SpawnCell = &world.At(4, 4);
		select(Library::Id::Delta5);
		Check("delta5 ConsideredAs: not recruited for the tanks", !team.Recruit(1) && other.Team == nullptr);
		select(Library::Id::Delta6);
		Check("delta6 ConsideredAs: recruited for the tanks", team.Recruit(1) && other.Team == &team
			&& team.CountObjects[1] == 1 && team.CountObjects[0] == 0 && far.Team == nullptr);
		team.LiberateMember(&other, -1, true);
		Check("delta6 ConsideredAs: its count back when it leaves", other.Team == nullptr && team.CountObjects[1] == 0
			&& team.TotalObjects == 0);
		// Listed first: the transport's entry (room for one) when added
		// directly; then the tanks'.
		Check("delta6 ConsideredAs: AddMember fills the first listed entry with room", team.AddMember(&other, false)
			&& team.CountObjects[0] == 1 && team.CountObjects[1] == 0);
		team.LiberateMember(&other, -1, true);
		Check("delta6 ConsideredAs: that entry's count back", team.CountObjects[0] == 0);
		team.CountObjects[0] = 1; // the transport's entry full
		Check("delta6 ConsideredAs: the next listed one", team.AddMember(&other, false) && team.CountObjects[1] == 1);
		team.LiberateMember(&other, -1, true);
		Check("delta6 ConsideredAs: its count back", team.CountObjects[1] == 0 && team.CountObjects[0] == 1);
		team.CountObjects[0] = 0;
		// A tank: its own entry as gamemd's; a listing type does not make
		// other types listed.
		Check("delta6 a tank: its own entry", team.AddMember(&tank, false) && team.CountObjects[1] == 1);
		team.LiberateMember(&tank, -1, true);
		Check("delta6 a tank leaves: its own entry", team.CountObjects[1] == 0);
		Unlink(team);
	}
	Library::Clear();
	fx->unitType->ID[0] = fx->transportType->ID[0] = fx->otherType->ID[0] = '\0';
	fx->teamType.Group = 0;
	guard.Recruitable = guardRecruitable;
}

// --- 0x6EAEE0 ---------------------------------------------------------------

void TestCalcCenter()
{
	World & world = World_();
	TeamClass team;
	Setup(team);
	AbstractClass * center = &world.At(1, 1);
	FootClass * closest = reinterpret_cast<FootClass *>(&world);
	team.CalcCenter(&center, &closest);
	Check("centre: no members: none", center == nullptr && closest == nullptr);

	Member a;
	Member b;
	Member c;
	Member d;
	Member e;
	Ready(a, 4, 4);
	Ready(b, 6, 4);
	Ready(c, 5, 7);
	Ready(d, 2, 2);
	Ready(e, 2, 3);
	for (Member * member : {&a, &b, &c, &e}) {
		member->IsInPlayfield = true;
	}
	e.IsInitiated = false; // d is outside the playfield
	Link(team, {&a, &b, &c, &d, &e});
	// The average of a, b and c: (1408, 1408), cell (5, 5). The distances
	// to the focus (6, 4): a 262144, b 0, c 655360. Quirk kept: a best of
	// 0 counts as none yet, so c replaces b.
	team.Focus = &world.At(6, 4);
	team.CalcCenter(&center, &closest);
	Check("centre: the average's cell", center == &world.At(5, 5));
	Check("centre: the closest after a zero distance is the next one (c)", closest == &c && c.OccupiedAsked == 1
		&& c.LastOccupiedCell == &world.At(5, 5));

	// A cell the closest could not enter: the closest is the centre.
	c.Occupied = 1;
	team.CalcCenter(&center, &closest);
	Check("centre: occupied: the member", center == &c && closest == &c);
	c.Occupied = 0;

	// GuardSlower counts a slow member twice: a at (3, 3) moves the
	// average of (3, 3), (6, 4), (5, 7) from (5, 5) to (4, 4).
	a.Location = Center(3, 3);
	team.CalcCenter(&center, &closest);
	Check("centre: unweighted", center == &world.At(5, 5));
	fx->teamType.GuardSlower = true;
	a.Slow = true;
	team.CalcCenter(&center, &closest);
	Check("centre: a slow member weighed twice", center == &world.At(4, 4));
	fx->teamType.GuardSlower = false;
	a.Slow = false;

	// A naval transport that carries passengers is never the closest; with
	// none left the first member is.
	static UnitTypeClass * boat = new UnitTypeClass;
	boat->Naval = true;
	boat->Passengers = 4;
	for (Member * member : {&a, &b, &c}) {
		member->Type = boat;
	}
	team.CalcCenter(&center, &closest);
	Check("centre: only naval transports: the first member", closest == &a && a.LastOccupiedCell == &world.At(5, 5));
	for (Member * member : {&a, &b, &c}) {
		member->Type = fx->unitType;
	}

	// Action 10: the nearest allied foot outside the team.
	static ScriptTypeClass * follow = new ScriptTypeClass;
	follow->ActionsCount = 1;
	ScriptActionNode ten;
	ten.Action = 10;
	ten.Argument = 0;
	follow->ScriptActions[0] = ten;
	ScriptClass onTen;
	onTen.Type = follow;
	onTen.CurrentMission = 0;
	team.CurrentScript = &onTen;
	a.Location = Center(4, 4);
	Member mine;
	Member foreign;
	Member friendly;
	Ready(mine, 9, 9);
	Ready(foreign, 4, 5);
	Ready(friendly, 8, 8);
	foreign.Owner = &fx->enemy;
	friendly.Owner = &fx->ally;
	UnitClass * units[4] = {&a, &mine, &foreign, &friendly};
	LentArray<UnitClass *> lentUnits(UnitClass::Array, units, 4);
	InfantryClass * none[1] = {nullptr};
	LentArray<InfantryClass *> lentSoldiers(InitialValues::InfantryClass_Array, none, 0);
	team.CalcCenter(&center, &closest);
	Check("centre 10: the nearest allied vehicle not in the team (the ally's)", center == &friendly && closest == &a);
	FakeInfantry soldier;
	Ready<FakeInfantry>(soldier, 6, 6);
	InfantryClass * soldiers[1] = {&soldier};
	LentArray<InfantryClass *> lentOne(InitialValues::InfantryClass_Array, soldiers, 1);
	team.CalcCenter(&center, &closest);
	Check("centre 10: a nearer soldier", center == &soldier);
	CellStruct const zero{0, 0};
	TubeClass tube(&zero, 0);
	tube.ExitCell = CellStruct{9, 4};
	TubeClass * tubes[1] = {&tube};
	LentArray<TubeClass *> lentTubes(TubeClass::Array, tubes, 1);
	soldier.TubeIndex = 0;
	team.CalcCenter(&center, &closest);
	Check("centre 10: one in a tunnel: the tunnel's exit cell", center == &world.At(9, 4) && closest == &a);
	soldier.TubeIndex = -1;
	soldier.IsAlive = false;
	friendly.Owner = &fx->enemy;
	mine.Owner = &fx->enemy;
	center = &world.At(1, 1);
	closest = &b;
	team.CalcCenter(&center, &closest);
	Check("centre 10: none: both cleared", center == nullptr && closest == nullptr);
	team.CurrentScript = &fx->script;
	Unlink(team);
}

// --- 0x6EB380 ---------------------------------------------------------------

void TestTookDamage()
{
	World & world = World_();
	TeamClass team;
	Setup(team);
	Member a;
	Ready(a, 5, 5);
	Link(team, {&a});
	Member source;
	Ready(source, 9, 9);
	source.Owner = &fx->enemy;
	CellClass & spawn = world.At(5, 5);
	auto reset = [&]() {
		team.SpawnCell = &spawn;
		team.NeedsReGrouping = false;
		team.IsReforming = false;
	};
	auto untouched = [&]() { return team.SpawnCell == &spawn && !team.NeedsReGrouping && !team.IsReforming; };

	reset();
	team.TookDamage(&a, DamageState::NowYellow, nullptr);
	Check("damage: no source: nothing", untouched());
	team.TookDamage(&a, DamageState::Unaffected, &source);
	Check("damage: unaffected: nothing", untouched());
	fx->teamType.Suicide = true;
	team.TookDamage(&a, DamageState::NowYellow, &source);
	Check("damage: a suicide team: nothing", untouched());
	fx->teamType.Suicide = false;
	team.TookDamage(&a, DamageState::NowYellow, &source);
	Check("damage: standing: regroup", team.SpawnCell == nullptr && team.NeedsReGrouping && team.IsReforming);

	team.IsMoving = true;
	fx->teamType.Annoyance = true;
	reset();
	team.TookDamage(&a, DamageState::NowYellow, &a);
	Check("damage on the move: from a member: nothing", untouched());
	team.TookDamage(&a, DamageState::NowYellow, &source);
	Check("damage on the move: an unarmed first member: nothing", untouched());
	fx->unitType->Weapon[0].WeaponType = fx->gun;
	team.Focus = &source;
	team.TookDamage(&a, DamageState::NowYellow, &source);
	Check("damage on the move: from the focus: nothing", untouched());
	team.Focus = nullptr;
	team.TookDamage(&a, DamageState::NowYellow, &source);
	Check("damage on the move: Annoyance: regroup", team.SpawnCell == nullptr && team.NeedsReGrouping && team.IsReforming);
	fx->teamType.Annoyance = false;
	reset();
	team.TookDamage(&a, DamageState::NowYellow, &source);
	Check("damage on the move: no Annoyance: nothing", untouched());
	fx->unitType->Weapon[0].WeaponType = nullptr;
	Unlink(team);
}

// --- 0x6EB490 ---------------------------------------------------------------

void TestCoordinateAttack()
{
	World & world = World_();
	world.Reset();
	world.Rules.Stray = 512;
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Ready(a, 5, 5);
	Ready(b, 5, 6);
	b.CurrentMission = Mission::Attack;
	Link(team, {&a, &b});
	Member foe;
	Ready(foe, 7, 7);
	foe.Owner = &fx->enemy;

	team.CoordinateAttack();
	Check("attack: no focus: done", team.StepCompleted && a.TargetsSet == 0);
	team.StepCompleted = false;

	team.QueuedFocus = &foe;
	team.CoordinateAttack();
	Check("attack: the focus taken from the queued one", team.Focus == &foe);
	Check("attack: a guarding member is sent to attack it", a.QueuedMission == Mission::Attack && a.TargetsSet == 2
		&& a.LastTargetSet == &foe && a.DestinationsSet == 1 && a.LastDestinationSet == nullptr);
	Check("attack: an attacking one only gets the target", b.QueuedMission == Mission::None && b.TargetsSet == 1
		&& b.LastTargetSet == &foe && b.DestinationsSet == 0);
	Check("attack: busy", !team.StepCompleted);

	// Members with a target keep it; Enter, Capture and Sabotage are left;
	// Unload only when the member can deploy.
	a.Target = &b;
	b.Target = &foe;
	a.CurrentMission = Mission::Enter;
	b.CurrentMission = Mission::Unload;
	b.Deployable = true;
	team.CoordinateAttack();
	Check("attack: a target kept, Enter and a deployable Unload left alone", a.TargetsSet == 2 && b.TargetsSet == 1
		&& b.QueuedMission == Mission::None);
	b.Deployable = false;
	team.CoordinateAttack();
	Check("attack: an Unload that cannot deploy is sent", b.QueuedMission == Mission::Attack && b.TargetsSet == 2
		&& b.LastTargetSet == nullptr);
	a.Target = nullptr;
	b.Target = nullptr;

	// A cell focus with something on it: the object.
	team.Focus = &world.At(7, 7);
	world.At(7, 7).FirstObject = &foe;
	team.CoordinateAttack();
	Check("attack: the object on the focus cell", team.Focus == &foe);
	world.At(7, 7).FirstObject = nullptr;

	// Every eighth frame (remainder 4) the leader's fire error is asked;
	// ILLEGAL (5) marks the target not assigned.
	Unsorted::CurrentFrame = 100;
	a.FireError = 5;
	team.CoordinateAttack();
	Check("attack: frame 100: the leader asked, illegal", a.FireErrorsAsked == 1 && a.LastFireErrorTarget == &foe
		&& team.TargetNotAssigned && b.FireErrorsAsked == 0);
	team.TargetNotAssigned = false;
	a.FireError = 0;
	team.CoordinateAttack();
	Check("attack: frame 100: a legal shot", a.FireErrorsAsked == 2 && !team.TargetNotAssigned);
	Unsorted::CurrentFrame = 101;
	team.CoordinateAttack();
	Check("attack: frame 101: not asked", a.FireErrorsAsked == 2);

	// Action 15 with an infiltrating soldier: capture.
	static InfantryTypeClass * spyType = new InfantryTypeClass;
	spyType->Infiltrate = true;
	FakeInfantry spy;
	Ready<FakeInfantry>(spy, 5, 7);
	spy.Type = spyType;
	static ScriptTypeClass * infiltrate = new ScriptTypeClass;
	infiltrate->ActionsCount = 1;
	ScriptActionNode fifteen;
	fifteen.Action = 15;
	fifteen.Argument = 0;
	infiltrate->ScriptActions[0] = fifteen;
	ScriptClass onFifteen;
	onFifteen.Type = infiltrate;
	onFifteen.CurrentMission = 0;
	team.CurrentScript = &onFifteen;
	Link(team, {&spy});
	team.CoordinateAttack();
	Check("attack 15: the spy captures", spy.QueuedMission == Mission::Capture && spy.TargetsSet == 2 && spy.LastTargetSet == &foe);
	team.CurrentScript = &fx->script;

	// An aircraft with a weapon and no ammunition does not hold the step.
	static AircraftTypeClass * planeType = new AircraftTypeClass;
	planeType->Weapon[0].WeaponType = fx->gun;
	FakeAircraft plane;
	Ready<FakeAircraft>(plane, 6, 6);
	plane.Type = planeType;
	plane.Ammo = 0;
	plane.CurrentMission = Mission::Attack;
	Link(team, {&plane});
	team.StepCompleted = false;
	team.CoordinateAttack();
	Check("attack: an empty armed aircraft: done", team.StepCompleted);
	plane.Ammo = 1;
	team.StepCompleted = false;
	team.CoordinateAttack();
	Check("attack: with ammunition: busy", !team.StepCompleted);

	// Inactive members hold it only in limbo on a Droppod type.
	a.InLimbo = true;
	Link(team, {&a});
	team.StepCompleted = false;
	team.CoordinateAttack();
	Check("attack: only a member in limbo: done", team.StepCompleted);
	fx->teamType.Droppod = true;
	team.StepCompleted = false;
	team.CoordinateAttack();
	Check("attack: in limbo on a Droppod type: busy", !team.StepCompleted);
	fx->teamType.Droppod = false;
	a.InLimbo = false;

	// A straggler far from the spawn cell is called back.
	a.IsInitiated = false;
	a.CurrentMission = Mission::Guard;
	team.SpawnCell = &world.At(10, 10);
	int const targets = a.TargetsSet;
	team.CoordinateAttack();
	Check("attack: the straggler called back, not sent", a.QueuedMission == Mission::Move && a.LastDestinationSet == &world.At(10, 10)
		&& a.TargetsSet == targets + 1 && a.LastTargetSet == nullptr && team.StepCompleted);
	team.SpawnCell = nullptr;
	Unlink(team);
	world.Reset();
}

// --- 0x6EBF50 ---------------------------------------------------------------

void TestHandleLagging()
{
	World & world = World_();
	world.Rules.Stray = 512;
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Member c;
	Ready(a, 5, 5);
	Ready(b, 9, 9);
	Ready(c, 5, 6);
	c.CurrentMission = Mission::Move;
	Link(team, {&a, &b, &c});
	team.ClosestMember = &a;
	Check("lagging: not lagging: false", !team.HandleLaggingMembers() && b.DestinationsSet == 0);

	team.IsLagging = true;
	Check("lagging: one far", team.HandleLaggingMembers() && team.IsLagging);
	Check("lagging: the far one moves to the closest member", b.QueuedMission == Mission::Move && b.DestinationsSet == 1
		&& b.LastDestinationSet == &a);
	Check("lagging: a near one not guarding guards", c.QueuedMission == Mission::Guard && c.DestinationsSet == 1
		&& c.LastDestinationSet == nullptr);
	Check("lagging: the closest one itself is left", a.DestinationsSet == 0 && a.QueuedMission == Mission::None);

	b.Destination = &a;
	team.HandleLaggingMembers();
	Check("lagging: one under way is not told again", b.DestinationsSet == 1 && team.IsLagging);
	b.Destination = nullptr;

	// GuardSlower: a member that is not slow strays a third as far (170):
	// c one cell away lags.
	fx->teamType.GuardSlower = true;
	b.Location = Center(5, 4);
	team.HandleLaggingMembers();
	Check("lagging GuardSlower: a cell is too far", c.QueuedMission == Mission::Move && c.LastDestinationSet == &a);
	c.Slow = true;
	b.Slow = true;
	a.Slow = true;
	c.CurrentMission = Mission::Move;
	Check("lagging GuardSlower: slow members keep the full distance", !team.HandleLaggingMembers() && !team.IsLagging);
	fx->teamType.GuardSlower = false;
	Unlink(team);
}

// --- 0x6EBAD0 ---------------------------------------------------------------

void TestCoordinateMove()
{
	World & world = World_();
	world.Reset();
	world.Rules.Stray = 512;
	world.Rules.CloseEnough = 300;
	CellClass & focus = world.At(5, 5);
	TeamClass team;
	Setup(team);
	team.QueuedFocus = &focus;
	team.CoordinateMove();
	Check("move: no members: the focus is not even taken", team.Focus == nullptr);

	Member a;
	Member b;
	Ready(a, 9, 9);
	Ready(b, 5, 6);
	a.Ready = true;
	Link(team, {&a, &b});
	team.QueuedFocus = nullptr;
	team.CoordinateMove();
	Check("move: no focus: nothing", a.DestinationsSet == 0 && b.DestinationsSet == 0);

	team.QueuedFocus = &focus;
	team.IsMoving = true;
	team.CoordinateMove();
	Check("move: the focus taken", team.Focus == &focus);
	Check("move: the far member starts moving to it at once", a.CurrentMission == Mission::Move && a.QueuedMission == Mission::None
		&& a.DestinationsSet == 1 && a.LastDestinationSet == &focus);
	Check("move: the near guarding member is left", b.DestinationsSet == 0 && b.EnterIdles == 0);
	Check("move: not arrived", !team.StepCompleted);

	// Arrived: a mover with no destination and no target idles.
	a.Location = Center(5, 5);
	team.CoordinateMove();
	Check("move: an arrived mover idles", a.DestinationsSet == 2 && a.LastDestinationSet == nullptr && a.EnterIdles == 1
		&& !a.LastEnterIdleInitial && a.LastEnterIdleUnused);
	Check("move: all there and moving: done", team.StepCompleted);
	team.StepCompleted = false;

	// A destination (the field) holds the step; close enough and stopped,
	// the mover idles all the same.
	Loco loco;
	a.Locomotor = &loco;
	loco.Moving = true;
	a.Destination = &world.At(5, 6);
	team.CoordinateMove();
	Check("move: still going: not idled, held", a.EnterIdles == 1 && !team.StepCompleted);
	loco.Moving = false;
	a.Target = &b;
	team.CoordinateMove();
	Check("move: stopped with a target: not idled", a.EnterIdles == 1 && !team.StepCompleted);
	a.Target = nullptr;
	team.CoordinateMove();
	Check("move: stopped close enough: idled", a.EnterIdles == 2 && a.LastDestinationSet == nullptr && !team.StepCompleted);
	a.Destination = nullptr;
	a.Locomotor = nullptr;
	team.IsMoving = false;
	team.CoordinateMove();
	Check("move: all there but not moving: not done", !team.StepCompleted);
	team.IsMoving = true;

	// Unloading holds the step and is left alone.
	b.CurrentMission = Mission::Unload;
	team.CoordinateMove();
	Check("move: one unloading holds the step", !team.StepCompleted && b.DestinationsSet == 0);
	b.CurrentMission = Mission::Guard;

	// Aggressive: a far member busy with a target is left unless flagged.
	fx->teamType.Aggressive = true;
	a.Location = Center(9, 9);
	a.CurrentMission = Mission::Guard;
	a.Target = &b;
	int const destinations = a.DestinationsSet;
	team.CoordinateMove();
	Check("move aggressive: a far member fighting is left", a.DestinationsSet == destinations && a.CurrentMission == Mission::Guard
		&& a.TargetsSet == 0);
	a.unknown_bool_68E = true;
	team.CoordinateMove();
	Check("move aggressive: flagged: the target dropped, sent", a.TargetsSet == 1 && a.LastTargetSet == nullptr
		&& a.CurrentMission == Mission::Move && a.LastDestinationSet == &focus);
	fx->teamType.Aggressive = false;
	a.Target = nullptr;

	// Below the ground (a negative height): far unless the next action is
	// a move to a waypoint.
	a.Location = Center(5, 5);
	a.CurrentMission = Mission::Guard;
	a.Height = -1;
	static ScriptTypeClass * steps = new ScriptTypeClass;
	steps->ActionsCount = 2;
	ScriptActionNode first;
	first.Action = 0;
	first.Argument = 0;
	ScriptActionNode second;
	second.Action = 5;
	second.Argument = 0;
	steps->ScriptActions[0] = first;
	steps->ScriptActions[1] = second;
	ScriptClass onFirst;
	onFirst.Type = steps;
	onFirst.CurrentMission = 0;
	team.CurrentScript = &onFirst;
	int const before = a.DestinationsSet;
	team.CoordinateMove();
	Check("move: under the ground, next action 5: far", a.CurrentMission == Mission::Move && a.DestinationsSet == before + 1);
	second.Action = 3;
	steps->ScriptActions[1] = second;
	a.CurrentMission = Mission::Guard;
	team.CoordinateMove();
	Check("move: under the ground, next action 3: near", a.CurrentMission == Mission::Guard && a.DestinationsSet == before + 1);
	a.Height = 0;
	team.CurrentScript = &fx->script;

	// Lagging members take over: nothing else happens.
	team.IsLagging = true;
	team.ClosestMember = &b;
	a.Location = Center(12, 12);
	a.CurrentMission = Mission::Guard;
	int const lagged = a.DestinationsSet;
	team.CoordinateMove();
	Check("move: lagging: only the lagging orders", a.QueuedMission == Mission::Move && a.CurrentMission == Mission::Guard
		&& a.DestinationsSet == lagged + 1 && a.LastDestinationSet == &b);
	team.IsLagging = false;
	Unlink(team);
	world.Reset();
}

// --- 0x6EB870 ---------------------------------------------------------------

void TestRegroup()
{
	World & world = World_();
	world.Rules.Stray = 512;
	TeamClass team;
	Setup(team);
	team.SpawnCell = &world.At(5, 5);
	team.NeedsReGrouping = true;
	Member a;
	Member b;
	Member c;
	Member d;
	Member e;
	Member f;
	Ready(a, 9, 9);
	Ready(b, 5, 6);
	Ready(c, 5, 4);
	Ready(d, 10, 10);
	Ready(e, 11, 11);
	Ready(f, 12, 12);
	b.CurrentMission = Mission::Move;
	c.CurrentMission = Mission::Area_Guard;
	d.CurrentMission = Mission::Area_Guard;
	d.Target = &a;
	e.CurrentMission = Mission::Area_Guard;
	f.IsAlive = false;
	Link(team, {&a, &b, &c, &d, &e, &f});
	Check("regroup: some far: not yet", !team.Regroup() && team.NeedsReGrouping);
	Check("regroup: a far one moves to the spawn cell", a.QueuedMission == Mission::Move && a.LastDestinationSet == &world.At(5, 5));
	Check("regroup: a near one guards", b.QueuedMission == Mission::Guard && b.DestinationsSet == 1 && b.LastDestinationSet == nullptr);
	Check("regroup: near on area guard: left", c.DestinationsSet == 0 && c.QueuedMission == Mission::None);
	Check("regroup: far on area guard with a target: left", d.DestinationsSet == 0);
	Check("regroup: far on area guard without one: moves", e.QueuedMission == Mission::Move && e.LastDestinationSet == &world.At(5, 5));
	Check("regroup: the dead one is skipped", f.DestinationsSet == 0);
	a.Destination = &world.At(5, 5);
	e.Destination = &world.At(5, 5);
	// Members under way to somewhere count as regrouped.
	Check("regroup: the far ones under way: regrouped", team.Regroup() && !team.NeedsReGrouping);
	a.Destination = nullptr;
	e.Destination = nullptr;
	Unlink(team);
}

// --- 0x6EC250 ---------------------------------------------------------------

void TestSuspendTeams()
{
	TeamTypeClass lowType;
	lowType.Priority = 2;
	TeamTypeClass highType;
	highType.Priority = 5;
	TeamClass low;
	low.Type = &lowType;
	low.Owner = &fx->me;
	TeamClass high;
	high.Type = &highType;
	high.Owner = &fx->me;
	TeamClass foreign;
	foreign.Type = &lowType;
	foreign.Owner = &fx->enemy;
	Member a;
	Member b;
	Ready(a, 5, 5);
	Ready(b, 5, 6);
	Link(low, {&a});
	Link(high, {&b});
	TeamClass * teams[4] = {&low, nullptr, &high, &foreign};
	LentArray<TeamClass *> lent(TeamClass::Array, teams, 4);
	Unsorted::CurrentFrame = 101;
	// [General] SuspendDelay 2 minutes (the rules' constructor's value):
	// 2 x 900 = 1800 frames.
	World & world = World_();
	double const delay = world.Rules.SuspendDelay;
	world.Rules.SuspendDelay = 2.0;
	TeamClass::SuspendTeams(5, &fx->me);
	world.Rules.SuspendDelay = delay;
	Check("suspend: the lower team of the house lets its members go", low.FirstUnit == nullptr && a.Team == nullptr);
	Check("suspend: suspended for SuspendDelay from now", low.IsSuspended && low.JustDisappeared
		&& low.NeedsToDisappear && low.SuspendTimer.StartTime == 101 && low.SuspendTimer.TimeLeft == 1800);
	Check("suspend: the same priority and another house's are left", !high.IsSuspended && b.Team == &high && !foreign.IsSuspended);
	Unlink(high);
}

// --- 0x6EC450 ---------------------------------------------------------------

struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Cursor + count > Bytes.size()) {
			if (read != nullptr) {
				*read = 0;
			}
			return static_cast<long>(0x80004005u);
		}
		std::memcpy(buffer, Bytes.data() + Cursor, count);
		Cursor += count;
		if (read != nullptr) {
			*read = count;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Cursor = 0;
};

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

bool Swizzled(void * field, unsigned id)
{
	DynamicVectorClass<SwizzlePointerClass> const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		if (old.Items[i].Pointer == field && old.Items[i].ID == id) {
			return true;
		}
	}
	return false;
}

void ForgetSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

void TestLoad()
{
	World & world = World_();
	TagClass tag;
	Member a;
	Member b;
	Ready(a, 5, 5);
	Ready(b, 5, 6);
	TeamClass team;
	Setup(team);
	Link(team, {&a, &b});
	team.Tag = &tag;
	team.ClosestMember = &b;
	team.Focus = &world.At(5, 5);
	team.SpawnCell = &a;
	team.QueuedFocus = &world.At(6, 6);
	team.Target = &fx->enemy;
	team.TotalThreatValue = 77;
	team.CreationFrame = 33;
	team.IsMoving = true;
	team.IsSuspended = true;
	team.CountObjects[1] = 2;
	team.SuspendTimer.TimeLeft = 45;
	MemStream stream;
	Check("load: saved", team.Save(&stream, 0) == 0);
	static TeamClass back;
	ForgetSwizzles();
	Check("load: read", back.Load(&stream) == 0);
	Check("load: the ten pointers handed to the swizzle manager", SwizzleManagerClass::Instance.Swizzles_Old.Count == 10
		&& Swizzled(&back.Type, Id(&fx->teamType)) && Swizzled(&back.CurrentScript, Id(&fx->script))
		&& Swizzled(&back.Owner, Id(&fx->me)) && Swizzled(&back.Tag, Id(&tag)) && Swizzled(&back.FirstUnit, Id(&a))
		&& Swizzled(&back.ClosestMember, Id(&b)) && Swizzled(&back.Focus, Id(&world.At(5, 5)))
		&& Swizzled(&back.SpawnCell, Id(&a)) && Swizzled(&back.QueuedFocus, Id(&world.At(6, 6)))
		&& Swizzled(&back.Target, Id(&fx->enemy)));
	Check("load: the old address announced", SwizzleManagerClass::Instance.Swizzles_New.Count == 1);
	Check("load: the values back", back.TotalObjects == 2 && back.TotalThreatValue == 77 && back.CreationFrame == 33
		&& back.IsMoving && back.IsSuspended && !back.IsLagging && back.CountObjects[1] == 2 && back.SuspendTimer.TimeLeft == 45);
	// A null pointer is not asked for.
	team.Tag = nullptr;
	team.Target = nullptr;
	MemStream again;
	team.Save(&again, 0);
	ForgetSwizzles();
	back.Load(&again);
	Check("load: null pointers are not swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 8);
	ForgetSwizzles();
	MemStream empty;
	Check("load: a failed read", static_cast<int>(back.Load(&empty)) < 0 && SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	// The loaded words are not pointers on this host: cleared before the
	// static goes.
	back.Type = nullptr;
	back.CurrentScript = nullptr;
	back.Owner = nullptr;
	back.Tag = nullptr;
	back.FirstUnit = nullptr;
	back.ClosestMember = nullptr;
	back.Focus = nullptr;
	back.SpawnCell = nullptr;
	back.QueuedFocus = nullptr;
	back.Target = nullptr;
	ForgetSwizzles();
	Unlink(team);
	team.Tag = nullptr;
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
	TestFetchLeader();
	TestBeginMoving();
	TestRecalculate();
	TestCanAddMember();
	TestAddMember();
	TestRecruit();
	TestDelta6ConsideredAs();
	TestCalcCenter();
	TestTookDamage();
	TestCoordinateAttack();
	TestHandleLagging();
	TestCoordinateMove();
	TestRegroup();
	TestSuspendTeams();
	TestLoad();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
