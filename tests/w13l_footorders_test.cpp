// VERIFIES 0x4D4CB0
// VERIFIES 0x4D4200
// VERIFIES 0x4D4DC0
// VERIFIES 0x4D5350
// VERIFIES 0x51F660
// VERIFIES 0x51F3E0
// VERIFIES 0x51F540
// VERIFIES 0x4D9720
// VERIFIES 0x4DE5D0
// FootClass's eaten, move, attack and hunt missions, InfantryClass's own
// move, attack and hunt missions, and FootClass's Disappear and UnInit
// (wave 13b, lower range), on the wave 10a ground. Expected values by hand
// from the disassembly; the missions' delays are predicted with a copy of
// the scenario's generator, and the place a hover attacker lifts off to
// (TechnoClass::NearbyLocation) and the distance to a target (Math::sqrt)
// are asked of the converted functions again.
// The bodies run on doubles by their qualified names; the doubles script
// the threat searches (slots 231 and 241) and record the radio, the
// destination, the target and the scatter.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

template<class Base>
struct Walker : Base
{
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++this->DestinationsSet;
		this->LastDestinationSet = destination;
		this->Destination = destination;
		LastDestinationUnknown = unknown;
	}
	void SetTarget(AbstractClass * target) override
	{
		++this->TargetsSet;
		this->LastTargetSet = target;
		this->Target = target;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	// Slot 241: Threat, the question recorded.
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		ThreatsAsked.push_back(threat);
		LastThreatCoords = *coords;
		LastThreatEnemyOnly = onlyTargetHouseEnemy;
		return Threat;
	}
	// Slot 231: Prey taken as the target (slot 242) when there is one.
	bool TargetAndEstimateDamage(CoordStruct * coords, unsigned threat) override
	{
		++Hunts;
		LastHuntCoords = *coords;
		LastHuntThreat = threat;
		if (Prey != nullptr) {
			SetTarget(Prey);
		}
		return Prey != nullptr;
	}
	// Slot 157: recorded.
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		FirstLinkSends.push_back(command);
		return RadioCommand::AnswerPositive;
	}
	void Clear()
	{
		this->Target = nullptr;
		this->Destination = nullptr;
		this->QueuedMission = Mission::None;
		this->MissionStatus = 0;
		this->DestinationsSet = 0;
		this->LastDestinationSet = nullptr;
		this->TargetsSet = 0;
		this->LastTargetSet = nullptr;
		this->EnterIdles = 0;
		this->IdleActionUpdates = 0;
		this->Approaches = 0;
		this->LastApproachUnknown = true;
		this->Height = 0;
		this->unknown_bool_68E = false;
		this->AnimsPlayed = 0;
		this->Ready = true;
		Scatters = 0;
		ThreatsAsked.clear();
		Threat = nullptr;
		Prey = nullptr;
		Hunts = 0;
		LastHuntThreat = 99;
		FirstLinkSends.clear();
	}
	bool LastDestinationUnknown = false;
	int Scatters = 0;
	CoordStruct LastScatter{1, 1, 1};
	bool LastScatterMission = false;
	bool LastScatterDestination = true;
	std::vector<unsigned> ThreatsAsked;
	CoordStruct LastThreatCoords{};
	bool LastThreatEnemyOnly = true;
	AbstractClass * Threat = nullptr;
	AbstractClass * Prey = nullptr;
	int Hunts = 0;
	CoordStruct LastHuntCoords{};
	unsigned LastHuntThreat = 99;
	std::vector<RadioCommand> FirstLinkSends;
};

using Soldier = Walker<FakeInfantry>;
using Tank = Walker<Vehicle>;

constexpr double Rate = 0.25; // the missions' Rate here: 225 frames
constexpr double NextRate = 0.5; // Capture's and Sabotage's: 450 frames

// Rate x 900 plus 0 to 2 from the generator.
int Delay(double rate = Rate)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return FPU::Ftol(FPU::Chop_Multiply(rate, 900.0)) + copy.RandomRanged(0, 2);
}

struct Houses
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	Houses()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.Type = &Country;
		Enemy.ArrayIndex = 1;
	}
};

template<class Foot>
void Retire(Foot & foot)
{
	foot.Clear();
	foot.Type = nullptr;
	foot.Owner = nullptr;
	foot.Locomotor = nullptr;
	foot.InLimbo = true;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestEaten(Houses & h)
{
	InfantryTypeClass soldierType;
	Soldier soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &h.House;
	FakeBuilding works;
	BuildingTypeClass worksType;
	works.Type = &worksType;
	works.Owner = &h.Enemy;
	auto ready = [&]() {
		world->Reset();
		Place(soldier, Centre(5, 5));
		soldier.Clear();
		soldier.CurrentMission = Mission::Eaten;
	};

	// A C4 soldier or an engineer with a building target walks to it.
	for (bool InfantryTypeClass::*const use : {&InfantryTypeClass::C4, &InfantryTypeClass::Engineer}) {
		ready();
		soldier.Target = &works;
		soldierType.*use = true;
		int const expected = Delay();
		CheckIs("eaten: the delay", soldier.FootClass::Mission_Eaten(), expected);
		Check("eaten: sent to the building", soldier.DestinationsSet == 1 && soldier.Destination == &works
			&& soldier.LastDestinationUnknown && soldier.EnterIdles == 0 && soldier.Scatters == 0);
		soldierType.*use = false;
	}
	// The others of Capture's list do not: idle (false, true).
	for (bool InfantryTypeClass::*const use : {&InfantryTypeClass::Occupier, &InfantryTypeClass::Assaulter,
			 &InfantryTypeClass::Infiltrate}) {
		ready();
		soldier.Target = &works;
		soldierType.*use = true;
		soldier.FootClass::Mission_Eaten();
		Check("eaten, an occupier, assaulter or infiltrator: idle", soldier.DestinationsSet == 0
			&& soldier.EnterIdles == 1 && !soldier.LastEnterIdleInitial && soldier.LastEnterIdleUnused
			&& soldier.Scatters == 0);
		soldierType.*use = false;
	}
	// Standing in a building (CellClass::GetBuilding sees one in a running
	// game): a scatter from the zero coordinate too.
	ready();
	Game::IsActive = true;
	world->At(5, 5).FirstObject = &works;
	soldier.FootClass::Mission_Eaten();
	Check("eaten, in a building: idle, scattered", soldier.EnterIdles == 1 && soldier.Scatters == 1
		&& soldier.LastScatter.X == 0 && soldier.LastScatter.Y == 0 && soldier.LastScatter.Z == 0
		&& soldier.LastScatterMission && !soldier.LastScatterDestination);
	world->At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;
	// Under way: nothing.
	ready();
	soldier.Target = &works;
	soldier.Destination = &world->At(9, 9);
	soldierType.C4 = true;
	soldier.FootClass::Mission_Eaten();
	Check("eaten, under way: nothing", soldier.DestinationsSet == 0 && soldier.EnterIdles == 0
		&& soldier.Destination == &world->At(9, 9));
	soldierType.C4 = false;
	// Without a target a computer player's foot does not hunt (unlike
	// Capture).
	ready();
	soldier.FootClass::Mission_Eaten();
	Check("eaten, no target: no hunt", soldier.QueuedMission == Mission::None && soldier.TargetsSet == 0
		&& soldier.EnterIdles == 1);

	Retire(soldier);
	::Retire(works);
	world->Reset();
}

void TestMove(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	Motor motor;
	auto ready = [&]() {
		Place(tank, Centre(5, 5));
		tank.Clear();
		tank.Locomotor = &motor; // at rest (the executable asks it)
		tank.CurrentMission = Mission::Move;
		motor.Moving = false;
	};

	if constexpr (Fixes::Enabled) {
		// FIX FootMissionMoveNoLocomotor: the executable raises E_POINTER.
		// Nowhere to go, no locomotor, nothing queued: idle, 1.
		ready();
		tank.Locomotor = nullptr;
		CheckIs("move, arrived: 1", tank.FootClass::Mission_Move(), 1);
		Check("move, arrived: idle (false, true)", tank.EnterIdles == 1 && !tank.LastEnterIdleInitial
			&& tank.LastEnterIdleUnused);
	}
	// A locomotor at rest: the same.
	ready();
	tank.Locomotor = &motor;
	CheckIs("move, at rest: 1", tank.FootClass::Mission_Move(), 1);
	Check("move, at rest: idle (false, true)", tank.EnterIdles == 1 && !tank.LastEnterIdleInitial
		&& tank.LastEnterIdleUnused);
	// Still moving, a destination, or a mission queued: the delay.
	ready();
	tank.Locomotor = &motor;
	motor.Moving = true;
	int expected = Delay();
	CheckIs("move, moving: the delay", tank.FootClass::Mission_Move(), expected);
	Check("move, moving: no idle", tank.EnterIdles == 0);
	ready();
	tank.Destination = &world->At(7, 7);
	expected = Delay();
	CheckIs("move, under way: the delay", tank.FootClass::Mission_Move(), expected);
	Check("move, under way: no idle", tank.EnterIdles == 0);
	ready();
	tank.QueuedMission = Mission::Guard;
	expected = Delay();
	CheckIs("move, a mission queued: the delay", tank.FootClass::Mission_Move(), expected);
	Check("move, a mission queued: no idle", tank.EnterIdles == 0);

	Retire(tank);
}

void TestAttack(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	FakeObject truck;
	FakeObject other;
	Place(other, Centre(9, 9));
	auto ready = [&]() {
		world->Reset();
		Place(tank, Centre(5, 5));
		tank.Clear();
		tank.CurrentMission = Mission::Attack;
		type.HoverAttack = false;
		type.Weapon[0].WeaponType = nullptr;
		Place(truck, Centre(9, 5)); // 1024 away
	};

	// A target: closer (slot 335 with false).
	ready();
	tank.Target = &truck;
	int expected = Delay();
	CheckIs("attack, a target: the delay", tank.FootClass::Mission_Attack(), expected);
	Check("attack, a target: closing in", tank.Approaches == 1 && !tank.LastApproachUnknown && tank.EnterIdles == 0
		&& tank.ThreatsAsked.empty());
	// None: idle.
	ready();
	expected = Delay();
	CheckIs("attack, no target: the delay", tank.FootClass::Mission_Attack(), expected);
	Check("attack, no target: idle (false, true)", tank.Approaches == 0 && tank.EnterIdles == 1
		&& !tank.LastEnterIdleInitial && tank.LastEnterIdleUnused);

	// The flag at +0x68E: the greatest threat (kind 1, from here, any
	// house) is taken and the flag dropped; without one both stay.
	ready();
	tank.unknown_bool_68E = true;
	tank.Target = &other;
	tank.Threat = &truck;
	tank.FootClass::Mission_Attack();
	Check("attack, +0x68E: the threat taken", tank.ThreatsAsked.size() == 1 && tank.ThreatsAsked[0] == 1
		&& Same(tank.LastThreatCoords, tank.Location) && !tank.LastThreatEnemyOnly && tank.TargetsSet == 1
		&& tank.Target == &truck && !tank.unknown_bool_68E && tank.Approaches == 1);
	ready();
	tank.unknown_bool_68E = true;
	tank.Target = &other;
	tank.FootClass::Mission_Attack();
	Check("attack, +0x68E, no threat: kept", tank.ThreatsAsked.size() == 1 && tank.TargetsSet == 0
		&& tank.Target == &other && tank.unknown_bool_68E && tank.Approaches == 1);

	// A hover attacker on the ground lifts off to the place NearbyLocation
	// finds; in the air it does not.
	ready();
	type.HoverAttack = true;
	tank.Target = &truck;
	CellStruct near;
	tank.NearbyLocation(&near, &tank);
	tank.FootClass::Mission_Attack();
	Check("attack, hover: off to the place near it", tank.DestinationsSet == 1
		&& tank.Destination == MapClass::Instance.GetCellAt(near) && tank.LastDestinationUnknown
		&& tank.Approaches == 1);
	ready();
	type.HoverAttack = true;
	tank.Target = &truck;
	tank.Height = 5;
	tank.FootClass::Mission_Attack();
	Check("attack, hover in the air: no destination", tank.DestinationsSet == 0);

	// A weapon of range 0x200 or less: half the delay when the target is
	// 281.6 to 768 away (X and Y only, through Math::sqrt and a chop);
	// not nearer, not further. The game's square root answers a hair
	// under the root of a perfect square, so 282 away counts as 281 (the
	// whole delay) and 769 as 768 (half): the distances are asked of
	// Math::sqrt (0x4CAC40) again, and those two pinned by hand.
	WeaponTypeClass gun;
	gun.Range = 0x200;
	struct Case
	{
		int Away;
		int Z;
		int Half; // -1: as the distance says
	};
	for (Case const c : {Case{300, 0, 1}, Case{283, 0, -1}, Case{282, 0, 0}, Case{281, 0, 0}, Case{768, 0, -1},
			 Case{769, 0, 1}, Case{770, 0, 0}, Case{500, 4000, 1}}) {
		ready();
		type.Weapon[0].WeaponType = &gun;
		truck.Location = CoordStruct{tank.Location.X + c.Away, tank.Location.Y, c.Z};
		tank.Target = &truck;
		double const away = static_cast<double>(c.Away);
		int const distance = FPU::Ftol(Math::sqrt(away * away + 0.0 * 0.0));
		bool const half = distance <= 0x300 && static_cast<double>(distance) >= 281.6;
		Check("attack, short range: the pinned cases agree with Math::sqrt", c.Half == -1 || half == (c.Half == 1));
		expected = Delay();
		int const got = tank.FootClass::Mission_Attack();
		if (got != (half ? expected / 2 : expected)) {
			std::printf("at %d away (Z %d):\n", c.Away, c.Z);
		}
		CheckIs(half ? "attack, short range: half the delay" : "attack, short range: the whole delay", got,
			half ? expected / 2 : expected);
	}
	// Diagonally: 300 x 300 is 424 away.
	ready();
	type.Weapon[0].WeaponType = &gun;
	truck.Location = CoordStruct{tank.Location.X - 300, tank.Location.Y + 300, 0};
	tank.Target = &truck;
	expected = Delay();
	CheckIs("attack, short range, diagonal: half", tank.FootClass::Mission_Attack(), expected / 2);
	// Range 0x201: the whole delay.
	ready();
	gun.Range = 0x201;
	type.Weapon[0].WeaponType = &gun;
	truck.Location = CoordStruct{tank.Location.X + 300, tank.Location.Y, 0};
	tank.Target = &truck;
	expected = Delay();
	CheckIs("attack, range 0x201: the whole delay", tank.FootClass::Mission_Attack(), expected);
	// No target: never halved.
	ready();
	gun.Range = 0x200;
	type.Weapon[0].WeaponType = &gun;
	expected = Delay();
	CheckIs("attack, no target: the whole delay", tank.FootClass::Mission_Attack(), expected);
	type.Weapon[0].WeaponType = nullptr;

	// A soldier of a close-range type halves without a weapon.
	InfantryTypeClass soldierType;
	soldierType.CloseRange = true;
	Soldier soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &h.House;
	Place(soldier, Centre(5, 6));
	soldier.Clear();
	soldier.CurrentMission = Mission::Attack;
	truck.Location = CoordStruct{soldier.Location.X, soldier.Location.Y + 400, 0};
	soldier.Target = &truck;
	expected = Delay();
	CheckIs("attack, close-range soldier: half", soldier.FootClass::Mission_Attack(), expected / 2);
	soldierType.CloseRange = false;
	soldier.Target = &truck;
	expected = Delay();
	CheckIs("attack, other soldier: the whole delay", soldier.FootClass::Mission_Attack(), expected);

	Retire(soldier);
	Retire(tank);
	truck.InLimbo = true;
	other.InLimbo = true;
	world->Reset();
}

void TestHunt(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	FakeObject truck;
	Place(truck, Centre(9, 5));
	FakeBuilding works;
	BuildingTypeClass worksType;
	works.Type = &worksType;
	works.Owner = &h.Enemy;
	works.Location = Centre(8, 8);
	works.InLimbo = false;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	auto ready = [&](auto & foot, Mission mission = Mission::Hunt) {
		Place(foot, Centre(5, 5));
		foot.Clear();
		foot.CurrentMission = mission;
	};

	// Prey found (the search asked from here, kind 0): a vehicle closes in.
	ready(tank);
	tank.Prey = &truck;
	int expected = Delay();
	CheckIs("hunt, found: the delay", tank.FootClass::Mission_Hunt(), expected);
	Check("hunt, found: asked from here, kind 0", tank.Hunts == 1 && tank.LastHuntThreat == 0
		&& Same(tank.LastHuntCoords, tank.Location));
	Check("hunt, found: a vehicle closes in", tank.Target == &truck && tank.Approaches == 1
		&& !tank.LastApproachUnknown && tank.DestinationsSet == 0 && tank.CurrentMission == Mission::Hunt
		&& tank.IdleActionUpdates == 0);
	// A stupid hunter does not search: a computer player's in a campaign
	// heads for the current player's base.
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &h.Enemy;
	h.Enemy.BaseCenter = CellStruct{7, 7};
	ready(tank);
	type.StupidHunt = true;
	tank.Prey = &truck;
	expected = Delay();
	CheckIs("hunt, stupid: the delay", tank.FootClass::Mission_Hunt(), expected);
	Check("hunt, stupid: no search; to the player's base, moving", tank.Hunts == 0 && tank.Target == nullptr
		&& tank.DestinationsSet == 1 && tank.Destination == &world->At(7, 7) && tank.LastDestinationUnknown
		&& tank.CurrentMission == Mission::Move && tank.QueuedMission == Mission::None
		&& tank.IdleActionUpdates == 0);
	type.StupidHunt = false;
	// Not ready for the next mission: Move only queued.
	ready(tank);
	tank.Ready = false;
	tank.FootClass::Mission_Hunt();
	Check("hunt, nothing found, not ready: Move queued", tank.Hunts == 1 && tank.Destination == &world->At(7, 7)
		&& tank.QueuedMission == Mission::Move && tank.CurrentMission == Mission::Hunt);
	// No base (the spawn cell, unset): nothing.
	h.Enemy.BaseCenter = CellStruct{0, 0};
	h.Enemy.BaseSpawnCell = Jumpjet_NoCell;
	ready(tank);
	tank.FootClass::Mission_Hunt();
	Check("hunt, no base: nothing", tank.DestinationsSet == 0 && tank.QueuedMission == Mission::None
		&& tank.IdleActionUpdates == 0);
	// The base spawn cell when the centre is unset.
	h.Enemy.BaseSpawnCell = CellStruct{8, 6};
	ready(tank);
	tank.FootClass::Mission_Hunt();
	Check("hunt, the spawn cell", tank.Destination == &world->At(8, 6) && tank.CurrentMission == Mission::Move);
	h.Enemy.BaseSpawnCell = CellStruct{0, 0};
	// Not a campaign, or a human player: the idle action.
	SessionClass::Instance.GameMode = 5;
	h.Enemy.BaseCenter = CellStruct{7, 7};
	ready(tank);
	tank.FootClass::Mission_Hunt();
	Check("hunt, skirmish: the idle action", tank.IdleActionUpdates == 1 && tank.DestinationsSet == 0);
	SessionClass::Instance.GameMode = 0;
	h.House.IsHumanPlayer = true;
	ready(tank);
	expected = Delay();
	CheckIs("hunt, human: the delay", tank.FootClass::Mission_Hunt(), expected);
	Check("hunt, human: the idle action", tank.IdleActionUpdates == 1 && tank.DestinationsSet == 0);
	h.House.IsHumanPlayer = false;
	h.Enemy.BaseCenter = CellStruct{0, 0};
	HouseClass::CurrentPlayer = savedPlayer;

	// Soldiers that found prey.
	InfantryTypeClass soldierType;
	Soldier soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &h.House;
	struct Case
	{
		bool InfantryTypeClass::*Use;
		bool InfantryTypeClass::*Also;
		bool Building;
		Mission Next; // None: no destination kept, closes in
	};
	bool InfantryTypeClass::*const none = nullptr;
	for (Case const c : {Case{&InfantryTypeClass::Engineer, none, true, Mission::Capture},
			 Case{&InfantryTypeClass::Engineer, none, false, Mission::Capture},
			 Case{&InfantryTypeClass::C4, none, true, Mission::Sabotage},
			 Case{&InfantryTypeClass::Engineer, &InfantryTypeClass::C4, true, Mission::Sabotage},
			 Case{&InfantryTypeClass::C4, none, false, Mission::None},
			 Case{&InfantryTypeClass::VehicleThief, none, false, Mission::Capture},
			 Case{&InfantryTypeClass::C4, &InfantryTypeClass::VehicleThief, false, Mission::Capture},
			 Case{&InfantryTypeClass::Occupier, none, true, Mission::None}}) {
		ready(soldier);
		soldierType.*c.Use = true;
		if (c.Also != nullptr) {
			soldierType.*c.Also = true;
		}
		soldier.Prey = c.Building ? static_cast<AbstractClass *>(&works) : &truck;
		// The delay is of the mission current at the end: the next one
		// when it started.
		expected = Delay(c.Next == Mission::None ? Rate : NextRate);
		CheckIs("hunt, a soldier: the delay", soldier.FootClass::Mission_Hunt(), expected);
		if (c.Next != Mission::None) {
			Check("hunt, a soldier: to the prey, the next mission started", soldier.DestinationsSet == 1
				&& soldier.Destination == soldier.Prey && soldier.LastDestinationUnknown
				&& soldier.CurrentMission == c.Next && soldier.QueuedMission == Mission::None
				&& soldier.Approaches == 0);
		} else {
			Check("hunt, a soldier: no destination, closes in", soldier.DestinationsSet == 1
				&& soldier.LastDestinationSet == nullptr && soldier.Approaches == 1 && !soldier.LastApproachUnknown
				&& soldier.CurrentMission == Mission::Hunt && soldier.QueuedMission == Mission::None);
		}
		soldierType.*c.Use = false;
		if (c.Also != nullptr) {
			soldierType.*c.Also = false;
		}
	}
	// Not ready: the mission only queued.
	ready(soldier);
	soldierType.Engineer = true;
	soldier.Prey = &works;
	soldier.Ready = false;
	soldier.FootClass::Mission_Hunt();
	Check("hunt, an engineer not ready: Capture queued", soldier.QueuedMission == Mission::Capture
		&& soldier.CurrentMission == Mission::Hunt);
	soldierType.Engineer = false;

	SessionClass::Instance.GameMode = savedMode;
	Retire(soldier);
	Retire(tank);
	truck.InLimbo = true;
	::Retire(works);
	world->Reset();
}

void TestInfantry(Houses & h)
{
	InfantryTypeClass soldierType;
	SequenceStruct sequences{};
	sequences.Sequences[static_cast<int>(Sequence::Undeploy)].CountFrames = 17;
	soldierType.Sequence = &sequences;
	Soldier soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &h.House;
	FakeObject truck;
	Place(truck, Centre(9, 5));
	FakeBuilding works;
	BuildingTypeClass worksType;
	works.Type = &worksType;
	works.Owner = &h.Enemy;
	works.Location = Centre(8, 8);
	works.InLimbo = false;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	// FootClass's hunt asks the current player's base: none here.
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &h.Enemy;
	h.Enemy.BaseCenter = CellStruct{0, 0};
	h.Enemy.BaseSpawnCell = Jumpjet_NoCell;
	auto ready = [&](Mission mission, Sequence sequence = Sequence::Ready) {
		world->Reset();
		Place(soldier, Centre(5, 5));
		soldier.Clear();
		soldier.CurrentMission = mission;
		soldier.SequenceAnim = sequence;
	};
	Sequence const deployed[] = {Sequence::Deploy, Sequence::Deployed, Sequence::DeployedFire,
		Sequence::DeployedIdle};

	// Move. Deployed: a human player's stops (SetDestination null), 1.
	h.House.IsHumanPlayer = true;
	for (Sequence const s : deployed) {
		ready(Mission::Move, s);
		soldier.Destination = &world->At(7, 7);
		CheckIs("infantry move, deployed, human: 1", soldier.InfantryClass::Mission_Move(), 1);
		Check("infantry move, deployed, human: stopped", soldier.DestinationsSet == 1
			&& soldier.LastDestinationSet == nullptr && soldier.LastDestinationUnknown && soldier.AnimsPlayed == 0);
	}
	h.House.IsHumanPlayer = false;
	// A computer player's with UndeployDelay -1 or less: the undeploy
	// sequence, its frame count.
	for (int const delay : {-1, -5}) {
		ready(Mission::Move, Sequence::DeployedIdle);
		soldierType.UndeployDelay = delay;
		soldier.Destination = &world->At(7, 7);
		CheckIs("infantry move, deployed, computer: the undeploy frames", soldier.InfantryClass::Mission_Move(), 17);
		Check("infantry move: undeploy played", soldier.AnimsPlayed == 1 && soldier.LastAnimPlayed == Sequence::Undeploy
			&& !soldier.LastAnimForced && !soldier.LastAnimRandomStart && soldier.DestinationsSet == 0);
	}
	// UndeployDelay 0: FootClass's (under way: the delay).
	ready(Mission::Move, Sequence::Deployed);
	soldierType.UndeployDelay = 0;
	soldier.Destination = &world->At(7, 7);
	int expected = Delay();
	CheckIs("infantry move, deployed, a delay: FootClass's", soldier.InfantryClass::Mission_Move(), expected);
	Check("infantry move, a delay: nothing played", soldier.AnimsPlayed == 0 && soldier.DestinationsSet == 0);
	// Undeploying, or standing: FootClass's (arrived: 1 and idle).
	soldierType.UndeployDelay = -1;
	Motor legs; // at rest (the executable asks the locomotor)
	for (Sequence const s : {Sequence::Undeploy, Sequence::Ready}) {
		ready(Mission::Move, s);
		soldier.Locomotor = &legs;
		h.House.IsHumanPlayer = true;
		CheckIs("infantry move, not deployed: FootClass's 1", soldier.InfantryClass::Mission_Move(), 1);
		Check("infantry move, not deployed: idle", soldier.EnterIdles == 1 && soldier.DestinationsSet == 0
			&& soldier.AnimsPlayed == 0);
		h.House.IsHumanPlayer = false;
		soldier.Locomotor = nullptr;
	}
	soldierType.UndeployDelay = 0;

	// Attack. A C4 soldier against a building that takes C4: sabotage
	// queued, 1.
	worksType.CanC4 = true;
	ready(Mission::Attack);
	soldierType.C4 = true;
	soldier.Target = &works;
	CheckIs("infantry attack, C4: 1", soldier.InfantryClass::Mission_Attack(), 1);
	Check("infantry attack, C4: to it, Sabotage queued", soldier.DestinationsSet == 1 && soldier.Destination == &works
		&& soldier.QueuedMission == Mission::Sabotage && soldier.CurrentMission == Mission::Attack
		&& soldier.Approaches == 0);
	// A building that takes no C4 (or is invisible): FootClass's.
	for (int which = 0; which < 2; ++which) {
		worksType.CanC4 = which == 1;
		worksType.InvisibleInGame = which == 1;
		ready(Mission::Attack);
		soldier.Target = &works;
		expected = Delay();
		CheckIs("infantry attack, no C4 target: FootClass's", soldier.InfantryClass::Mission_Attack(), expected);
		Check("infantry attack, no C4 target: closes in", soldier.Approaches == 1 && soldier.DestinationsSet == 0
			&& soldier.QueuedMission == Mission::None);
	}
	worksType.CanC4 = true;
	worksType.InvisibleInGame = false;
	// Not a building: FootClass's.
	ready(Mission::Attack);
	soldier.Target = &truck;
	soldier.InfantryClass::Mission_Attack();
	Check("infantry attack, C4, a vehicle: closes in", soldier.Approaches == 1 && soldier.DestinationsSet == 0);
	soldierType.C4 = false;

	// A computer player's infiltrator: Capture forced, 1; a human player's
	// goes on to FootClass's.
	ready(Mission::Attack);
	soldierType.Infiltrate = true;
	soldier.Target = &works;
	CheckIs("infantry attack, infiltrator: 1", soldier.InfantryClass::Mission_Attack(), 1);
	Check("infantry attack, infiltrator: to it, Capture now", soldier.Destination == &works
		&& soldier.CurrentMission == Mission::Capture && soldier.QueuedMission == Mission::None);
	h.House.IsHumanPlayer = true;
	ready(Mission::Attack);
	soldier.Target = &works;
	soldier.InfantryClass::Mission_Attack();
	Check("infantry attack, human infiltrator: FootClass's", soldier.CurrentMission == Mission::Attack
		&& soldier.Approaches == 1 && soldier.DestinationsSet == 0);
	h.House.IsHumanPlayer = false;
	soldierType.Infiltrate = false;

	// An occupier against a building of its own house with room: Capture.
	worksType.CanBeOccupied = true;
	worksType.MaxNumberOccupants = 3;
	works.Owner = &h.House;
	ready(Mission::Attack);
	soldierType.Occupier = true;
	soldier.Target = &works;
	CheckIs("infantry attack, occupier: 1", soldier.InfantryClass::Mission_Attack(), 1);
	Check("infantry attack, occupier: Capture now", soldier.Destination == &works
		&& soldier.CurrentMission == Mission::Capture);
	// One it may not enter (another house's): FootClass's.
	works.Owner = &h.Enemy;
	ready(Mission::Attack);
	soldier.Target = &works;
	soldier.InfantryClass::Mission_Attack();
	Check("infantry attack, occupier, not enterable: FootClass's", soldier.CurrentMission == Mission::Attack
		&& soldier.Approaches == 1);
	soldierType.Occupier = false;
	worksType.CanBeOccupied = false;

	// A human player's deployed soldier: the deployed idle step (slot 266:
	// no target and no threat, idle), Rate x 900 plus 0 to 2.
	h.House.IsHumanPlayer = true;
	for (Sequence const s : deployed) {
		ready(Mission::Attack, s);
		expected = Delay();
		CheckIs("infantry attack, deployed, human: the delay", soldier.InfantryClass::Mission_Attack(), expected);
		Check("infantry attack, deployed, human: slot 266", soldier.ThreatsAsked.size() == 1
			&& soldier.ThreatsAsked[0] == 1 && soldier.EnterIdles == 1 && soldier.Approaches == 0);
	}
	h.House.IsHumanPlayer = false;
	// A computer player's deployed soldier: FootClass's (no threat asked).
	ready(Mission::Attack, Sequence::Deployed);
	soldier.InfantryClass::Mission_Attack();
	Check("infantry attack, deployed, computer: FootClass's", soldier.ThreatsAsked.empty() && soldier.EnterIdles == 1);

	// Hunt. A computer player's infiltrator after a building: Capture.
	ready(Mission::Hunt);
	soldierType.Infiltrate = true;
	soldier.Target = &works;
	CheckIs("infantry hunt, infiltrator: 1", soldier.InfantryClass::Mission_Hunt(), 1);
	Check("infantry hunt, infiltrator: Capture now", soldier.Destination == &works
		&& soldier.CurrentMission == Mission::Capture && soldier.Hunts == 0);
	soldierType.Infiltrate = false;
	// A computer player's deployed soldier without a target: undeploys, 1.
	for (Sequence const s : deployed) {
		ready(Mission::Hunt, s);
		CheckIs("infantry hunt, deployed: 1", soldier.InfantryClass::Mission_Hunt(), 1);
		Check("infantry hunt, deployed: undeploy played", soldier.AnimsPlayed == 1
			&& soldier.LastAnimPlayed == Sequence::Undeploy && !soldier.LastAnimForced && !soldier.LastAnimRandomStart
			&& soldier.Hunts == 0);
	}
	// With a target: FootClass's (the search runs).
	ready(Mission::Hunt, Sequence::Deployed);
	soldier.Target = &truck;
	soldier.InfantryClass::Mission_Hunt();
	Check("infantry hunt, deployed with a target: FootClass's", soldier.AnimsPlayed == 0 && soldier.Hunts == 1);
	// A human player's deployed soldier: FootClass's (the idle action).
	h.House.IsHumanPlayer = true;
	ready(Mission::Hunt, Sequence::Deployed);
	expected = Delay();
	CheckIs("infantry hunt, deployed, human: FootClass's", soldier.InfantryClass::Mission_Hunt(), expected);
	Check("infantry hunt, deployed, human: the idle action", soldier.AnimsPlayed == 0 && soldier.Hunts == 1
		&& soldier.IdleActionUpdates == 1);
	h.House.IsHumanPlayer = false;

	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	soldierType.Sequence = nullptr;
	Retire(soldier);
	truck.InLimbo = true;
	::Retire(works);
	world->Reset();
}

void TestDisappear(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	UnitTypeClass otherType;
	FakeUnit other;
	other.Type = &otherType;
	// An owner throughout: told of the tank leaving for now, a techno reads
	// its owner's index unchecked (TechnoClass::PointerExpired, 0x7077C0).
	other.Owner = &h.House;
	Place(other, Centre(7, 7));
	auto ready = [&]() {
		Place(tank, Centre(5, 5));
		tank.Clear();
		tank.IsSelected = false;
		tank.Team = nullptr;
		tank.unknown_bool_6B8 = false;
		tank.RadioLinks.Items[0] = nullptr;
	};

	// For good: the first link told to unlink, deselected.
	ready();
	tank.IsSelected = true;
	tank.FootClass::Disappear(true);
	Check("disappear for good: unlink sent", tank.FirstLinkSends.size() == 1
		&& tank.FirstLinkSends[0] == RadioCommand::NotifyUnlink);
	Check("disappear for good: deselected (ObjectClass's)", !tank.IsSelected);
	// A team member leaves its team, unless the scenario is starting.
	TeamClass team;
	ready();
	tank.Team = &team;
	team.FirstUnit = &tank;
	tank.FootClass::Disappear(true);
	Check("disappear for good: out of the team", tank.Team == nullptr && team.FirstUnit == nullptr
		&& tank.unknown_bool_6B8 && tank.EnterIdles == 1 && tank.FirstLinkSends.size() == 1);
	ready();
	tank.Team = &team;
	team.FirstUnit = &tank;
	Unsorted::ScenarioInit = 1;
	tank.FootClass::Disappear(true);
	Check("disappear for good, scenario starting: still in the team", tank.Team == &team
		&& team.FirstUnit == &tank && !tank.unknown_bool_6B8 && tank.FirstLinkSends.size() == 1);
	Unsorted::ScenarioInit = 0;
	tank.Team = nullptr;
	team.FirstUnit = nullptr;

	// For now: unlinked only from a link of a house not allied.
	ready();
	tank.FootClass::Disappear(false);
	Check("disappear for now, no link: nothing sent", tank.FirstLinkSends.empty());
	other.Owner = &h.House;
	ready();
	tank.RadioLinks.Items[0] = &other;
	tank.FootClass::Disappear(false);
	Check("disappear for now, own link: nothing sent", tank.FirstLinkSends.empty());
	other.Owner = &h.Enemy;
	ready();
	tank.RadioLinks.Items[0] = &other;
	tank.FootClass::Disappear(false);
	Check("disappear for now, enemy link: unlink sent", tank.FirstLinkSends.size() == 1
		&& tank.FirstLinkSends[0] == RadioCommand::NotifyUnlink);
	h.House.Allies |= 1u << 1;
	ready();
	tank.RadioLinks.Items[0] = &other;
	tank.FootClass::Disappear(false);
	Check("disappear for now, allied link: nothing sent", tank.FirstLinkSends.empty());
	h.House.Allies &= ~(1u << 1);
	// A human player's foot stays selected for now (ObjectClass's).
	h.House.IsHumanPlayer = true;
	ready();
	tank.IsSelected = true;
	tank.FootClass::Disappear(false);
	Check("disappear for now, the player's: still selected", tank.IsSelected);
	tank.IsSelected = false;
	h.House.IsHumanPlayer = false;

	ready();
	other.Owner = nullptr;
	other.Type = nullptr;
	other.InLimbo = true;
	Retire(tank);
}

void TestUnInit(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	int const destroyed = DestroyedObjects.Count;
	auto ready = [&]() {
		Place(tank, Centre(5, 5));
		tank.Clear();
		tank.Limbos = 0;
		tank.Team = nullptr;
		tank.CaptureManager = nullptr;
		tank.LocomotorTarget = nullptr;
	};
	// ObjectClass's end: limbo, dead, on the destroyed list.
	auto gone = [&]() {
		bool const ok = tank.Limbos == 1 && !tank.IsAlive && DestroyedObjects.Count == destroyed + 1
			&& DestroyedObjects.Items[destroyed] == &tank;
		DestroyedObjects.Count = destroyed;
		return ok;
	};

	ready();
	tank.FootClass::UnInit();
	Check("uninit: ObjectClass's", gone() && tank.TargetsSet == 0);

	// A magnetron lets its victim go (and drops its target).
	UnitTypeClass victimType;
	FakeUnit victim;
	victim.Type = &victimType;
	Place(victim, Centre(7, 7));
	ready();
	tank.LocomotorTarget = &victim;
	victim.LocomotorSource = &tank;
	tank.FootClass::UnInit();
	Check("uninit, a magnetron: the victim let go", tank.LocomotorTarget == nullptr && victim.LocomotorSource == nullptr
		&& victim.IsLetGoByLocomotor && victim.DestinationsSet == 2 && victim.LastDestinationSet == nullptr);
	Check("uninit, a magnetron: the target dropped", tank.TargetsSet == 1 && tank.LastTargetSet == nullptr && gone());

	// A team member leaves its team.
	TeamClass team;
	ready();
	tank.Team = &team;
	team.FirstUnit = &tank;
	tank.FootClass::UnInit();
	Check("uninit: out of the team", tank.Team == nullptr && team.FirstUnit == nullptr && tank.unknown_bool_6B8
		&& gone());

	// A mind controller frees what it holds (a human player's unit: no
	// fate decided).
	HouseClass human;
	human.Type = &h.Country;
	human.ArrayIndex = 2;
	human.IsHumanPlayer = true;
	UnitTypeClass captiveType;
	captiveType.MindClearedSound = -1;
	FakeUnit captive;
	captive.Type = &captiveType;
	captive.Owner = &human;
	Place(captive, Centre(8, 7));
	CaptureManagerClass manager;
	manager.Owner = &tank;
	manager.MaxControlNodes = 3;
	manager.ControlNodes.AddItem(new ControlNode{&captive, &h.Enemy, {}});
	captive.MindControlledBy = &tank;
	ready();
	tank.CaptureManager = &manager;
	tank.FootClass::UnInit();
	Check("uninit, a mind controller: the captive freed", manager.ControlNodes.Count == 0
		&& captive.OwningHousesSet == 1 && captive.LastOwningHouseSet == &h.Enemy && captive.LastOwningHouseAnnounce
		&& captive.MindControlledBy == nullptr && gone());
	tank.CaptureManager = nullptr;

	captive.Owner = nullptr;
	captive.Type = nullptr;
	captive.InLimbo = true;
	victim.Type = nullptr;
	victim.InLimbo = true;
	Retire(tank);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	Mission const missions[] = {Mission::Eaten, Mission::Move, Mission::Attack, Mission::Hunt, Mission::Capture,
		Mission::Sabotage};
	double saved[6];
	for (int i = 0; i < 6; ++i) {
		saved[i] = MissionControlClass::Array[static_cast<int>(missions[i])].Rate;
		MissionControlClass::Array[static_cast<int>(missions[i])].Rate = i < 4 ? Rate : NextRate;
	}
	{
		Houses h;
		TestEaten(h);
		TestMove(h);
		TestAttack(h);
		TestHunt(h);
		TestInfantry(h);
		TestDisappear(h);
		TestUnInit(h);
	}
	for (int i = 0; i < 6; ++i) {
		MissionControlClass::Array[static_cast<int>(missions[i])].Rate = saved[i];
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
