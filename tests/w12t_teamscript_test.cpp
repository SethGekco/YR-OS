// TeamClass: the script step handlers and the building searches (wave 12a,
// team range).
// VERIFIES 0x6EC7D0
// VERIFIES 0x6EC9A0
// VERIFIES 0x6ECA70
// VERIFIES 0x6ECE60
// VERIFIES 0x6ECF10
// VERIFIES 0x6ECFB0
// VERIFIES 0x6ED030
// VERIFIES 0x6ED200
// VERIFIES 0x6EDB50
// VERIFIES 0x6EDC70
// VERIFIES 0x6EDCA0
// VERIFIES 0x6EDD60
// VERIFIES 0x6EDD90
// VERIFIES 0x6EDE40
// VERIFIES 0x6EDE60
// VERIFIES 0x6EDF10
// VERIFIES 0x6EE0A0
// VERIFIES 0x6EE0E0
// VERIFIES 0x6EE1F0
// VERIFIES 0x6EE230
// VERIFIES 0x6EE2A0
// VERIFIES 0x6EE310
// VERIFIES 0x6EE3F0
// VERIFIES 0x6EE5C0
// VERIFIES 0x6EEBD0
// VERIFIES 0x6EEEA0
// VERIFIES 0x6EF110
// VERIFIES 0x6EF470
// VERIFIES 0x6EF610
//
// Expected values by hand from the pseudocode and the disassembly. Where a
// handler asks MapClass::NearByLocation for a free cell, or
// LightningStorm::Start draws a random cell, the expected cell comes from
// calling the same converted function (or a copy of the randomizer) as a
// model with the arguments worked out by hand. The members are recorders
// (tests/fakes.h): SetTarget and SetDestination record and leave the
// fields alone, so the handlers' later reads of Target and Destination see
// what the test put there.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "locomotion/locomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/destroyedobjects.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"

#include <initializer_list>

using namespace W10a;

namespace {

World * theWorld = nullptr;

World & World_()
{
	return *theWorld;
}

// A team member that records the slots the handlers reach.
class Member : public FakeUnit
{
public:
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	void Panic() override { ++Panics; }
	void UnPanic() override { ++UnPanics; }
	void GoBerzerk() override { ++Berzerks; }
	bool IsArmed() const override { return Armed; }
	int IsCellOccupied(CellClass * destination, FacingType, int, CellClass *, bool) const override
	{
		++OccupiedAsked;
		LastOccupiedCell = destination;
		return Occupied;
	}
	bool vt_entry_4E0() const override { return false; }

	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterMission = false;
	bool LastScatterDestination = true;
	int Panics = 0;
	int UnPanics = 0;
	int Berzerks = 0;
	bool Armed = false;
	int Occupied = 0;
	mutable int OccupiedAsked = 0;
	mutable CellClass * LastOccupiedCell = nullptr;
};

// A locomotor that answers Moving and records the turns.
class Loco : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override
	{
		++Turns;
		LastTurn = facing;
	}
	bool Moving = false;
	int Turns = 0;
	DirStruct LastTurn{0, 0};
};

CoordStruct Center(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// The objects every test shares: never deleted (the type destructors
// announce to the rules, which live in the world).
struct Fixture
{
	Fixture()
	{
		me.ArrayIndex = 0;
		enemy.ArrayIndex = 1;
		ally.ArrayIndex = 2;
		other.ArrayIndex = 3;
		me.Allies = 1u << 2;
		me.Type = &country;
		enemy.Type = &country;
		ally.Type = &allyCountry;
		other.Type = &country;
		unitType->SpeedType = 2; // the world lets speed type 2 walk on clear ground
		transportType->SpeedType = 2;
		transportType->Passengers = 2;
		force.CountEntries = 2;
		force.Entries[0] = TaskForceEntryStruct{1, transportType};
		force.Entries[1] = TaskForceEntryStruct{3, unitType};
		teamType.TaskForce = &force;
		script.Type = scriptType;
		script.CurrentMission = -1;
	}

	HouseTypeClass country;
	HouseTypeClass allyCountry;
	HouseClass me;
	HouseClass enemy;
	HouseClass ally;
	HouseClass other;
	UnitTypeClass * unitType = new UnitTypeClass;
	UnitTypeClass * transportType = new UnitTypeClass;
	TaskForceClass force;
	TeamTypeClass teamType;
	ScriptTypeClass * scriptType = new ScriptTypeClass;
	ScriptClass script;
};

Fixture * fx = nullptr;

// A live, initiated member of `fx->me` at the centre of cell (x, y) that
// takes queued missions without starting them (ReadyToNextMission false).
void Ready(Member & member, int x, int y, UnitTypeClass * type = nullptr)
{
	member.Type = type != nullptr ? type : fx->unitType;
	member.Owner = &fx->me;
	member.IsAlive = true;
	member.Health = 100;
	member.InLimbo = false;
	member.IsInitiated = true;
	member.Location = Center(x, y);
	member.Ready = false;
	member.CurrentMission = Mission::Guard;
}

// A team of `fx->teamType` owned by `fx->me` on the shared script.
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

// --- 0x6ECF10, 0x6EDD60, 0x6EDC70, 0x6EDD90 --------------------------------

void TestEveryMember()
{
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Ready(a, 6, 6);
	Ready(b, 7, 6);
	Link(team, {&a, &b});
	ScriptActionNode node = Node(0, 0);

	team.Step_Scatter(&node, true);
	Check("scatter: each member once, from the zero position, the mission ignored, the destination not",
		a.Scatters == 1 && b.Scatters == 1 && a.LastScatter.X == 0 && a.LastScatter.Y == 0 && a.LastScatter.Z == 0
			&& a.LastScatterMission && !a.LastScatterDestination);
	Check("scatter: done", team.StepCompleted);

	team.StepCompleted = false;
	team.Step_Panic(&node, false);
	Check("panic: each member, done", a.Panics == 1 && b.Panics == 1 && team.StepCompleted);
	team.StepCompleted = false;
	team.Step_UnPanic(&node, true);
	Check("unpanic: each member, done", a.UnPanics == 1 && b.UnPanics == 1 && team.StepCompleted);
	team.StepCompleted = false;
	team.Step_GoBerzerk(&node, true);
	Check("berzerk: each member, done", a.Berzerks == 1 && b.Berzerks == 1 && team.StepCompleted);

	Unlink(team);
	team.StepCompleted = false;
	team.Step_Scatter(&node, true);
	Check("scatter: no members, still done", team.StepCompleted && a.Scatters == 1);
}

// --- 0x6ED030 ---------------------------------------------------------------

void TestChangeScript()
{
	static ScriptTypeClass * first = new ScriptTypeClass;
	static ScriptTypeClass * second = new ScriptTypeClass;
	ScriptTypeClass * items[2] = {first, second};
	LentArray<ScriptTypeClass *> lent(ScriptTypeClass::Array, items, 2);
	TeamClass team;
	Setup(team);
	team.CurrentScript = new ScriptClass(first);
	team.CurrentScript->CurrentMission = 4;
	int const scripts = ScriptClass::Array.Count;
	ScriptActionNode node = Node(0, 1);
	team.Step_ChangeScript(&node, true);
	Check("change script: the old one deleted, the new one listed", ScriptClass::Array.Count == scripts
		&& ScriptClass::Array.Items[scripts - 1] == team.CurrentScript);
	Check("change script: of type 1, on no step", team.CurrentScript->Type == second && team.CurrentScript->CurrentMission == -1);
	Check("change script: the step is not marked done", !team.StepCompleted);

	if constexpr (Fixes::Enabled) {
		// The executable reads the type past the array (FIX
		// TeamChangeScriptGuards).
		node.Argument = 2;
		team.Step_ChangeScript(&node, false);
		Check("change script: an index past the array gives a script without a type", team.CurrentScript != nullptr
			&& team.CurrentScript->Type == nullptr && ScriptClass::Array.Count == scripts);
	}
	delete team.CurrentScript;
	team.CurrentScript = nullptr;
}

// --- 0x6EF470 ---------------------------------------------------------------

void TestCarryingAircraft()
{
	static AircraftTypeClass * plane = new AircraftTypeClass;
	static AircraftTypeClass * carrier = new AircraftTypeClass;
	carrier->Passengers = 3;
	TaskForceClass force;
	force.CountEntries = 3;
	// An entry without a type is asked its kind through null in the
	// executable (a fault): only with the fixes; a vehicle otherwise.
	force.Entries[0] = TaskForceEntryStruct{1, Fixes::Enabled ? nullptr : fx->transportType};
	force.Entries[1] = TaskForceEntryStruct{1, plane};
	force.Entries[2] = TaskForceEntryStruct{1, fx->transportType};
	TeamTypeClass type;
	type.TaskForce = &force;
	TeamClass team;
	team.Type = &type;
	Check("carrier: no type (fix), an aircraft without room, a vehicle with room: no", !team.HasCarryingAircraftType());
	force.Entries[3] = TaskForceEntryStruct{1, carrier};
	Check("carrier: an entry past the count is not read", !team.HasCarryingAircraftType());
	force.CountEntries = 4;
	Check("carrier: an aircraft type with room: yes", team.HasCarryingAircraftType());
	type.TaskForce = nullptr;
}

// --- 0x6ED200 ---------------------------------------------------------------

void TestLoadOntoTransport()
{
	TeamClass team;
	Setup(team);
	ScriptActionNode node = Node(0, 0);
	Member t;
	Member p;
	Ready(t, 6, 7, fx->transportType);
	Ready(p, 6, 6);

	// Nobody with room.
	Link(team, {&p});
	team.Step_LoadOntoTransport(&node, true);
	Check("load: no transport: done at once", team.StepCompleted && p.DestinationsSet == 0);

	// A full transport is none.
	team.StepCompleted = false;
	t.Passengers.NumPassengers = 2;
	Link(team, {&t, &p});
	team.Step_LoadOntoTransport(&node, true);
	Check("load: a full transport is none", team.StepCompleted && p.DestinationsSet == 0);
	t.Passengers.NumPassengers = 1;

	// A transport in radio contact waits.
	team.StepCompleted = false;
	t.RadioLinks.SetCapacity(1);
	t.RadioLinks.Items[0] = &p;
	team.Step_LoadOntoTransport(&node, true);
	Check("load: a transport in contact: nothing yet", !team.StepCompleted && p.DestinationsSet == 0 && p.TargetsSet == 0);
	t.RadioLinks.Items[0] = nullptr;

	// One passenger is sent in.
	team.Step_LoadOntoTransport(&node, true);
	Check("load: the passenger is told to enter the transport", p.QueuedMission == Mission::Enter && p.TargetsSet == 1
		&& p.LastTargetSet == nullptr && p.DestinationsSet == 1 && p.LastDestinationSet == &t);
	Check("load: not done", !team.StepCompleted);
	Check("load: the transport is not told anything", t.DestinationsSet == 0 && t.TargetsSet == 0);

	// Entering: nothing new, not done.
	p.CurrentMission = Mission::Enter;
	team.Step_LoadOntoTransport(&node, false);
	Check("load: one entering holds the step", !team.StepCompleted && p.DestinationsSet == 1);

	// Aboard (in limbo): done; the transport keeps no return point.
	p.InLimbo = true;
	team.Step_LoadOntoTransport(&node, false);
	Check("load: all aboard: done", team.StepCompleted && t.ArchiveTarget == nullptr);

	// A type whose transports come back: the transport's cell is kept.
	fx->teamType.TransportsReturnOnUnload = true;
	team.StepCompleted = false;
	t.Location = CoordStruct{6 * 256 + 10, 7 * 256 + 250, 0};
	team.Step_LoadOntoTransport(&node, false);
	Check("load: the cell to come back to", team.StepCompleted && t.ArchiveTarget == &World_().At(6, 7));
	fx->teamType.TransportsReturnOnUnload = false;
	t.ArchiveTarget = nullptr;

	// The members are looked at only while the team counts more than one.
	p.InLimbo = false;
	p.CurrentMission = Mission::Guard;
	team.StepCompleted = false;
	team.TotalObjects = 1;
	team.Step_LoadOntoTransport(&node, false);
	Check("load: a team of one is aboard", team.StepCompleted && p.DestinationsSet == 1);
	team.TotalObjects = 2;

	// A straggler far from the spawn cell is called back and does not
	// hold the step.
	World_().Rules.Stray = 512;
	team.SpawnCell = &World_().At(10, 10);
	p.IsInitiated = false;
	team.StepCompleted = false;
	team.Step_LoadOntoTransport(&node, false);
	Check("load: the straggler goes to the spawn cell", p.QueuedMission == Mission::Move && p.DestinationsSet == 2
		&& p.LastDestinationSet == &World_().At(10, 10) && p.TargetsSet == 2);
	Check("load: a straggler does not hold the step", team.StepCompleted);
	team.SpawnCell = nullptr;
	Unlink(team);
}

// --- 0x6EDCA0 ---------------------------------------------------------------

void TestForceFacing()
{
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Member c;
	Ready(a, 6, 6);
	Ready(b, 7, 6);
	Ready(c, 6, 7);
	Loco la;
	Loco lb;
	a.Locomotor = &la;
	b.Locomotor = &lb;
	b.PrimaryFacing.SetCurrent(DirStruct{0x4000, 0});
	Link(team, {&a, &b, &c});
	ScriptActionNode node = Node(0, 2);
	team.Step_ForceFacing(&node, true);
	Check("facing: eighth 2 is 0x4000; the one facing elsewhere turns", la.Turns == 1 && la.LastTurn.Raw == 0x4000
		&& la.LastTurn.Padding == 0);
	Check("facing: the one facing that way does not; none without a locomotor", lb.Turns == 0);
	Check("facing: all standing: done", team.StepCompleted);

	team.StepCompleted = false;
	lb.Moving = true;
	team.Step_ForceFacing(&node, false);
	Check("facing: one moving: not done; the others turned again", !team.StepCompleted && la.Turns == 2 && lb.Turns == 0);

	// The argument is shifted into the 16-bit word: eighth 9 is eighth 1.
	lb.Moving = false;
	node.Argument = 9;
	team.Step_ForceFacing(&node, false);
	Check("facing: eighth 9 wraps to 0x2000", la.LastTurn.Raw == 0x2000 && lb.LastTurn.Raw == 0x2000 && team.StepCompleted);
	a.Locomotor = nullptr;
	b.Locomotor = nullptr;
	Unlink(team);
}

// --- 0x6EDE40, 0x6EDE60 -----------------------------------------------------

void TestWinLose()
{
	TeamClass team;
	Setup(team);
	ScriptActionNode node = Node(0, 0);
	HouseClass::CurrentPlayer = nullptr;
	team.Step_PlayerWins(&node, true);
	Check("wins: no player: only done", team.StepCompleted);
	team.StepCompleted = false;
	team.Step_PlayerLoses(&node, true);
	Check("loses: no player: only done", team.StepCompleted);

	// A computer player in a campaign: the flags and the grace timer only.
	static HouseClass player;
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = &player;
	team.StepCompleted = false;
	team.Step_PlayerWins(&node, true);
	Check("wins: the player has won, the grace timer runs from now", player.IsWinner && !player.IsLoser
		&& player.BorrowedTime.StartTime == Unsorted::CurrentFrame && team.StepCompleted);
	team.StepCompleted = false;
	team.Step_PlayerLoses(&node, true);
	Check("loses: the player has lost (the win cleared)", player.IsLoser && !player.IsWinner && team.StepCompleted);
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = mode;
}

// --- 0x6EDF10 ---------------------------------------------------------------

void TestReduceTiberium()
{
	World & world = World_();
	world.Reset();
	static OverlayTypeClass overlays[5];
	static OverlayTypeClass * overlayItems[5];
	for (int i = 0; i < 5; ++i) {
		overlays[i].ArrayIndex = i;
		overlayItems[i] = &overlays[i];
	}
	overlays[4].Tiberium = true;
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlayItems, 5);
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &overlays[4];
	ore.NumImages = 1;
	TiberiumClass * oreItems[1] = {&ore};
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = oreItems;
	TiberiumClass::Array.Count = 1;
	for (int x = 5; x <= 7; ++x) {
		world.At(x, 6).OverlayTypeIndex = 4;
		world.At(x, 6).OverlayData = 250;
	}
	world.At(9, 9).OverlayTypeIndex = 4;
	world.At(9, 9).OverlayData = 200;

	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Member c;
	Ready(a, 6, 6);
	Ready(b, 6, 6);
	Ready(c, 9, 9);
	Link(team, {&a, &b, &c});
	ScriptActionNode node = Node(0, 0);
	team.Step_ReduceTiberium(&node, true);
	// MapClass::ReduceTiberiumAround takes 109 steps off the member's own
	// cell (its quirk), once per member standing there.
	CheckIs("tiberium: two members on (6, 6)", world.At(6, 6).OverlayData, 250 - 2 * 109);
	CheckIs("tiberium: one on (9, 9)", world.At(9, 9).OverlayData, 200 - 109);
	Check("tiberium: the cells beside keep theirs", world.At(5, 6).OverlayData == 250 && world.At(7, 6).OverlayData == 250);
	Check("tiberium: done", team.StepCompleted);
	Unlink(team);

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	world.Reset();
}

// --- 0x6EE0A0, 0x6EE0E0 -----------------------------------------------------

void TestLightningStorm()
{
	World & world = World_();
	bool const active = LightningStorm::Active;
	int const deferment = LightningStorm::Deferment;
	bool const timeToEnd = LightningStorm::TimeToEnd;
	CellStruct const coords = LightningStorm::Coords;
	HouseClass * const owner = LightningStorm::Owner;
	int const duration = LightningStorm::Duration;
	LTRBStruct const bounds = MapClass::Instance.MapCoordBounds;

	TeamClass team;
	Setup(team);
	ScriptActionNode node = Node(0, 300);

	// A storm under way: not started again.
	LightningStorm::Active = true;
	LightningStorm::Coords = CellStruct{3, 3};
	LightningStorm::TimeToEnd = false;
	team.Step_StartLightningStorm(&node, true);
	Check("storm: running: not asked again", LightningStorm::Coords.X == 3 && LightningStorm::Coords.Y == 3
		&& team.StepCompleted);
	team.StepCompleted = false;
	team.Step_StopLightningStorm(&node, true);
	Check("storm: running: asked to end", LightningStorm::TimeToEnd && team.StepCompleted);

	// None under way: booked with the rules' deferment, the place drawn
	// for the zero cell (the row first, then the column, until legal).
	LightningStorm::Active = false;
	LightningStorm::TimeToEnd = false;
	LightningStorm::Deferment = 0;
	LightningStorm::Owner = &fx->me;
	world.Rules.LightningDeferment = 50;
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 15, 15};
	Randomizer model = world.Scenario.Random;
	CellStruct expected{0, 0};
	while (!MapClass::Instance.CoordinatesLegal(expected)) {
		short const y = static_cast<short>(model.RandomRanged(0, 15));
		short const x = static_cast<short>(model.RandomRanged(0, 15));
		expected = CellStruct{x, y};
	}
	team.StepCompleted = false;
	team.Step_StartLightningStorm(&node, true);
	Check("storm: booked for the argument's duration after the rules' deferment", !LightningStorm::Active
		&& LightningStorm::Deferment == 50 && LightningStorm::Duration == 300 && team.StepCompleted);
	Check("storm: a drawn legal cell, no owner", LightningStorm::Coords.X == expected.X && LightningStorm::Coords.Y == expected.Y
		&& LightningStorm::Owner == nullptr);
	team.StepCompleted = false;
	team.Step_StopLightningStorm(&node, true);
	Check("storm: none running: nothing to end", !LightningStorm::TimeToEnd && team.StepCompleted);

	LightningStorm::Active = active;
	LightningStorm::Deferment = deferment;
	LightningStorm::TimeToEnd = timeToEnd;
	LightningStorm::Coords = coords;
	LightningStorm::Owner = owner;
	LightningStorm::Duration = duration;
	MapClass::Instance.MapCoordBounds = bounds;
	world.Rules.LightningDeferment = 0;
}

// --- 0x6EE1F0 ---------------------------------------------------------------

void TestWaitTillFullyLoaded()
{
	TeamClass team;
	Setup(team);
	Member t;
	Member p;
	Ready(t, 6, 6, fx->transportType);
	Ready(p, 7, 6);
	Link(team, {&p, &t});
	ScriptActionNode node = Node(0, 0);
	t.Passengers.NumPassengers = 1;
	team.Step_WaitTillFullyLoaded(&node, true);
	Check("loaded: room left: not done", !team.StepCompleted);
	t.Passengers.NumPassengers = 2;
	team.Step_WaitTillFullyLoaded(&node, true);
	Check("loaded: full (and the one without room): done", team.StepCompleted);
	Unlink(team);
	team.StepCompleted = false;
	team.Step_WaitTillFullyLoaded(&node, true);
	Check("loaded: no members: done", team.StepCompleted);
}

// --- 0x6EF110 ---------------------------------------------------------------

void TestUnload()
{
	World & world = World_();
	ScriptActionNode node = Node(0, 1);
	Member passenger;
	{
		TeamClass team;
		Setup(team);
		Member t;
		Member a;
		Ready(t, 6, 6, fx->transportType);
		Ready(a, 7, 6);
		Link(team, {&t, &a});
		t.Passengers.FirstPassenger = &passenger;
		team.Step_Unload(&node, true);
		Check("unload: a loaded transport is told to unload", t.QueuedMission == Mission::Unload && t.DestinationsSet == 1
			&& t.LastDestinationSet == nullptr && t.TargetsSet == 1 && t.LastTargetSet == nullptr);
		Check("unload: not done, nobody let go", !team.StepCompleted && t.Team == &team && a.Team == &team && a.TargetsSet == 0);

		t.CurrentMission = Mission::Unload;
		team.Step_Unload(&node, false);
		Check("unload: unloading already: not told again", t.DestinationsSet == 1 && !team.StepCompleted);

		// On a building's cell (looked for only in a running game) it waits.
		t.CurrentMission = Mission::Guard;
		t.QueuedMission = Mission::None;
		FakeBuilding building;
		building.Type = new BuildingTypeClass;
		world.At(6, 6).FirstObject = &building;
		Game::IsActive = true;
		team.Step_Unload(&node, false);
		Game::IsActive = false;
		world.At(6, 6).FirstObject = nullptr;
		Check("unload: over a building: not told", t.DestinationsSet == 1 && t.QueuedMission == Mission::None && !team.StepCompleted);

		// Empty: argument 1 lets the members without room go.
		t.Passengers.FirstPassenger = nullptr;
		team.Step_Unload(&node, false);
		Check("unload 1: the member without room let go, its orders cleared", a.Team == nullptr && a.TargetsSet == 1
			&& a.DestinationsSet == 1 && a.LastDestinationSet == nullptr);
		Check("unload 1: the transport stays", t.Team == &team && team.FirstUnit == &t && t.TargetsSet == 1);
		Check("unload 1: done", team.StepCompleted);

		team.StepCompleted = false;
		node.Argument = 2;
		team.Step_Unload(&node, false);
		Check("unload 2: the transport let go", t.Team == nullptr && team.FirstUnit == nullptr && t.TargetsSet == 2
			&& t.DestinationsSet == 2 && team.StepCompleted);
		Unlink(team);
	}
	{
		// Argument 0 keeps both; a type whose transports come back sends
		// the transport to its kept cell anyway.
		TeamClass team;
		Setup(team);
		Member t;
		Member a;
		Ready(t, 6, 6, fx->transportType);
		Ready(a, 7, 6);
		Link(team, {&t, &a});
		node.Argument = 0;
		team.Step_Unload(&node, true);
		Check("unload 0: nobody let go", t.Team == &team && a.Team == &team && team.StepCompleted);
		fx->teamType.TransportsReturnOnUnload = true;
		t.ArchiveTarget = &world.At(9, 9);
		t.Ready = true;
		team.Step_Unload(&node, true);
		Check("unload back: the transport let go and sent to its kept cell", t.Team == nullptr && t.LastDestinationSet == &world.At(9, 9)
			&& t.LastTargetSet == nullptr);
		Check("unload back: moving at once, the kept cell forgotten", t.CurrentMission == Mission::Move
			&& t.QueuedMission == Mission::None && t.ArchiveTarget == nullptr);
		Check("unload back: the other one stays (argument 0)", a.Team == &team);
		fx->teamType.TransportsReturnOnUnload = false;
		Unlink(team);
	}
	{
		// With a carrying aircraft type in the task force, a vehicle with
		// room is no transport: argument 3 and 1 let it go as such.
		static AircraftTypeClass * carrier = new AircraftTypeClass;
		carrier->Passengers = 4;
		TaskForceClass force;
		force.CountEntries = 1;
		force.Entries[0] = TaskForceEntryStruct{1, carrier};
		TeamTypeClass type;
		type.TaskForce = &force;
		TeamClass team;
		Setup(team);
		team.Type = &type;
		Member t;
		Ready(t, 6, 6, fx->transportType);
		Link(team, {&t});
		node.Argument = 1;
		team.Step_Unload(&node, true);
		Check("unload by air: a vehicle with room let go by 1", t.Team == nullptr && team.StepCompleted);
		Unlink(team);
		type.TaskForce = nullptr;
	}
}

// --- 0x6EF610 ---------------------------------------------------------------

void TestPlayAnim()
{
	World & world = World_();
	world.Reset();
	static AnimTypeClass type;
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	AnimTypeClass * items[1] = {&type};
	AnimTypeClass ** const savedItems = AnimTypeClass::ArrayItems;
	int const savedCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = items;
	AnimTypeClass::ArrayCount = 1;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Ready(a, 6, 6);
	Ready(b, 7, 6);
	Link(team, {&a, &b});
	ScriptActionNode node = Node(0, (3 << 16) | 0);
	team.Step_PlayAnim(&node, false);
	Check("anim: not the first pass: none, done", AnimClass::Array.Count == anims && team.StepCompleted);
	team.StepCompleted = false;
	team.Step_PlayAnim(&node, true);
	Check("anim: one per member", AnimClass::Array.Count == anims + 2);
	if (AnimClass::Array.Count == anims + 2) {
		AnimClass * const first = AnimClass::Array.Items[anims];
		AnimClass * const second = AnimClass::Array.Items[anims + 1];
		Check("anim: of the type, on the members in order", first->Type == &type && second->Type == &type
			&& first->OwnerObject == &a && second->OwnerObject == &b);
		// The type's LoopCount 2 times the argument's 3 loops.
		Check("anim: no delay, flags 0x600, the loops", first->LoopDelay == 0 && first->AnimFlags == 0x600u
			&& first->RemainingIterations == 6);
		Check("anim: the members carry them", a.HasParachute && b.HasParachute);
	}
	Check("anim: done", team.StepCompleted);
	team.StepCompleted = false;
	node.Argument = (3 << 16) | 1;
	team.Step_PlayAnim(&node, true);
	Check("anim: a type past the array: none, done", AnimClass::Array.Count == anims + 2 && team.StepCompleted);

	while (AnimClass::Array.Count > anims) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		anim->OwnerObject = nullptr;
		--AnimClass::Array.Count;
		delete anim;
	}
	DestroyedObjects.Count = destroyed;
	Unlink(team);
	AnimTypeClass::ArrayItems = savedItems;
	AnimTypeClass::ArrayCount = savedCount;
	world.Reset();
}

// --- 0x6EEBD0, 0x6EEEA0 and the structure steps ---------------------------

// The buildings the searches look at, around the searcher at (6, 6):
// E1 (5, 5) and E2 (9, 9) of the enemy, O1 (7, 9) of a fourth house, A1
// (6, 7) of an ally and X1 (6, 5) of another type. Threat blocks of four
// cells: E1's [2][2] 10, E2's [3][3] 30, O1's [3][2] 40.
struct Site
{
	Site()
	{
		e1.Type = &type;
		e2.Type = &type;
		o1.Type = &type;
		a1.Type = &type;
		x1.Type = &otherType;
		e1.Owner = &fx->enemy;
		e2.Owner = &fx->enemy;
		o1.Owner = &fx->other;
		a1.Owner = &fx->ally;
		x1.Owner = &fx->enemy;
		e1.Location = Center(5, 5);
		e2.Location = Center(9, 9);
		o1.Location = Center(7, 9);
		a1.Location = Center(6, 7);
		x1.Location = Center(6, 5);
		fx->me.ThreatPosedEstimates[2][2] = 10;
		fx->me.ThreatPosedEstimates[3][3] = 30;
		fx->me.ThreatPosedEstimates[3][2] = 40;
		Ready(from, 6, 6);
	}
	~Site()
	{
		fx->me.ThreatPosedEstimates[2][2] = 0;
		fx->me.ThreatPosedEstimates[3][3] = 0;
		fx->me.ThreatPosedEstimates[3][2] = 0;
		fx->allyCountry.MultiplayPassive = false;
	}
	BuildingTypeClass type;
	BuildingTypeClass otherType;
	FakeBuilding e1;
	FakeBuilding e2;
	FakeBuilding o1;
	FakeBuilding a1;
	FakeBuilding x1;
	BuildingClass * items[5] = {&x1, &e1, &a1, &o1, &e2};
	LentArray<BuildingClass *> lent{BuildingClass::Array, items, 5};
	Member from;
};

void TestFindBuilding()
{
	Site site;
	HouseClass * const enemy = &fx->enemy;
	BuildingClass * found = TeamClass::FindBuilding(&site.type, enemy, &site.from, 0, false);
	Check("find 0: the least threat (E1)", found == &site.e1);
	found = TeamClass::FindBuilding(&site.type, enemy, &site.from, 1, false);
	Check("find 1: the most threat of all (O1)", found == &site.o1);
	found = TeamClass::FindBuilding(&site.type, enemy, &site.from, 1, true);
	Check("find 1, house only: the house's most (E2)", found == &site.e2);
	found = TeamClass::FindBuilding(&site.type, enemy, &site.from, 2, false);
	Check("find 2: the nearest (E1; the ally's and the other type's skipped)", found == &site.e1);
	found = TeamClass::FindBuilding(&site.type, enemy, &site.from, 3, true);
	Check("find 3: the farthest (E2)", found == &site.e2);
	Check("find 4: no value, none", TeamClass::FindBuilding(&site.type, enemy, &site.from, 4, false) == nullptr);
	Check("find: a house without buildings, house only: none",
		TeamClass::FindBuilding(&site.type, &fx->me, &site.from, 2, true) == nullptr);
	Check("find: the ally's own house is not skipped", TeamClass::FindBuilding(&site.type, &fx->ally, &site.from, 2, true) == &site.a1);
	fx->allyCountry.MultiplayPassive = true;
	Check("find: a passive ally's building counts", TeamClass::FindBuilding(&site.type, enemy, &site.from, 2, false) == &site.a1);
	Check("find: the other type", TeamClass::FindBuilding(&site.otherType, enemy, &site.from, 2, false) == &site.x1);
}

void TestFindOwnBuilding()
{
	Site site;
	// The searcher's own list: E1, X1, E2 and O1 as if they were its
	// house's (the owner field is not read). M4 shares E1's threat block.
	FakeBuilding m4;
	m4.Type = &site.type;
	m4.Location = Center(4, 5);
	BuildingClass * own[5] = {&site.e1, &site.x1, &m4, &site.e2, &site.o1};
	LentArray<BuildingClass *> lent(fx->me.Buildings, own, 5);
	Check("own 0: the least threat, the first of a tie (E1)",
		TeamClass::FindOwnBuilding(&site.type, nullptr, &site.from, 0, false) == &site.e1);
	Check("own 1: the most threat (O1)", TeamClass::FindOwnBuilding(&site.type, &fx->enemy, &site.from, 1, true) == &site.o1);
	Check("own 2: the nearest (E1)", TeamClass::FindOwnBuilding(&site.type, nullptr, &site.from, 2, false) == &site.e1);
	Check("own 3: the farthest (E2)", TeamClass::FindOwnBuilding(&site.type, nullptr, &site.from, 3, false) == &site.e2);
	Check("own 5: none", TeamClass::FindOwnBuilding(&site.type, nullptr, &site.from, 5, false) == nullptr);
	Check("own: the other type", TeamClass::FindOwnBuilding(&site.otherType, nullptr, &site.from, 1, false) == &site.x1);
}

// The cell NearByLocation gives for `mover` next to `building` (the
// handlers' arguments worked out by hand).
CellClass * Near(FakeBuilding const & building, Member & mover)
{
	MapClass & map = MapClass::Instance;
	CellStruct const from = Coord2Cell(mover.Location);
	int const zone = map.GetMovementZoneType(from, static_cast<MovementZone>(mover.Type->MovementZone), mover.OnBridge);
	CellStruct result;
	CellStruct const cell = *map.NearByLocation(result, Coord2Cell(building.Location), mover.Type->SpeedType, zone,
		static_cast<MovementZone>(mover.Type->MovementZone), false, 1, 1, false, false, false, true, CellStruct{0, 0}, false, false);
	return cell.X == 0 && cell.Y == 0 ? nullptr : map.GetCellAt(cell);
}

void TestStructureSteps()
{
	World & world = World_();
	world.Reset();
	Site site;
	BuildingTypeClass * types[2] = {&site.otherType, &site.type};
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, types, 2);
	HouseClass * houses[4] = {&fx->me, &fx->enemy, &fx->ally, &fx->other};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 4;
	fx->me.EnemyHouseIndex = 1;
	world.Rules.Stray = 512;

	// 0x6EE310: mode 1 (most threat) of type 1.
	{
		TeamClass team;
		Setup(team);
		Link(team, {&site.from});
		ScriptActionNode node = Node(0, (1 << 16) | 1);
		team.Step_AttackEnemyStructure(&node, true);
		Check("attack structure: the most threatening of all (O1)", team.QueuedFocus == &site.o1 && team.Focus == &site.o1);
		Check("attack structure: attacked", site.from.QueuedMission == Mission::Attack && site.from.LastTargetSet == &site.o1
			&& !team.StepCompleted);
		team.AssignMissionTarget(nullptr);
		fx->teamType.OnlyTargetHouseEnemy = true;
		team.Step_AttackEnemyStructure(&node, true);
		Check("attack structure: only the enemy house's (E2)", team.QueuedFocus == &site.e2);
		team.Step_AttackEnemyStructure(&node, true);
		Check("attack structure: a focus already: not looked for again", team.QueuedFocus == &site.e2);
		team.AssignMissionTarget(nullptr);
		fx->me.EnemyHouseIndex = -1;
		team.Step_AttackEnemyStructure(&node, true);
		Check("attack structure: no enemy house, house only: none, done", team.QueuedFocus == nullptr && team.StepCompleted);
		fx->me.EnemyHouseIndex = 1;
		fx->teamType.OnlyTargetHouseEnemy = false;
		team.StepCompleted = false;
		team.Step_AttackEnemyStructure(&node, false);
		Check("attack structure: not the first pass: no search, done", team.QueuedFocus == nullptr && team.StepCompleted);
		// A type past the array: the executable reads a stale word there,
		// so only with the fixes.
		if constexpr (Fixes::Enabled) {
			team.StepCompleted = false;
			node.Argument = (1 << 16) | 2;
			team.Step_AttackEnemyStructure(&node, true);
			Check("attack structure: a type past the array: none (fix)", team.QueuedFocus == nullptr && team.StepCompleted);
		}
		Unlink(team);
	}

	// 0x6EE3F0: mode 2 (nearest) of type 1: E1, then the cell by it.
	{
		world.At(5, 5).OccupationFlags = 0x20;
		TeamClass team;
		Setup(team);
		Link(team, {&site.from});
		ScriptActionNode node = Node(0, (2 << 16) | 1);
		CellClass * const expected = Near(site.e1, site.from);
		team.Step_MoveToEnemyStructure(&node, false);
		Check("move to structure: the cell by the nearest (E1), not its own", expected != nullptr && expected != &world.At(5, 5)
			&& team.QueuedFocus == expected
			&& team.Focus == expected && !team.StepCompleted);
		team.Step_MoveToEnemyStructure(&node, false);
		Check("move to structure: a focus already: kept", team.QueuedFocus == expected && !team.StepCompleted);
		team.AssignMissionTarget(nullptr);
		node.Argument = (4 << 16) | 1;
		team.Step_MoveToEnemyStructure(&node, true);
		Check("move to structure: nothing found: done", team.QueuedFocus == nullptr && team.StepCompleted);
		Unlink(team);
		world.At(5, 5).OccupationFlags = 0;
	}

	// 0x6EE5C0: the leader's (highest LeadershipRating) own buildings.
	{
		static UnitTypeClass * leaderType = new UnitTypeClass;
		leaderType->SpeedType = 2;
		leaderType->LeadershipRating = 5;
		Member leader;
		Ready(leader, 8, 8, leaderType);
		BuildingClass * own[3] = {&site.e1, &site.e2, &site.x1};
		LentArray<BuildingClass *> lent(fx->me.Buildings, own, 3);
		TeamClass team;
		Setup(team);
		Link(team, {&site.from, &leader});
		ScriptActionNode node = Node(0, (2 << 16) | 1);
		CellClass * const expected = Near(site.e2, leader);
		team.Step_MoveToOwnBuilding(&node, true);
		Check("move to own: the cell by the leader's nearest (E2)", expected != nullptr && team.QueuedFocus == expected
			&& !team.StepCompleted);
		team.Step_MoveToOwnBuilding(&node, true);
		Check("move to own: a focus already: only moving", team.QueuedFocus == expected && !team.StepCompleted);
		team.AssignMissionTarget(nullptr);
		team.Step_MoveToOwnBuilding(&node, false);
		Check("move to own: not the first pass, no focus: done", team.StepCompleted);
		team.StepCompleted = false;
		node.Argument = (3 << 16) | 0;
		team.Step_MoveToOwnBuilding(&node, true);
		CellClass * const farthest = Near(site.x1, leader);
		Check("move to own: type 0, the farthest (X1)", team.QueuedFocus == farthest);
		team.AssignMissionTarget(nullptr);
		Unlink(team);
		team.StepCompleted = false;
		team.Step_MoveToOwnBuilding(&node, true);
		Check("move to own: no members: done", team.QueuedFocus == nullptr && team.StepCompleted);
	}

	fx->me.EnemyHouseIndex = -1;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	world.Reset();
}

// --- 0x6EC7D0 ---------------------------------------------------------------

void TestMoveToWaypoint()
{
	World & world = World_();
	world.Reset();
	world.Rules.Stray = 512;
	ScenarioClass & scenario = world.Scenario;
	scenario.Waypoints[3] = CellStruct{6, 6};
	scenario.Waypoints[4] = CellStruct{40, 2}; // outside the usable area
	scenario.Waypoints[5] = CellStruct{7, 6};
	scenario.Waypoints[6] = CellStruct{0, 0};
	static UnitTypeClass * leaderType = new UnitTypeClass;
	leaderType->SpeedType = 2;
	leaderType->LeadershipRating = 5;
	TeamClass team;
	Setup(team);
	Member a;
	Member leader;
	Ready(a, 9, 9);
	Ready(leader, 9, 8, leaderType);
	Link(team, {&a, &leader});
	ScriptActionNode node = Node(3, 3);

	// The waypoint's cell is free for the leader.
	team.Step_MoveToWaypoint(&node, true);
	Check("waypoint: the leader asked about the waypoint's cell", leader.OccupiedAsked == 1 && a.OccupiedAsked == 0
		&& leader.LastOccupiedCell == &world.At(6, 6));
	Check("waypoint: the focus is the cell", team.QueuedFocus == &world.At(6, 6) && team.Focus == &world.At(6, 6)
		&& !team.IsLeavingMap);
	Check("waypoint: the members move to it", a.QueuedMission == Mission::Move && a.LastDestinationSet == &world.At(6, 6)
		&& leader.LastDestinationSet == &world.At(6, 6) && !team.StepCompleted);

	// Taken: the nearest free cell for the leader's SpeedType.
	team.AssignMissionTarget(nullptr);
	world.At(6, 6).OccupationFlags = 0x20;
	CellStruct result;
	CellStruct const near = *MapClass::Instance.NearByLocation(result, CellStruct{6, 6}, 2, -1, static_cast<MovementZone>(0),
		false, 1, 1, false, false, false, true, CellStruct{0, 0}, false, false);
	leader.Occupied = 1;
	team.Step_MoveToWaypoint(&node, true);
	Check("waypoint taken: the free cell near it", (near.X != 0 || near.Y != 0) && (near.X != 6 || near.Y != 6)
		&& team.QueuedFocus == &world.At(near.X, near.Y)
		&& team.Focus == team.QueuedFocus);

	// Not the first pass: only the move.
	team.Step_MoveToWaypoint(&node, false);
	Check("waypoint: not the first pass: not asked again", leader.OccupiedAsked == 2);

	// Under way on a move-to-waypoint step whose waypoint lies outside the
	// usable area: nobody is asked, the waypoint's cell stays.
	static ScriptTypeClass * moving = new ScriptTypeClass;
	moving->ActionsCount = 1;
	moving->ScriptActions[0] = Node(3, 4);
	ScriptClass script;
	script.Type = moving;
	script.CurrentMission = 0;
	team.CurrentScript = &script;
	team.IsMoving = true;
	team.AssignMissionTarget(nullptr);
	team.Step_MoveToWaypoint(&node, true);
	Check("waypoint under way off the map: not asked, the cell kept", leader.OccupiedAsked == 2
		&& team.QueuedFocus == &world.At(6, 6));

	// That step's waypoint inside: asked about it; taken: the cell near the
	// waypoint of this step.
	moving->ScriptActions[0] = Node(3, 5);
	team.AssignMissionTarget(nullptr);
	team.Step_MoveToWaypoint(&node, true);
	Check("waypoint under way: asked about the step's waypoint", leader.OccupiedAsked == 3
		&& leader.LastOccupiedCell == &world.At(7, 6) && team.QueuedFocus == &world.At(near.X, near.Y));
	team.CurrentScript = &fx->script;
	team.IsMoving = false;
	world.At(6, 6).OccupationFlags = 0;
	leader.Occupied = 0;

	// The zero cell is none: the team is left without a focus.
	team.AssignMissionTarget(nullptr);
	node.Argument = 6;
	team.Step_MoveToWaypoint(&node, true);
	Check("waypoint at the zero cell: no focus, leaving the map", team.QueuedFocus == nullptr && team.Focus == nullptr
		&& team.IsLeavingMap);
	team.IsLeavingMap = false;

	// Without members the waypoint's cell stays (the executable asks the
	// null leader, a fault).
	Unlink(team);
	if constexpr (Fixes::Enabled) {
		node.Argument = 3;
		team.Step_MoveToWaypoint(&node, true);
		Check("waypoint without members: the cell (fix)", team.QueuedFocus == &world.At(6, 6));
	}
	team.AssignMissionTarget(nullptr);
	world.Reset();
}

// --- 0x6EC9A0, 0x6ECA70, 0x6ECE60 -------------------------------------------

void TestAttackWaypoint()
{
	World & world = World_();
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	scenario.Waypoints[3] = CellStruct{6, 6};
	CellClass & cell = world.At(6, 6);
	TeamClass team;
	Setup(team);
	Member a;
	Ready(a, 9, 9);
	Link(team, {&a});
	Member foe;
	Ready(foe, 6, 6);
	foe.Owner = &fx->enemy;
	ScriptActionNode node = Node(0, 3);

	// 0x6EC9A0: an empty cell is the target itself.
	team.Step_AttackWaypoint(&node, true);
	Check("attack waypoint: the empty cell", team.QueuedFocus == &cell && team.Focus == &cell);
	Check("attack waypoint: the member attacks it", a.QueuedMission == Mission::Attack && a.LastTargetSet == &cell
		&& !team.StepCompleted);
	team.AssignMissionTarget(nullptr);
	// A techno on the cell is the target.
	cell.FirstObject = &foe;
	team.Step_AttackWaypoint(&node, true);
	Check("attack waypoint: the techno on it", team.QueuedFocus == &foe && a.LastTargetSet == &foe);
	team.AssignMissionTarget(nullptr);
	// A bridge head cell looks at the bridge's objects.
	cell.FirstObject = nullptr;
	cell.AltObject = &foe;
	team.Step_AttackWaypoint(&node, true);
	Check("attack waypoint: no bridge: the cell", team.QueuedFocus == &cell);
	team.AssignMissionTarget(nullptr);
	cell.Flags = 0x100;
	team.Step_AttackWaypoint(&node, true);
	Check("attack waypoint: a bridge head: the techno on the bridge", team.QueuedFocus == &foe);
	cell.Flags = 0;
	cell.AltObject = nullptr;
	// Not the first pass: the focus is kept.
	team.Step_AttackWaypoint(&node, false);
	Check("attack waypoint: not the first pass: kept", team.QueuedFocus == &foe && !team.StepCompleted);
	// No member with ammunition: the target goes, done.
	static UnitTypeClass * gunType = new UnitTypeClass;
	gunType->Ammo = 1;
	a.Type = gunType;
	a.Ammo = 0;
	team.Step_AttackWaypoint(&node, false);
	Check("attack waypoint: out of ammunition: done, no focus", team.QueuedFocus == nullptr && team.StepCompleted);
	a.Ammo = 1;
	team.StepCompleted = false;

	// 0x6ECA70: only a building.
	cell.FirstObject = &foe;
	team.Step_AttackWaypointBuilding(&node, true);
	Check("attack building: a unit is no target: done", team.QueuedFocus == nullptr && team.StepCompleted);
	team.StepCompleted = false;
	FakeBuilding building;
	building.Type = new BuildingTypeClass;
	building.Owner = &fx->enemy;
	building.Location = Center(6, 6);
	cell.FirstObject = &building;
	team.Step_AttackWaypointBuilding(&node, true);
	Check("attack building: the building", team.QueuedFocus == &building && a.LastTargetSet == &building && !team.StepCompleted);
	team.AssignMissionTarget(nullptr);
	cell.FirstObject = nullptr;

	// 0x6ECE60: the cell first, then what stands on it.
	int const targets = a.TargetsSet;
	team.Step_AttackWaypointObject(&node, true);
	Check("attack object: an empty cell: wait on it", team.QueuedFocus == &cell && a.TargetsSet == targets && !team.StepCompleted);
	cell.FirstObject = &foe;
	team.Step_AttackWaypointObject(&node, false);
	Check("attack object: then the techno on it", team.QueuedFocus == &foe && team.Focus == &foe && a.LastTargetSet == &foe);
	int const after = a.TargetsSet;
	team.Step_AttackWaypointObject(&node, false);
	Check("attack object: a focus that is no cell: attacked again", team.QueuedFocus == &foe && a.TargetsSet > after);
	team.AssignMissionTarget(nullptr);
	team.Step_AttackWaypointObject(&node, false);
	Check("attack object: no focus: done", team.QueuedFocus == nullptr && team.StepCompleted);
	cell.FirstObject = nullptr;
	Unlink(team);
	world.Reset();
}

// --- 0x6ECFB0 ---------------------------------------------------------------

void TestChangeTeam()
{
	static TeamTypeClass * target = new TeamTypeClass;
	target->TaskForce = &fx->force;
	TeamTypeClass * items[2] = {&fx->teamType, target};
	LentArray<TeamTypeClass *> lent(TeamTypeClass::Array, items, 2);
	Member a;
	Member b;
	Ready(a, 6, 6);
	Ready(b, 7, 6);
	a.CurrentMission = Mission::None;
	b.CurrentMission = Mission::None;
	a.RecruitableA = true;
	b.RecruitableA = true;
	int const teams = TeamClass::Array.Count;
	{
		TeamClass * const team = new TeamClass;
		Setup(*team);
		Link(*team, {&a, &b});
		team->CountObjects[1] = 2;
		ScriptActionNode node = Node(0, 1);
		team->Step_ChangeTeam(&node, true);
	}
	Check("change team: one new team listed", TeamClass::Array.Count == teams + 1);
	if (TeamClass::Array.Count == teams + 1) {
		TeamClass * const made = TeamClass::Array.Items[teams];
		Check("change team: of type 1, the old owner", made->Type == target && made->Owner == &fx->me);
		// Each member let go and added in turn: the last one heads the list.
		Check("change team: both members, in reverse order", made->FirstUnit == &b && b.NextTeamMember == &a
			&& a.NextTeamMember == nullptr && a.Team == made && b.Team == made);
		Check("change team: counted on the vehicle entry", made->TotalObjects == 2 && made->CountObjects[1] == 2
			&& a.IsInitiated && !b.IsInitiated);
		made->LiberateMember(&b, -1, true);
		made->LiberateMember(&a, -1, true);
		delete made;
	}
	Check("change team: the old team is gone", TeamClass::Array.Count == teams);

	// A type past the array: no team, the members only let go (the
	// executable reads the type past the array: FIX TeamChangeTeamGuards).
	if constexpr (Fixes::Enabled) {
		{
			TeamClass * const team = new TeamClass;
			Setup(*team);
			Link(*team, {&a});
			ScriptActionNode node = Node(0, 2);
			team->Step_ChangeTeam(&node, true);
		}
		Check("change team: no type: no team, the member free", TeamClass::Array.Count == teams && a.Team == nullptr);
	}
}

// --- 0x6EDB50 ---------------------------------------------------------------

void TestFollowFriendlies()
{
	World & world = World_();
	world.Reset();
	world.Rules.Stray = 512;
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Member c;
	Ready(a, 5, 5);
	Ready(b, 5, 6);
	Ready(c, 6, 5);
	for (Member * member : {&a, &b, &c}) {
		member->IsInPlayfield = true;
	}
	Link(team, {&a, &b, &c});
	ScriptActionNode node = Node(0, 0);
	Member foe;
	Member stray;
	a.Target = &stray;
	a.Armed = true;
	b.Armed = true;
	b.Target = &foe;

	// The centre cell (5, 5) is free: it is the spawn cell, no friendly.
	team.Focus = &world.At(5, 5);
	team.Step_FollowFriendlies(&node, true);
	Check("follow: a free centre cell", team.SpawnCell == &world.At(5, 5) && team.Focus == &world.At(5, 5));
	Check("follow: no friendly: nobody told", a.TargetsSet == 0 && b.TargetsSet == 0);

	// The closest member (a at distance 0 counts as none yet, so b) cannot
	// enter it: b is the centre and the friendly.
	team.Focus = &world.At(5, 5);
	b.Occupied = 1;
	team.Step_FollowFriendlies(&node, true);
	Check("follow: the closest member is the centre", team.SpawnCell == &b && team.ClosestMember == &b && team.Focus == &b);
	Check("follow: a member on another target drops it, then takes the friendly's", a.TargetsSet == 2
		&& a.LastTargetSet == &foe && a.QueuedMission == Mission::Attack);
	Check("follow: the friendly itself (guarding, armed) is told too", b.TargetsSet == 1 && b.LastTargetSet == &foe);
	Check("follow: an unarmed one is not", c.TargetsSet == 0 && c.QueuedMission == Mission::None);
	Check("follow: never done", !team.StepCompleted);

	// A friendly without a target: only the other targets are dropped.
	b.Target = nullptr;
	a.CurrentMission = Mission::Guard;
	team.Focus = &world.At(5, 5);
	team.Step_FollowFriendlies(&node, true);
	Check("follow: no target to share", a.TargetsSet == 3 && a.LastTargetSet == nullptr && b.TargetsSet == 1);
	Unlink(team);
	world.Reset();
}

// --- 0x6EE230, 0x6EE2A0 -----------------------------------------------------

void TestTrucks()
{
	static UnitTypeClass * truckA = new UnitTypeClass("TRUCKA");
	static UnitTypeClass * truckB = new UnitTypeClass("TRUCKB");
	TeamClass team;
	Setup(team);
	Member a;
	Member b;
	Ready(a, 6, 6, truckB);
	Ready(b, 7, 6);
	Link(team, {&a, &b});
	ScriptActionNode node = Node(0, 0);
	team.Step_TruckUnload(&node, true);
	Check("truck unload: TRUCKB becomes TRUCKA, others stay", a.Type == truckA && b.Type == fx->unitType && team.StepCompleted);
	team.StepCompleted = false;
	team.Step_TruckLoad(&node, true);
	Check("truck load: TRUCKA becomes TRUCKB", a.Type == truckB && team.StepCompleted);
	{
		UnitTypeClass * only[1] = {truckB};
		LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, only, 1);
		team.Step_TruckUnload(&node, true);
		Check("truck unload: no TRUCKA type: unchanged", a.Type == truckB);
	}
	Unlink(team);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	theWorld = &world;
	// Frame 101: CoordinateAttack's every-eighth-frame weapon check (frame
	// % 8 == 4) stays out.
	Unsorted::CurrentFrame = 101;
	static Fixture fixture;
	fx = &fixture;
	TestEveryMember();
	TestChangeScript();
	TestCarryingAircraft();
	TestLoadOntoTransport();
	TestForceFacing();
	TestWinLose();
	TestReduceTiberium();
	TestLightningStorm();
	TestWaitTillFullyLoaded();
	TestUnload();
	TestPlayAnim();
	TestFindBuilding();
	TestFindOwnBuilding();
	TestStructureSteps();
	TestMoveToWaypoint();
	TestAttackWaypoint();
	TestChangeTeam();
	TestFollowFriendlies();
	TestTrucks();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
