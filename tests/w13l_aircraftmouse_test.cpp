// VERIFIES 0x417F80
// VERIFIES 0x417CC0
// The cursor's answers of an aircraft (slots 28 and 29; wave 13b, lower
// range), run by their qualified names. The fixture is wave 13a's cursor
// test's (tests/w13a_mouseover_test.cpp): the slots the cursor code asks
// are scripted by a small subclass that records what it was asked; the
// houses, map, fog and keys are the real ones, and TechnoClass's and
// FootClass's converted answers come first. Expected values by hand from
// the disassembly. Action names (YRpp): None 0, Move 1, NoMove 2, Enter
// 3, Self_Deploy 4, Attack 5, Select 7, ToggleSelect 8, Tote 17,
// NoEnter 31.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/keyboard.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "planning/planningtokenclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // index 0, the human player at this computer
HouseClass * enemy = nullptr; // index 1, a computer house
HouseClass * houses[2] = {};

// A techno whose answers to the cursor code's questions are scripted, and
// which records what it was asked.
template<class Base>
struct Probe : Base
{
	bool IsActive() const override { return Active; }
	bool IsControllable() const override { return Controllable; }
	bool IsEngineer() const override { return Engineer; }
	bool IsUnitFactory() const override { return Factory; }
	bool IsArmed() const override { return Armed; }
	bool CanBeSelected() const override { return Selectable; }
	bool CanDisguiseAs(AbstractClass * target) const override
	{
		++DisguisesAsked;
		LastDisguiseTarget = target;
		return Disguisable;
	}
	bool IsCloseEnough3D(CoordStruct const * coords, int weaponIndex) const override
	{
		++Close3DAsked;
		LastClose3D = *coords;
		LastClose3DWeapon = weaponIndex;
		return Close3D;
	}
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++OccupiedAsked;
		LastOccupiedCell = destination;
		LastOccupiedFacing = static_cast<int>(facing);
		LastOccupiedLevel = level;
		LastOccupiedSource = source;
		LastOccupiedAlt = alt;
		return alt ? OccupiedAlt : Occupied;
	}
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		++FireErrorsAsked;
		LastFireTarget = target;
		LastFireWeapon = weaponIndex;
		LastFireRange = checkRange;
		return FireError;
	}
	bool vt_entry_310() const override { return Support; }
	bool CanDeploySlashUnload() const override
	{
		++DeployAsked;
		return CanDeploy;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++CommandsSent;
		LastCommand = command;
		LastCommandTarget = target;
		return Answer;
	}
	WeaponStruct * GetWeapon(int index) override { return index == 0 || index == 1 ? &Weapons[index] : nullptr; }
	int SelectWeapon(AbstractClass * target) const override
	{
		++Selections;
		LastSelectedFor = target;
		return Chosen;
	}
	bool Mark(MarkType mark) override
	{
		MarkLog += mark == MarkType::Up ? 'U' : mark == MarkType::Down ? 'D' : '?';
		return true;
	}

	bool Active = true;
	bool Controllable = true;
	bool Engineer = false;
	bool Factory = false;
	bool Armed = true;
	bool Selectable = true;
	bool Disguisable = false;
	mutable int DisguisesAsked = 0;
	mutable AbstractClass * LastDisguiseTarget = nullptr;
	bool Close3D = false;
	mutable int Close3DAsked = 0;
	mutable CoordStruct LastClose3D{};
	mutable int LastClose3DWeapon = -9;
	int Occupied = 0;
	int OccupiedAlt = 0;
	mutable int OccupiedAsked = 0;
	mutable CellClass * LastOccupiedCell = nullptr;
	mutable int LastOccupiedFacing = -9;
	mutable int LastOccupiedLevel = -9;
	mutable CellClass * LastOccupiedSource = nullptr;
	mutable bool LastOccupiedAlt = false;
	int FireError = 0;
	int FireErrorsAsked = 0;
	AbstractClass * LastFireTarget = nullptr;
	int LastFireWeapon = -9;
	bool LastFireRange = false;
	bool Support = true;
	bool CanDeploy = true;
	mutable int DeployAsked = 0;
	RadioCommand Answer = RadioCommand::AnswerNegative;
	int CommandsSent = 0;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	TechnoClass * LastCommandTarget = nullptr;
	WeaponStruct Weapons[2]{};
	int Chosen = 0;
	mutable int Selections = 0;
	mutable AbstractClass * LastSelectedFor = nullptr;
	std::string MarkLog;
};

using Unit = Probe<FakeUnit>;
using Jet = Probe<FakeAircraft>;

unsigned char const FootFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object)
	| static_cast<unsigned char>(AbstractFlag::Foot);
unsigned char const BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);

// The modifier keys: GameOptionsClass's pairs, the first of each pair.
int const MoveKey = 0x10;
int const FireKey = 0x11;
int const SelectKey = 0x12;
short const Down = static_cast<short>(-0x8000);

void Keys(bool move, bool fire, bool select)
{
	Platform::Keyboard_AsyncStates[MoveKey] = move ? Down : 0;
	Platform::Keyboard_AsyncStates[FireKey] = fire ? Down : 0;
	Platform::Keyboard_AsyncStates[SelectKey] = select ? Down : 0;
}

WeaponTypeClass * Weapon(int damage)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	weapon->Warhead = new WarheadTypeClass;
	weapon->Damage = damage;
	return weapon;
}

UnitTypeClass * VehicleType()
{
	UnitTypeClass * const type = new UnitTypeClass; // never deleted
	type->LegalTarget = true;
	type->Selectable = true;
	type->Strength = 100;
	return type;
}

// A vehicle on cell (x, y) with a 50-damage gun in the first slot.
Unit * Vehicle(HouseClass * owner, int x, int y)
{
	Unit * const unit = new Unit; // never deleted
	unit->Type = VehicleType();
	unit->Owner = owner;
	unit->AbstractFlags = FootFlags;
	Place(*unit, Centre(x, y));
	unit->Weapons[0].WeaponType = Weapon(50);
	return unit;
}

FakeBuilding * Structure(HouseClass * owner, int x, int y)
{
	FakeBuilding * const building = new FakeBuilding; // never deleted
	BuildingTypeClass * const type = new BuildingTypeClass;
	type->LegalTarget = true;
	type->Selectable = true;
	type->Strength = 100;
	building->Type = type;
	building->Owner = owner;
	building->AbstractFlags = BuildingFlags;
	Place(*building, Centre(x, y));
	return building;
}
void Fresh()
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
			world->At(x, y).FoggedObjects = nullptr;
		}
	}
	ScenarioClass::Instance->SpecialFlags = 0;
	Keys(false, false, false);
	HouseClass::CurrentPlayer = me;
	me->IsHumanPlayer = true;
	me->IsInPlayerControl = false;
	SessionClass::Instance.GameMode = 0;
	world->Rules.AttackCursorOnDisguise = false;
	world->Rules.CanDetonateTimeBomb = false;
	world->Rules.CanDetonateDeathBomb = false;
	world->Rules.unknown_double_16F8 = 0.5;
	PlanningNodeClass::PlanningModeActive = false;
	Game::IsActive = false;
}


// An aircraft whose turret weapon (slot 253) is its own, apart from the
// first slot (slot 254), so a force-fired cell answers Attack while the
// first slot is empty.
struct Plane : Jet
{
	WeaponStruct * GetTurretWeapon() override { return &Turret; }
	WeaponStruct Turret{};
};

// An aircraft of `owner` on cell (x, y), a 50-damage gun in the first
// slot and in the turret.
Plane * Aircraft(HouseClass * owner, int x, int y)
{
	Plane * const plane = new Plane; // never deleted
	AircraftTypeClass * const type = new AircraftTypeClass; // never deleted
	type->LegalTarget = true;
	type->Selectable = true;
	type->Strength = 100;
	plane->Type = type;
	plane->Owner = owner;
	plane->AbstractFlags = FootFlags;
	Place(*plane, Centre(x, y));
	plane->Weapons[0].WeaponType = Weapon(50);
	plane->Turret.WeaponType = plane->Weapons[0].WeaponType;
	return plane;
}

void TestCell()
{
	Fresh();
	Plane * const plane = Aircraft(me, 5, 5);
	CellStruct const cell{6, 6};
	CheckIs("cell: move", plane->AircraftClass::MouseOverCell(&cell, false, false), 1);
	CheckIs("cell: the occupation asked", plane->OccupiedAsked, 1);
	Keys(false, true, false);
	CheckIs("cell: force fire, attack", plane->AircraftClass::MouseOverCell(&cell, false, false), 5);
	WeaponTypeClass * const gun = plane->Weapons[0].WeaponType;
	plane->Weapons[0].WeaponType = nullptr;
	CheckIs("cell: force fire, nothing in the first slot", plane->AircraftClass::MouseOverCell(&cell, false, false), 0);
	plane->Weapons[0].WeaponType = gun;
	Keys(false, false, false);
	me->IsHumanPlayer = false;
	int const asked = plane->OccupiedAsked;
	CheckIs("cell: not the player's", plane->AircraftClass::MouseOverCell(&cell, false, false), 0);
	CheckIs("cell: not the player's, nothing asked", plane->OccupiedAsked, asked);
	me->IsHumanPlayer = true;
}

void TestObject()
{
	Fresh();
	Plane * const plane = Aircraft(me, 5, 5);
	Unit * const foe = Vehicle(enemy, 7, 7);
	Unit * const pal = Vehicle(me, 6, 7);

	Keys(false, false, true);
	CheckIs("object: toggle select", plane->AircraftClass::MouseOverObject(pal, false), 8);
	Keys(false, false, false);
	CheckIs("object: select a friend", plane->AircraftClass::MouseOverObject(pal, false), 7);
	CheckIs("object: attack an enemy", plane->AircraftClass::MouseOverObject(foe, false), 5);
	foe->Type->Immune = true;
	CheckIs("object: attack an immune enemy", plane->AircraftClass::MouseOverObject(foe, false), 2);
	foe->Type->Immune = false;
	WeaponTypeClass * const gun = plane->Weapons[0].WeaponType;
	plane->Weapons[0].WeaponType = nullptr;
	CheckIs("object: attack, nothing in the first slot", plane->AircraftClass::MouseOverObject(foe, false), 0);
	plane->Weapons[0].WeaponType = gun;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMouseNoObject: the executable reads through a null
		// object.
		CheckIs("object: none", plane->AircraftClass::MouseOverObject(nullptr, false), 0);
	}

	// None at the object: the cell under it is asked (slot 28).
	plane->FireError = 5;
	int const asked = plane->OccupiedAsked;
	CheckIs("none: the cell, move", plane->AircraftClass::MouseOverObject(foe, false), 1);
	Check("none: the object's cell asked", plane->OccupiedAsked == asked + 1 && plane->LastOccupiedCell == &world->At(7, 7));
	plane->OccupiedAlt = 2;
	CheckIs("none: the cell, occupied", plane->AircraftClass::MouseOverObject(foe, false), 2);
	// NoMove at a disguise with no house that shows an overlay type: Move.
	foe->Disguised = true;
	foe->Disguise = new OverlayTypeClass; // never deleted
	CheckIs("disguise: an overlay", plane->AircraftClass::MouseOverObject(foe, false), 1);
	foe->Disguise = VehicleType();
	CheckIs("disguise: a vehicle", plane->AircraftClass::MouseOverObject(foe, false), 2);
	foe->Disguise = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMouseNoDisguise: the executable asks the null
		// disguise its kind.
		CheckIs("disguise: none", plane->AircraftClass::MouseOverObject(foe, false), 2);
	}
	foe->Disguised = false;
	plane->OccupiedAlt = 0;
	plane->FireError = 0;

	// Itself, alone: deploy only with passengers, else None (the cell is
	// asked only for a None before the deploy check).
	{
		ObjectClass * alone[1] = {plane};
		LentArray<ObjectClass *> selection(ObjectClass::CurrentObjects, alone, 1);
		int const before = plane->OccupiedAsked;
		CheckIs("self: no passengers, none", plane->AircraftClass::MouseOverObject(plane, false), 0);
		CheckIs("self: no cell asked", plane->OccupiedAsked, before);
		plane->Passengers.NumPassengers = 1;
		CheckIs("self: passengers, deploy", plane->AircraftClass::MouseOverObject(plane, false), 4);
		plane->Passengers.NumPassengers = 0;
	}
}

void TestCarryall()
{
	Fresh();
	Plane * const plane = Aircraft(me, 5, 5);
	plane->Type->Carryall = true;
	Unit * const foe = Vehicle(enemy, 7, 7);
	Unit * const pal = Vehicle(me, 6, 7);

	CheckIs("carryall: tote a friend's vehicle", plane->AircraftClass::MouseOverObject(pal, false), 17);
	CheckIs("carryall: attack an enemy", plane->AircraftClass::MouseOverObject(foe, false), 5);
	plane->Passengers.FirstPassenger = pal;
	CheckIs("carryall, carrying: select", plane->AircraftClass::MouseOverObject(pal, false), 7);
	plane->Passengers.FirstPassenger = nullptr;
	me->IsHumanPlayer = false;
	CheckIs("carryall, not the player's: no tote", plane->AircraftClass::MouseOverObject(pal, false) == 17 ? 1 : 0, 0);
	me->IsHumanPlayer = true;
	// Over a war factory: none.
	BuildingTypeClass * const factoryType = new BuildingTypeClass; // never deleted
	factoryType->WeaponsFactory = true;
	FakeBuilding * const factory = new FakeBuilding; // never deleted
	factory->Type = factoryType;
	world->At(6, 7).FirstObject = factory;
	Game::IsActive = true;
	CheckIs("carryall: over a war factory, none", plane->AircraftClass::MouseOverObject(pal, false), 0);
	factoryType->WeaponsFactory = false;
	CheckIs("carryall: over another building, tote", plane->AircraftClass::MouseOverObject(pal, false), 17);
	world->At(6, 7).FirstObject = nullptr;
	Game::IsActive = false;
	plane->Type->Carryall = false;
	CheckIs("no carryall: select", plane->AircraftClass::MouseOverObject(pal, false), 7);
}

void TestDock()
{
	Fresh();
	Plane * const plane = Aircraft(me, 5, 5);
	FakeBuilding * const pad = Structure(me, 8, 8);
	CheckIs("building: select", plane->AircraftClass::MouseOverObject(pad, false), 7);
	pad->Type->UnitRepair = true;
	CheckIs("UnitRepair, not a dock: no enter", plane->AircraftClass::MouseOverObject(pad, false), 31);
	plane->Type->Dock.AddItem(pad->Type);
	pad->SetLinkCount(1);
	CheckIs("a dock, answered no: no enter", plane->AircraftClass::MouseOverObject(pad, false), 31);
	Check("the dock asked QueryCanEnter", plane->CommandsSent == 1 && plane->LastCommand == RadioCommand::QueryCanEnter
		&& plane->LastCommandTarget == pad);
	plane->Answer = RadioCommand::AnswerPositive;
	CheckIs("a dock, answered yes: enter", plane->AircraftClass::MouseOverObject(pad, false), 3);
	Unit * const rider = Vehicle(me, 9, 9);
	pad->Passengers.FirstPassenger = rider;
	CheckIs("a dock with a passenger: no enter", plane->AircraftClass::MouseOverObject(pad, false), 31);
	pad->Passengers.FirstPassenger = nullptr;
	pad->GetNthLink(0) = rider;
	int const before = plane->CommandsSent;
	CheckIs("a dock linked to another: no enter", plane->AircraftClass::MouseOverObject(pad, false), 31);
	CheckIs("no free link: nothing sent", plane->CommandsSent, before);
	pad->GetNthLink(0) = plane;
	CheckIs("a dock linked to the aircraft: enter", plane->AircraftClass::MouseOverObject(pad, false), 3);
	pad->GetNthLink(0) = nullptr;
	me->IsHumanPlayer = false;
	int const sent = plane->CommandsSent;
	plane->AircraftClass::MouseOverObject(pad, false);
	CheckIs("not the player's: nothing sent", plane->CommandsSent, sent);
	me->IsHumanPlayer = true;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	houses[0] = me;
	houses[1] = enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	GameOptionsClass::Instance.KeyForceMove1 = MoveKey;
	GameOptionsClass::Instance.KeyForceFire1 = FireKey;
	GameOptionsClass::Instance.KeyForceSelect1 = SelectKey;
	GameOptionsClass::Instance.KeyForceMove2 = 0x20;
	GameOptionsClass::Instance.KeyForceFire2 = 0x21;
	GameOptionsClass::Instance.KeyForceSelect2 = 0x22;

	TestCell();
	TestObject();
	TestCarryall();
	TestDock();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
