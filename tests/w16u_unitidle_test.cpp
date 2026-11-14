// UnitClass slot 289 (wave 16b, upper range): the mission a vehicle idles
// in, run by its qualified name on the wave 10a ground. Expected values by
// hand from the disassembly of 0x738970. FootClass's body (0x4D82B0, the
// lower range's) answers false at once while unknown_bool_6B3 is set,
// which every case but the first sets; the mega mission, the weapon and
// the radio's first-link order are scripted, the target, destination and
// queued mission recorded.
// VERIFIES 0x738970
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Idler : FakeUnit
{
	bool HaveMegaMission() const override { return Mega; }
	bool IsArmed() const override { return Armed; }
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(command);
		return RadioCommand::AnswerInvalid;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		Started = Started || start;
	}
	bool Mega = false;
	bool Armed = false;
	std::vector<RadioCommand> Sent;
	std::vector<Mission> Queued;
	bool Started = false;
};

bool Only(Idler const & unit, Mission mission)
{
	return unit.Queued.size() == 1 && unit.Queued[0] == mission && !unit.Started;
}

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	RulesClass & rules = *RulesClass::Instance;
	rules.IQGuardArea = 3;
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.IQLevel2 = 0;
	SessionClass::Instance.GameMode = 1; // the human flag alone decides

	UnitTypeClass type;
	Idler & unit = *new Idler; // placed: never freed, as the world
	unit.Type = &type;
	unit.Owner = &house;
	auto ready = [&](Mission current) {
		Place(unit, Centre(5, 5));
		unit.Location.X += 10; // off the cell's centre
		unit.unknown_bool_6B3 = true;
		unit.CurrentMission = current;
		unit.QueuedMission = Mission::None;
		unit.Destination = nullptr;
		unit.Mega = false;
		unit.Armed = false;
		unit.Sent.clear();
		unit.Queued.clear();
		unit.Started = false;
		unit.TargetsSet = 0;
		unit.DestinationsSet = 0;
		unit.Team = nullptr;
		unit.SlaveOwner = nullptr;
		unit.SlaveManager = nullptr;
		unit.BunkerLinkedItem = nullptr;
		unit.Spawned = false;
		unit.Passengers.FirstPassenger = nullptr;
		unit.IsDeploying = false;
		unit.SetLinkCount(0);
		for (int i = 0; i < unit.RadioLinks.Capacity; ++i) {
			unit.RadioLinks.Items[i] = nullptr; // HasAnyLink looks at every slot
		}
	};
	auto idle = [&](bool initial = false) { return unit.UnitClass::EnterIdleMode(initial, false); };

	// A mega mission, or Wait: nothing beyond FootClass's body.
	ready(Mission::Sleep);
	unit.Mega = true;
	Check("mega mission: FootClass's answer, nothing queued", !idle() && unit.Queued.empty() && unit.TargetsSet == 0);
	ready(Mission::Wait);
	Check("Wait: nothing queued", !idle() && unit.Queued.empty());

	// The answer is FootClass's: with an entry in its list it heads there
	// and answers true.
	ready(Mission::Sleep);
	unit.unknown_bool_6B3 = false;
	FakeObject waypoint;
	unit.unknown_abstract_array_588.AddItem(&waypoint);
	bool const footAnswer = idle();
	Check("FootClass's true is the answer", footAnswer && unit.unknown_abstract_array_588.Count == 0);
	unit.unknown_abstract_array_588.Clear();

	// Unarmed, idle: Guard, target and destination dropped.
	ready(Mission::Sleep);
	idle();
	Check("unarmed: Guard", Only(unit, Mission::Guard) && unit.TargetsSet == 1 && unit.LastTargetSet == nullptr
		&& unit.DestinationsSet == 1 && unit.LastDestinationSet == nullptr && unit.Sent.empty());
	// A destination: Move, nothing dropped.
	ready(Mission::Sleep);
	FakeObject there;
	unit.Destination = &there;
	idle();
	Check("a destination: Move", Only(unit, Mission::Move) && unit.TargetsSet == 0 && unit.DestinationsSet == 0);
	// On Move without a destination at its cell's centre at height 0: the
	// first link hears NotifyUnlink; off the centre it does not.
	ready(Mission::Move);
	unit.Location = Centre(5, 5);
	idle();
	Check("Move at the centre: NotifyUnlink", unit.Sent.size() == 1 && unit.Sent[0] == RadioCommand::NotifyUnlink
		&& Only(unit, Mission::Guard));
	ready(Mission::Move);
	idle();
	Check("Move off the centre: no order", unit.Sent.empty());
	ready(Mission::Move);
	unit.Location = Centre(5, 5, 8);
	idle();
	Check("Move at the centre but raised: no order", unit.Sent.empty());

	// Unarmed: a spawned vehicle with passengers unloads.
	type.Passengers = 2;
	FakeUnit rider;
	ready(Mission::Sleep);
	unit.Spawned = true;
	unit.Passengers.FirstPassenger = &rider;
	idle();
	Check("spawned with passengers: Unload", Only(unit, Mission::Unload) && unit.TargetsSet == 0);
	ready(Mission::Sleep);
	unit.Spawned = true;
	unit.Passengers.FirstPassenger = &rider;
	FakeObject team; // only compared with null
	unit.Team = reinterpret_cast<TeamClass *>(&team);
	idle();
	Check("spawned with passengers, in a team: Guard", Only(unit, Mission::Guard));
	type.Passengers = 0;
	// Deploying, Area_Guard, or unloading as a DeploysInto type: nothing.
	ready(Mission::Sleep);
	unit.IsDeploying = true;
	idle();
	Check("deploying: nothing", unit.Queued.empty() && unit.TargetsSet == 0);
	ready(Mission::Area_Guard);
	idle();
	Check("on Area_Guard: nothing", unit.Queued.empty() && unit.TargetsSet == 0);
	BuildingTypeClass yard;
	type.DeploysInto = &yard;
	ready(Mission::Unload);
	idle();
	Check("unloading, deploys into a building: nothing", unit.Queued.empty());
	type.DeploysInto = nullptr;
	ready(Mission::Unload);
	idle();
	Check("unloading otherwise: dropped, but Unload is not replaced", unit.Queued.empty() && unit.TargetsSet == 1);

	// Armed.
	ready(Mission::Guard);
	unit.Armed = true;
	idle();
	Check("armed on Guard: nothing", unit.Queued.empty());
	ready(Mission::Hunt);
	unit.Armed = true;
	MissionControlClass & hunt = MissionControlClass::Array[static_cast<int>(Mission::Hunt)];
	MissionControlClass const savedHunt = hunt;
	hunt.Zombie = true;
	idle();
	Check("armed, a Zombie mission: nothing", unit.Queued.empty());
	hunt.Zombie = false;
	hunt.Paralyzed = true;
	ready(Mission::Hunt);
	unit.Armed = true;
	idle();
	Check("armed, a Paralyzed mission: nothing", unit.Queued.empty());
	hunt = savedHunt;
	hunt.Zombie = false;
	hunt.Paralyzed = false;
	ready(Mission::Sleep);
	unit.Armed = true;
	idle();
	Check("armed, a simple owner: Guard, nothing dropped", Only(unit, Mission::Guard) && unit.TargetsSet == 0
		&& unit.DestinationsSet == 0);
	house.IQLevel2 = 3;
	ready(Mission::Sleep);
	unit.Armed = true;
	idle();
	Check("armed, a clever owner: Area_Guard", Only(unit, Mission::Area_Guard));
	ready(Mission::Sleep);
	unit.Armed = true;
	unit.Team = reinterpret_cast<TeamClass *>(&team);
	idle();
	Check("armed, clever, in a team: Guard", Only(unit, Mission::Guard));
	ready(Mission::Sleep);
	unit.Armed = true;
	FakeUnit owner;
	unit.SlaveOwner = &owner;
	idle();
	Check("armed, clever, a slave: Guard", Only(unit, Mission::Guard));
	ready(Mission::Sleep);
	unit.Armed = true;
	unit.BunkerLinkedItem = &owner;
	idle();
	Check("armed, clever, in a bunker: Guard", Only(unit, Mission::Guard));
	house.IQLevel2 = 0;
	type.DefaultToGuardArea = true;
	ready(Mission::Sleep);
	unit.Armed = true;
	idle();
	Check("armed, DefaultToGuardArea: Area_Guard", Only(unit, Mission::Area_Guard));
	type.DefaultToGuardArea = false;

	// Harvesters.
	type.Harvester = true;
	ready(Mission::Sleep);
	idle();
	Check("harvester: Harvest, dropped", Only(unit, Mission::Harvest) && unit.TargetsSet == 1 && unit.DestinationsSet == 1);
	ready(Mission::Harvest);
	idle();
	Check("harvester on Harvest: nothing", unit.Queued.empty() && unit.TargetsSet == 0);
	ready(Mission::Sleep);
	unit.QueuedMission = Mission::Harvest;
	idle();
	Check("harvester with Harvest queued: nothing", unit.Queued.empty());
	ready(Mission::Sleep);
	FakeUnit refinery;
	unit.SetLinkCount(1);
	unit.RadioLinks.Items[0] = &refinery;
	idle();
	Check("harvester with a link: nothing", unit.Queued.empty());
	// A human's, off its ore: Guard; on it, or the first idle: Harvest.
	house.IsHumanPlayer = true;
	ready(Mission::Sleep);
	idle();
	Check("human harvester off the ore: Guard", Only(unit, Mission::Guard) && unit.TargetsSet == 1);
	ready(Mission::Sleep);
	idle(true);
	Check("human harvester, initial: Harvest", Only(unit, Mission::Harvest));
	world->At(5, 5).Land = LandType::Tiberium;
	ready(Mission::Sleep);
	idle();
	Check("human harvester on Tiberium: Harvest", Only(unit, Mission::Harvest));
	type.Harvester = false;
	type.Weeder = true;
	ready(Mission::Sleep);
	idle();
	Check("human weeder on Tiberium: Guard", Only(unit, Mission::Guard));
	world->At(5, 5).Land = LandType::Weeds;
	ready(Mission::Sleep);
	idle();
	Check("human weeder on weeds: Harvest", Only(unit, Mission::Harvest));
	world->At(5, 5).Land = LandType::Clear;
	type.Weeder = false;
	house.IsHumanPlayer = false;

	// On Enter toward a bunker it does not stand in: not queued; in it,
	// queued.
	BuildingTypeClass bunkerType;
	bunkerType.Bunker = true;
	FakeBuilding & bunker = *new FakeBuilding; // placed: never freed
	bunker.Type = &bunkerType;
	Place(bunker, Centre(9, 9));
	ready(Mission::Enter);
	unit.SetLinkCount(1);
	unit.RadioLinks.Items[0] = &bunker;
	Game::IsActive = true; // CellClass::GetBuilding answers only in a running game
	idle();
	Check("Enter, a bunker elsewhere: not queued", unit.Queued.empty() && unit.TargetsSet == 1);
	world->At(5, 5).FirstObject = &bunker;
	bunker.NextObject = nullptr;
	ready(Mission::Enter);
	unit.SetLinkCount(1);
	unit.RadioLinks.Items[0] = &bunker;
	idle();
	Check("Enter, standing in the bunker: queued", Only(unit, Mission::Guard));
	world->At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;

	// Patrol, Area_Guard, Unload and Eaten are not replaced.
	ready(Mission::Patrol);
	idle();
	Check("Patrol: not replaced", unit.Queued.empty() && unit.TargetsSet == 1);
	ready(Mission::Eaten);
	idle();
	Check("Eaten: not replaced", unit.Queued.empty());

	if (failures == 0) {
		std::printf("w16u_unitidle_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
