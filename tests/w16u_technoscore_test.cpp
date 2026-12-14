// TechnoClass slots 56 and 57 (wave 16b, upper range): the score, the
// veterancy and the statistics of a death, on the wave 10a ground.
// Expected values by hand from the disassembly of 0x702D40 and 0x703230.
// The costs are whole and every multiplier 1.0, so the worth is the cost
// (doubled, tripled or zero); the veterancy gained is worth / (earner's
// cost * VeteranRatio 2.0), exact in a float. The tag events are seen
// through a volatile tag whose one trigger waits for a single kind: the
// kind was raised when the trigger was destroyed.
// VERIFIES 0x702D40
// VERIFIES 0x703230
#include "w12n_common.h"

#include "library/library.h"
#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "radar/radarclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

struct Houses
{
	HouseTypeClass Country;
	HouseClass Victims;
	HouseClass Killers;
	Houses()
	{
		Victims.Type = &Country;
		Victims.ArrayIndex = 0;
		Killers.Type = &Country;
		Killers.ArrayIndex = 1;
	}
	void Clear()
	{
		for (HouseClass * house : {&Victims, &Killers}) {
			house->PointTotal = 0;
			house->WhoLastHurtMe = -1;
			house->TotalKilledUnits = 0;
			house->TotalKilledBuildings = 0;
			for (int i = 0; i < 20; ++i) {
				house->KilledUnitsOfHouses[i] = 0;
				house->KilledBuildingsOfHouses[i] = 0;
			}
			house->KilledAircraftTypes.ClearUnitCount();
			house->KilledInfantryTypes.ClearUnitCount();
			house->KilledUnitTypes.ClearUnitCount();
			house->KilledBuildingTypes.ClearUnitCount();
		}
	}
};

// A garrisoned building that may fire.
struct Bunker : FakeBuilding
{
	bool CanOccupyFire() const override { return true; }
};

// Whether `kill` raises event `kind` at `victim`.
template <typename Kill>
bool Raises(TechnoClass & victim, int kind, Kill kill)
{
	static TagTypeClass tagType;
	tagType.Persistence = 0; // volatile
	TEventClass event;
	event.EventKind = kind;
	event.Value = -1;
	TriggerTypeClass triggerType;
	triggerType.FirstEvent = &event;
	TriggerClass trigger;
	trigger.Type = &triggerType;
	trigger.Enabled = true;
	TagClass tag;
	tag.Type = &tagType;
	tag.FirstTrigger = &trigger;
	tag.InstanceCount = 1;
	victim.AttachedTag = &tag;
	int const destroyed = DestroyedObjects.Count;
	kill();
	bool const raised = trigger.Destroyed;
	victim.AttachedTag = nullptr;
	DestroyedObjects.Count = destroyed;
	triggerType.FirstEvent = nullptr; // its destructor deletes the chain
	return raised;
}

int Count(UnitTrackerClass const & tracker, int index)
{
	return tracker.GetArray()[index];
}

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	RulesClass & rules = *RulesClass::Instance;
	rules.VeteranRatio = 2.0;
	rules.VeteranCap = 2.0;
	static Houses h;
	RadarClass & radar = RadarClass::Instance;

	UnitTypeClass tankType;
	tankType.Cost = 1000;
	tankType.ArrayIndex = 3;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &h.Victims;
	UnitTypeClass hunterType;
	hunterType.Cost = 500;
	hunterType.Trainable = true;
	FakeUnit hunter;
	hunter.Type = &hunterType;
	hunter.Owner = &h.Killers;
	Place(hunter, Centre(9, 9));

	auto ready = [&](TechnoClass & victim) {
		h.Clear();
		Place(victim, Centre(5, 5));
		victim.Veterancy.Veterancy = 0.0f;
		hunter.Veterancy.Veterancy = 0.0f;
		radar.unknown_14B0 = 2;
		radar.unknown_14AC = 1;
		radar.unknown_bool_14D9 = false;
	};

	// A vehicle killed by an enemy vehicle: worth its cost; the hunter
	// gains 1000 / (500 * 2); the counts; the radar redraws in mode 2.
	ready(tank);
	tank.RegisterDestruction(&hunter);
	CheckIs("vehicle: scored", h.Killers.PointTotal, 1000);
	Check("vehicle: the hunter gains 1.0", hunter.Veterancy.Veterancy == 1.0f);
	CheckIs("vehicle: who last hurt the owner", h.Victims.WhoLastHurtMe, 1);
	Check("vehicle: in the killers' killed vehicle types", Count(h.Killers.KilledUnitTypes, 3) == 1
		&& h.Killers.KilledUnitTypes.GetUnitCount() == 1 && h.Killers.KilledInfantryTypes.GetUnitCount() == 0);
	Check("vehicle: the owner's loss, by house", h.Victims.TotalKilledUnits == 1 && h.Killers.KilledUnitsOfHouses[0] == 1
		&& h.Killers.TotalKilledUnits == 0);
	Check("vehicle: the radar redraws", radar.unknown_bool_14D9 && !radar.unknown_bool_14DA);
	// Not in mode 2: no redraw.
	ready(tank);
	radar.unknown_14AC = 0;
	tank.RegisterDestruction(&hunter);
	Check("vehicle, radar in another mode: no redraw", !radar.unknown_bool_14D9 && h.Victims.TotalKilledUnits == 1);

	// Veteran and elite victims are worth two and three times as much.
	ready(tank);
	tank.Veterancy.Veterancy = 1.5f;
	tank.RegisterDestruction(&hunter);
	CheckIs("veteran: twice", h.Killers.PointTotal, 2000);
	Check("veteran: the hunter gains 2.0 (the cap)", hunter.Veterancy.Veterancy == 2.0f);
	ready(tank);
	tank.Veterancy.Veterancy = 2.0f;
	tank.RegisterDestruction(&hunter);
	CheckIs("elite: three times", h.Killers.PointTotal, 3000);

	// An ally is worth nothing, but still counted.
	ready(tank);
	hunter.Owner = &h.Victims;
	tank.RegisterDestruction(&hunter);
	Check("ally: worth nothing", h.Victims.PointTotal == 0 && hunter.Veterancy.Veterancy == 0.0f && h.Victims.WhoLastHurtMe == 0);
	Check("ally: counted", Count(h.Victims.KilledUnitTypes, 3) == 1 && h.Victims.TotalKilledUnits == 1
		&& h.Victims.KilledUnitsOfHouses[0] == 1);
	hunter.Owner = &h.Killers;

	// No destroyer: only the owner's loss.
	ready(tank);
	tank.RegisterDestruction(nullptr);
	Check("no destroyer: the loss only", h.Victims.TotalKilledUnits == 1 && h.Victims.WhoLastHurtMe == -1
		&& h.Killers.PointTotal == 0 && h.Killers.KilledUnitTypes.GetUnitCount() == 0);

	// DontScore: nothing at all past the events.
	ready(tank);
	tankType.DontScore = true;
	tank.RegisterDestruction(&hunter);
	Check("DontScore: nothing", h.Killers.PointTotal == 0 && h.Victims.TotalKilledUnits == 0 && h.Victims.WhoLastHurtMe == -1
		&& hunter.Veterancy.Veterancy == 0.0f && !radar.unknown_bool_14D9);
	// RegisterKill scores it all the same, but keeps it out of the types.
	ready(tank);
	tank.RegisterKill(&h.Killers);
	Check("DontScore by a house: scored, a loss, not by type", h.Killers.PointTotal == 1000 && h.Victims.WhoLastHurtMe == 1
		&& h.Victims.TotalKilledUnits == 1 && h.Killers.KilledUnitTypes.GetUnitCount() == 0
		&& h.Killers.KilledUnitsOfHouses[0] == 0 && radar.unknown_bool_14D9);
	tankType.DontScore = false;

	// RegisterKill: the house's index, the counts in that house, no
	// veterancy.
	ready(tank);
	tank.RegisterKill(&h.Killers);
	Check("by a house: scored and counted", h.Killers.PointTotal == 1000 && h.Victims.WhoLastHurtMe == 1
		&& Count(h.Killers.KilledUnitTypes, 3) == 1 && h.Killers.KilledUnitsOfHouses[0] == 1 && h.Victims.TotalKilledUnits == 1
		&& hunter.Veterancy.Veterancy == 0.0f);
	ready(tank);
	tank.RegisterKill(nullptr);
	Check("by no house: the loss only", h.Victims.TotalKilledUnits == 1 && h.Victims.WhoLastHurtMe == -1
		&& h.Killers.PointTotal == 0);

	// A soldier and an aircraft go in their own types.
	InfantryTypeClass gruntType;
	gruntType.Cost = 200;
	gruntType.ArrayIndex = 5;
	FakeInfantry grunt;
	grunt.Type = &gruntType;
	grunt.Owner = &h.Victims;
	ready(grunt);
	grunt.RegisterDestruction(&hunter);
	Check("soldier: killed infantry types", Count(h.Killers.KilledInfantryTypes, 5) == 1
		&& h.Killers.KilledUnitTypes.GetUnitCount() == 0 && h.Victims.TotalKilledUnits == 1 && h.Killers.KilledUnitsOfHouses[0] == 1
		&& h.Killers.PointTotal == 200);
	AircraftTypeClass planeType;
	planeType.Cost = 1500;
	planeType.ArrayIndex = 7;
	FakeAircraft plane;
	plane.Type = &planeType;
	plane.Owner = &h.Victims;
	ready(plane);
	plane.RegisterDestruction(&hunter);
	Check("aircraft: killed aircraft types only", Count(h.Killers.KilledAircraftTypes, 7) == 1
		&& h.Killers.KilledInfantryTypes.GetUnitCount() == 0 && h.Killers.KilledUnitTypes.GetUnitCount() == 0
		&& h.Victims.TotalKilledUnits == 1);

	// A building: by type and house, counted against its house when
	// placed for a country; nothing for an Insignificant one.
	BuildingTypeClass hutType;
	hutType.Cost = 300;
	hutType.ArrayIndex = 9;
	FakeBuilding hut;
	hut.Type = &hutType;
	hut.Owner = &h.Victims;
	hut.OwnerCountryIndex = 0;
	ready(hut);
	hut.RegisterDestruction(&hunter);
	Check("building: counted", Count(h.Killers.KilledBuildingTypes, 9) == 1 && h.Killers.KilledBuildingsOfHouses[0] == 1
		&& h.Victims.TotalKilledBuildings == 1 && h.Victims.TotalKilledUnits == 0 && radar.unknown_bool_14D9);
	ready(hut);
	hut.OwnerCountryIndex = -1;
	hut.RegisterDestruction(&hunter);
	Check("building without a country: not its house's loss", h.Victims.TotalKilledBuildings == 0
		&& Count(h.Killers.KilledBuildingTypes, 9) == 1);
	ready(hut);
	hutType.Insignificant = true;
	hut.RegisterDestruction(&hunter);
	Check("insignificant building: scored, not counted", h.Killers.KilledBuildingTypes.GetUnitCount() == 0
		&& h.Victims.TotalKilledBuildings == 0 && !radar.unknown_bool_14D9 && h.Killers.PointTotal == 300);
	hutType.Insignificant = false;

	// Who gains the veterancy.
	UnitTypeClass carrierType;
	carrierType.Cost = 250;
	carrierType.Trainable = true;
	FakeUnit carrier;
	carrier.Type = &carrierType;
	carrier.Owner = &h.Killers;
	// A passenger firing from an open-topped transport: the transport.
	ready(tank);
	carrier.Veterancy.Veterancy = 0.0f;
	hunter.InOpenToppedTransport = true;
	hunter.Transporter = &carrier;
	tank.RegisterDestruction(&hunter);
	Check("open-topped: the transport gains", carrier.Veterancy.Veterancy == 2.0f && hunter.Veterancy.Veterancy == 0.0f);
	// Not Trainable: the passenger itself.
	ready(tank);
	carrier.Veterancy.Veterancy = 0.0f;
	carrierType.Trainable = false;
	tank.RegisterDestruction(&hunter);
	Check("open-topped, not Trainable: the passenger", carrier.Veterancy.Veterancy == 0.0f && hunter.Veterancy.Veterancy == 1.0f);
	carrierType.Trainable = true;
	hunter.InOpenToppedTransport = false;
	hunter.Transporter = nullptr;
	// A missile of a spawner: the spawner.
	UnitTypeClass missileType;
	missileType.Cost = 100;
	missileType.MissileSpawn = true;
	FakeUnit missile;
	missile.Type = &missileType;
	missile.Owner = &h.Killers;
	missile.SpawnOwner = &carrier;
	ready(tank);
	carrier.Veterancy.Veterancy = 0.0f;
	tank.RegisterDestruction(&missile);
	Check("missile: the spawner gains", carrier.Veterancy.Veterancy == 2.0f && missile.Veterancy.Veterancy == 0.0f
		&& h.Killers.PointTotal == 1000);
	// A garrison: the firing occupant, through its own type.
	InfantryTypeClass gunnerType;
	gunnerType.Cost = 1000;
	FakeInfantry gunner;
	gunner.Type = &gunnerType;
	gunner.Owner = &h.Killers;
	BuildingTypeClass bunkerType;
	Bunker bunker;
	bunker.Type = &bunkerType;
	bunker.Owner = &h.Killers;
	FakeInfantry idle;
	idle.Type = &gunnerType;
	bunker.Occupants.AddItem(&idle);
	bunker.Occupants.AddItem(&gunner);
	bunker.FiringOccupantIndex = 1;
	ready(tank);
	gunner.Veterancy.Veterancy = 0.0f;
	idle.Veterancy.Veterancy = 0.0f;
	tank.RegisterDestruction(&bunker);
	Check("garrison: the firing occupant gains", gunner.Veterancy.Veterancy == 0.5f && idle.Veterancy.Veterancy == 0.0f
		&& h.Killers.PointTotal == 1000);
	// FIX FiringOccupantBound: an index past the occupants earns nothing
	// (the executable reads past them).
	if constexpr (Fixes::Enabled) {
		ready(tank);
		gunner.Veterancy.Veterancy = 0.0f;
		bunker.FiringOccupantIndex = 2;
		tank.RegisterDestruction(&bunker);
		Check("garrison, no such occupant: nobody gains, still scored (FIX)", gunner.Veterancy.Veterancy == 0.0f
			&& h.Killers.PointTotal == 1000);
	}
	bunker.Occupants.Clear();

	// FIX RegisterDestructionNoType, FIX DestroyerNoOwner: no type, or a
	// destroyer without an owner (the executable goes through null).
	if constexpr (Fixes::Enabled) {
		ready(tank);
		tank.Type = nullptr;
		tank.RegisterDestruction(&hunter);
		Check("no type: nothing (FIX)", h.Killers.PointTotal == 0 && h.Victims.TotalKilledUnits == 0);
		tank.Type = &tankType;
		ready(tank);
		hunter.Owner = nullptr;
		tank.RegisterDestruction(&hunter);
		Check("destroyer without an owner: the loss only (FIX)", h.Victims.TotalKilledUnits == 1 && h.Victims.WhoLastHurtMe == -1
			&& hunter.Veterancy.Veterancy == 0.0f);
		hunter.Owner = &h.Killers;
	}

	// The tag events.
	ready(tank);
	Check("events: a vehicle with a culprit raises 6", Raises(tank, 6, [&] { tank.RegisterDestruction(&hunter); }));
	ready(tank);
	Check("events: and 4", Raises(tank, 4, [&] { tank.RegisterDestruction(&hunter); }));
	// TechnoClass's body leaves 7 and 0x30 out for a vehicle; UnitClass's
	// own slot 56 (0x744720, converted in wave 19b and pinned in
	// w19u_unitslots_test) raises them before calling it, so the body is
	// called by name here.
	ready(tank);
	Check("events: a vehicle raises no 7", !Raises(tank, 7, [&] { tank.TechnoClass::RegisterDestruction(&hunter); }));
	ready(tank);
	Check("events: nor 0x30", !Raises(tank, 0x30, [&] { tank.TechnoClass::RegisterDestruction(&hunter); }));
	ready(grunt);
	Check("events: a soldier with a culprit raises 7", Raises(grunt, 7, [&] { grunt.RegisterDestruction(&hunter); }));
	ready(grunt);
	Check("events: without one no 6", !Raises(grunt, 6, [&] { grunt.RegisterDestruction(nullptr); }));
	ready(grunt);
	Check("events: nor 7", !Raises(grunt, 7, [&] { grunt.RegisterDestruction(nullptr); }));
	ready(grunt);
	Check("events: but 0x30", Raises(grunt, 0x30, [&] { grunt.RegisterDestruction(nullptr); }));
	ready(grunt);
	Check("events: and 0x1D", Raises(grunt, 0x1D, [&] { grunt.RegisterDestruction(nullptr); }));
	ready(grunt);
	Check("events: by a house, 7", Raises(grunt, 7, [&] { grunt.RegisterKill(&h.Killers); }));
	// LIBRARY Delta3 (Phobos 0.3): a vehicle killed by a house alone raises
	// its own events too (7 with the house, 0x30, 0x1D); Delta 2 not.
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	ready(tank);
	Check("delta3 events: a vehicle by a house, 7", Raises(tank, 7, [&] { tank.RegisterKill(&h.Killers); }));
	ready(tank);
	Check("delta3 events: and 0x30", Raises(tank, 0x30, [&] { tank.RegisterKill(&h.Killers); }));
	ready(tank);
	Check("delta3 events: and 0x1D", Raises(tank, 0x1D, [&] { tank.RegisterKill(&h.Killers); }));
	ready(tank);
	Check("delta3 events: by no house, no 7", !Raises(tank, 7, [&] { tank.RegisterKill(nullptr); }));
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	ready(tank);
	Check("delta2 events: a vehicle by a house, no 7", !Raises(tank, 7, [&] { tank.RegisterKill(&h.Killers); }));
	Library::Clear();
	ready(grunt);
	grunt.IsAlive = false;
	Check("events: none once dead", !Raises(grunt, 0x30, [&] { grunt.RegisterDestruction(nullptr); }));
	ready(tank);
	tankType.DontScore = true;
	Check("events: raised for a DontScore type too", Raises(tank, 6, [&] { tank.RegisterDestruction(&hunter); }));
	tankType.DontScore = false;

	if (failures == 0) {
		std::printf("w16u_technoscore_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
