// A building's repair, sale and primary-factory orders (wave 13b, lower
// range).
// VERIFIES 0x446FF0 (BuildingClass::SetRepairState)
// VERIFIES 0x447110 (BuildingClass::Sell)
// VERIFIES 0x448160 (BuildingClass::TogglePrimaryFactory)
//
// Expected values by hand from the disassembly. Speech is seen as the
// announcement waiting in the announcer's queues (a stream without a
// device: nothing plays); the sound effects are not observable here (no
// voices), so only their absence of side effects is checked. The flash is
// BuildingClass's (slot 82, 0x456E00) over TechnoClass's: its
// DurationRemaining.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

// The announcer with a stream and no device; the named announcements.
struct Announcer
{
	explicit Announcer(char const * a, char const * b)
	{
		VoxClass::QueuedInterrupts.InitHead();
		VoxClass::Criticals.InitHead();
		for (AudioListNode & queue : VoxClass::PriorityQueues) {
			queue.InitHead();
		}
		VoxClass::Reserved = nullptr;
		VoxClass::Current = nullptr;
		VoxClass::DisableCount = 0;
		Ready = VoxClass::QueuesReady;
		VoxClass::QueuesReady = 1;
		VoxClass::Stream = &Stream;
		First = new VoxClass(a);
		Second = new VoxClass(b);
	}
	~Announcer()
	{
		VoxClass::ClearQueues();
		VoxClass::Current = nullptr;
		delete Second;
		delete First;
		VoxClass::Stream = nullptr;
		VoxClass::QueuesReady = Ready;
	}
	void Quiet()
	{
		VoxClass::ClearQueues();
		VoxClass::Current = nullptr;
	}
	AudioStream Stream;
	VoxClass * First = nullptr;
	VoxClass * Second = nullptr;
	int Ready = 0;
};

void TestRepair(HouseClass & house)
{
	Announcer eva("EVA_Repairing", "EVA_PrimaryBuildingSelected");
	BuildingTypeClass type;
	type.Strength = 400;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.Health = 250;
	house.IsHumanPlayer = true;

	building.BuildingClass::SetRepairState(1);
	Check("on: repairing, flashing 7, needs repairs", building.IsBeingRepaired && building.Flashing.DurationRemaining == 7
		&& building.NeedsRepairs);
	Check("on: EVA_Repairing for the player", eva.First->State == VoxClass::Waiting);
	eva.Quiet();

	building.NeedsRepairs = false;
	building.Flashing.DurationRemaining = 0;
	building.BuildingClass::SetRepairState(1);
	Check("on again: nothing", building.IsBeingRepaired && !building.NeedsRepairs && building.Flashing.DurationRemaining == 0
		&& eva.First->State != VoxClass::Waiting);

	building.BuildingClass::SetRepairState(0);
	Check("off", !building.IsBeingRepaired && !building.NeedsRepairs && building.Flashing.DurationRemaining == 0);
	building.BuildingClass::SetRepairState(0);
	Check("off again: still off", !building.IsBeingRepaired);

	building.BuildingClass::SetRepairState(-1);
	Check("toggle: on, the damaged steps again", building.IsBeingRepaired && building.NeedsRepairs
		&& building.Flashing.DurationRemaining == 7);
	building.BuildingClass::SetRepairState(-1);
	Check("toggle: off", !building.IsBeingRepaired);

	building.NeedsRepairs = false;
	building.Flashing.DurationRemaining = 0;
	building.BuildingClass::SetRepairState(5);
	Check("another value: unchanged, nothing", !building.IsBeingRepaired && !building.NeedsRepairs
		&& building.Flashing.DurationRemaining == 0);
	building.IsBeingRepaired = true;
	building.BuildingClass::SetRepairState(5);
	Check("another value while repairing: the damaged steps", building.IsBeingRepaired && building.NeedsRepairs
		&& building.Flashing.DurationRemaining == 7);
	eva.Quiet();

	// At full health: no flash, no announcement, NeedsRepairs untouched.
	building.IsBeingRepaired = false;
	building.NeedsRepairs = false;
	building.Flashing.DurationRemaining = 0;
	building.Health = 400;
	building.BuildingClass::SetRepairState(1);
	Check("full health: repairing but no flash, no need", building.IsBeingRepaired && !building.NeedsRepairs
		&& building.Flashing.DurationRemaining == 0 && eva.First->State != VoxClass::Waiting);

	// A computer's building: needs repairs, no flash, no announcement.
	house.IsHumanPlayer = false;
	building.IsBeingRepaired = false;
	building.Health = 100;
	building.BuildingClass::SetRepairState(1);
	Check("computer's: needs repairs, no flash, silent", building.IsBeingRepaired && building.NeedsRepairs
		&& building.Flashing.DurationRemaining == 0 && eva.First->State != VoxClass::Waiting);

	building.Owner = nullptr;
	building.Type = nullptr;
}

void TestSell(HouseClass & house)
{
	BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.HasBuildUp = true;
	house.IsHumanPlayer = true;

	building.CurrentMission = Mission::Guard;
	building.BuildingClass::Sell(0);
	Check("0 while not selling: nothing", building.CurrentMission == Mission::Guard && building.QueuedMission == Mission::None);
	building.BuildingClass::Sell(-1);
	Check("-1: selling", building.CurrentMission == Mission::Selling);
	building.CurrentMission = Mission::Guard;
	building.C4Applied = true;
	building.BuildingClass::Sell(1);
	Check("1 with C4 in it: nothing", building.CurrentMission == Mission::Guard && building.QueuedMission == Mission::None);
	building.C4Applied = false;
	building.BuildingClass::Sell(1);
	Check("1: selling", building.CurrentMission == Mission::Selling);
	building.QueuedMission = Mission::None;
	building.BuildingClass::Sell(1);
	Check("1 while selling: nothing queued", building.CurrentMission == Mission::Selling && building.QueuedMission == Mission::None);
	building.BuildingClass::Sell(-1);
	Check("-1 while selling: still selling, nothing queued", building.CurrentMission == Mission::Selling
		&& building.QueuedMission == Mission::None);
	building.BuildingClass::Sell(0);
	Check("0 while selling: unchanged", building.CurrentMission == Mission::Selling);
	building.CurrentMission = Mission::Guard;
	building.BuildingClass::Sell(7);
	Check("another value: no sale", building.CurrentMission == Mission::Guard && building.QueuedMission == Mission::None);
	Check("with a build-up: never off the map", building.Limbos == 0 && building.UnInits == 0);

	// Without a build-up only a firestorm wall goes, at once.
	building.HasBuildUp = false;
	building.BuildingClass::Sell(1);
	Check("no build-up, not a firestorm wall: nothing", building.Limbos == 0 && building.UnInits == 0
		&& building.CurrentMission == Mission::Guard);
	type.FirestormWall = true;
	building.BuildingClass::Sell(1);
	// Limbo twice: once by Sell, once inside UnInit (the fake forwards a
	// building's UnInit to ObjectClass's, which calls Limbo).
	Check("a firestorm wall: off the map and gone", building.Limbos == 2 && building.UnInits == 1
		&& building.CurrentMission == Mission::Guard);

	building.Owner = nullptr;
	building.Type = nullptr;
}

void TestPrimary(HouseClass & house)
{
	Announcer eva("EVA_PrimaryBuildingSelected", "EVA_Repairing");
	BuildingTypeClass barracks;
	barracks.Factory = AbstractType::InfantryType;
	BuildingTypeClass shipyard;
	shipyard.Factory = AbstractType::InfantryType;
	shipyard.Naval = true;
	BuildingTypeClass warFactory;
	warFactory.Factory = AbstractType::UnitType;
	BuildingTypeClass plain;

	FakeBuilding self;
	FakeBuilding same;
	FakeBuilding naval;
	FakeBuilding other;
	FakeBuilding stored;
	self.Type = &barracks;
	same.Type = &barracks;
	naval.Type = &shipyard;
	other.Type = &warFactory;
	stored.Type = &barracks;
	for (FakeBuilding * b : {&self, &same, &naval, &other, &stored}) {
		b->InLimbo = b == &stored; // objects start in limbo
		b->Owner = &house;
		b->IsPrimaryFactory = b != &self;
		house.Buildings.AddItem(b);
	}
	house.IsHumanPlayer = true;
	house.Edge = 99;

	bool const on = self.BuildingClass::TogglePrimaryFactory();
	Check("on: primary, answered", on && self.IsPrimaryFactory);
	Check("on: the other barracks no longer primary", !same.IsPrimaryFactory);
	Check("on: a naval one, another kind and one in limbo keep theirs", naval.IsPrimaryFactory && other.IsPrimaryFactory
		&& stored.IsPrimaryFactory);
	Check("on: EVA for the player, marked Change", eva.First->State == VoxClass::Waiting && self.Marks == 1
		&& self.LastMark == MarkType::Change);
	Check("on: not a construction yard, the edge untouched", house.Edge == 99);
	eva.Quiet();

	bool const off = self.BuildingClass::TogglePrimaryFactory();
	Check("off: answered false, the others untouched, marked again", !off && !self.IsPrimaryFactory && naval.IsPrimaryFactory
		&& self.Marks == 2 && eva.First->State != VoxClass::Waiting);

	// A computer's: silent.
	house.IsHumanPlayer = false;
	self.BuildingClass::TogglePrimaryFactory();
	Check("computer's: primary, silent", self.IsPrimaryFactory && eva.First->State != VoxClass::Waiting);

	// A type that makes nothing: nothing changes, the flag is answered.
	FakeBuilding wall;
	wall.Type = &plain;
	wall.Owner = &house;
	wall.IsPrimaryFactory = true;
	Check("no factory: the flag as it is, unmarked", wall.BuildingClass::TogglePrimaryFactory() && wall.IsPrimaryFactory
		&& wall.Marks == 0);
	wall.IsPrimaryFactory = false;
	Check("no factory, not primary: false", !wall.BuildingClass::TogglePrimaryFactory());

	// A construction yard: the owner's edge follows the base.
	BuildingTypeClass yard;
	yard.Factory = AbstractType::BuildingType;
	FakeBuilding conyard;
	conyard.Type = &yard;
	conyard.Owner = &house;
	conyard.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	house.Edge = 99;
	conyard.BuildingClass::TogglePrimaryFactory();
	Check("construction yard: primary, the owner's edge set", conyard.IsPrimaryFactory && house.Edge >= 0 && house.Edge <= 3);

	house.Buildings.Clear();
	for (FakeBuilding * b : {&self, &same, &naval, &other, &stored, &wall, &conyard}) {
		b->Owner = nullptr;
		b->Type = nullptr;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	// Colour scheme 0, for the palette the flash (BuildingClass slot 82)
	// asks of slot 121 (never freed: it stays in ColorScheme::Array).
	new ColorScheme;
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	TestRepair(house);
	TestSell(house);
	TestPrimary(house);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
