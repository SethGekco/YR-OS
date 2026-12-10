// UnitClass::Update (wave 21a, foundation pass): one logic frame of a
// vehicle, called by its qualified name on the wave 10a world's fake
// vehicle, set up (as in tests/w20l_foot_update_test.cpp) so that
// FootClass's frame does nothing of its own. Covered: the chrono warp
// (warped out: target and destination dropped, the locomotor processed
// only when immobilized; warping in: processed, a death there ends the
// frame, a temporal weapon on it ends the frame after its own update),
// the death counter (counting, and at the type's maximum the end: Mark up
// and UnInit), the firing-frame countdown, a computer MCV without
// construction yards hunting in a multiplayer game, the sinking (5 leptons
// a frame, gone below -400), the harvesting flag, a guard off the map's
// diamond (its team leaving, stunned, gone), the transport's door, the
// flag carrier revealed, the drain ended, a damaged computer vehicle
// heading for a repair depot, and a computer harvester standing on the
// refinery's dock sent next to it. Expected values by hand from the
// disassembly of 0x7360C0.
// VERIFIES 0x7360C0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle whose Reveal (slot 63) and RegisterDestruction (slot 56) are
// counted, and whose radio question to a repair depot (slot 158) is
// answered yes.
struct Subject : Vehicle
{
	void Reveal() override { ++Reveals; }
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		++Destructions;
		LastDestroyer = destroyer;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++CommandsSent;
		LastCommandSent = command;
		LastCommandTarget = target;
		return RadioCommand::AnswerPositive;
	}
	int Reveals = 0;
	int Destructions = 0;
	TechnoClass * LastDestroyer = nullptr;
	int CommandsSent = 0;
	RadioCommand LastCommandSent = RadioCommand::AnswerInvalid;
	TechnoClass * LastCommandTarget = nullptr;
};

// A locomotor that counts Process, can kill the object it moves, and
// moves when the test says so.
struct Legs : Motor
{
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		if (Kill != nullptr) {
			Kill->IsAlive = false;
		}
		return true;
	}
	int Processes = 0;
	ObjectClass * Kill = nullptr;
};

// A temporal weapon's state whose frame (slot 23) counts.
struct Clock : TemporalClass
{
	void Update() override { ++Updates; }
	int Updates = 0;
};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country;
	UnitTypeClass Type;
	BuildingTypeClass Yard;
	BuildingTypeClass Depot;
	Subject Unit;
	Subject Victim;
	FakeBuilding Station;
	FakeBuilding Refinery;
	FakeAnim Drain;
	Legs Loco;
	Clock Temporal;
	TeamClass Team;
};

// A frame on which no periodic step of the frames runs (see
// tests/w20l_foot_update_test.cpp): not a multiple of 16 (the repair
// look), of 24 (the chrono sparkle) or of 4 (the wake), and not 2 past a
// multiple of 16 (the drain check).
constexpr int QuietFrame = 97;

// The vehicle at (5, 5) at full health, owned by a computer house in a
// campaign, on the ground, standing, guarding, nothing targeted.
void Arm(Rig & r)
{
	Unsorted::CurrentFrame = QuietFrame;
	Game::IsActive = false;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass & rules = *RulesClass::Instance;
	rules.RadApplicationDelay = 1;
	rules.SinkingSound = -1;
	rules.ChronoSparkle1 = nullptr;
	rules.Wake = nullptr;
	r.House.ArrayIndex = 0;
	r.House.IsHumanPlayer = false;
	r.House.IsInPlayerControl = false;
	r.House.Type = &r.Country;
	r.House.Allies = 0;
	r.House.AutoBaseBuilding = false;
	r.House.RecheckPower = false;
	r.Enemy.ArrayIndex = 1;
	r.Enemy.Type = &r.Country;
	r.Enemy.Allies = 0;
	r.Enemy.RecheckPower = false;
	r.Type.Strength = 200;
	r.Type.ImmuneToRadiation = true;
	r.Type.BalloonHover = false;
	r.Type.WalkRate = 3;
	r.Type.IdleRate = 0;
	r.Type.MoveSound.Clear();
	r.Type.VoiceSinking = -1;
	r.Type.SinkingSound = -1;
	r.Type.MaxDeathCounter = 10;
	r.Type.DeploysInto = nullptr;
	r.Type.CanDisguise = false;
	r.Type.SmallVisceroid = false;
	r.Type.LargeVisceroid = false;
	r.Type.Passengers = 0;
	r.Type.DeployTime = 0.5;
	r.Type.Harvester = false;
	r.Type.Weeder = false;
	r.Depot.Refinery = true;

	Subject & u = r.Unit;
	u.Type = &r.Type;
	u.Owner = &r.House;
	u.Locomotor = &r.Loco;
	r.Loco.Link_To_Object(&u);
	r.Loco.Moving = false;
	r.Loco.Processes = 0;
	r.Loco.Kill = nullptr;
	Place(u, Centre(5, 5));
	u.Health = 200;
	u.EstimatedHealth = 200;
	u.Target = nullptr;
	u.Destination = nullptr;
	u.ArchiveTarget = nullptr;
	u.Team = nullptr;
	u.CurrentMission = Mission::Guard;
	u.QueuedMission = Mission::None;
	u.CurrentMissionStartTime = QuietFrame;
	u.Ready = false; // ReadyToNextMission (slot 128): no mission change
	u.TargetingTimer.Start(1000);
	u.UpdateTimer.Start(1000);
	u.SightTimer.Start(1000);
	u.DrainingMe = nullptr;
	u.DrainTarget = nullptr;
	u.DrainAnim = nullptr;
	u.TemporalTargetingMe = nullptr;
	u.CloakState = 0;
	u.FlagHouseIndex = -1;
	u.Deactivated = false;
	u.BeingWarpedOut = false;
	u.WarpingOut = false;
	u.IsImmobilized = false;
	u.DeathFrameCounter = -1;
	u.TubeIndex = -1;
	u.CurrentFiringFrame = 5;
	u.IsSinking = false;
	u.IsHarvesting = true;
	u.IsInPlayfield = true;
	u.UnloadTimer.State1 = false;
	u.UnloadTimer.State2 = false;
	u.UnloadTimer.Rate2 = 0;
	u.Height = 0;
	u.SameZone = true;
	u.CloseEnough = true;
	u.LastSightRange = 0;
	u.unknown_bool_6B3 = true;
	u.IonRippleBump = true;

	u.TargetsSet = 0;
	u.LastTargetSet = &r.Victim;
	u.DestinationsSet = 0;
	u.LastDestinationSet = &r.Victim;
	u.UnInits = 0;
	u.Stuns = 0;
	u.Marks = 0;
	u.Reveals = 0;
	u.Destructions = 0;
	u.LastDestroyer = &r.Victim;
	u.CommandsSent = 0;

	r.Victim.Owner = &r.House;
	Place(r.Victim, Centre(6, 5));
	r.Temporal.Updates = 0;
	r.Team.IsLeavingMap = false;
	r.Drain.UnInits = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).RadLevel = 0.0;
			world->At(x, y).AttachedTag = nullptr;
			world->At(x, y).AltFlags = 0;
			world->At(x, y).FirstObject = nullptr;
		}
	}
}

void Run(Rig & r)
{
	r.Unit.UnitClass::Update();
}

// The frame reached its last steps: the firing frame counted down.
bool WentOn(Rig const & r)
{
	return r.Unit.CurrentFiringFrame == 4;
}

// ---- The chrono warp ----------------------------------------------------

void TestWarp(Rig & r)
{
	Arm(r);
	r.Unit.BeingWarpedOut = true;
	r.Unit.Target = &r.Victim;
	r.Unit.Destination = &r.Victim;
	Run(r);
	Check("warped out: the target dropped (slot 242, null), then the destination (slot 288, null)",
		r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr && r.Unit.DestinationsSet == 1
			&& r.Unit.LastDestinationSet == nullptr);
	Check("warped out: no locomotor frame, the frame ends there", r.Loco.Processes == 0 && !WentOn(r)
		&& r.Unit.CurrentFiringFrame == 5);

	Arm(r);
	r.Unit.BeingWarpedOut = true;
	Run(r);
	Check("warped out with nothing targeted: neither dropped", r.Unit.TargetsSet == 0 && r.Unit.DestinationsSet == 0
		&& !WentOn(r));

	Arm(r);
	r.Unit.BeingWarpedOut = true;
	r.Unit.IsImmobilized = true;
	Run(r);
	Check("warped out and immobilized: the locomotor's frame, then the end", r.Loco.Processes == 1 && !WentOn(r));

	Arm(r);
	r.Unit.WarpingOut = true; // IsWarpingIn (0x70C5C0)
	r.Loco.Kill = &r.Unit;
	Run(r);
	Check("warping in: the locomotor's frame; a death in it ends the frame", r.Loco.Processes == 1 && !WentOn(r));

	Arm(r);
	r.Unit.WarpingOut = true;
	r.Unit.TemporalTargetingMe = &r.Temporal;
	r.Unit.Target = &r.Victim;
	Run(r);
	Check("warping in under a temporal weapon: its frame, the locomotor's, the target dropped, the end",
		r.Temporal.Updates == 1 && r.Loco.Processes == 1 && r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr
			&& !WentOn(r));

	Arm(r);
	r.Unit.TemporalTargetingMe = &r.Temporal;
	Run(r);
	Check("a temporal weapon on a unit not warping: its frame, and the frame goes on", r.Temporal.Updates == 1
		&& WentOn(r));
}

// ---- The death counter --------------------------------------------------

void TestDeathCounter(Rig & r)
{
	Arm(r);
	Run(r);
	Check("no death counter (-1): left alone", r.Unit.DeathFrameCounter == -1 && WentOn(r));

	Arm(r);
	r.Unit.DeathFrameCounter = 3;
	Run(r);
	Check("counting toward MaxDeathCounter 10: 3 becomes 4, the frame goes on",
		r.Unit.DeathFrameCounter == 4 && r.Unit.UnInits == 0 && WentOn(r));

	Arm(r);
	r.Unit.DeathFrameCounter = 10;
	Run(r);
	Check("at MaxDeathCounter: counted to 11, marked up (slot 73) and UnInit (slot 62), the end",
		r.Unit.DeathFrameCounter == 11 && r.Unit.Marks == 1 && r.Unit.LastMark == MarkType::Up && r.Unit.UnInits == 1
			&& !WentOn(r));
}

// ---- The firing frame and the harvesting flag ---------------------------

void TestCountdowns(Rig & r)
{
	Arm(r);
	r.Unit.CurrentFiringFrame = 0;
	Run(r);
	Check("firing frame 0 counts down to -1", r.Unit.CurrentFiringFrame == -1);

	Arm(r);
	r.Unit.CurrentFiringFrame = -1;
	Run(r);
	Check("firing frame -1 stays -1", r.Unit.CurrentFiringFrame == -1);

	Arm(r);
	Run(r);
	Check("not harvesting (guarding): the harvesting flag cleared", !r.Unit.IsHarvesting && WentOn(r));

	Arm(r);
	r.Unit.CurrentMission = Mission::Harvest;
	Run(r);
	Check("harvesting: the harvesting flag kept", r.Unit.IsHarvesting);
}

// ---- A computer MCV without construction yards --------------------------

void TestMcv(Rig & r)
{
	DynamicVectorClass<BuildingTypeClass *> & yards = RulesClass::Instance->BuildConst;
	yards.AddItem(&r.Depot);
	yards.AddItem(&r.Yard);

	auto arm = [&r] {
		Arm(r);
		SessionClass::Instance.GameMode = 5;
		r.House.AutoBaseBuilding = true;
		r.Type.DeploysInto = &r.Yard;
	};

	arm();
	Run(r);
	Check("a computer MCV (deploys into the second BuildConst) in a skirmish without yards: Hunt queued",
		r.Unit.QueuedMission == Mission::Hunt && WentOn(r));

	arm();
	SessionClass::Instance.GameMode = 0;
	Run(r);
	Check("in a campaign: nothing queued", r.Unit.QueuedMission == Mission::None);

	arm();
	r.House.AutoBaseBuilding = false;
	Run(r);
	Check("a house not building its base: nothing queued", r.Unit.QueuedMission == Mission::None);

	arm();
	r.House.IsHumanPlayer = true;
	Run(r);
	Check("a human's MCV: nothing queued", r.Unit.QueuedMission == Mission::None);
	r.House.IsHumanPlayer = false;

	arm();
	r.House.ConYards.AddItem(&r.Station);
	Run(r);
	r.House.ConYards.Clear();
	Check("a house with a construction yard: nothing queued", r.Unit.QueuedMission == Mission::None);

	arm();
	r.Unit.CurrentMission = Mission::Unload;
	Run(r);
	Check("an MCV unloading: nothing queued", r.Unit.QueuedMission == Mission::None);

	arm();
	r.Type.DeploysInto = nullptr;
	Run(r);
	Check("a unit deploying into nothing: nothing queued", r.Unit.QueuedMission == Mission::None);

	yards.Clear();
	arm();
	Run(r);
	Check("a yard type not in BuildConst: nothing queued", r.Unit.QueuedMission == Mission::None);
}

// ---- Sinking ------------------------------------------------------------

void TestSinking(Rig & r)
{
	Arm(r);
	r.Unit.IsSinking = true;
	int const z = r.Unit.Location.Z;
	Run(r);
	Check("sinking: 5 leptons lower (slot 109), the frame goes on", r.Unit.Location.Z == z - 5 && r.Unit.UnInits == 0
		&& r.Unit.Destructions == 0 && WentOn(r));

	Arm(r);
	r.Unit.IsSinking = true;
	r.Unit.Height = -401;
	Run(r);
	Check("sunk below -400: its destruction recorded (no destroyer), UnInit, the end",
		r.Unit.Destructions == 1 && r.Unit.LastDestroyer == nullptr && r.Unit.UnInits == 1 && r.Unit.IsHarvesting);

	Arm(r);
	r.Unit.IsSinking = true;
	r.Unit.Height = -400;
	Run(r);
	Check("at -400: still sinking", r.Unit.Destructions == 0 && r.Unit.UnInits == 0 && WentOn(r));
}

// ---- A guard off the map ------------------------------------------------

void TestOffMap(Rig & r)
{
	Arm(r);
	Place(r.Unit, Centre(1, 1)); // x + y = 2, not above the map's width 4
	r.Unit.Team = &r.Team;
	r.Unit.CloakState = 2;
	r.Unit.FlagHouseIndex = 0;
	Run(r);
	Check("a guard off the map's diamond: its team leaving, stunned (slot 232), UnInit, the end",
		r.Team.IsLeavingMap && r.Unit.Stuns == 1 && r.Unit.UnInits == 1 && r.Unit.Reveals == 0);

	Arm(r);
	Place(r.Unit, Centre(1, 1));
	r.Unit.IsInPlayfield = false;
	Run(r);
	Check("off the map but not yet in the playfield: stays", r.Unit.Stuns == 0 && r.Unit.UnInits == 0);

	Arm(r);
	Place(r.Unit, Centre(1, 1));
	r.Unit.CurrentMission = Mission::Area_Guard;
	Run(r);
	Check("off the map guarding an area: stays", r.Unit.Stuns == 0 && r.Unit.UnInits == 0);

	Arm(r);
	Place(r.Unit, Centre(1, 1));
	Run(r);
	Check("off the map without a team: stunned and gone", r.Unit.Stuns == 1 && r.Unit.UnInits == 1);
}

// ---- The transport's door, the flag, the drain --------------------------

void TestDoorFlagDrain(Rig & r)
{
	Arm(r);
	r.Type.Passengers = 1;
	r.Unit.UnloadTimer.State2 = true; // state 01: open, at rest
	Run(r);
	Check("a transport's open door (no link answering yes): closing over DeployTime 0.5 (450 frames)",
		r.Unit.UnloadTimer.State1 && !r.Unit.UnloadTimer.State2 && r.Unit.UnloadTimer.Rate2 == 450);

	Arm(r);
	r.Type.Passengers = 1;
	Run(r);
	Check("a closed door (state 00): left alone", !r.Unit.UnloadTimer.State1 && r.Unit.UnloadTimer.Rate2 == 0);

	Arm(r);
	r.Type.Passengers = 1;
	r.Unit.UnloadTimer.State2 = true;
	r.Unit.CurrentMission = Mission::Unload;
	Run(r);
	Check("unloading: the door left open", !r.Unit.UnloadTimer.State1 && r.Unit.UnloadTimer.State2);

	Arm(r);
	r.Unit.UnloadTimer.State2 = true;
	Run(r);
	Check("not a transport: the door left alone", !r.Unit.UnloadTimer.State1 && r.Unit.UnloadTimer.State2);

	Arm(r);
	r.Unit.CloakState = 2;
	r.Unit.FlagHouseIndex = 0;
	Run(r);
	Check("cloaked carrying a flag: revealed (slot 63)", r.Unit.Reveals == 1);

	Arm(r);
	r.Unit.CloakState = 2;
	Run(r);
	Check("cloaked without a flag: not revealed", r.Unit.Reveals == 0);

	Arm(r);
	r.Unit.DrainAnim = &r.Drain;
	Run(r);
	Check("a drain animation without a drain target: the animation gone (slot 62)",
		r.Drain.UnInits == 1 && r.Unit.DrainAnim == nullptr);

	// An enemy's building: TechnoClass's frame stops draining an ally's.
	Arm(r);
	r.Station.Owner = &r.Enemy;
	r.Station.DrainingMe = &r.Unit;
	r.Unit.DrainTarget = &r.Station;
	Unsorted::CurrentFrame = 98; // 2 past a multiple of 16
	Run(r);
	Check("draining a building not in its cell (frame 98): stopped, its owner's power rechecked",
		r.Unit.DrainTarget == nullptr && r.Station.DrainingMe == nullptr && r.Enemy.RecheckPower);

	Arm(r);
	r.Station.DrainingMe = &r.Unit;
	r.Unit.DrainTarget = &r.Station;
	Run(r);
	Check("draining on another frame (97): kept", r.Unit.DrainTarget == &r.Station && r.Station.DrainingMe == &r.Unit);
	r.Unit.DrainTarget = nullptr;
	r.Station.DrainingMe = nullptr;
	r.Station.Owner = &r.House;
}

// ---- The repair look and the refinery's dock ----------------------------

void TestRepair(Rig & r)
{
	r.House.UnitRepairStations.AddItem(&r.Station);
	r.Station.Location = Centre(7, 7);

	auto arm = [&r] {
		Arm(r);
		Unsorted::CurrentFrame = 112; // a multiple of 16
		r.Unit.Health = 150;
	};

	arm();
	Run(r);
	Check("a damaged computer guard on frame 112: the depot asked (slot 158, QueryCanEnter)",
		r.Unit.CommandsSent == 1 && r.Unit.LastCommandSent == RadioCommand::QueryCanEnter
			&& r.Unit.LastCommandTarget == &r.Station);
	Check("...its own cell archived, Enter queued, the target dropped, the depot its destination",
		r.Unit.ArchiveTarget == MapClass::Instance.GetCellAt(CellStruct{5, 5}) && r.Unit.QueuedMission == Mission::Enter
			&& r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr && r.Unit.DestinationsSet == 1
			&& r.Unit.LastDestinationSet == &r.Station);

	arm();
	r.Unit.ArchiveTarget = &r.Victim;
	Run(r);
	Check("guarding with an archived target: no look", r.Unit.CommandsSent == 0 && r.Unit.QueuedMission == Mission::None);

	arm();
	r.Unit.ArchiveTarget = &r.Victim;
	r.Unit.CurrentMission = Mission::Area_Guard;
	Run(r);
	Check("guarding an area with an archived target: the depot, the archive kept",
		r.Unit.CommandsSent == 1 && r.Unit.ArchiveTarget == &r.Victim && r.Unit.QueuedMission == Mission::Enter
			&& r.Unit.LastDestinationSet == &r.Station);

	arm();
	Unsorted::CurrentFrame = 97;
	Run(r);
	Check("on frame 97: no look", r.Unit.CommandsSent == 0);

	arm();
	r.Unit.Health = 200;
	Run(r);
	Check("at full strength: no look", r.Unit.CommandsSent == 0);

	arm();
	r.Unit.QueuedMission = Mission::Move;
	Run(r);
	Check("a mission queued: no look", r.Unit.CommandsSent == 0);

	arm();
	r.Type.Harvester = true;
	Run(r);
	Check("a harvester: no look", r.Unit.CommandsSent == 0);

	arm();
	r.House.IsHumanPlayer = true;
	Run(r);
	r.House.IsHumanPlayer = false;
	Check("a human's: no look", r.Unit.CommandsSent == 0);
	r.House.UnitRepairStations.Clear();
}

void TestDock(Rig & r)
{
	// The refinery's own cell is (2, 4); its dock (2 + 3, 4 + 1) is the
	// harvester's cell (5, 5), whose object list holds the refinery.
	auto arm = [&r] {
		Arm(r);
		Game::IsActive = true;
		r.Type.Harvester = true;
		r.Unit.CurrentMissionStartTime = QuietFrame - 301;
		r.Refinery.Type = &r.Depot;
		r.Refinery.Owner = &r.House;
		r.Refinery.Location = Centre(2, 4);
		r.Refinery.NextObject = nullptr;
		world->At(5, 5).FirstObject = &r.Refinery;
	};

	arm();
	CellStruct expected;
	r.Unit.NearbyLocation(&expected, &r.Refinery);
	Run(r);
	Game::IsActive = false;
	Check("a computer harvester resting on the dock for 301 frames: sent next to the refinery, Move queued",
		r.Unit.DestinationsSet == 1 && r.Unit.LastDestinationSet == MapClass::Instance.GetCellAt(expected)
			&& r.Unit.QueuedMission == Mission::Move);

	arm();
	r.Unit.CurrentMissionStartTime = QuietFrame - 300;
	Run(r);
	Game::IsActive = false;
	Check("after 300 frames: stays", r.Unit.DestinationsSet == 0);

	arm();
	r.Loco.Moving = true;
	Run(r);
	Game::IsActive = false;
	Check("moving: stays", r.Unit.DestinationsSet == 0);

	arm();
	r.Depot.Refinery = false;
	Run(r);
	Game::IsActive = false;
	r.Depot.Refinery = true;
	Check("a building not a refinery: stays", r.Unit.DestinationsSet == 0);

	arm();
	r.Refinery.Location = Centre(2, 5);
	Run(r);
	Game::IsActive = false;
	Check("not on the dock cell: stays", r.Unit.DestinationsSet == 0);
	world->At(5, 5).FirstObject = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	Rig & rig = *new Rig; // never deleted
	TestWarp(rig);
	TestDeathCounter(rig);
	TestCountdowns(rig);
	TestMcv(rig);
	TestSinking(rig);
	TestOffMap(rig);
	TestDoorFlagDrain(rig);
	TestRepair(rig);
	TestDock(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
