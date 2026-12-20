// VERIFIES 0x4D8F40
// VERIFIES 0x41BB30
// VERIFIES 0x4D4B20
// VERIFIES 0x4D5070
// VERIFIES 0x4DDF90
// FootClass's mission override and its capture, guard and rescue missions,
// and AircraftClass's mission override (wave 13b), on the wave 10a ground.
// Expected values by hand from the disassembly; the missions' delays are
// predicted with a copy of the scenario's generator, the place a hover
// attacker lifts off to (TechnoClass::NearbyLocation), the distance to a
// threat (Math::sqrt) and where a rescuer's house sends it
// (HouseClass::WhereToGo) are asked of the converted functions again. The
// guard range (slot 199, 0x707E60) is answered by the test's doubles.
// The bodies run on doubles by their qualified names.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <functional>
#include <utility>

using namespace W13f;

namespace {

World * world = nullptr;

// The guard range (slot 199) the test answers while one is set; otherwise
// TechnoClass's own (0x707E60, converted in wave 13b and pinned in
// w13u_technoslots_test).
std::function<int(TechnoClass const *, int)> rangeAnswer;

// Sets rangeAnswer for a scope.
struct RangeAnswer
{
	explicit RangeAnswer(std::function<int(TechnoClass const *, int)> answer) { rangeAnswer = std::move(answer); }
	~RangeAnswer() { rangeAnswer = nullptr; }
	RangeAnswer(RangeAnswer const &) = delete;
	RangeAnswer & operator=(RangeAnswer const &) = delete;
};

// A double whose destination and target slots take what they are told
// (and count it), whose scatter (slot 93) is recorded and whose guard
// range (slot 199) is rangeAnswer's.
template<class Base>
struct Walker : Base
{
	int GetGuardRange(int mode) const override
	{
		return rangeAnswer ? rangeAnswer(this, mode) : Base::GetGuardRange(mode);
	}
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
	void Clear()
	{
		this->Target = nullptr;
		this->ArchiveTarget = nullptr;
		this->Destination = nullptr;
		this->LastDestination = nullptr;
		this->QueuedMission = Mission::None;
		this->SuspendedMission = Mission::None;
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
		this->RearmTimer = CDTimerClass{};
		this->unknown_bool_68E = false;
		this->IsScanLimited = true;
		Scatters = 0;
	}
	bool LastDestinationUnknown = false;
	int Scatters = 0;
	CoordStruct LastScatter{1, 1, 1};
	bool LastScatterMission = false;
	bool LastScatterDestination = true;
};

using Soldier = Walker<FakeInfantry>;
using Tank = Walker<Vehicle>;

constexpr double Rate = 0.25; // the three missions' Rate here: 225 frames

// Rate x 900 plus 0 to 2 from the generator.
int Delay()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return FPU::Ftol(FPU::Chop_Multiply(Rate, 900.0)) + copy.RandomRanged(0, 2);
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
	foot.InLimbo = true;
}

void TestOverride(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	Place(tank, Centre(5, 5));
	tank.Clear();
	FakeObject first;
	FakeObject second;
	CellClass * const before = &world->At(6, 5);
	CellClass * const after = &world->At(7, 5);
	tank.CurrentMission = Mission::Guard;
	tank.Target = &first;
	tank.Destination = before;
	tank.FootClass::Override_Mission(Mission::Move, &second, after);
	Check("override: the old destination kept", tank.LastDestination == before && tank.LastTarget == &first);
	Check("override: the mission", tank.CurrentMission == Mission::Move && tank.SuspendedMission == Mission::Guard);
	Check("override: the new target and destination", tank.Target == &second && tank.TargetsSet == 1
		&& tank.Destination == after && tank.DestinationsSet == 1 && tank.LastDestinationUnknown);
	Retire(tank);

	// An aircraft on a run without an airstrike takes only another run.
	AircraftTypeClass jetType;
	FakeAircraft jet;
	jet.Type = &jetType;
	jet.Owner = &h.House;
	Place(jet, Centre(5, 5));
	for (Mission const run : {Mission::Retreat, Mission::ParadropApproach, Mission::ParadropOverfly,
			 Mission::SpyplaneApproach, Mission::SpyplaneOverfly}) {
		jet.CurrentMission = run;
		jet.QueuedMission = Mission::None;
		jet.DestinationsSet = 0;
		jet.FootClass::LastDestination = nullptr;
		jet.Destination = before;
		jet.AircraftClass::Override_Mission(Mission::Move, &second, after);
		Check("aircraft run: not overridden", jet.CurrentMission == run && jet.DestinationsSet == 0
			&& jet.LastDestination == nullptr);
	}
	jet.CurrentMission = Mission::Retreat;
	jet.AircraftClass::Override_Mission(Mission::SpyplaneApproach, &second, after);
	Check("aircraft run: another run overrides", jet.CurrentMission == Mission::SpyplaneApproach
		&& jet.SuspendedMission == Mission::Retreat && jet.DestinationsSet == 1 && jet.LastDestinationSet == after
		&& jet.LastDestination == before);
	alignas(8) static unsigned char strikeBytes[64];
	jet.Airstrike = reinterpret_cast<AirstrikeClass *>(strikeBytes);
	jet.CurrentMission = Mission::Retreat;
	jet.DestinationsSet = 0;
	jet.AircraftClass::Override_Mission(Mission::Move, &second, after);
	Check("aircraft run with an airstrike: overridden", jet.CurrentMission == Mission::Move && jet.DestinationsSet == 1);
	jet.Airstrike = nullptr;
	jet.CurrentMission = Mission::Guard;
	jet.DestinationsSet = 0;
	jet.AircraftClass::Override_Mission(Mission::Move, &second, after);
	Check("aircraft not on a run: overridden", jet.CurrentMission == Mission::Move && jet.DestinationsSet == 1);
	jet.Destination = nullptr;
	jet.LastDestination = nullptr;
	jet.Type = nullptr;
	jet.Owner = nullptr;
	jet.InLimbo = true;
	first.InLimbo = true;
	second.InLimbo = true;
}

void TestCapture(Houses & h)
{
	InfantryTypeClass soldierType;
	Soldier soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &h.House;
	FakeBuilding works;
	BuildingTypeClass worksType;
	works.Type = &worksType;
	works.Owner = &h.Enemy;
	FakeObject truck;
	Place(truck, Centre(8, 5));

	// A soldier with a building target and a use for it walks there; its
	// destination set, nothing idles.
	bool InfantryTypeClass::*const uses[] = {&InfantryTypeClass::C4, &InfantryTypeClass::Engineer,
		&InfantryTypeClass::Occupier, &InfantryTypeClass::Assaulter, &InfantryTypeClass::Infiltrate};
	for (bool InfantryTypeClass::*const use : uses) {
		world->Reset();
		Place(soldier, Centre(5, 5));
		soldier.Clear();
		soldier.CurrentMission = Mission::Capture;
		soldier.Target = &works;
		soldierType.*use = true;
		int const expected = Delay();
		CheckIs("capture: the delay", soldier.FootClass::Mission_Capture(), expected);
		Check("capture: sent to the building", soldier.DestinationsSet == 1 && soldier.Destination == &works
			&& soldier.LastDestinationUnknown && soldier.EnterIdles == 0 && soldier.TargetsSet == 0
			&& soldier.QueuedMission == Mission::None);
		soldierType.*use = false;
	}

	// No use for it, standing in a building: idle mode (false, true) and a
	// scatter from the zero coordinate (true, false); a computer player's
	// soldier with a target does not hunt.
	world->Reset();
	Game::IsActive = true;
	Place(soldier, Centre(5, 5));
	soldier.Clear();
	soldier.CurrentMission = Mission::Capture;
	soldier.Target = &works;
	world->At(5, 5).FirstObject = &works;
	works.NextObject = nullptr;
	soldier.FootClass::Mission_Capture();
	Check("capture, no use: idle, scattered", soldier.DestinationsSet == 0 && soldier.EnterIdles == 1
		&& !soldier.LastEnterIdleInitial && soldier.LastEnterIdleUnused && soldier.Scatters == 1
		&& soldier.LastScatter.X == 0 && soldier.LastScatter.Y == 0 && soldier.LastScatter.Z == 0
		&& soldier.LastScatterMission && !soldier.LastScatterDestination && soldier.QueuedMission == Mission::None);
	// Not in a building: idle only.
	world->At(5, 5).FirstObject = nullptr;
	soldier.Clear();
	soldier.Target = &truck;
	soldier.FootClass::Mission_Capture();
	Check("capture, a target that is no building: idle only", soldier.EnterIdles == 1 && soldier.Scatters == 0
		&& soldier.DestinationsSet == 0);
	// Going somewhere: nothing at all.
	soldier.Clear();
	soldier.Target = &works;
	soldier.Destination = &world->At(9, 9);
	soldierType.Engineer = true;
	soldier.FootClass::Mission_Capture();
	Check("capture, under way: nothing", soldier.DestinationsSet == 0 && soldier.EnterIdles == 0
		&& soldier.Destination == &world->At(9, 9));
	soldierType.Engineer = false;

	// Library Delta 4 (Phobos 0.4): on the way to a building taken off the
	// map: target and destination dropped, idle; gamemd goes on.
	soldier.Clear();
	soldier.Target = &works;
	soldier.Destination = &works;
	works.InLimbo = true;
	soldier.FootClass::Mission_Capture();
	Check("capture, a removed building: gamemd goes on", soldier.DestinationsSet == 0 && soldier.Destination == &works);
	soldier.Clear();
	soldier.Target = &works;
	soldier.Destination = &works;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	soldier.FootClass::Mission_Capture();
	Library::Clear();
	// (A computer player's soldier then hunts, as without a target.)
	Check("delta4 capture, a removed building: given up, idle, hunting", soldier.Destination == nullptr
		&& soldier.Target == nullptr && soldier.LastDestinationSet == nullptr && soldier.LastTargetSet == nullptr
		&& soldier.EnterIdles == 1 && soldier.QueuedMission == Mission::Hunt);
	works.InLimbo = false;
	soldier.Target = nullptr;
	soldier.Destination = nullptr;

	// Without a target a computer player's foot hunts (target and
	// destination dropped); not a human player's, not an Occupier soldier.
	soldier.Clear();
	soldier.FootClass::Mission_Capture();
	Check("capture, no target: hunt", soldier.QueuedMission == Mission::Hunt && soldier.TargetsSet == 1
		&& soldier.LastTargetSet == nullptr && soldier.DestinationsSet == 1 && soldier.LastDestinationSet == nullptr
		&& soldier.EnterIdles == 1);
	soldier.Clear();
	soldierType.Occupier = true;
	soldier.FootClass::Mission_Capture();
	Check("capture, no target, an Occupier: no hunt", soldier.QueuedMission == Mission::None
		&& soldier.TargetsSet == 0);
	soldierType.Occupier = false;
	soldier.Clear();
	h.House.IsHumanPlayer = true;
	soldier.FootClass::Mission_Capture();
	Check("capture, no target, human: no hunt", soldier.QueuedMission == Mission::None && soldier.TargetsSet == 0);
	h.House.IsHumanPlayer = false;

	// A vehicle without a target hunts too.
	UnitTypeClass tankType;
	Tank tank;
	tank.Type = &tankType;
	tank.Owner = &h.House;
	Place(tank, Centre(6, 6));
	tank.Clear();
	tank.CurrentMission = Mission::Capture;
	tank.FootClass::Mission_Capture();
	Check("capture, a vehicle: hunt", tank.QueuedMission == Mission::Hunt && tank.EnterIdles == 1);

	Game::IsActive = false;
	world->Reset();
	Retire(tank);
	Retire(soldier);
	truck.InLimbo = true;
	::Retire(works);
}

void TestGuard(Houses & h)
{
	UnitTypeClass type;
	Tank tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	auto ready = [&]() {
		world->Reset();
		Place(tank, Centre(5, 5));
		tank.Clear();
		tank.CurrentMission = Mission::Guard;
		type.Weapon[1].WeaponType = nullptr;
		type.HoverAttack = false;
		type.DistributedFire = false;
	};

	// Ordered in: Rate x 900, nothing else (no building to enter here).
	for (int which = 0; which < 3; ++which) {
		ready();
		tank.ShouldEnterAbsorber = which == 0;
		tank.ShouldEnterOccupiable = which == 1;
		tank.ShouldGarrisonStructure = which == 2;
		CheckIs("guard, ordered in: Rate x 900", tank.FootClass::Mission_Guard(), 225);
		Check("guard, ordered in: no idle action", tank.IdleActionUpdates == 0);
		tank.ShouldEnterAbsorber = false;
		tank.ShouldEnterOccupiable = false;
		tank.ShouldGarrisonStructure = false;
	}

	// Nothing to do: the idle action, Rate x 900 plus 0 to 2.
	ready();
	int expected = Delay();
	CheckIs("guard: the delay", tank.FootClass::Mission_Guard(), expected);
	Check("guard: an idle action", tank.IdleActionUpdates == 1 && tank.TargetsSet == 0);

	// An electric-assault foot charges the coil of its own east of it (past
	// an enemy coil north and a plain building of its own north-east).
	BulletTypeClass shell;
	WarheadTypeClass shock;
	shock.ElectricAssault = true;
	WeaponTypeClass zap;
	zap.Projectile = &shell;
	zap.Warhead = &shock;
	BuildingTypeClass coilType;
	coilType.Overpowerable = true;
	BuildingTypeClass plainType;
	FakeBuilding enemyCoil;
	FakeBuilding plain;
	FakeBuilding coil;
	enemyCoil.Type = &coilType;
	enemyCoil.Owner = &h.Enemy;
	plain.Type = &plainType;
	plain.Owner = &h.House;
	coil.Type = &coilType;
	coil.Owner = &h.House;
	Game::IsActive = true;
	ready();
	type.Weapon[1].WeaponType = &zap;
	world->At(5, 4).FirstObject = &enemyCoil;
	world->At(6, 4).FirstObject = &plain;
	world->At(6, 5).FirstObject = &coil;
	expected = Delay();
	CheckIs("guard, electric: the delay", tank.FootClass::Mission_Guard(), expected);
	Check("guard, electric: the coil east, Attack queued", tank.TargetsSet == 1 && tank.Target == &coil
		&& tank.unknown_bool_68E && tank.QueuedMission == Mission::Attack && tank.IdleActionUpdates == 0);
	// No coil of its own: the idle action.
	ready();
	type.Weapon[1].WeaponType = &zap;
	world->At(5, 4).FirstObject = &enemyCoil;
	tank.FootClass::Mission_Guard();
	Check("guard, electric, no coil: an idle action", tank.TargetsSet == 0 && tank.IdleActionUpdates == 1);
	// LIBRARY Delta6 (Phobos 0.5's fix): an ally's coil is charged too.
	h.House.Allies |= 1u << (h.Enemy.ArrayIndex & 0x1F);
	ready();
	type.Weapon[1].WeaponType = &zap;
	world->At(5, 4).FirstObject = &enemyCoil;
	Library::Select(Library::Id::Delta6);
	tank.FootClass::Mission_Guard();
	Library::Clear();
	Check("guard, electric, delta6: an ally's coil charged", tank.TargetsSet == 1 && tank.Target == &enemyCoil
		&& tank.QueuedMission == Mission::Attack && tank.IdleActionUpdates == 0);
	h.House.Allies &= ~(1u << (h.Enemy.ArrayIndex & 0x1F));
	world->Reset();
	for (FakeBuilding * building : {&enemyCoil, &plain, &coil}) {
		::Retire(*building);
	}
	Game::IsActive = false;

	// A hover attacker on the ground with a target lifts off to the place
	// NearbyLocation finds; in the air it does not.
	FakeObject truck;
	Place(truck, Centre(8, 5));
	ready();
	type.HoverAttack = true;
	tank.Target = &truck;
	CellStruct near;
	tank.NearbyLocation(&near, &tank);
	expected = Delay();
	CheckIs("guard, hover attack: the delay", tank.FootClass::Mission_Guard(), expected);
	Check("guard, hover attack: off to the place near it", tank.DestinationsSet == 1
		&& tank.Destination == MapClass::Instance.GetCellAt(near) && tank.LastDestinationUnknown
		&& tank.IdleActionUpdates == 0);
	ready();
	type.HoverAttack = true;
	tank.Target = &truck;
	tank.Height = 5;
	tank.FootClass::Mission_Guard();
	Check("guard, hover attack in the air: nothing", tank.DestinationsSet == 0);

	// Rearming: the frames left (50 started 10 frames ago).
	ready();
	tank.RearmTimer.StartTime = Unsorted::CurrentFrame - 10;
	tank.RearmTimer.TimeLeft = 50;
	CheckIs("guard, rearming: the frames left", tank.FootClass::Mission_Guard(), 40);
	// Rearmed (the time used up): the delay.
	ready();
	tank.RearmTimer.StartTime = Unsorted::CurrentFrame - 60;
	tank.RearmTimer.TimeLeft = 50;
	expected = Delay();
	CheckIs("guard, rearmed: the delay", tank.FootClass::Mission_Guard(), expected);
	// Distributed fire with current targets: 0.
	ready();
	type.DistributedFire = true;
	tank.CurrentTargets.AddItem(&truck);
	CheckIs("guard, distributed fire with targets: 0", tank.FootClass::Mission_Guard(), 0);
	tank.CurrentTargets.Clear();
	expected = Delay();
	CheckIs("guard, distributed fire without targets: the delay", tank.FootClass::Mission_Guard(), expected);
	type.DistributedFire = false;

	// A computer player's saboteur queues Sabotage against a building
	// target; not a human player's, not one already on it.
	InfantryTypeClass soldierType;
	Soldier soldier;
	soldier.Type = &soldierType;
	soldier.Owner = &h.House;
	Place(soldier, Centre(5, 6));
	FakeBuilding works;
	BuildingTypeClass worksType;
	works.Type = &worksType;
	works.Owner = &h.Enemy;
	struct Case
	{
		bool C4;
		bool Human;
		bool Building;
		Mission Current;
		bool Queued;
	};
	for (Case const c : {Case{true, false, true, Mission::Guard, true}, Case{false, false, true, Mission::Guard, false},
			 Case{true, true, true, Mission::Guard, false}, Case{true, false, false, Mission::Guard, false},
			 Case{true, false, true, Mission::Sabotage, false}}) {
		soldier.Clear();
		soldierType.C4 = c.C4;
		h.House.IsHumanPlayer = c.Human;
		soldier.CurrentMission = c.Current;
		soldier.Target = c.Building ? static_cast<AbstractClass *>(&works) : &truck;
		soldier.FootClass::Mission_Guard();
		Check(c.Queued ? "guard: Sabotage queued" : "guard: no Sabotage",
			(soldier.QueuedMission == Mission::Sabotage) == c.Queued);
	}
	h.House.IsHumanPlayer = false;
	soldierType.C4 = false;
	Retire(soldier);
	::Retire(works);
	truck.InLimbo = true;
	Retire(tank);
	world->Reset();
}

void TestRescue(Houses & h)
{
	AircraftTypeClass type;
	Walker<Plane> plane;
	plane.Type = &type;
	plane.Owner = &h.House;
	int guardRange = 0x300;
	int rangeAsked = 0;
	RangeAnswer range([&](TechnoClass const * self, int mode) {
		Check("rescue: the guard range of the plane, mode 1", self == &plane && mode == 1);
		++rangeAsked;
		return guardRange;
	});
	FakeObject threat;
	Place(threat, Centre(8, 5));
	auto ready = [&]() {
		world->Reset();
		Place(plane, Centre(5, 5));
		plane.Clear();
		plane.ThreatsAsked.clear();
		plane.Threat = nullptr;
		plane.CurrentMission = Mission::Rescue;
		rangeAsked = 0;
	};

	// Step 0 with a target: closer (slot 335 with false).
	ready();
	plane.Target = &threat;
	int expected = Delay();
	CheckIs("rescue, a target: the delay", plane.FootClass::Mission_Rescue(), expected);
	Check("rescue, a target: closing in", plane.Approaches == 1 && !plane.LastApproachUnknown
		&& plane.ThreatsAsked.empty() && plane.MissionStatus == 0);

	// Step 0 without: the plane's own cell archived, the threat around it
	// asked for (kind 0), taken on 3 cells away within 1.5 x 0x300: 1.
	ready();
	plane.Threat = &threat;
	CellClass * const own = &world->At(5, 5);
	CoordStruct place;
	own->GetCoords(&place);
	CheckIs("rescue, a threat near: 1", plane.FootClass::Mission_Rescue(), 1);
	Check("rescue, a threat near: taken on", plane.ArchiveTarget == own && !plane.IsScanLimited
		&& plane.ThreatsAsked.size() == 1 && plane.ThreatsAsked[0] == 0 && plane.LastThreatCoords.X == place.X
		&& plane.LastThreatCoords.Y == place.Y && plane.LastThreatCoords.Z == place.Z && plane.Target == &threat
		&& rangeAsked == 1 && plane.MissionStatus == 0 && plane.DestinationsSet == 0);

	// Too far (1.5 x 400 = 600 against the distance): step 1, off where the
	// house sends it, the archive target dropped. The map's search finds
	// nowhere for tracks here (no cell), then somewhere once clear ground
	// is opened to them.
	CoordStruct there;
	threat.GetCoords(&there);
	double const dx = there.X - place.X;
	double const dy = there.Y - place.Y;
	double const dz = there.Z - place.Z;
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	Check("rescue: the threat is further than 600", distance > 600 && distance < 1152);
	float & trackCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	float const savedCost = trackCost;
	for (int open = 0; open < 2; ++open) {
		trackCost = open == 1 ? 1.0f : savedCost;
		ready();
		plane.Threat = &threat;
		guardRange = 400;
		Randomizer const saved = ScenarioClass::Instance->Random;
		CellStruct sent;
		h.House.WhereToGo(&sent, &plane);
		// The delay is drawn after what WhereToGo draws.
		expected = Delay();
		ScenarioClass::Instance->Random = saved;
		bool const none = sent.X == Jumpjet_NoCell.X && sent.Y == Jumpjet_NoCell.Y;
		Check(open == 1 ? "rescue: somewhere to go" : "rescue: nowhere to go", none == (open == 0));
		CheckIs("rescue, too far: the delay", plane.FootClass::Mission_Rescue(), expected);
		Check("rescue, too far: step 1, sent", plane.Target == nullptr && plane.MissionStatus == 1
			&& plane.DestinationsSet == 1
			&& plane.LastDestinationSet == (none ? nullptr : static_cast<AbstractClass *>(MapClass::Instance.GetCellAt(sent)))
			&& plane.LastDestinationUnknown && plane.ArchiveTarget == nullptr);
	}
	trackCost = savedCost;
	guardRange = 0x300;

	// Step 1: arrived, area guard (started at once); under way, nothing.
	ready();
	plane.MissionStatus = 1;
	plane.ArchiveTarget = &world->At(7, 7);
	plane.Destination = &world->At(9, 9);
	plane.FootClass::Mission_Rescue();
	Check("rescue, under way: nothing", plane.ArchiveTarget == &world->At(7, 7)
		&& plane.QueuedMission == Mission::None && plane.CurrentMission == Mission::Rescue);
	plane.Destination = nullptr;
	plane.FootClass::Mission_Rescue();
	Check("rescue, arrived: area guard", plane.ArchiveTarget == nullptr
		&& plane.CurrentMission == Mission::Area_Guard);
	// Any other step: only the delay.
	ready();
	plane.MissionStatus = 2;
	expected = Delay();
	CheckIs("rescue, step 2: the delay", plane.FootClass::Mission_Rescue(), expected);
	Check("rescue, step 2: nothing", plane.ArchiveTarget == nullptr && plane.Approaches == 0);

	threat.InLimbo = true;
	Retire(plane);
	world->Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	Mission const missions[] = {Mission::Capture, Mission::Guard, Mission::Rescue};
	double saved[3];
	for (int i = 0; i < 3; ++i) {
		saved[i] = MissionControlClass::Array[static_cast<int>(missions[i])].Rate;
		MissionControlClass::Array[static_cast<int>(missions[i])].Rate = Rate;
	}
	{
		Houses h;
		TestOverride(h);
		TestCapture(h);
		TestGuard(h);
		TestRescue(h);
	}
	for (int i = 0; i < 3; ++i) {
		MissionControlClass::Array[static_cast<int>(missions[i])].Rate = saved[i];
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
