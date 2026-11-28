// InfantryClass slot 107 (YRpp's "Move", here IsCellOccupied; wave 20b,
// lower range): whether a soldier may walk into a cell, run by its
// qualified name on the wave 10a world, asked for cell (6, 5) facing east
// from (5, 5). Expected values by hand from the disassembly of 0x51BF90:
// 0 free, 1 a cloaked enemy, 2 something moving (or the vehicle bit, or
// the three outer spots taken by friends), 3 a closed allied gate, 4 a
// friendly wall, 5 an enemy in the way, 6 something standing, 7 no. The
// tunnel face (8) needs a tube that leads somewhere; a tube turns the
// soldier away when the facing is more than a quarter turn off its exit
// face (|facing - ExitFace| 3..5), at the cell or at the one behind; a
// level more than 4 above the cell's is free at once; on the bridge level
// (bridge head, level + 4) the bridge's bits count; the foot cost of the
// ground (column 0; set to 1.0 for clear ground here, water stays 0) stops
// it unless tethered or on the bridge. The type columns of the object
// switch (0x51C894 over WhatAmI - 1) send units to the standing/moving
// test, aircraft and buildings to 7, infantry to the standing count.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // the soldier's, a human
HouseClass * enemy = nullptr; // a computer house

// A soldier whose level step (slot 108) is scripted and recorded, and
// whose two weapons the test sets.
struct Soldier : FakeInfantry
{
	int vt_entry_1B0(CellClass * destination, FacingType facing, int * level, bool * flag, CellClass * source) const override
	{
		++StepsAsked;
		StepCell = destination;
		StepFacing = static_cast<int>(facing);
		StepLevel = *level;
		StepFlag = *flag;
		StepSource = source;
		return Step;
	}
	WeaponStruct * GetWeapon(int index) override { return &Weapons[index & 1]; }
	int Step = 0;
	mutable int StepsAsked = 0;
	mutable CellClass * StepCell = nullptr;
	mutable int StepFacing = -2;
	mutable int StepLevel = -2;
	mutable bool StepFlag = false;
	mutable CellClass * StepSource = nullptr;
	WeaponStruct Weapons[2] = {};
};

// Another soldier, disguised as the house the test says.
struct Other : FakeInfantry
{
	bool IsDisguisedAs(HouseClass * house) const override { return house != nullptr && house == DisguisedAs; }
	HouseClass * DisguisedAs = nullptr;
};

Soldier * soldier = nullptr;
InfantryTypeClass * type = nullptr;
WeaponTypeClass * gun = nullptr;
WarheadTypeClass * wallBuster = nullptr;

CellClass & Target()
{
	return world->At(6, 5);
}

// A human's armed soldier at (5, 5), guarding, on bare clear ground; the
// target cell holds nothing.
void Fresh()
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world->At(x, y);
			cell.OccupationFlags = 0;
			cell.AltOccupationFlags = 0;
			cell.InfantryOwnerIndex = -1;
			cell.AltInfantryOwnerIndex = -1;
		}
	}
	Place(*soldier, Centre(5, 5));
	soldier->Owner = me;
	soldier->CurrentMission = Mission::Guard;
	soldier->Destination = nullptr;
	soldier->Target = nullptr;
	soldier->ArchiveTarget = nullptr;
	soldier->IsTether = false;
	soldier->IsInPlayfield = false;
	soldier->Step = 0;
	soldier->StepsAsked = 0;
	soldier->Weapons[0].WeaponType = gun;
	soldier->Weapons[1].WeaponType = nullptr;
	type->Engineer = false;
	gun->Warhead = nullptr;
	me->FirestormActive = false;
	enemy->FirestormActive = false;
	Unsorted::ScenarioInit = 0;
}

int Ask(int facing = 2, int level = 0)
{
	return soldier->InfantryClass::IsCellOccupied(&Target(), static_cast<FacingType>(facing), level, nullptr, false);
}

// `object` is the only thing in the target cell (or put in front of
// `next`).
void Into(ObjectClass & object, ObjectClass * next = nullptr)
{
	Place(object, Centre(6, 5));
	object.NextObject = next;
	Target().FirstObject = &object;
}

void TestGround()
{
	Fresh();
	// VERIFIES 0x51BF90
	CheckIs("bare clear ground: free", Ask(), 0);
	Check("the level step asked: the cell, the facing, the level, no bridge, no source",
		soldier->StepsAsked == 1 && soldier->StepCell == &Target() && soldier->StepFacing == 2
			&& soldier->StepLevel == 0 && !soldier->StepFlag && soldier->StepSource == nullptr);
	soldier->Step = 7;
	CheckIs("the level step says no: 7", Ask(), 7);
	soldier->Step = 5;
	CheckIs("the level step's other answers are not read", Ask(), 0);

	Fresh();
	Target().Land = LandType::Water;
	CheckIs("water: 7", Ask(), 7);
	soldier->IsTether = true;
	CheckIs("water, tethered: free", Ask(), 0);
	soldier->IsTether = false;
	soldier->StepsAsked = 0;
	CheckIs("water, five levels up: free at once", Ask(2, 5), 0);
	Check("five levels up: the level step not asked", soldier->StepsAsked == 0);
	CheckIs("water, four levels up: 7", Ask(2, 4), 7);

	// The bridge: a bridge head asked about a level two or more away from
	// its own (or any level, -1) is the bridge, whose ground does not
	// count; at the bridge's level (+4) the bridge's bits do.
	Fresh();
	Target().Land = LandType::Water;
	Target().Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	CheckIs("bridge head, its own level: the water, 7", Ask(2, 0), 7);
	Check("bridge head, its own level: not the bridge", !soldier->StepFlag);
	CheckIs("bridge head, the bridge's level: free", Ask(2, 4), 0);
	Check("the bridge's level: told the bridge", soldier->StepFlag && soldier->StepLevel == 4);
	CheckIs("bridge head, any level: free", Ask(2, -1), 0);
	Target().AltOccupationFlags = 0x20;
	CheckIs("on the bridge: its vehicle bit, 2", Ask(2, 4), 2);
	CheckIs("under the bridge: not its bits (the water, 7)", Ask(2, 0), 7);
	Target().AltOccupationFlags = 0;
	Target().OccupationFlags = 0x20;
	CheckIs("on the bridge: not the ground's bits", Ask(2, 4), 0);

	// Outside the usable area (the cell raised to level 11) in the
	// playfield: 7, unless it may leave the map.
	Fresh();
	Target().Level = 11;
	CheckIs("outside, not in the playfield: free", Ask(2, 11), 0);
	soldier->IsInPlayfield = true;
	CheckIs("outside, in the playfield: 7", Ask(2, 11), 7);
	soldier->MayLeave = true;
	CheckIs("outside, may leave: free", Ask(2, 11), 0);
	soldier->MayLeave = false;
	Unsorted::ScenarioInit = 1;
	CheckIs("outside, the scenario being set up: free", Ask(2, 11), 0);
	Unsorted::ScenarioInit = 0;
}

void TestTubes()
{
	CellStruct const nowhere{0, 0};
	TubeClass * const tube = new TubeClass(&nowhere, 2); // never deleted
	int const index = TubeClass::ArrayCount - 1;
	Check("the tube is in the array", TubeClass::ArrayItems[index] == tube);

	Fresh();
	CheckIs("the tunnel face, no tube: 7", Ask(8), 7);
	Target().TubeIndex = static_cast<short>(index);
	tube->EnterCell = CellStruct{6, 5};
	tube->ExitCell = CellStruct{6, 5};
	CheckIs("the tunnel face, a tube leading nowhere: 7", Ask(8), 7);
	tube->ExitCell = CellStruct{9, 5};
	Target().Land = LandType::Water;
	CheckIs("the tunnel face, a tube leading on: free (the ground not asked)", Ask(8), 0);
	Target().Land = LandType::Clear;

	// At the cell: facing east (2) with the exit face 6, 5 or 7 is turned
	// away (4, 3, 5 off), with 4 or 2 not (2, 0 off).
	struct
	{
		int exitFace;
		int answer;
	} const faces[] = {{6, 7}, {5, 7}, {7, 7}, {4, 0}, {2, 0}, {0, 0}};
	for (auto const & f : faces) {
		tube->ExitFace = f.exitFace;
		CheckIs("a tube at the cell", Ask(2), f.answer);
	}
	// No facing (-1): |-1 - 3| is 4, but nothing is turned away.
	tube->ExitFace = 3;
	CheckIs("a tube at the cell, no facing: free", Ask(-1), 0);
	Target().TubeIndex = -1;

	// The cell behind (west, 6, for facing east): its exit face against 6.
	world->At(5, 5).TubeIndex = static_cast<short>(index);
	tube->ExitFace = 2;
	CheckIs("a tube behind, exit face 2: 7", Ask(2), 7);
	tube->ExitFace = 6;
	CheckIs("a tube behind, exit face 6: free", Ask(2), 0);
	world->At(5, 5).TubeIndex = -1;
}

void TestOverlays()
{
	OverlayTypeClass crate;
	crate.Crate = true;
	OverlayTypeClass wall;
	wall.Wall = true;
	wall.DamageLevels = 3;
	OverlayTypeClass * overlays[2] = {&crate, &wall};
	OverlayTypeClass ** const savedItems = OverlayTypeClass::ArrayItems;
	int const savedCount = OverlayTypeClass::ArrayCount;
	OverlayTypeClass::ArrayItems = overlays;
	OverlayTypeClass::ArrayCount = 2;

	Fresh();
	Target().OverlayTypeIndex = 0;
	CheckIs("a crate, a human's soldier: free", Ask(), 0);
	soldier->Owner = enemy;
	CheckIs("a crate, a computer's soldier: 7", Ask(), 7);

	Fresh();
	Target().OverlayTypeIndex = 1;
	Target().WallOwnerIndex = 0;
	// Unarmed, the executable reads the warhead through the missing
	// weapon type (0x772AC0).
	if constexpr (Fixes::Enabled) {
		soldier->Weapons[0].WeaponType = nullptr;
		CheckIs("a wall, unarmed: 7 (fix)", Ask(), 7);
		soldier->Weapons[0].WeaponType = gun;
	}
	CheckIs("a wall, a gun that does not break walls: 7", Ask(), 7);
	gun->Warhead = wallBuster;
	CheckIs("a wall, a wall breaker, the soldier's own: 4", Ask(), 4);
	Target().WallOwnerIndex = 1;
	CheckIs("a wall, a wall breaker, an enemy's: 5", Ask(), 5);
	Target().OverlayData = 3 << 4;
	soldier->Weapons[0].WeaponType = nullptr;
	CheckIs("a wall at its last damage stage: free", Ask(), 0);

	OverlayTypeClass::ArrayItems = savedItems;
	OverlayTypeClass::ArrayCount = savedCount;
}

void TestFriends()
{
	UnitTypeClass * const unitType = new UnitTypeClass; // never deleted
	FakeUnit * const unit = new FakeUnit;               // never deleted
	unit->Type = unitType;
	unit->Owner = me;
	Motor * const motor = new Motor; // never deleted
	// A locomotor at rest: without one the executable raises E_POINTER
	// (0x7DC720); FIX InfantryNullLocomotor counts it as this one.
	Motor * const still = new Motor; // never deleted

	Fresh();
	Into(*unit);
	unit->Destination = nullptr;
	if constexpr (Fixes::Enabled) {
		unit->Locomotor = nullptr;
		CheckIs("a friendly unit without a locomotor: standing, 6 (fix)", Ask(), 6);
	}
	unit->Locomotor = still;
	CheckIs("a friendly unit standing: 6", Ask(), 6);
	unit->Destination = &world->At(9, 9);
	unit->FrozenStill = false;
	CheckIs("a friendly unit going somewhere, not frozen: free", Ask(), 0);
	unit->FrozenStill = true;
	CheckIs("a friendly unit going somewhere, frozen: 2", Ask(), 2);
	unit->Destination = nullptr;
	unit->Locomotor = motor;
	motor->Moving = true;
	CheckIs("a friendly unit moving, frozen: 2", Ask(), 2);
	unit->FrozenStill = false;
	CheckIs("a friendly unit moving, not frozen: free", Ask(), 0);
	motor->Moving = false;
	CheckIs("a friendly unit with a locomotor at rest: 6", Ask(), 6);
	unit->Locomotor = still;
	// Guarding it as an Area_Guard soldier: 7.
	soldier->CurrentMission = Mission::Area_Guard;
	soldier->ArchiveTarget = unit;
	CheckIs("the unit an Area_Guard soldier guards: 7", Ask(), 7);
	soldier->CurrentMission = Mission::Guard;
	CheckIs("the same, guarding: 6", Ask(), 6);
	soldier->ArchiveTarget = nullptr;
	// Entering it: free; on water, 7 unless tethered.
	soldier->CurrentMission = Mission::Enter;
	soldier->Destination = unit;
	CheckIs("the unit it enters: free", Ask(), 0);
	Target().Land = LandType::Water;
	CheckIs("the unit it enters, on water: 7", Ask(), 7);
	soldier->IsTether = true;
	CheckIs("the unit it enters, on water, tethered: free", Ask(), 0);
	soldier->IsTether = false;
	Target().Land = LandType::Clear;
	soldier->Target = unit;
	soldier->Destination = nullptr;
	CheckIs("the unit it enters, its target: free", Ask(), 0);
	soldier->CurrentMission = Mission::Guard;
	soldier->Target = nullptr;
	unit->FrozenStill = true;

	// Aircraft and buildings: 7.
	FakeAircraft * const plane = new FakeAircraft; // never deleted
	plane->Owner = me;
	Fresh();
	Into(*plane);
	CheckIs("a friendly aircraft: 7", Ask(), 7);
	BuildingTypeClass * const hutType = new BuildingTypeClass; // never deleted
	Concrete<BuildingClass> * const hut = new Concrete<BuildingClass>; // never deleted
	hut->Type = hutType;
	hut->Owner = me;
	Fresh();
	Into(*hut);
	CheckIs("a friendly building: 7", Ask(), 7);
	// An engineer guarding may walk into the building it heads for.
	type->Engineer = true;
	soldier->Destination = hut;
	CheckIs("an engineer to its building: free", Ask(), 0);
	type->Engineer = false;
	CheckIs("not an engineer: 7", Ask(), 7);
	soldier->Destination = nullptr;
	// Passed over: invisible, an open laser fence, a firestorm wall that
	// is off.
	hutType->InvisibleInGame = true;
	CheckIs("an invisible building: free", Ask(), 0);
	hutType->InvisibleInGame = false;
	hutType->LaserFence = true;
	hut->LaserFenceFrame = 8;
	CheckIs("a laser fence at frame 8: free", Ask(), 0);
	hut->LaserFenceFrame = 12;
	CheckIs("a laser fence at frame 12: free", Ask(), 0);
	hut->LaserFenceFrame = 0;
	CheckIs("a laser fence at frame 0: 7", Ask(), 7);
	hutType->LaserFence = false;
	hutType->FirestormWall = true;
	CheckIs("a firestorm wall, off: free", Ask(), 0);
	me->FirestormActive = true;
	CheckIs("a firestorm wall, on: 7", Ask(), 7);
	me->FirestormActive = false;
	hutType->FirestormWall = false;
	// A gate: closed and allied 3; an enemy's 5 for an armed soldier, 7
	// for an unarmed one.
	hutType->Gate = true;
	CheckIs("a closed allied gate: 3", Ask(), 3);
	hut->Owner = enemy;
	CheckIs("a closed enemy gate, armed: 5", Ask(), 5);
	soldier->Weapons[0].WeaponType = nullptr;
	CheckIs("a closed enemy gate, unarmed: 7", Ask(), 7);
	hutType->Gate = false;
	hut->Owner = me;
	Target().FirstObject = nullptr;

	// Friendly soldiers: counted when standing; the three outer spots
	// taken by friends give 6 with three standing, else 2.
	Other * const mates[3] = {new Other, new Other, new Other}; // never deleted
	for (Other * mate : mates) {
		mate->Type = type;
		mate->Owner = me;
		mate->Locomotor = still;
	}
	Fresh();
	Into(*mates[2]);
	Into(*mates[1], mates[2]);
	Into(*mates[0], mates[1]);
	CheckIs("three friends, the spots free: free", Ask(), 0);
	Target().OccupationFlags = 0x1C;
	Target().InfantryOwnerIndex = 0;
	CheckIs("three friends standing in the three spots: 6", Ask(), 6);
	if constexpr (Fixes::Enabled) {
		mates[1]->Locomotor = nullptr;
		CheckIs("one of them without a locomotor: standing, 6 (fix)", Ask(), 6);
		mates[1]->Locomotor = still;
	}
	mates[1]->Locomotor = motor;
	motor->Moving = true;
	CheckIs("one of them moving: 2", Ask(), 2);
	motor->Moving = false;
	CheckIs("its locomotor at rest: 6", Ask(), 6);
	mates[1]->Locomotor = still;
	Target().FirstObject = nullptr;
	CheckIs("the three spots a friend's, nobody listed: 2", Ask(), 2);
	Target().OccupationFlags = 0x0C;
	CheckIs("two spots a friend's: free", Ask(), 0);
	Target().OccupationFlags = 0x1C;
	Target().InfantryOwnerIndex = -1;
	CheckIs("the three spots taken, no owner: 7", Ask(), 7);
	Target().OccupationFlags = 0x20;
	CheckIs("the vehicle bit: 2", Ask(), 2);
	Into(*unit);
	CheckIs("the vehicle bit and a standing unit: 6", Ask(), 6);
	Target().FirstObject = nullptr;
}

void TestEnemies()
{
	UnitTypeClass * const unitType = new UnitTypeClass; // never deleted
	FakeUnit * const unit = new FakeUnit;               // never deleted
	unit->Type = unitType;
	unit->Owner = enemy;
	unit->Locomotor = new Motor; // at rest; never deleted

	Fresh();
	Into(*unit);
	CheckIs("an enemy unit, armed: 5", Ask(), 5);
	soldier->Weapons[0].WeaponType = nullptr;
	CheckIs("an enemy unit, unarmed: 7", Ask(), 7);
	soldier->Weapons[0].WeaponType = gun;
	unit->CloakState = 2;
	CheckIs("a cloaked enemy unit: 1", Ask(), 1);
	soldier->Weapons[0].WeaponType = nullptr;
	CheckIs("a cloaked enemy unit, unarmed: 1", Ask(), 1);
	soldier->Weapons[0].WeaponType = gun;
	unit->CloakState = 0;
	// While the scenario is set up it is a friend.
	Unsorted::ScenarioInit = 1;
	CheckIs("an enemy unit while the scenario is set up: standing, 6", Ask(), 6);
	Unsorted::ScenarioInit = 0;

	BuildingTypeClass * const hutType = new BuildingTypeClass; // never deleted
	Concrete<BuildingClass> * const hut = new Concrete<BuildingClass>; // never deleted
	hut->Type = hutType;
	hut->Owner = enemy;
	Fresh();
	Into(*hut);
	CheckIs("an enemy building: 5", Ask(), 5);
	hutType->BridgeRepairHut = true;
	CheckIs("an enemy bridge repair hut: 7", Ask(), 7);
	hutType->BridgeRepairHut = false;

	Other * const spy = new Other; // never deleted
	spy->Type = type;
	spy->Owner = enemy;
	Fresh();
	Into(*spy);
	CheckIs("an enemy soldier: free", Ask(), 0);
	spy->DisguisedAs = me;
	CheckIs("an enemy soldier disguised as ours: 6", Ask(), 6);
	// With an enemy building either side of it: 6.
	Into(*hut, spy);
	CheckIs("an enemy building, then a disguised soldier: 6 over 5", Ask(), 6);
	Into(*spy, hut);
	hut->NextObject = nullptr;
	CheckIs("a disguised soldier, then an enemy building: 6", Ask(), 6);
	spy->DisguisedAs = nullptr;
	Target().FirstObject = nullptr;

	// The infantry owner of the cell an enemy: 5 when armed, else 7.
	Fresh();
	Target().InfantryOwnerIndex = 1;
	CheckIs("an enemy's soldiers in the cell: 5", Ask(), 5);
	soldier->Weapons[0].WeaponType = nullptr;
	CheckIs("an enemy's soldiers in the cell, unarmed: 7", Ask(), 7);
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World; // never freed, as the other tests on this world
	SessionClass::Instance.GameMode = 0;
	HouseTypeClass * const country = new HouseTypeClass; // never deleted
	me = new HouseClass;                                 // never deleted
	me->Type = country;
	me->ArrayIndex = 0;
	me->IsHumanPlayer = true;
	enemy = new HouseClass; // never deleted
	enemy->Type = country;
	enemy->ArrayIndex = 1;
	enemy->IsHumanPlayer = false;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	type = new InfantryTypeClass; // never deleted
	type->Strength = 100;
	gun = new WeaponTypeClass; // never deleted
	gun->Damage = 10;
	wallBuster = new WarheadTypeClass; // never deleted
	wallBuster->Wall = true;
	soldier = new Soldier; // never deleted
	soldier->Type = type;

	TestGround();
	TestTubes();
	TestOverlays();
	TestFriends();
	TestEnemies();

	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = savedCost;
	world->Reset();
	if (failures == 0) {
		std::printf("w20l_inf_occupy: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
