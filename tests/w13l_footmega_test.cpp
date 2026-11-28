// VERIFIES 0x4DF0E0
// VERIFIES 0x4DF3A0
// VERIFIES 0x4D8560
// VERIFIES 0x4DB810
// VERIFIES 0x4D9E70
// VERIFIES 0x4D9F70
// VERIFIES 0x4DEAE0
// VERIFIES 0x4DA030
// VERIFIES 0x4DA2C0
// FootClass's attack-move answers (slots 297 and 307), its attack
// coordinates (267), SetLocation (109), selling (38 and 104), the iron
// curtain (85), the navigation queue's next step and the Retreat mission
// (140), wave 13b lower range, run by their qualified names on the wave
// 10a ground. Expected values by hand from the disassembly; the retreat
// cell is the one MapClass::PickCellOnEdge (the middle range's converted
// body) answers for the arguments the disassembly passes, asked here
// directly.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "event/eventclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "target/targetclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle whose attack-on-the-move answer (slot 304), target search
// (slot 231), weapon reach (slot 235) and refund (slot 175) the test sets.
struct Walker : FakeUnit
{
	bool CanAttackOnTheMove() const override { return OnTheMove; }
	bool TargetAndEstimateDamage(CoordStruct * coords, unsigned threat) override
	{
		++Searches;
		LastSearchAt = *coords;
		LastThreat = threat;
		if (Found != nullptr) {
			Target = Found;
		}
		return Found != nullptr;
	}
	bool IsCloseEnoughToAttack(AbstractClass * target) const override { return target != nullptr && target == Near; }
	int GetRefund() const override { return 300; }

	bool OnTheMove = true;
	int Searches = 0;
	CoordStruct LastSearchAt{};
	unsigned LastThreat = 0;
	AbstractClass * Found = nullptr;
	AbstractClass * Near = nullptr;
};

EventTarget At(int x, int y)
{
	TargetClass const target(CellStruct{static_cast<short>(x), static_cast<short>(y)});
	return EventTarget{target.m_ID, target.m_RTTI};
}

EventClass MegaEvent(int mission, EventTarget target, EventTarget destination)
{
	EventClass event(0, EventType::MegaMission);
	event.MegaMission.Mission = static_cast<unsigned char>(mission);
	event.MegaMission.Target = target;
	event.MegaMission.Destination = destination;
	return event;
}

void TestRespond()
{
	UnitTypeClass type;
	Walker unit;
	unit.Type = &type;
	EventTarget const none{0, 0};
	CellClass * const six = &world->At(6, 6);
	CellClass * const seven = &world->At(7, 7);

	// Anything but AttackMove: the mega mission cleared, the mission as
	// it is (a signed byte).
	unit.MegaMission = Mission::AttackMove;
	unit.MegaTarget = seven;
	EventClass event = MegaEvent(2, At(7, 7), none);
	Check("move: Move", unit.FootClass::RespondMegaEventMission(&event) == Mission::Move);
	Check("move: cleared", unit.MegaMission == Mission::None && unit.MegaTarget == nullptr);
	event = MegaEvent(0xFF, none, none);
	Check("mission byte 0xFF: None", unit.FootClass::RespondMegaEventMission(&event) == Mission::None);

	// Not on the move: Attack with a target, else Move; nothing stored.
	unit.OnTheMove = false;
	event = MegaEvent(29, At(7, 7), At(6, 6));
	Check("cannot: target, Attack", unit.FootClass::RespondMegaEventMission(&event) == Mission::Attack);
	Check("cannot: nothing stored", unit.MegaMission == Mission::None && unit.MegaDestination == nullptr
		&& unit.MegaTarget == nullptr);
	event = MegaEvent(29, none, At(6, 6));
	Check("cannot: no target, Move", unit.FootClass::RespondMegaEventMission(&event) == Mission::Move);

	// On the move: the destination first, then the target.
	unit.OnTheMove = true;
	unit.AttackMoveTargetHeld = true;
	event = MegaEvent(29, At(7, 7), At(6, 6));
	Check("destination: Move", unit.FootClass::RespondMegaEventMission(&event) == Mission::Move);
	Check("destination: stored", unit.MegaMission == Mission::AttackMove && unit.MegaDestination == six
		&& unit.MegaTarget == nullptr && !unit.AttackMoveTargetHeld);
	unit.ClearMegaMissionData();
	event = MegaEvent(29, At(7, 7), none);
	Check("target: Attack", unit.FootClass::RespondMegaEventMission(&event) == Mission::Attack);
	Check("target: stored", unit.MegaMission == Mission::AttackMove && unit.MegaTarget == seven
		&& unit.MegaDestination == nullptr);
	event = MegaEvent(29, none, none);
	Check("neither: AttackMove", unit.FootClass::RespondMegaEventMission(&event) == Mission::AttackMove);
	Check("neither: cleared again", unit.MegaMission == Mission::None && unit.MegaTarget == nullptr);
	unit.Type = nullptr;
}

void TestAttackMove()
{
	UnitTypeClass type;
	Walker unit;
	unit.Type = &type;
	unit.Location = Centre(5, 5);
	FakeObject prey;
	FakeObject held;
	FakeObject mega;
	auto fresh = [&]() {
		unit.Searches = 0;
		unit.LastThreat = 0;
		unit.Found = nullptr;
		unit.Near = nullptr;
		unit.CurrentMission = Mission::Move;
		unit.QueuedMission = Mission::None;
		unit.Target = nullptr;
		unit.AttackMoveTargetHeld = false;
		unit.MegaDestination = nullptr;
		unit.MegaTarget = nullptr;
	};

	// No mega destination: a mega target within reach ends it.
	fresh();
	unit.MegaTarget = &mega;
	unit.Near = &mega;
	unit.Target = &held;
	unit.FootClass::UpdateAttackMove();
	Check("mega target near: nothing", unit.Searches == 0 && unit.Target == &held);
	// A held target within reach ends it too.
	fresh();
	unit.MegaTarget = &mega;
	unit.AttackMoveTargetHeld = true;
	unit.Target = &held;
	unit.Near = &held;
	unit.FootClass::UpdateAttackMove();
	Check("held near: nothing", unit.Searches == 0 && unit.Target == &held);
	// Out of reach: dropped, a search around the foot (threat 1); nothing
	// found: the mega target is the target again.
	unit.Near = nullptr;
	unit.FootClass::UpdateAttackMove();
	Check("nothing found: searched here", unit.Searches == 1 && unit.LastThreat == 1 && unit.LastSearchAt == Centre(5, 5));
	Check("nothing found: the mega target", unit.Target == &mega && unit.CurrentMission == Mission::Move
		&& unit.AttackMoveTargetHeld);
	// Found: Attack at once, held.
	fresh();
	unit.MegaTarget = &mega;
	unit.Found = &prey;
	unit.FootClass::UpdateAttackMove();
	Check("found: Attack, held", unit.CurrentMission == Mission::Attack && unit.AttackMoveTargetHeld && unit.Target == &prey);

	// A mega destination: the mega target is not asked.
	fresh();
	unit.MegaDestination = &world->At(8, 8);
	unit.MegaTarget = &mega;
	unit.Near = &mega;
	unit.Target = &held;
	unit.FootClass::UpdateAttackMove();
	Check("destination: searched all the same, the target kept", unit.Searches == 1 && unit.Target == &held
		&& unit.CurrentMission == Mission::Move && !unit.AttackMoveTargetHeld);
	// Held and near: nothing; held and far: dropped and searched.
	unit.AttackMoveTargetHeld = true;
	unit.Target = &held;
	unit.Near = &held;
	unit.FootClass::UpdateAttackMove();
	Check("destination, held near: nothing", unit.Searches == 1 && unit.Target == &held);
	unit.Near = nullptr;
	unit.Found = &prey;
	unit.FootClass::UpdateAttackMove();
	Check("destination, held far, found: Attack", unit.Searches == 2 && unit.Target == &prey
		&& unit.CurrentMission == Mission::Attack && unit.AttackMoveTargetHeld);
	unit.Type = nullptr;
}

void TestAttackCoordinates()
{
	UnitTypeClass type;
	Walker unit;
	unit.Type = &type;
	unit.Location = Centre(5, 5);
	FakeObject before;
	before.Location = CoordStruct{100, 200, 300};
	FakeObject prey;
	prey.Location = CoordStruct{400, 500, 600};
	FakeObject there;
	there.Location = CoordStruct{700, 800, 900};
	CoordStruct where{};

	unit.CurrentMission = Mission::Move;
	unit.unknown_5A0 = &before;
	unit.Destination = &there;
	Check("moving: unknown_5A0", *unit.FootClass::GetAttackCoordinates(&where) == before.Location && where == before.Location);
	unit.unknown_5A0 = nullptr;
	Check("moving: the destination", *unit.FootClass::GetAttackCoordinates(&where) == there.Location);
	unit.Destination = nullptr;
	Check("moving: neither, its own", *unit.FootClass::GetAttackCoordinates(&where) == Centre(5, 5));
	unit.CurrentMission = Mission::Attack;
	unit.Target = &prey;
	unit.unknown_5A0 = &before;
	Check("attacking: the target", *unit.FootClass::GetAttackCoordinates(&where) == prey.Location);
	unit.Target = nullptr;
	Check("attacking, no target: its own", *unit.FootClass::GetAttackCoordinates(&where) == Centre(5, 5));
	unit.unknown_5A0 = nullptr;
	unit.Type = nullptr;
}

void TestSetLocation()
{
	UnitTypeClass type;
	type.OpenTopped = true;
	Walker unit;
	unit.Type = &type;
	unit.Location = Centre(5, 5);
	FakeInfantry rider;
	rider.Location = CoordStruct{1, 2, 3};
	unit.Passengers.FirstPassenger = &rider;
	unit.Passengers.NumPassengers = 1;
	rider.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Foot);

	// Off the map: no marks; moved, so the rider comes along.
	unit.IsOnMap = false;
	unit.Marks = 0;
	unit.FootClass::SetLocation(Centre(6, 6));
	Check("off the map: moved, no marks", unit.Location == Centre(6, 6) && unit.Marks == 0);
	Check("off the map: the rider along", rider.Location == Centre(6, 6));
	// Not moved: the rider stays where it is.
	rider.Location = CoordStruct{1, 2, 3};
	unit.FootClass::SetLocation(Centre(6, 6));
	Check("same place: the rider stays", rider.Location == CoordStruct{1, 2, 3});
	// On the map: up, moved, down.
	unit.IsOnMap = true;
	unit.FootClass::SetLocation(Centre(6, 7));
	Check("on the map: up and down", unit.Marks == 2 && unit.LastMark == MarkType::Down && unit.Location == Centre(6, 7));
	Check("on the map: the rider along", rider.Location == Centre(6, 7));
	// Not open-topped: the rider is left.
	type.OpenTopped = false;
	rider.Location = CoordStruct{1, 2, 3};
	unit.FootClass::SetLocation(Centre(7, 7));
	Check("closed: the rider left", rider.Location == CoordStruct{1, 2, 3} && unit.Marks == 4);
	unit.IsOnMap = false;
	unit.Passengers.FirstPassenger = nullptr;
	unit.Passengers.NumPassengers = 0;
	unit.Type = nullptr;
}

void TestCanBeSold()
{
	BuildingTypeClass depotType;
	depotType.UnitRepair = true;
	FakeBuilding depot;
	depot.Type = &depotType;
	depot.Location = Centre(6, 6);
	CoordStruct middle{};
	depot.GetCoords(&middle);
	UnitTypeClass type;
	Walker unit;
	unit.Type = &type;
	unit.SetLinkCount(2);

	unit.Location = middle;
	Check("no link: no", !unit.FootClass::CanBeSold());
	unit.GetNthLink(0) = &depot;
	// 100, 50 and 30 apart: 115.8.
	unit.Location = CoordStruct{middle.X + 100, middle.Y + 50, middle.Z + 30};
	Check("depot, 115 away: yes", unit.FootClass::CanBeSold());
	// 120 and 50: 130.
	unit.Location = CoordStruct{middle.X + 120, middle.Y - 50, middle.Z};
	Check("depot, 130 away: no", !unit.FootClass::CanBeSold());
	unit.Location = middle;
	depotType.UnitRepair = false;
	Check("not UnitRepair: no", !unit.FootClass::CanBeSold());
	depotType.UnitRepair = true;
	// A vehicle link is no depot.
	Walker other;
	other.Type = &type;
	unit.GetNthLink(0) = &other;
	Check("a vehicle link: no", !unit.FootClass::CanBeSold());
	// The first link empty, the second held: the executable asks the empty
	// link its kind; FIX FootSoldNoLink: no.
	unit.GetNthLink(0) = nullptr;
	if constexpr (Fixes::Enabled) {
		unit.GetNthLink(1) = &depot;
		Check("first link empty: no", !unit.FootClass::CanBeSold());
		unit.GetNthLink(1) = nullptr;
	}
	// A soldier is never sold so.
	InfantryTypeClass soldierType;
	FakeInfantry soldier;
	soldier.Type = &soldierType;
	soldier.SetLinkCount(1);
	soldier.GetNthLink(0) = &depot;
	soldier.Location = middle;
	Check("a soldier: no", !soldier.FootClass::CanBeSold());
	soldier.GetNthLink(0) = nullptr;
	soldier.Type = nullptr;
	other.Type = nullptr;
	unit.Type = nullptr;
}

void TestSell(HouseClass & house)
{
	static AudioStream stream;
	VoxClass::QueuedInterrupts.InitHead();
	VoxClass::Criticals.InitHead();
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		queue.InitHead();
	}
	VoxClass::Reserved = nullptr;
	VoxClass::Current = nullptr;
	VoxClass::DisableCount = 0;
	int const ready = VoxClass::QueuesReady;
	VoxClass::QueuesReady = 1;
	VoxClass::Stream = &stream;
	VoxClass * const sold = new VoxClass("EVA_UnitSold");

	UnitTypeClass type;
	Walker unit;
	unit.Type = &type;
	unit.Owner = &house;
	house.Balance = 1000;
	house.IsHumanPlayer = false;
	house.IsInPlayerControl = false;

	unit.FootClass::Sell(0);
	Check("no control: nothing", house.Balance == 1000 && unit.Stuns == 0 && unit.Limbos == 0 && unit.UnInits == 0);
	unit.FootClass::Sell(1);
	Check("sold: the refund paid", house.Balance == 1300);
	Check("sold: stunned, off the map, gone", unit.Stuns == 1 && unit.Limbos == 1 && unit.UnInits == 1);
	Check("a computer's: no announcement", sold->State != VoxClass::Waiting);
	house.IsHumanPlayer = true;
	unit.FootClass::Sell(1);
	Check("the player's: EVA_UnitSold", sold->State == VoxClass::Waiting && house.Balance == 1600);
	house.IsHumanPlayer = false;

	VoxClass::ClearQueues();
	VoxClass::Current = nullptr;
	delete sold;
	VoxClass::Stream = nullptr;
	VoxClass::QueuesReady = ready;
	unit.Owner = nullptr;
	unit.Type = nullptr;
}

void TestIronCurtain(HouseClass & house)
{
	WarheadTypeClass c4;
	WarheadTypeClass * const savedC4 = RulesClass::Instance->C4Warhead;
	RulesClass::Instance->C4Warhead = &c4;
	UnitTypeClass type;
	type.Strength = 250;
	type.Organic = true;
	Walker unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(5, 5));

	// Organic: hurt by its Strength from the C4 warhead, no shield.
	unit.FootClass::IronCurtain(300, &house, true);
	Check("organic: damaged", unit.DamagesReceived == 1 && unit.LastDamage == 250 && unit.LastDamageWarhead == &c4
		&& unit.LastDamageAttacker == nullptr && !unit.LastDamageIgnoredDefenses && !unit.LastDamagePreventedEscape);
	Check("organic: no shield", unit.IronCurtainTimer.TimeLeft == 0 && unit.ForceShielded == 0);

	// A parasite inside: suppressed for 50 frames and ejected; the
	// paralysis timer started with 0; shielded.
	type.Organic = false;
	UnitTypeClass droneType;
	droneType.Strength = 50;
	FakeUnit drone;
	drone.Type = &droneType;
	drone.Owner = &house;
	ParasiteClass parasite(&drone);
	parasite.Victim = &unit;
	drone.ParasiteImUsing = &parasite;
	unit.ParasiteEatingMe = &drone;
	Place(drone, Centre(5, 5));
	unit.ParalysisTimer.Start(100);
	unit.IronTintStage = 3;
	unit.FootClass::IronCurtain(300, &house, true);
	Check("parasite: suppressed for 50", parasite.SuppressionTimer.StartTime == Unsorted::CurrentFrame
		&& parasite.SuppressionTimer.TimeLeft == 50);
	Check("parasite: gone", unit.ParasiteEatingMe == nullptr && parasite.Victim == nullptr && drone.UnInits == 1);
	Check("paralysis: started with 0", unit.ParalysisTimer.StartTime == Unsorted::CurrentFrame
		&& unit.ParalysisTimer.TimeLeft == 0);
	Check("shielded", unit.IronCurtainTimer.StartTime == Unsorted::CurrentFrame && unit.IronCurtainTimer.TimeLeft == 300
		&& unit.ForceShielded == 1 && unit.IronTintStage == 0);
	unit.FootClass::IronCurtain(200, nullptr, false);
	Check("no parasite: the iron curtain", unit.IronCurtainTimer.TimeLeft == 200 && unit.ForceShielded == 0
		&& unit.DamagesReceived == 1);

	drone.ParasiteImUsing = nullptr;
	parasite.Victim = nullptr;
	parasite.Owner = nullptr;
	drone.Type = nullptr;
	drone.Owner = nullptr;
	drone.InLimbo = true;
	unit.Type = nullptr;
	unit.Owner = nullptr;
	unit.InLimbo = true;
	RulesClass::Instance->C4Warhead = savedC4;
	world->Reset();
}

void TestNextNavigation()
{
	UnitTypeClass type;
	Walker unit;
	unit.Type = &type;
	CellClass * const a = &world->At(6, 6);
	CellClass * const b = &world->At(7, 7);
	auto queue = [&](std::initializer_list<AbstractClass *> items) {
		unit.NavQueue.Clear();
		for (AbstractClass * item : items) {
			unit.NavQueue.AddItem(item);
		}
		unit.Destination = nullptr;
		unit.DestinationsSet = 0;
	};

	queue({a, b});
	unit.Destination = b;
	unit.FootClass::NextNavigation();
	Check("a destination: nothing", unit.DestinationsSet == 0 && unit.NavQueue.Count == 2);
	queue({});
	unit.FootClass::NextNavigation();
	Check("empty: nothing", unit.DestinationsSet == 0);
	queue({nullptr, b});
	unit.FootClass::NextNavigation();
	Check("an empty front: nothing", unit.DestinationsSet == 0 && unit.NavQueue.Count == 2);
	queue({a, b});
	unit.FootClass::NextNavigation();
	Check("the front: the destination", unit.DestinationsSet == 1 && unit.LastDestinationSet == a);
	Check("the front: dropped", unit.NavQueue.Count == 1 && unit.NavQueue.Items[0] == b);
	unit.NavQueueLoops = true;
	queue({a, b});
	unit.FootClass::NextNavigation();
	Check("looping: to the back", unit.NavQueue.Count == 2 && unit.NavQueue.Items[0] == b && unit.NavQueue.Items[1] == a);
	unit.NavQueueLoops = false;
	unit.NavQueue.Clear();
	unit.Destination = nullptr;
	unit.Type = nullptr;
}

void TestRetreat(HouseClass & house)
{
	double const savedRate = MissionControlClass::Array[static_cast<int>(Mission::Retreat)].Rate;
	MissionControlClass::Array[static_cast<int>(Mission::Retreat)].Rate = 0.25; // 225 frames
	ScenarioClass::Instance->Random.Disabled = true; // RandomRanged(0, 2) answers 0
	UnitTypeClass type;
	type.SpeedType = 1;
	Walker unit;
	unit.Type = &type;
	unit.Owner = &house;
	house.StartingEdge = 1;
	unit.Location = Centre(5, 6);
	unit.CurrentMission = Mission::Retreat; // the delay is the current mission's rate
	CellStruct const here{5, 6};

	// With a destination: on to status 1.
	unit.MissionStatus = 0;
	unit.Destination = &world->At(9, 9);
	Check("destination: the delay", unit.FootClass::Mission_Retreat() == 225);
	Check("destination: status 1, no new destination", unit.MissionStatus == 1 && unit.DestinationsSet == 0);
	CheckIs("status 1, a destination: stays", (unit.FootClass::Mission_Retreat(), unit.MissionStatus), 1);
	unit.Destination = nullptr;
	CheckIs("status 1, none: back to 0", (unit.FootClass::Mission_Retreat(), unit.MissionStatus), 0);

	// No team: the edge cell with no place to start from.
	CellStruct expected{};
	MapClass::Instance.PickCellOnEdge(&expected, 1, Jumpjet_NoCell, here, 1, true, MovementZone::Normal);
	Check("no team: the delay", unit.FootClass::Mission_Retreat() == 225);
	Check("no team: the edge cell", unit.DestinationsSet == 1 && unit.LastDestinationSet == MapClass::Instance.GetCellAt(expected)
		&& unit.MissionStatus == 1);

	// A team whose type has a waypoint: the edge cell nearest it.
	TeamTypeClass teamType;
	teamType.Waypoint = 3;
	CellStruct const savedWaypoint = ScenarioClass::Instance->Waypoints[3];
	ScenarioClass::Instance->Waypoints[3] = CellStruct{8, 4};
	TeamClass team;
	team.Type = &teamType;
	unit.Team = &team;
	unit.MissionStatus = 0;
	unit.Destination = nullptr;
	MapClass::Instance.PickCellOnEdge(&expected, 1, CellStruct{8, 4}, here, 1, true, MovementZone::Normal);
	unit.FootClass::Mission_Retreat();
	Check("team: the edge cell near the waypoint", unit.DestinationsSet == 2
		&& unit.LastDestinationSet == MapClass::Instance.GetCellAt(expected) && unit.MissionStatus == 1);
	// The waypoint undefined: as without a team.
	teamType.Waypoint = -1;
	unit.MissionStatus = 0;
	unit.Destination = nullptr;
	MapClass::Instance.PickCellOnEdge(&expected, 1, Jumpjet_NoCell, here, 1, true, MovementZone::Normal);
	unit.FootClass::Mission_Retreat();
	Check("team, no waypoint: the plain edge cell", unit.LastDestinationSet == MapClass::Instance.GetCellAt(expected));

	unit.Team = nullptr;
	unit.Destination = nullptr;
	ScenarioClass::Instance->Waypoints[3] = savedWaypoint;
	house.StartingEdge = 0;
	ScenarioClass::Instance->Random.Disabled = false;
	MissionControlClass::Array[static_cast<int>(Mission::Retreat)].Rate = savedRate;
	unit.Owner = nullptr;
	unit.Type = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	TestRespond();
	TestAttackMove();
	TestAttackCoordinates();
	TestSetLocation();
	TestCanBeSold();
	TestSell(house);
	TestIronCurtain(house);
	TestNextNavigation();
	TestRetreat(house);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
