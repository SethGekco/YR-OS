// TeamClass::Update, the team's logic frame (wave 12b, upper range).
// VERIFIES 0x6E9140
// VERIFIES 0x6EC770 (TeamClass::Step_MoveToCell, through action 4)
// VERIFIES 0x6ED770 (TeamClass::Step_Guard, through action 5)
// VERIFIES 0x6EDE10 (TeamClass::Step_JumpToLine, through action 6)
// VERIFIES 0x6EDA90 (TeamClass::Step_SetGlobal, through action 12)
// VERIFIES 0x6EDDC0 (TeamClass::Step_IdleAnim, through action 13)
// VERIFIES 0x6ECF50 (TeamClass::Step_ChangeHouse, through action 20)
// VERIFIES 0x6EC730 (TeamClass::Step_MoveToShroud, through action 22)
// VERIFIES 0x6EDE80 (TeamClass::Step_Nothing, through action 24)
// VERIFIES 0x6EDF90 (TeamClass::Step_BeginProduction, through action 29)
// VERIFIES 0x6EDFB0 (TeamClass::Step_FireSale, through action 30)
// VERIFIES 0x6EDFD0 (TeamClass::Step_SelfDestruct, through action 31)
// VERIFIES 0x6EE050 (TeamClass::Step_DeleteMembers, through action 37)
// VERIFIES 0x6EDAC0 (TeamClass::Step_ClearGlobal, through action 38)
// VERIFIES 0x6EDAF0 (TeamClass::Step_SetLocal, through action 39)
// VERIFIES 0x6EDB20 (TeamClass::Step_ClearLocal, through action 40)
// VERIFIES 0x6EF450 (TeamClass::Step_GreatSuccess, through action 49)
// VERIFIES 0x6EF5C0 (TeamClass::Step_FlashMembers, through action 50)
// VERIFIES 0x6ECB50 (TeamClass::Step_EnterGrinder, through action 60)
// VERIFIES 0x6ECBA0 (TeamClass::Step_EnterTankBunker, through action 61)
// VERIFIES 0x6ECBF0 (TeamClass::Step_EnterBioReactor, through action 62)
// VERIFIES 0x6ECC40 (TeamClass::Step_EnterBattleBunker, through action 63)
// VERIFIES 0x6ECC90 (TeamClass::Step_GarrisonStructure, through action 64)
// (Wave 25b: the out-of-line copies of those cases, which Update now
// calls; the same instructions as the cases, by hand from the
// disassembly.)
//
// Expected values by hand from the pseudocode and the disassembly. The
// members are recorders (tests/fakes.h) with the slots the frame asks
// answered by the test; the step handlers it hands actions to are the
// converted ones (tested in w12t_teamscript_test and
// w12u_teamsteps_test), so only that the right one ran is checked here.
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <initializer_list>

using namespace W10a;

namespace {

// A member whose bunker slots, idle animation and panic the test answers
// or counts, and that dies of any damage.
class Member : public FakeUnit
{
public:
	bool EnterGrinder() override { ++Enters[0]; return Enter == 60; }
	bool EnterTankBunker() override { ++Enters[1]; return Enter == 61; }
	bool EnterBioReactor() override { ++Enters[2]; return Enter == 62; }
	bool EnterBattleBunker() override { ++Enters[3]; return Enter == 63; }
	bool GarrisonStructure() override { ++Enters[4]; return Enter == 64; }
	void PlayIdleAnim(int animNumber) override { LastIdleAnim = animNumber; }
	void Panic() override { ++Panics; }
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		DamageState const state = FakeUnit::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
			preventPassengerEscape, attackingHouse);
		Health = 0;
		return state;
	}
	int Enter = 0;
	int Enters[5] = {};
	int LastIdleAnim = -1;
	int Panics = 0;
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
		me.Type = &country;
		follower->SpeedType = 2;
		follower->LeadershipRating = 1;
		force.CountEntries = 1;
		force.Entries[0] = TaskForceEntryStruct{2, follower};
		teamType.TaskForce = &force;
		script.Type = scriptType;
		script.CurrentMission = -1;
	}

	HouseTypeClass country;
	HouseClass me;
	UnitTypeClass * follower = new UnitTypeClass;
	TaskForceClass force;
	TeamTypeClass teamType;
	ScriptTypeClass * scriptType = new ScriptTypeClass;
	ScriptClass script;
};

Fixture * fx = nullptr;
World * theWorld = nullptr;

void Ready(Member & member, int x, int y)
{
	member.Type = fx->follower;
	member.Owner = &fx->me;
	member.IsAlive = true;
	member.IsOnMap = true;
	member.IsInPlayfield = true;
	member.Health = 100;
	member.InLimbo = false;
	member.IsInitiated = true;
	member.Location = Center(x, y);
	member.Ready = false;
	member.CurrentMission = Mission::Guard;
	member.QueuedMission = Mission::None;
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

// A moving team at full strength (no recruiting) of the fixture's house,
// on step 0 of a two-step script.
void Moving(TeamClass & team)
{
	team.Type = &fx->teamType;
	team.Owner = &fx->me;
	team.CurrentScript = &fx->script;
	team.IsMoving = true;
	team.IsFullStrength = true;
	team.IsHasBeen = true;
	team.IsReforming = false;
	team.IsUnderStrength = false;
	team.StepCompleted = false;
	team.TargetNotAssigned = false;
}

// Runs one frame on action `action` with `argument`; a first pass is had
// through TargetNotAssigned.
void Run(TeamClass & team, int action, int argument, bool firstPass)
{
	ScriptActionNode node;
	node.Action = action;
	node.Argument = argument;
	fx->scriptType->ScriptActions[0] = node;
	fx->scriptType->ActionsCount = 2;
	fx->script.CurrentMission = 0;
	team.StepCompleted = false;
	team.TargetNotAssigned = firstPass;
	team.Update();
}

void TestSuspended()
{
	TeamClass team;
	team.Type = &fx->teamType;
	team.Owner = &fx->me;
	team.CurrentScript = &fx->script;
	team.IsFullStrength = true;
	team.IsSuspended = true;
	team.SuspendTimer.StartTime = Unsorted::CurrentFrame;
	team.SuspendTimer.TimeLeft = 10;
	team.Update();
	Check("suspended: still waiting, nothing done", team.IsSuspended && !team.IsMoving);

	// The time is up: the suspension ends and a full team sets out
	// (BeginMoving); its first step then runs on a first pass.
	Member a;
	Ready(a, 6, 6);
	a.ArchiveTarget = &theWorld->At(1, 1);
	Link(team, {&a});
	team.SuspendTimer.StartTime = Unsorted::CurrentFrame - 20;
	ScriptActionNode node;
	node.Action = 50; // flash, first pass only
	node.Argument = 33;
	fx->scriptType->ScriptActions[0] = node;
	fx->scriptType->ActionsCount = 2;
	team.Update();
	Check("suspension over", !team.IsSuspended);
	Check("full strength: the team set out", team.IsMoving && team.IsHasBeen);
	Check("set out: the script moved to its first step", fx->script.CurrentMission == 0);
	Check("set out: a member's archive target dropped", a.ArchiveTarget == nullptr);
	Check("set out: the first step on a first pass, done", a.Flashing.DurationRemaining == 33 && team.StepCompleted);
	Check("set out: the center computed", team.SpawnCell != nullptr);
	Unlink(team);
}

void TestDisappearingTeams()
{
	// Gone after having been at full strength without members.
	int const teams = TeamClass::Array.Count;
	// (NeedsToDisappear, set by the constructor, is cleared throughout so
	// that Recalculate, tested in w12t_teammembers_test, does not delete
	// the team first.)
	TeamClass * const doomed = new TeamClass(&fx->teamType, &fx->me, 0);
	ScriptClass * const script = doomed->CurrentScript;
	doomed->NeedsToDisappear = false;
	doomed->IsHasBeen = true;
	doomed->IsLeavingMap = true;
	doomed->Update();
	Check("empty after full strength: deleted", TeamClass::Array.Count == teams);
	--fx->teamType.cntInstances;
	delete script;

	// A multiplayer team that never filled: gone after the delay.
	SessionClass::Instance.GameMode = 1;
	theWorld->Rules.DissolveUnfilledTeamDelay = 100;
	TeamClass * const young = new TeamClass(&fx->teamType, &fx->me, 0);
	ScriptClass * const youngScript = young->CurrentScript;
	young->NeedsToDisappear = false;
	young->CreationFrame = Unsorted::CurrentFrame - 100;
	young->Update();
	Check("unfilled multiplayer team: kept until past the delay", TeamClass::Array.Count == teams + 1);
	young->CreationFrame = Unsorted::CurrentFrame - 101;
	young->Update();
	Check("unfilled multiplayer team: deleted past the delay", TeamClass::Array.Count == teams);
	SessionClass::Instance.GameMode = 0;
	--fx->teamType.cntInstances;
	delete youngScript;

	// The script is over: the team deletes itself on the next completed
	// step.
	TeamClass * const done = new TeamClass(&fx->teamType, &fx->me, 0);
	ScriptClass * const doneScript = done->CurrentScript;
	Member a;
	Ready(a, 6, 6);
	Link(*done, {&a});
	done->CurrentScript = &fx->script;
	done->NeedsToDisappear = false;
	done->IsUnderStrength = false;
	done->IsMoving = true;
	done->IsHasBeen = true;
	done->IsFullStrength = true;
	done->StepCompleted = true;
	fx->scriptType->ActionsCount = 1;
	fx->script.CurrentMission = 0;
	int const before = TeamClass::Array.Count;
	done->Update();
	Check("script over: deleted", TeamClass::Array.Count == before - 1);
	Check("script over: the script ran past its last step", fx->script.CurrentMission == 1);
	// Outside a running game the destructor leaves the members linked.
	a.Team = nullptr;
	a.NextTeamMember = nullptr;
	--fx->teamType.cntInstances;
	delete doneScript;
}

void TestRegroupAndMove()
{
	TeamClass team;
	Moving(team);
	Member a;
	Ready(a, 6, 6);
	Link(team, {&a});
	// Reforming: the team regroups around its center (the member is
	// there, so it is done) and stops reforming; no step runs.
	team.IsReforming = true;
	Run(team, 49, 0, false);
	Check("reforming: regrouped, reforming over, no step", !team.IsReforming && !team.AchievedGreatSuccess
		&& !team.StepCompleted);
	// Not moving and not full: no step either.
	team.IsMoving = false;
	team.IsFullStrength = false;
	team.IsHasBeen = true;
	Run(team, 49, 0, false);
	Check("not moving: no step", !team.AchievedGreatSuccess && !team.IsMoving);
	Unlink(team);
}

void TestActions()
{
	TeamClass team;
	Moving(team);
	Member a;
	Member b;
	Ready(a, 6, 6);
	Ready(b, 7, 6);
	Link(team, {&a, &b});

	Run(team, 24, 0, false);
	Check("24: done", team.StepCompleted);
	Run(team, 2, 0, false);
	Check("2: nothing, not done", !team.StepCompleted);
	Run(team, 65, 0, false);
	Check("above 64: nothing", !team.StepCompleted);
	Run(team, -1, 0, false);
	Check("negative: nothing", !team.StepCompleted);

	Run(team, 6, 5, false);
	Check("6: jump to line 5 (mission 3)", fx->script.CurrentMission == 3 && team.StepCompleted);

	Run(team, 12, 7, false);
	Check("12: global 7 set", theWorld->Scenario.GlobalVariables[7].Value && team.StepCompleted);
	Run(team, 38, 7, false);
	Check("38: global 7 cleared", !theWorld->Scenario.GlobalVariables[7].Value && team.StepCompleted);
	Run(team, 39, 9, false);
	Check("39: local 9 set", theWorld->Scenario.LocalVariables[9].Value && team.StepCompleted);
	Run(team, 40, 9, false);
	Check("40: local 9 cleared", !theWorld->Scenario.LocalVariables[9].Value);

	Run(team, 13, 3, false);
	Check("13: idle animation 3 for each", a.LastIdleAnim == 3 && b.LastIdleAnim == 3 && team.StepCompleted);
	Run(team, 19, 0, false);
	Check("19: everyone panics (Step_Panic)", a.Panics == 1 && b.Panics == 1 && team.StepCompleted);

	int const mode = fx->me.AIMode;
	Run(team, 29, 0, false);
	Check("29: production begins", fx->me.Production && team.StepCompleted);
	Run(team, 30, 0, false);
	Check("30: AI mode 4", fx->me.AIMode == 4);
	fx->me.AIMode = mode;
	fx->me.Production = false;

	Run(team, 49, 0, false);
	Check("49: great success", team.AchievedGreatSuccess && team.StepCompleted);
	team.AchievedGreatSuccess = false;

	a.Flashing.DurationRemaining = 0;
	Run(team, 50, 12, false);
	Check("50: only on a first pass", a.Flashing.DurationRemaining == 0 && !team.StepCompleted);
	team.Focus = &theWorld->At(3, 3);
	Run(team, 50, 12, true);
	Check("50: members flash", a.Flashing.DurationRemaining == 12 && b.Flashing.DurationRemaining == 12
		&& team.StepCompleted);
	Check("first pass: TargetNotAssigned cleared, focus dropped", !team.TargetNotAssigned && team.Focus == nullptr);

	// Not a first pass: a missing focus falls back to the queued one.
	team.Focus = nullptr;
	team.QueuedFocus = &theWorld->At(2, 2);
	Run(team, 24, 0, false);
	Check("focus falls back to the queued focus", team.Focus == &theWorld->At(2, 2));

	// 5: the guard timer starts on the first pass; argument 0 is done at
	// once, the argument also lands in the clock word.
	Run(team, 5, 4, true);
	Check("5: the timer, not done", team.GuardAreaTimer.StartTime == Unsorted::CurrentFrame
		&& team.GuardAreaTimer.Clock == 4 && team.GuardAreaTimer.TimeLeft == 60 && !team.StepCompleted);
	Run(team, 5, 0, true);
	Check("5: no time: done", team.GuardAreaTimer.TimeLeft == 0 && team.StepCompleted);

	// 4: move to cell x + y * 128.
	Run(team, 4, 3 * 128 + 5, true);
	Check("4: the cell is the target", team.QueuedFocus == &theWorld->At(5, 3));
	team.QueuedFocus = nullptr;
	team.Focus = nullptr;

	// 31: everyone takes C4 damage of its health until no one is left.
	WarheadTypeClass c4;
	theWorld->Rules.C4Warhead = &c4;
	Run(team, 31, 0, false);
	Check("31: each killed once with C4, defenses ignored", a.DamagesReceived == 1 && b.DamagesReceived == 1
		&& a.LastDamage == 100 && a.LastDamageWarhead == &c4 && a.LastDamageIgnoredDefenses
		&& !a.LastDamagePreventedEscape && a.LastDamageAttacker == nullptr && team.StepCompleted);
	a.Health = 100;
	b.Health = 100;
	theWorld->Rules.C4Warhead = nullptr;

	// 20: every member changes hands to the house of the country index.
	Run(team, 20, 0, false);
	Check("20: handed to country 0's house, announced", a.LastOwningHouseSet == HouseClass::FindByCountryIndex(0)
		&& b.LastOwningHouseAnnounce && team.StepCompleted);

	// 37: limboed and destroyed.
	Run(team, 37, 0, false);
	Check("37: limbo then UnInit for each", a.Limbos == 1 && a.UnInits == 1 && b.Limbos == 1 && b.UnInits == 1
		&& team.StepCompleted);

	// 60 to 64: the member that enters leaves the team.
	int const slots[5] = {60, 61, 62, 63, 64};
	bool all = true;
	for (int k = 0; k < 5; ++k) {
		Unlink(team);
		Ready(a, 6, 6);
		Ready(b, 7, 6);
		Link(team, {&a, &b});
		a.Enter = 0;
		b.Enter = slots[k];
		int const asked = a.Enters[k];
		Run(team, slots[k], 0, false);
		all = all && a.Enters[k] == asked + 1 && a.Team == &team && b.Team == nullptr && team.FirstUnit == &a
			&& team.StepCompleted;
	}
	Check("60..64: grinder, tank bunker, bio reactor, battle bunker, garrison: the entering member leaves", all);
	Unlink(team);
}

void TestRunForShroud()
{
	TeamClass team;
	Moving(team);
	Member a;
	Ready(a, 6, 6);
	Link(team, {&a});
	// Every cell mapped but (9, 9) (and the cell off the map): the
	// shrouded cell found near the spawn cell (MapClass::ShroudedCellNear,
	// converted in wave 13a) is that one.
	unsigned const mapped = static_cast<unsigned>(AltCellFlag::Mapped);
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			theWorld->At(x, y).AltFlags |= mapped;
		}
	}
	theWorld->At(9, 9).AltFlags &= ~mapped;
	unsigned const invalidFlags = MapClass::InvalidCell.AltFlags;
	MapClass::InvalidCell.AltFlags |= mapped;
	CellClass * const answer = &theWorld->At(9, 9);
	Run(team, 22, 0, true);
	Check("22: the shrouded cell near the spawn cell is the target", team.SpawnCell != nullptr
		&& team.QueuedFocus == answer);
	team.QueuedFocus = nullptr;
	Run(team, 22, 0, false);
	Check("22: not again after the first pass", team.QueuedFocus == nullptr);
	MapClass::InvalidCell.AltFlags = invalidFlags;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			theWorld->At(x, y).AltFlags &= ~mapped;
		}
	}
	Unlink(team);
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	static Fixture fixture;
	fx = &fixture;
	TestSuspended();
	TestDisappearingTeams();
	TestRegroupAndMove();
	TestActions();
	TestRunForShroud();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
