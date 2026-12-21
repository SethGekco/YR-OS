// VERIFIES 0x53EC90 (Get_Key_State)
// VERIFIES 0x54F5C0 (InputManagerClass::IsKeyPressed)
// VERIFIES 0x4D28C0 (FoggedObjectClass::GetFirstPictureType)
// VERIFIES 0x484F10 (CellClass::CanEnterTunnel)
// VERIFIES 0x487EA0 (Adjacent_Cell)
// VERIFIES 0x484AE0 (CellClass::IsAtTunnelMouth)
// VERIFIES 0x465D30 (BuildingTypeClass::CanDeploySlashUnload)
// VERIFIES 0x5224F0 (InfantryClass::HasUndeployDelay)
// VERIFIES 0x700D50 (TechnoClass::CanDeploySlashUnload, slot 197)
// VERIFIES 0x700600 (TechnoClass::MouseOverCell, slot 28)
// VERIFIES 0x6FFEC0 (TechnoClass::MouseOverObject, slot 29)
// VERIFIES 0x4DDDE0 (FootClass::MouseOverCell)
// VERIFIES 0x4DDED0 (FootClass::MouseOverObject)
// VERIFIES 0x7404B0 (UnitClass::MouseOverCell)
// VERIFIES 0x73FD50 (UnitClass::MouseOverObject)
// The cursor's answers (wave 13a): what a selected techno, foot and
// vehicle would do at a cell or an object (the Action values as ints),
// the modifier keys they read, whether a techno may deploy or unload
// (slot 197) and the small helpers those use (the tunnel mouth, the
// adjacent cell, the first fogged picture, the soldier's undeploy delay).
//
// Expected values by hand from the disassembly. The slots the cursor code
// asks (active, controllable, engineer, factory, armed, the selection,
// disguise and range questions, the cell occupation, the fire error,
// vt_entry_310, slot 197, the radio command, the weapons and the weapon
// choice) are scripted by a small subclass that records what it was
// asked; the cell answers' houses, map, fog, overlays, tunnels and keys
// are the real ones. Action names (YRpp): None 0, Move 1, NoMove 2,
// Enter 3, Self_Deploy 4, Attack 5, Harvest 6, Select 7, ToggleSelect 8,
// Repair 11, GuardArea 26, GRepair 29, NoDeploy 30, NoEnter 31,
// EnterTunnel 35, NoEnterTunnel 36, PatrolWaypoint 51, Detonate 55,
// AttackSupport 59.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/gameoptionsclass.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "planning/planningtokenclass.h"
#include "platform/keyboard.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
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
using Soldier = Probe<FakeInfantry>;

// A locomotor that records the occupation marks.
struct Wheels : Motor
{
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override { Log += mark == MarkType::Up ? 'U' : 'D'; }
	std::string Log;
};

// A locomotor marking as TeleportLocomotionClass does (0x71A090): Up
// lifts the linked unit's occupation at its head-to point, Down does
// nothing.
struct Warper : Motor
{
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override
	{
		if (mark == MarkType::Up && Rider != nullptr) {
			// Slot 61, UnitClass's body (0x744210; the test double only
			// counts).
			Rider->UnitClass::UnmarkAllOccupationBits(Head_To_Coord());
		}
	}
	UnitClass * Rider = nullptr;
};

// A building type whose placement answer (slot 42) is scripted.
struct Plot : BuildingTypeClass
{
	bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const override
	{
		++Asked;
		LastCell = *cell;
		LastOwner = owner;
		return Fits;
	}
	bool Fits = true;
	mutable int Asked = 0;
	mutable CellStruct LastCell{-1, -1};
	mutable HouseClass * LastOwner = nullptr;
};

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
	// A locomotor standing still: the deploy and transport questions ask
	// it unchecked (FIX UnitMouseNoLocomotor).
	unit->Locomotor = new FakeLocomotion; // never deleted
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

Soldier * Infantry(HouseClass * owner, int x, int y)
{
	Soldier * const soldier = new Soldier; // never deleted
	soldier->Type = new InfantryTypeClass;
	soldier->Type->LegalTarget = true;
	soldier->Type->Selectable = true;
	soldier->Type->Strength = 100;
	soldier->Owner = owner;
	soldier->AbstractFlags = FootFlags;
	Place(*soldier, Centre(x, y));
	return soldier;
}

void Tunnel(int x, int y)
{
	world->At(x, y).Land = LandType::Tunnel;
	world->At(x, y).TubeIndex = 0;
}

// Bare ground, every cell mapped, no fog, no keys; the player's house in
// control in a campaign; the rules' cursor flags clear.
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

void TestKeys()
{
	KeyStateMode = 0;
	Platform::Keyboard_AsyncStates[0x41] = Down;
	CheckIs("key state: live", Get_Key_State(0x41), -0x8000);
	CheckIs("key state: the whole word goes to GetAsyncKeyState", Get_Key_State(0x141), 0);
	Check("pressed", InputManagerClass::IsKeyPressed(0x41));
	Check("pressed: the key is masked to its low byte", InputManagerClass::IsKeyPressed(0x141));
	Check("not pressed", !InputManagerClass::IsKeyPressed(0x42));
	Platform::Keyboard_AsyncStates[0x42] = 1; // only "pressed since the last ask"
	Check("any non-zero state is down", InputManagerClass::IsKeyPressed(0x42));

	KeyStateMode = 1;
	RecordedKeyStates[0x41] = 5;
	CheckIs("key state: recorded, at the low byte", Get_Key_State(0x141), 5);
	Check("recorded: the live state is not asked", !InputManagerClass::IsKeyPressed(0x42));
	Check("recorded: pressed", InputManagerClass::IsKeyPressed(0x41));
	RecordedKeyStates[0x41] = 0;
	KeyStateMode = 0;
	Platform::Keyboard_AsyncStates[0x41] = 0;
	Platform::Keyboard_AsyncStates[0x42] = 0;

	// The mouse buttons trade places when Windows swaps them.
	Platform::Keyboard_AsyncStates[1] = 0;
	Platform::Keyboard_AsyncStates[2] = Down;
	Platform::Keyboard_AsyncStates[3] = Down;
	Platform::Keyboard_SwapButtons = 0;
	Check("buttons: left up", !InputManagerClass::IsKeyPressed(1));
	Check("buttons: right down", InputManagerClass::IsKeyPressed(2));
	Platform::Keyboard_SwapButtons = 1;
	Check("swapped: left reads the right button", InputManagerClass::IsKeyPressed(1));
	Check("swapped: right reads the left button", !InputManagerClass::IsKeyPressed(2));
	Check("swapped: 0x101 is masked, then swapped", InputManagerClass::IsKeyPressed(0x101));
	Check("swapped: key 3 is not a swapped button", InputManagerClass::IsKeyPressed(3));
	Platform::Keyboard_SwapButtons = 0;
	Platform::Keyboard_AsyncStates[2] = 0;
	Platform::Keyboard_AsyncStates[3] = 0;

	// Either key of a pair (the second one alone).
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	unit->Weapons[0].WeaponType = nullptr;
	unit->OccupiedAlt = 2;
	CellStruct const cell{6, 6};
	CheckIs("no key: occupied cell", unit->TechnoClass::MouseOverCell(&cell, false, false), 2);
	Platform::Keyboard_AsyncStates[0x22] = Down; // KeyForceSelect2
	CheckIs("the second force-select key", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	Platform::Keyboard_AsyncStates[0x22] = 0;
}

void TestFogPicture()
{
	FoggedObjectClass * const fog = new FoggedObjectClass; // never deleted
	Check("no picture: no type", fog->GetFirstPictureType() == nullptr);
	OverlayTypeClass * const first = new OverlayTypeClass;
	OverlayTypeClass * const second = new OverlayTypeClass;
	FoggedObjectClass::DrawRecord record;
	record.Type = first;
	fog->DrawRecords.AddItem(record);
	record.Type = second;
	fog->DrawRecords.AddItem(record);
	Check("the first picture's type", fog->GetFirstPictureType() == first);
}

void TestTunnels()
{
	CellStruct const from{5, 5};
	CellStruct step{0, 0};
	Check("adjacent: answers the result", Adjacent_Cell(&step, &from, 0) == &step);
	Check("adjacent: north", step.X == 5 && step.Y == 4);
	Adjacent_Cell(&step, &from, 6);
	Check("adjacent: west", step.X == 4 && step.Y == 5);
	Adjacent_Cell(&step, &from, 3);
	Check("adjacent: south-east", step.X == 6 && step.Y == 6);
	Adjacent_Cell(&step, &from, 8);
	Check("adjacent: the low three bits (8 is north)", step.X == 5 && step.Y == 4);
	Adjacent_Cell(&step, &from, -1);
	Check("adjacent: the low three bits (-1 is north-west)", step.X == 4 && step.Y == 4);

	Fresh();
	Check("tunnel entry: always", world->At(5, 5).CanEnterTunnel(nullptr));

	TubeClass * tubes[1] = {nullptr};
	LentArray<TubeClass *> lent(TubeClass::Array, tubes, 1);
	CellClass const & here = world->At(5, 5);
	Check("tunnel mouth: none", !here.IsAtTunnelMouth());
	Tunnel(5, 5);
	Check("tunnel mouth: in a tunnel", here.IsAtTunnelMouth());
	world->At(5, 5).TubeIndex = 1; // not below the tube count
	Check("tunnel mouth: a tube index past the tubes", !here.IsAtTunnelMouth());
	Fresh();
	Tunnel(5, 4);
	Check("tunnel mouth: one north", here.IsAtTunnelMouth());
	Tunnel(5, 3);
	Check("tunnel mouth: two north, the third not", here.IsAtTunnelMouth());
	Tunnel(5, 2);
	Check("tunnel mouth: three north", !here.IsAtTunnelMouth());
	Fresh();
	Tunnel(5, 3);
	Check("tunnel mouth: the second north only", here.IsAtTunnelMouth());
	Fresh();
	Tunnel(4, 5);
	Check("tunnel mouth: one west", here.IsAtTunnelMouth());
	Tunnel(3, 5);
	Check("tunnel mouth: two west, the third not", here.IsAtTunnelMouth());
	Tunnel(2, 5);
	Check("tunnel mouth: three west", !here.IsAtTunnelMouth());
	Fresh();
	Tunnel(3, 5);
	Check("tunnel mouth: the second west only", here.IsAtTunnelMouth());
	Fresh();
	Tunnel(6, 5);
	Tunnel(5, 6);
	Tunnel(4, 4);
	Check("tunnel mouth: east, south and diagonal are not looked at", !here.IsAtTunnelMouth());
	Fresh();
}

void TestSmallHelpers()
{
	BuildingTypeClass * const type = new BuildingTypeClass; // never deleted
	type->Bunker = true;
	type->Passengers = 2;
	Check("a building type never deploys or unloads", !type->CanDeploySlashUnload());

	Soldier * const soldier = Infantry(me, 5, 5);
	soldier->Type->UndeployDelay = -1;
	Check("undeploy delay: -1 is none", !soldier->HasUndeployDelay());
	soldier->Type->UndeployDelay = 0;
	Check("undeploy delay: 0 is one", soldier->HasUndeployDelay());
	soldier->Type->UndeployDelay = 30;
	Check("undeploy delay: 30", soldier->HasUndeployDelay());
}

void TestCanDeploy()
{
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	Check("vehicle: nothing to deploy or unload", !unit->TechnoClass::CanDeploySlashUnload());
	unit->Type->IsSimpleDeployer = true;
	Check("vehicle: a simple deployer", unit->TechnoClass::CanDeploySlashUnload());
	{
		TubeClass * tubes[1] = {nullptr};
		LentArray<TubeClass *> lent(TubeClass::Array, tubes, 1);
		Tunnel(5, 5);
		Check("vehicle: in a tunnel", !unit->TechnoClass::CanDeploySlashUnload());
		Fresh();
		Tunnel(4, 5);
		Check("vehicle: at a tunnel mouth", !unit->TechnoClass::CanDeploySlashUnload());
		Fresh();
	}
	unit->EMPLockRemaining = 5;
	Check("vehicle: under EMP", !unit->TechnoClass::CanDeploySlashUnload());
	unit->EMPLockRemaining = 0;
	unit->DeathFrameCounter = 0;
	Check("vehicle: dying (UnitClass's EMP answer)", !unit->TechnoClass::CanDeploySlashUnload());
	unit->DeathFrameCounter = -1;
	unit->TubeIndex = 0;
	Check("vehicle: in a tube", !unit->TechnoClass::CanDeploySlashUnload());
	unit->TubeIndex = -1;
	unit->Type->IsSimpleDeployer = false;

	unit->Type->DeployFire = true;
	Check("vehicle: DeployFire", unit->TechnoClass::CanDeploySlashUnload());
	unit->Type->DeployFire = false;
	Unit * const other = Vehicle(me, 9, 9);
	unit->BunkerLinkedItem = other;
	Check("vehicle: in a bunker", unit->TechnoClass::CanDeploySlashUnload());
	unit->BunkerLinkedItem = nullptr;

	BuildingTypeClass * const yard = new BuildingTypeClass;
	unit->Type->DeploysInto = yard;
	Check("vehicle: deploys into a building", unit->TechnoClass::CanDeploySlashUnload());
	unit->ParasiteEatingMe = other;
	Check("vehicle: deploys, with a parasite inside", !unit->TechnoClass::CanDeploySlashUnload());
	unit->ParasiteEatingMe = nullptr;
	yard->ConstructionYard = true;
	Check("vehicle: deploys into a construction yard", unit->TechnoClass::CanDeploySlashUnload());
	unit->MindControlledBy = other;
	Check("vehicle: a mind-controlled MCV", !unit->TechnoClass::CanDeploySlashUnload());
	{
		// Library Delta 6 (Phobos 0.5) [General] AllowDeployControlledMCV=.
		CCINIClass general;
		general.WriteString("General", "AllowDeployControlledMCV", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&general);
		Check("delta5 AllowDeployControlledMCV=yes: still not", !unit->TechnoClass::CanDeploySlashUnload());
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Check("delta6 by default: not", !unit->TechnoClass::CanDeploySlashUnload());
		Library::Read_General(&general);
		Check("delta6 AllowDeployControlledMCV=yes: deploys", unit->TechnoClass::CanDeploySlashUnload());
		Library::Clear();
	}
	unit->MindControlledBy = nullptr;
	yard->ConstructionYard = false;
	unit->Type->DeploysInto = nullptr;

	// A transport unloads away from bridges, off water for a human, and
	// not in a building other than a bunker.
	unit->Type->Passengers = 2;
	Check("transport: unloads", unit->TechnoClass::CanDeploySlashUnload());
	unit->OnBridge = true;
	Check("transport: on a bridge", !unit->TechnoClass::CanDeploySlashUnload());
	unit->OnBridge = false;
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	struct Side
	{
		int X;
		int Y;
		bool Blocks;
		char const * Name;
	};
	Side const sides[] = {
		{5, 5, true, "transport: on a bridge head"},
		{5, 6, true, "transport: a bridge head south"},
		{4, 5, true, "transport: a bridge head west"},
		{6, 5, true, "transport: a bridge head east"},
		{5, 4, true, "transport: a bridge head north"},
		{6, 6, false, "transport: a bridge head diagonally"},
	};
	for (Side const & side : sides) {
		world->At(side.X, side.Y).Flags = head;
		Check(side.Name, unit->TechnoClass::CanDeploySlashUnload() == !side.Blocks);
		world->At(side.X, side.Y).Flags = 0;
	}
	world->At(5, 5).Land = LandType::Water;
	Check("transport: a human's on water", !unit->TechnoClass::CanDeploySlashUnload());
	me->IsHumanPlayer = false;
	me->IsInPlayerControl = true;
	Check("transport: a computer's on water", unit->TechnoClass::CanDeploySlashUnload());
	me->IsHumanPlayer = true;
	me->IsInPlayerControl = false;
	world->At(5, 5).Land = LandType::Clear;
	Game::IsActive = true;
	FakeBuilding * const building = Structure(me, 5, 5);
	world->At(5, 5).FirstObject = building;
	Check("transport: in a building", !unit->TechnoClass::CanDeploySlashUnload());
	building->Type->Bunker = true;
	Check("transport: in a bunker's cell", unit->TechnoClass::CanDeploySlashUnload());
	world->At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;
	unit->Type->Passengers = 0;

	Check("building: its type's answer", !building->TechnoClass::CanDeploySlashUnload());
	// LIBRARY Delta6 (Phobos 0.6): an absorber with passengers unloads.
	building->Type->InfantryAbsorb = true;
	building->Passengers.NumPassengers = 1;
	Check("building: an absorber with passengers, before Delta 6: no", !building->TechnoClass::CanDeploySlashUnload());
	Library::Select(Library::Id::Delta6);
	Check("delta6 building: an absorber with passengers unloads", building->TechnoClass::CanDeploySlashUnload());
	building->Passengers.NumPassengers = 0;
	Check("delta6 building: an empty absorber: no", !building->TechnoClass::CanDeploySlashUnload());
	building->Type->InfantryAbsorb = false;
	building->Passengers.NumPassengers = 1;
	Check("delta6 building: passengers but no absorber: no", !building->TechnoClass::CanDeploySlashUnload());
	building->Type->UnitAbsorb = true;
	Check("delta6 building: a vehicle absorber with passengers unloads", building->TechnoClass::CanDeploySlashUnload());
	building->Type->UnitAbsorb = false;
	building->Passengers.NumPassengers = 0;
	Library::Clear();

	Soldier * const soldier = Infantry(me, 5, 5);
	soldier->Type->UndeployDelay = -1;
	soldier->Type->Deployer = true;
	Check("soldier: a deployer", soldier->TechnoClass::CanDeploySlashUnload());
	soldier->Type->Deployer = false;
	Check("soldier: not a deployer", !soldier->TechnoClass::CanDeploySlashUnload());
	soldier->Type->Deployer = true;
	soldier->SequenceAnim = Sequence::Deploy;
	soldier->RearmTimer.Start(20);
	Check("soldier: no undeploy delay, deploying and rearming", soldier->TechnoClass::CanDeploySlashUnload());
	soldier->Type->UndeployDelay = 10;
	Check("soldier: undeploy delay, deploying", !soldier->TechnoClass::CanDeploySlashUnload());
	soldier->SequenceAnim = Sequence::Undeploy;
	Check("soldier: undeploy delay, undeploying", !soldier->TechnoClass::CanDeploySlashUnload());
	soldier->SequenceAnim = Sequence::Ready;
	Check("soldier: undeploy delay, rearming", !soldier->TechnoClass::CanDeploySlashUnload());
	soldier->RearmTimer = CDTimerClass{};
	Check("soldier: undeploy delay, ready", soldier->TechnoClass::CanDeploySlashUnload());

	FakeTechno * const plane = new FakeTechno(AbstractType::Aircraft); // never deleted
	UnitTypeClass * const planeType = VehicleType();
	plane->TypePtr = planeType;
	plane->Owner = me;
	Place(*plane, Centre(5, 5));
	Check("aircraft: no passengers", !plane->TechnoClass::CanDeploySlashUnload());
	planeType->Passengers = 1;
	Check("aircraft: passengers", plane->TechnoClass::CanDeploySlashUnload());
	plane->EMPLockRemaining = 1;
	Check("aircraft: under EMP", !plane->TechnoClass::CanDeploySlashUnload());
}

void TestTechnoCell()
{
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	unit->Weapons[0].WeaponType = nullptr; // no turret weapon: no ground attack
	CellStruct const cell{6, 6};
	CellClass * const target = &world->At(6, 6);

	CheckIs("cell: move", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	CheckIs("cell: occupation asked once", unit->OccupiedAsked, 1);
	Check("cell: occupation of the target cell", unit->LastOccupiedCell == target);
	CheckIs("cell: occupation, no facing", unit->LastOccupiedFacing, -1);
	CheckIs("cell: occupation, level -1", unit->LastOccupiedLevel, -1);
	Check("cell: occupation, no source cell", unit->LastOccupiedSource == nullptr);
	Check("cell: occupation, alt first", unit->LastOccupiedAlt);
	unit->OccupiedAlt = 2;
	CheckIs("cell: occupied", unit->TechnoClass::MouseOverCell(&cell, false, false), 2);
	unit->Type->IsSubterranean = true;
	unit->Occupied = 1;
	CheckIs("cell: occupied, subterranean, free below", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	Check("cell: then the occupation without alt", !unit->LastOccupiedAlt);
	unit->Occupied = 2;
	CheckIs("cell: occupied, subterranean, occupied below", unit->TechnoClass::MouseOverCell(&cell, false, false), 2);
	unit->Type->IsSubterranean = false;
	int const asked = unit->OccupiedAsked;
	CheckIs("cell: under fog, move", unit->TechnoClass::MouseOverCell(&cell, true, false), 1);
	CheckIs("cell: under fog, no occupation asked", unit->OccupiedAsked, asked);
	Keys(false, false, true);
	CheckIs("cell: force select moves", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	CheckIs("cell: keys ignored", unit->TechnoClass::MouseOverCell(&cell, false, true), 2);
	Keys(false, true, true);
	CheckIs("cell: force fire with force select: both dropped", unit->TechnoClass::MouseOverCell(&cell, false, false), 2);
	Keys(false, false, false);
	unit->OccupiedAlt = 0;

	CellStruct const corner{0, 0};
	CheckIs("cell: outside the usable area", unit->TechnoClass::MouseOverCell(&corner, false, false), 2);
	unit->Controllable = false;
	CheckIs("cell: not controllable", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	unit->Factory = true;
	CheckIs("cell: a factory's rally point", unit->TechnoClass::MouseOverCell(&cell, false, false), 2);
	Keys(true, false, false);
	CheckIs("cell: a factory's rally point, force move", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	Keys(false, false, false);
	unit->Factory = false;
	unit->Controllable = true;
	me->IsHumanPlayer = false;
	CheckIs("cell: not the player's", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	me->IsHumanPlayer = true;
	unit->Berzerk = true;
	CheckIs("cell: berzerk", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	unit->Berzerk = false;
	Unit * const rocker = Vehicle(me, 9, 9);
	unit->DirectRockerLinkedUnit = rocker;
	CheckIs("cell: rocked", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	unit->Type->Pushy = true;
	CheckIs("cell: rocked, pushy", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	unit->Type->Pushy = false;
	unit->DirectRockerLinkedUnit = nullptr;
	unit->BeingWarpedOut = true;
	CheckIs("cell: being warped out", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	unit->BeingWarpedOut = false;
	unit->WarpingOut = true;
	CheckIs("cell: warping in", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	unit->WarpingOut = false;

	// Guard and patrol.
	Keys(true, true, false);
	CheckIs("cell: force fire and move: guard", unit->TechnoClass::MouseOverCell(&cell, false, false), 0x1A);
	unit->Active = false;
	CheckIs("cell: guard, not active", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	unit->Engineer = true;
	CheckIs("cell: guard, an engineer", unit->TechnoClass::MouseOverCell(&cell, false, false), 0x1A);
	unit->Engineer = false;
	unit->Active = true;
	unit->unknown_bool_43A = true;
	CheckIs("cell: the planning flag with the keys", unit->TechnoClass::MouseOverCell(&cell, false, false), 0x33);
	Keys(false, false, false);
	CheckIs("cell: the planning flag", unit->TechnoClass::MouseOverCell(&cell, false, false), 0x33);
	unit->unknown_bool_43A = false;

	// Attacking the ground.
	WeaponTypeClass * const gun = Weapon(50);
	unit->Weapons[0].WeaponType = gun;
	unit->Chosen = 1;
	CheckIs("ground: nothing to attack", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	Keys(false, true, false);
	CheckIs("ground: force fire", unit->TechnoClass::MouseOverCell(&cell, false, false), 5);
	Check("ground: the weapon chosen for the cell", unit->LastSelectedFor == target);
	unit->Controllable = false;
	CheckIs("ground: not controllable, out of range", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	CheckIs("ground: range asked once", unit->Close3DAsked, 1);
	Check("ground: range to the cell's middle",
		unit->LastClose3D.X == 6 * 256 + 128 && unit->LastClose3D.Y == 6 * 256 + 128 && unit->LastClose3D.Z == 0);
	CheckIs("ground: range with the chosen weapon", unit->LastClose3DWeapon, 1);
	unit->Close3D = true;
	CheckIs("ground: not controllable, in range", unit->TechnoClass::MouseOverCell(&cell, false, false), 5);
	unit->Close3D = false;
	unit->Controllable = true;
	Keys(false, true, true);
	CheckIs("ground: force fire dropped by force select", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	Keys(false, false, false);
	unit->Disguisable = true;
	CheckIs("ground: a disguise to take", unit->TechnoClass::MouseOverCell(&cell, false, false), 5);
	Check("ground: the disguise asked of the cell", unit->LastDisguiseTarget == target);
	unit->Controllable = false;
	CheckIs("ground: a disguise out of range", unit->TechnoClass::MouseOverCell(&cell, false, false), 0);
	unit->Controllable = true;
	unit->Disguisable = false;

	// Walls.
	OverlayTypeClass * const wall = new OverlayTypeClass;
	wall->LegalTarget = true;
	wall->Wall = true;
	OverlayTypeClass * const rock = new OverlayTypeClass;
	OverlayTypeClass * overlays[2] = {wall, rock};
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 2);
	gun->Warhead->Wall = true;
	target->OverlayTypeIndex = 0;
	target->WallOwnerIndex = 1;
	CheckIs("wall: an enemy's", unit->TechnoClass::MouseOverCell(&cell, false, false), 5);
	target->WallOwnerIndex = 0;
	CheckIs("wall: the player's own", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	target->WallOwnerIndex = -1;
	CheckIs("wall: nobody's", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	target->WallOwnerIndex = 1;
	enemy->Allies = 1;
	CheckIs("wall: an ally's", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	enemy->Allies = 0;
	gun->Warhead->Wall = false;
	CheckIs("wall: a warhead that does not break walls", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	gun->Warhead->Wood = true;
	wall->Armor = 6;
	CheckIs("wall: a wooden wall, a warhead for wood", unit->TechnoClass::MouseOverCell(&cell, false, false), 5);
	wall->Armor = 5;
	CheckIs("wall: not wooden, a warhead for wood", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	gun->Warhead->Wood = false;
	gun->Warhead->Wall = true;
	target->OverlayTypeIndex = 1;
	CheckIs("overlay: not a target", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);

	// Under fog the fogged overlay stands in for the cell's.
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	DynamicVectorClass<FoggedObjectClass *> * const fogs = new DynamicVectorClass<FoggedObjectClass *>; // never deleted
	FoggedObjectClass * const foggedWall = new FoggedObjectClass;
	foggedWall->CoveredType = AbstractType::Overlay;
	foggedWall->unknown_24 = 0;
	fogs->AddItem(foggedWall);
	target->FoggedObjects = fogs;
	CheckIs("fog: a fogged enemy wall", unit->TechnoClass::MouseOverCell(&cell, true, false), 5);
	CheckIs("fog: not checked", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	foggedWall->unknown_74 = false;
	CheckIs("fog: an entry without the flag", unit->TechnoClass::MouseOverCell(&cell, true, false), 1);
	foggedWall->unknown_74 = true;
	ScenarioClass::Instance->SpecialFlags = 0;
	CheckIs("fog: no fog of war", unit->TechnoClass::MouseOverCell(&cell, true, false), 1);

	// A fogged building of a house the player is not allied with.
	Fresh();
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	DynamicVectorClass<FoggedObjectClass *> * const fogs2 = new DynamicVectorClass<FoggedObjectClass *>; // never deleted
	FoggedObjectClass * const foggedBuilding = new FoggedObjectClass;
	foggedBuilding->CoveredType = AbstractType::Building;
	foggedBuilding->Owner = enemy;
	fogs2->AddItem(foggedBuilding);
	target->FoggedObjects = fogs2;
	CheckIs("fogged building: an enemy's", unit->TechnoClass::MouseOverCell(&cell, true, false), 5);
	CheckIs("fogged building: fog not checked", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	foggedBuilding->Owner = me;
	CheckIs("fogged building: the player's", unit->TechnoClass::MouseOverCell(&cell, true, false), 1);
	foggedBuilding->Owner = nullptr;
	CheckIs("fogged building: nobody's", unit->TechnoClass::MouseOverCell(&cell, true, false), 5);
	foggedBuilding->Owner = enemy;
	BuildingTypeClass * const picture = new BuildingTypeClass;
	FoggedObjectClass::DrawRecord record;
	record.Type = picture;
	foggedBuilding->DrawRecords.AddItem(record);
	CheckIs("fogged building: a picture that is not a target", unit->TechnoClass::MouseOverCell(&cell, true, false), 1);
	picture->LegalTarget = true;
	CheckIs("fogged building: a picture that is a target", unit->TechnoClass::MouseOverCell(&cell, true, false), 5);

	// A destroyable cliff, unless the warhead is a fire warhead.
	Fresh();
	int const cliffs = IsometricTileTypeClass::DestroyableCliffs;
	IsometricTileTypeClass::DestroyableCliffs = 40;
	target->IsoTileTypeIndex = 41;
	CheckIs("cliff: destroyable", unit->TechnoClass::MouseOverCell(&cell, false, false), 5);
	gun->Warhead->Fire = true;
	CheckIs("cliff: a fire warhead", unit->TechnoClass::MouseOverCell(&cell, false, false), 1);
	gun->Warhead->Fire = false;
	IsometricTileTypeClass::DestroyableCliffs = cliffs;
	Fresh();
}

void TestTechnoObject()
{
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	Unit * const foe = Vehicle(enemy, 7, 7);
	Unit * const pal = Vehicle(me, 6, 7);
	unit->Chosen = 1;

	CheckIs("object: attack an enemy", unit->TechnoClass::MouseOverObject(foe, false), 5);
	CheckIs("object: the fire error asked once", unit->FireErrorsAsked, 1);
	Check("object: the fire error for the enemy", unit->LastFireTarget == foe);
	CheckIs("object: the fire error with the chosen weapon", unit->LastFireWeapon, 1);
	Check("object: the fire error with range", unit->LastFireRange);
	Check("object: the weapon chosen for the enemy", unit->LastSelectedFor == foe);
	unit->FireError = 5;
	CheckIs("object: an illegal shot at an enemy", unit->TechnoClass::MouseOverObject(foe, false), 0);
	unit->FireError = 0;
	unit->Controllable = false;
	CheckIs("object: not controllable, out of range", unit->TechnoClass::MouseOverObject(foe, false), 0);
	Check("object: range to the enemy", unit->LastCloseEnoughTarget == foe);
	CheckIs("object: range with the chosen weapon", unit->LastCloseEnoughWeapon, 1);
	unit->CloseEnough = true;
	CheckIs("object: not controllable, in range", unit->TechnoClass::MouseOverObject(foe, false), 5);
	unit->CloseEnough = false;
	unit->Controllable = true;
	unit->Armed = false;
	CheckIs("object: unarmed at an enemy", unit->TechnoClass::MouseOverObject(foe, false), 7);
	foe->Selectable = false;
	CheckIs("object: unarmed at an enemy that cannot be selected", unit->TechnoClass::MouseOverObject(foe, false), 0);
	foe->Selectable = true;
	foe->IsSelected = true;
	CheckIs("object: unarmed at a selected enemy", unit->TechnoClass::MouseOverObject(foe, false), 0);
	foe->IsSelected = false;
	foe->BeingWarpedOut = true;
	CheckIs("object: unarmed at an enemy being warped out", unit->TechnoClass::MouseOverObject(foe, false), 0);
	foe->BeingWarpedOut = false;
	unit->Armed = true;
	foe->Type->LegalTarget = false;
	CheckIs("object: not a target", unit->TechnoClass::MouseOverObject(foe, false), 0);
	unit->Disguisable = true;
	CheckIs("object: not a target, a disguise to take", unit->TechnoClass::MouseOverObject(foe, false), 5);
	unit->Disguisable = false;
	foe->Type->LegalTarget = true;
	foe->Height = -20;
	CheckIs("object: under the surface", unit->TechnoClass::MouseOverObject(foe, false), 0);
	foe->Height = 0;

	// Friends.
	CheckIs("friend: select", unit->TechnoClass::MouseOverObject(pal, false), 7);
	unit->Type->AttackFriendlies = true;
	CheckIs("friend: AttackFriendlies", unit->TechnoClass::MouseOverObject(pal, false), 5);
	unit->Type->AttackFriendlies = false;
	unit->Type->AttackCursorOnFriendlies = true;
	CheckIs("friend: AttackCursorOnFriendlies", unit->TechnoClass::MouseOverObject(pal, false), 5);
	WeaponTypeClass * const gun = unit->Weapons[1].WeaponType = Weapon(50);
	gun->Warhead->IvanBomb = true;
	CheckIs("friend: an Ivan bomb, no passengers", unit->TechnoClass::MouseOverObject(pal, false), 5);
	pal->Type->Passengers = 2;
	CheckIs("friend: an Ivan bomb for a transport", unit->TechnoClass::MouseOverObject(pal, false), 7);
	pal->Type->Passengers = 0;
	gun->Warhead->IvanBomb = false;
	unit->Type->AttackCursorOnFriendlies = false;
	gun->Warhead->Sonic = true;
	CheckIs("friend: a sonic warhead, no parasite", unit->TechnoClass::MouseOverObject(pal, false), 7);
	pal->ParasiteEatingMe = foe;
	CheckIs("friend: a sonic warhead at a parasite's host", unit->TechnoClass::MouseOverObject(pal, false), 5);
	pal->ParasiteEatingMe = nullptr;
	gun->Warhead->Sonic = false;
	// LIBRARY Delta6 [Weapon] AttackCursorOnFriendlies=, AttackFriendlies=
	// (Phobos 0.5): the weapon's own over the type's.
	std::strcpy(gun->ID, "D6AFMGUN");
	{
		CCINIClass ini;
		ini.WriteString("D6AFMGUN", "AttackCursorOnFriendlies", "yes");
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Weapon_Type(gun, &ini);
		};
		read(Library::Id::Delta5);
		CheckIs("delta5: the weapon's AttackCursorOnFriendlies not read", unit->TechnoClass::MouseOverObject(pal, false), 7);
		read(Library::Id::Delta6);
		CheckIs("delta6: the weapon's AttackCursorOnFriendlies", unit->TechnoClass::MouseOverObject(pal, false), 5);
		ini.WriteString("D6AFMGUN", "AttackCursorOnFriendlies", "no");
		ini.WriteString("D6AFMGUN", "AttackFriendlies", "no");
		unit->Type->AttackFriendlies = true;
		unit->Type->AttackCursorOnFriendlies = true;
		read(Library::Id::Delta6);
		CheckIs("delta6: the weapon's no over the type's yes", unit->TechnoClass::MouseOverObject(pal, false), 7);
		unit->Type->AttackFriendlies = false;
		unit->Type->AttackCursorOnFriendlies = false;
		Library::Clear();
	}

	// Disguises. UnitClass::IsDisguisedAs (0x746750) is real since wave
	// 13b: the disguise fools this house when it shows this house (or one
	// allied with it, or none), not when it shows the foe's own.
	foe->Disguised = true;
	foe->DisguisedAsHouse = me;
	CheckIs("disguise: fooled", unit->TechnoClass::MouseOverObject(foe, false), 0);
	world->Rules.AttackCursorOnDisguise = true;
	CheckIs("disguise: AttackCursorOnDisguise", unit->TechnoClass::MouseOverObject(foe, false), 5);
	world->Rules.AttackCursorOnDisguise = false;
	foe->Type->PermaDisguise = true;
	CheckIs("disguise: PermaDisguise", unit->TechnoClass::MouseOverObject(foe, false), 5);
	foe->Type->PermaDisguise = false;
	foe->DisguiseBlinkTimer.Start(10);
	CheckIs("disguise: blinking", unit->TechnoClass::MouseOverObject(foe, false), 5);
	foe->DisguiseBlinkTimer = CDTimerClass{};
	unit->Type->AttackFriendlies = true;
	CheckIs("disguise: fooled, AttackFriendlies", unit->TechnoClass::MouseOverObject(foe, false), 5);
	unit->Type->AttackFriendlies = false;
	foe->DisguisedAsHouse = nullptr;
	CheckIs("disguise: no disguise house", unit->TechnoClass::MouseOverObject(foe, false), 0);
	unit->Disguisable = true;
	CheckIs("disguise: no disguise house, a disguise to take", unit->TechnoClass::MouseOverObject(foe, false), 5);
	unit->Disguisable = false;
	foe->Disguised = false;

	// Keys.
	Keys(false, false, true);
	CheckIs("keys: force select: toggle", unit->TechnoClass::MouseOverObject(pal, false), 8);
	CheckIs("keys: force select ignored", unit->TechnoClass::MouseOverObject(pal, true), 7);
	unit->Spawned = true;
	CheckIs("keys: force select, spawned", unit->TechnoClass::MouseOverObject(pal, false), 7);
	unit->Spawned = false;
	me->IsHumanPlayer = false;
	CheckIs("keys: force select, not the player's", unit->TechnoClass::MouseOverObject(pal, false), 7);
	me->IsHumanPlayer = true;
	Keys(false, true, true);
	CheckIs("keys: force select drops force fire", unit->TechnoClass::MouseOverObject(pal, false), 7);
	Keys(false, true, false);
	CheckIs("keys: force fire at a friend", unit->TechnoClass::MouseOverObject(pal, false), 5);
	Keys(true, true, false);
	CheckIs("keys: force fire and move at a friend: guard", unit->TechnoClass::MouseOverObject(pal, false), 0x1A);
	Keys(true, false, false);
	CheckIs("keys: force move at an enemy", unit->TechnoClass::MouseOverObject(foe, false), 1);
	Keys(false, false, false);

	// Being warped out: selecting only.
	unit->BeingWarpedOut = true;
	CheckIs("warped: a friend", unit->TechnoClass::MouseOverObject(pal, false), 7);
	CheckIs("warped: armed at an enemy", unit->TechnoClass::MouseOverObject(foe, false), 0);
	unit->Armed = false;
	CheckIs("warped: unarmed at an enemy", unit->TechnoClass::MouseOverObject(foe, false), 7);
	unit->Armed = true;
	pal->IsSelected = true;
	CheckIs("warped: a selected friend", unit->TechnoClass::MouseOverObject(pal, false), 0);
	pal->IsSelected = false;
	pal->Selectable = false;
	CheckIs("warped: a friend that cannot be selected", unit->TechnoClass::MouseOverObject(pal, false), 0);
	pal->Selectable = true;
	unit->Spawned = true;
	unit->IsOwnedByCurrentPlayer = true;
	CheckIs("warped: the player's spawn", unit->TechnoClass::MouseOverObject(pal, false), 0);
	unit->BeingWarpedOut = false;
	CheckIs("tail: the player's spawn", unit->TechnoClass::MouseOverObject(pal, false), 0);
	unit->Spawned = false;
	unit->IsOwnedByCurrentPlayer = false;

	unit->Berzerk = true;
	CheckIs("object: berzerk", unit->TechnoClass::MouseOverObject(foe, false), 0);
	unit->Berzerk = false;
	unit->DirectRockerLinkedUnit = pal;
	CheckIs("object: rocked", unit->TechnoClass::MouseOverObject(foe, false), 0);
	unit->DirectRockerLinkedUnit = nullptr;
	CheckIs("object: none", unit->TechnoClass::MouseOverObject(nullptr, false), 0);

	// Itself, alone.
	{
		ObjectClass * alone[1] = {unit};
		LentArray<ObjectClass *> selection(ObjectClass::CurrentObjects, alone, 1);
		CheckIs("self: deploy", unit->TechnoClass::MouseOverObject(unit, false), 4);
		BombClass * const bomb = new BombClass; // never deleted
		bomb->OwnerHouse = me;
		bomb->DeathBomb = 1;
		unit->AttachedBomb = bomb;
		world->Rules.CanDetonateDeathBomb = true;
		CheckIs("self: a death bomb to detonate", unit->TechnoClass::MouseOverObject(unit, false), 0x37);
		world->Rules.CanDetonateDeathBomb = false;
		world->Rules.CanDetonateTimeBomb = true;
		CheckIs("self: a death bomb, time bombs only", unit->TechnoClass::MouseOverObject(unit, false), 4);
		bomb->DeathBomb = 0;
		CheckIs("self: a time bomb to detonate", unit->TechnoClass::MouseOverObject(unit, false), 0x37);
		bomb->OwnerHouse = enemy;
		CheckIs("self: an enemy's bomb", unit->TechnoClass::MouseOverObject(unit, false), 4);
		unit->AttachedBomb = nullptr;
		world->Rules.CanDetonateTimeBomb = false;
	}
	{
		ObjectClass * two[2] = {unit, pal};
		LentArray<ObjectClass *> selection(ObjectClass::CurrentObjects, two, 2);
		CheckIs("self: not alone", unit->TechnoClass::MouseOverObject(unit, false), 7);
	}

	// A soldier that infiltrates.
	Soldier * const spy = Infantry(me, 5, 6);
	spy->Type->Infiltrate = true;
	spy->Armed = false;
	spy->FireError = 5;
	FakeBuilding * const lab = Structure(enemy, 8, 8);
	CheckIs("spy: a building it cannot take", spy->TechnoClass::MouseOverObject(lab, false), 7);
	lab->Type->Capturable = true;
	CheckIs("spy: a capturable building", spy->TechnoClass::MouseOverObject(lab, false), 5);
	spy->Type->Agent = true;
	CheckIs("agent: a capturable building", spy->TechnoClass::MouseOverObject(lab, false), 7);
	lab->Type->Spyable = true;
	CheckIs("agent: a spyable building", spy->TechnoClass::MouseOverObject(lab, false), 5);
	spy->Type->Agent = false;
	lab->Type->Capturable = false;
	CheckIs("spy: a spyable building", spy->TechnoClass::MouseOverObject(lab, false), 7);
	spy->Type->C4 = true;
	lab->Type->CanC4 = true;
	CheckIs("spy: C4", spy->TechnoClass::MouseOverObject(lab, false), 5);
	spy->Type->Infiltrate = false;
	CheckIs("soldier: unarmed, not an infiltrator", spy->TechnoClass::MouseOverObject(lab, false), 7);
}

void TestFoot()
{
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	unit->Weapons[0].WeaponType = nullptr;
	CellStruct const cell{6, 6};
	CheckIs("foot cell: mapped", unit->FootClass::MouseOverCell(&cell, false, false), 1);
	world->At(6, 6).AltFlags = 0;
	CheckIs("foot cell: shrouded", unit->FootClass::MouseOverCell(&cell, false, false), 2);
	unit->Type->MoveToShroud = true;
	CheckIs("foot cell: shrouded, MoveToShroud", unit->FootClass::MouseOverCell(&cell, false, false), 1);
	unit->unknown_bool_43A = true;
	CheckIs("foot cell: shrouded, patrol stays", unit->FootClass::MouseOverCell(&cell, false, false), 0x33);
	unit->unknown_bool_43A = false;
	unit->Weapons[0].WeaponType = Weapon(50);
	Keys(false, true, false);
	CheckIs("foot cell: shrouded, attack becomes move", unit->FootClass::MouseOverCell(&cell, false, false), 1);
	CellStruct const corner{0, 0};
	world->At(0, 0).AltFlags = 0;
	CheckIs("foot cell: shrouded attack outside the usable area", unit->FootClass::MouseOverCell(&corner, false, false), 2);
	unit->Type->MoveToShroud = false;
	CheckIs("foot cell: shrouded attack", unit->FootClass::MouseOverCell(&cell, false, false), 2);
	Keys(false, false, false);
	unit->Berzerk = true;
	CheckIs("foot cell: shrouded, none stays", unit->FootClass::MouseOverCell(&cell, false, false), 0);
	unit->Berzerk = false;
	// Over a bridge head the floor is raised by the bridge height (416
	// leptons, four levels): the shroud is read two cells up and left.
	world->At(6, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	CheckIs("foot cell: a bridge head, (4, 4) mapped", unit->FootClass::MouseOverCell(&cell, false, false), 1);
	world->At(4, 4).AltFlags = 0;
	CheckIs("foot cell: a bridge head, (4, 4) shrouded", unit->FootClass::MouseOverCell(&cell, false, false), 2);

	Fresh();
	Unit * const foe = Vehicle(enemy, 7, 7);
	CheckIs("foot object: mapped", unit->FootClass::MouseOverObject(foe, false), 5);
	world->At(7, 7).AltFlags = 0;
	CheckIs("foot object: shrouded", unit->FootClass::MouseOverObject(foe, false), 2);
	unit->Type->MoveToShroud = true;
	CheckIs("foot object: shrouded, MoveToShroud", unit->FootClass::MouseOverObject(foe, false), 1);
	SessionClass::Instance.GameMode = 5;
	CheckIs("foot object: shrouded, not a campaign", unit->FootClass::MouseOverObject(foe, false), 5);
	SessionClass::Instance.GameMode = 0;
	unit->Type->MoveToShroud = false;
	unit->Berzerk = true;
	CheckIs("foot object: shrouded, none stays", unit->FootClass::MouseOverObject(foe, false), 0);
	unit->Berzerk = false;
	if constexpr (Fixes::Enabled) {
		// FIX FootMouseNoObject: the executable asks the null object its
		// position.
		CheckIs("foot object: none", unit->FootClass::MouseOverObject(nullptr, false), 0);
	}
}

void TestUnitCell()
{
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	unit->Weapons[0].WeaponType = nullptr;
	CellStruct const cell{6, 6};
	CellClass & target = world->At(6, 6);
	CheckIs("unit cell: move", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
	me->IsHumanPlayer = false;
	int const asked = unit->OccupiedAsked;
	CheckIs("unit cell: not the player's", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	CheckIs("unit cell: not the player's, nothing asked", unit->OccupiedAsked, asked);
	me->IsHumanPlayer = true;

	// Harvesting.
	target.Land = LandType::Tiberium;
	CheckIs("harvest: ore, not a harvester", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
	unit->Type->Harvester = true;
	CheckIs("harvest: ore, a harvester", unit->UnitClass::MouseOverCell(&cell, false, false), 6);
	target.AltFlags = 0;
	unit->Type->MoveToShroud = true;
	CheckIs("harvest: shrouded ore", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
	unit->Type->MoveToShroud = false;
	target.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	unit->Type->Harvester = false;
	unit->Type->ResourceGatherer = true;
	CheckIs("harvest: ore, a gatherer that delivers nowhere", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
	unit->Type->ResourceDestination = true;
	CheckIs("harvest: ore, a gatherer", unit->UnitClass::MouseOverCell(&cell, false, false), 6);
	unit->Type->ResourceGatherer = false;
	unit->Type->ResourceDestination = false;
	target.Land = LandType::Weeds;
	CheckIs("harvest: weeds, not a weeder", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
	unit->Type->Weeder = true;
	CheckIs("harvest: weeds, a weeder", unit->UnitClass::MouseOverCell(&cell, false, false), 6);
	unit->Type->Weeder = false;
	target.Land = LandType::Clear;

	// Fogged ore and veins.
	{
		OverlayTypeClass * const ore = new OverlayTypeClass;
		ore->Tiberium = true;
		OverlayTypeClass * overlays[1] = {ore};
		LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 1);
		ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
		DynamicVectorClass<FoggedObjectClass *> * const fogs = new DynamicVectorClass<FoggedObjectClass *>; // never deleted
		FoggedObjectClass * const fogged = new FoggedObjectClass;
		fogged->CoveredType = AbstractType::Overlay;
		fogged->unknown_24 = 0;
		fogs->AddItem(fogged);
		target.FoggedObjects = fogs;
		unit->Type->Harvester = true;
		CheckIs("harvest: fogged ore", unit->UnitClass::MouseOverCell(&cell, true, false), 6);
		CheckIs("harvest: fogged ore, fog not checked", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
		unit->Type->Harvester = false;
		target.FoggedObjects = nullptr;
	}
	{
		OverlayTypeClass * const plain = new OverlayTypeClass;
		OverlayTypeClass * overlays[0x7F];
		for (OverlayTypeClass *& overlay : overlays) {
			overlay = plain;
		}
		LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 0x7F);
		DynamicVectorClass<FoggedObjectClass *> * const fogs = new DynamicVectorClass<FoggedObjectClass *>; // never deleted
		FoggedObjectClass * const fogged = new FoggedObjectClass;
		fogged->CoveredType = AbstractType::Overlay;
		fogged->unknown_24 = 0x7E;
		fogs->AddItem(fogged);
		target.FoggedObjects = fogs;
		target.OverlayData = 0x30;
		unit->Type->Weeder = true;
		CheckIs("harvest: fogged veins", unit->UnitClass::MouseOverCell(&cell, true, false), 6);
		target.OverlayData = 0x2F;
		CheckIs("harvest: fogged veins, too little", unit->UnitClass::MouseOverCell(&cell, true, false), 1);
		target.OverlayData = 0x30;
		CheckIs("harvest: fogged veins, fog not checked", unit->UnitClass::MouseOverCell(&cell, false, false), 1);
		unit->Type->Weeder = false;
		target.FoggedObjects = nullptr;
		target.OverlayData = 0;
		ScenarioClass::Instance->SpecialFlags = 0;
	}

	// Tunnels and deploying.
	{
		TubeClass * tubes[1] = {nullptr};
		LentArray<TubeClass *> lent(TubeClass::Array, tubes, 1);
		Tunnel(6, 6);
		CheckIs("tunnel: enter", unit->UnitClass::MouseOverCell(&cell, false, false), 0x23);
		target.Land = LandType::Clear;
		target.TubeIndex = -1;
	}
	unit->Deployed = true;
	CheckIs("deployed: no move", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	unit->Deployed = false;
	unit->Deploying = true;
	CheckIs("deploying: no move", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	unit->Deploying = false;
	unit->Undeploying = true;
	CheckIs("undeploying: no move", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	unit->Undeploying = false;

	// A deployed simple deployer: Deployed has made Move None before its
	// own Move-to-NoMove line, which is never reached.
	unit->Type->IsSimpleDeployer = true;
	unit->Deployed = true;
	CheckIs("deployer: move", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	unit->Weapons[0].WeaponType = Weapon(50);
	unit->Chosen = 1;
	Keys(false, true, false);
	CheckIs("deployer: attack, no DeployFire", unit->UnitClass::MouseOverCell(&cell, false, false), 2);
	unit->Type->DeployFire = true;
	int const before = unit->Close3DAsked;
	CheckIs("deployer: attack, out of range", unit->UnitClass::MouseOverCell(&cell, false, false), 2);
	CheckIs("deployer: range asked", unit->Close3DAsked, before + 1);
	Check("deployer: range to the cell's middle",
		unit->LastClose3D.X == 6 * 256 + 128 && unit->LastClose3D.Y == 6 * 256 + 128 && unit->LastClose3D.Z == 0);
	CheckIs("deployer: range with the weapon chosen for nothing", unit->LastClose3DWeapon, 1);
	Check("deployer: the weapon chosen for nothing", unit->LastSelectedFor == nullptr);
	unit->Close3D = true;
	CheckIs("deployer: attack, in range", unit->UnitClass::MouseOverCell(&cell, false, false), 5);
	unit->Support = false;
	CheckIs("deployer: attack, vt_entry_310 says no", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	unit->Support = true;
	Keys(true, true, false);
	CheckIs("deployer: guard", unit->UnitClass::MouseOverCell(&cell, false, false), 0x1A);
	Keys(false, true, false);
	unit->Close3D = false;
	unit->Type->DeployFire = false;
	unit->Type->IsSimpleDeployer = false;
	unit->Deployed = false;

	CheckIs("attack", unit->UnitClass::MouseOverCell(&cell, false, false), 5);
	unit->Support = false;
	CheckIs("attack, vt_entry_310 says no", unit->UnitClass::MouseOverCell(&cell, false, false), 0);
	unit->Weapons[0].WeaponType = Weapon(-50);
	CheckIs("attack: a healer supports", unit->UnitClass::MouseOverCell(&cell, false, false), 0x3B);
	unit->Support = true;
	Keys(false, false, false);
}

void TestUnitObject()
{
	Fresh();
	Unit * const unit = Vehicle(me, 5, 5);
	Unit * const foe = Vehicle(enemy, 7, 7);
	Unit * const pal = Vehicle(me, 6, 7);
	unit->Chosen = 1;

	Keys(false, false, true);
	CheckIs("unit: toggle select", unit->UnitClass::MouseOverObject(pal, false), 8);
	Keys(false, false, false);
	CheckIs("unit: attack", unit->UnitClass::MouseOverObject(foe, false), 5);
	unit->Support = false;
	CheckIs("unit: attack, vt_entry_310 says no", unit->UnitClass::MouseOverObject(foe, false), 0);
	unit->Support = true;
	foe->Type->Immune = true;
	CheckIs("unit: attack an immune target", unit->UnitClass::MouseOverObject(foe, false), 2);
	foe->Type->Immune = false;
	CheckIs("unit: select a friend", unit->UnitClass::MouseOverObject(pal, false), 7);
	unit->FireError = 5;
	CheckIs("unit: nothing to do at an enemy", unit->UnitClass::MouseOverObject(foe, false), 2);
	unit->Controllable = false;
	CheckIs("unit: nothing to do, not controllable", unit->UnitClass::MouseOverObject(foe, false), 0);
	unit->Controllable = true;
	unit->FireError = 0;

	// Crushing.
	unit->Active = false;
	CheckIs("crush: not crushable", unit->UnitClass::MouseOverObject(foe, false), 7);
	foe->Type->Crushable = true;
	CheckIs("crush: not a crusher", unit->UnitClass::MouseOverObject(foe, false), 7);
	unit->Type->Crusher = true;
	CheckIs("crush: run it over", unit->UnitClass::MouseOverObject(foe, false), 1);
	unit->Type->Crusher = false;
	foe->Type->Crushable = false;
	unit->Active = true;

	// A healer.
	unit->Weapons[0].WeaponType = Weapon(-50);
	CheckIs("healer: an enemy", unit->UnitClass::MouseOverObject(foe, false), 2);
	CheckIs("healer: a healthy friend", unit->UnitClass::MouseOverObject(pal, false), 7);
	pal->Health = 30;
	CheckIs("healer: a hurt friend", unit->UnitClass::MouseOverObject(pal, false), 0x1D);
	pal->Type->NonVehicle = true;
	CheckIs("healer: a hurt friend that is not a vehicle", unit->UnitClass::MouseOverObject(pal, false), 7);
	pal->Type->NonVehicle = false;
	pal->Health = 100;
	unit->Weapons[0].WeaponType = Weapon(50);

	// Entering buildings.
	unit->Armed = false;
	FakeBuilding * const depot = Structure(me, 8, 8);
	unit->Answer = RadioCommand::AnswerPositive;
	CheckIs("enter: an ally's building that takes it", unit->UnitClass::MouseOverObject(depot, false), 3);
	Check("enter: asked whether it may enter", unit->LastCommand == RadioCommand::QueryCanEnter);
	Check("enter: asked the building", unit->LastCommandTarget == depot);
	unit->Type->MovementZone = 9;
	CheckIs("enter: a flyer", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
	// LIBRARY Delta4 (Phobos 0.4): a Fly harvester gets Enter over a
	// refinery that takes it; gamemd's NoEnter otherwise.
	depot->Type->Refinery = true;
	CheckIs("enter: a flyer at a refinery", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
	unit->Type->Harvester = true;
	CheckIs("enter: a Fly harvester at a refinery (gamemd)", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	CheckIs("enter: Delta3, a Fly harvester at a refinery", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	CheckIs("enter: Delta4, a Fly harvester at a refinery: Enter", unit->UnitClass::MouseOverObject(depot, false), 3);
	unit->Answer = RadioCommand::AnswerNegative;
	CheckIs("enter: Delta4, a refinery that will not take it", unit->UnitClass::MouseOverObject(depot, false), 7);
	unit->Answer = RadioCommand::AnswerPositive;
	depot->Type->Refinery = false;
	CheckIs("enter: Delta4, a Fly harvester at another building", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
	unit->Type->Harvester = false;
	depot->Type->Refinery = true;
	CheckIs("enter: Delta4, a flyer at a refinery", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
	depot->Type->Refinery = false;
	Library::Clear();
	unit->Type->MovementZone = 0;
	depot->Type->Grinding = true;
	CheckIs("enter: a grinder", unit->UnitClass::MouseOverObject(depot, false), 0xB);
	depot->Type->Grinding = false;
	unit->Answer = RadioCommand::AnswerNegative;
	CheckIs("enter: refused", unit->UnitClass::MouseOverObject(depot, false), 7);

	FakeBuilding * const repair = Structure(enemy, 9, 8);
	repair->Type->UnitRepair = true;
	unit->Answer = RadioCommand::AnswerPositive;
	CheckIs("repair depot: empty", unit->UnitClass::MouseOverObject(repair, false), 1);
	repair->Passengers.FirstPassenger = pal;
	CheckIs("repair depot: taken", unit->UnitClass::MouseOverObject(repair, false), 7);
	repair->Passengers.FirstPassenger = nullptr;
	unit->Answer = RadioCommand::AnswerNegative;
	CheckIs("repair depot: refused", unit->UnitClass::MouseOverObject(repair, false), 7);

	FakeBuilding * const bunker = Structure(enemy, 9, 9);
	bunker->Type->Bunker = true;
	unit->Answer = RadioCommand::AnswerPositive;
	CheckIs("bunker: empty", unit->UnitClass::MouseOverObject(bunker, false), 1);
	unit->Answer = RadioCommand::AnswerNegative;
	CheckIs("bunker: refused", unit->UnitClass::MouseOverObject(bunker, false), 7);
	unit->Armed = true;

	// Boarding a friend's transport.
	Unit * const bus = Vehicle(me, 6, 6);
	bus->Type->Passengers = 2;
	Wheels * const wheels = new Wheels; // never deleted
	bus->Locomotor = wheels;
	unit->Answer = RadioCommand::AnswerPositive;
	CheckIs("board: room", unit->UnitClass::MouseOverObject(bus, false), 3);
	Check("board: asked the transport", unit->LastCommandTarget == bus);
	unit->Answer = RadioCommand::AnswerNegative;
	CheckIs("board: no room", unit->UnitClass::MouseOverObject(bus, false), 0x1F);
	unit->Answer = RadioCommand::AnswerInvalid;
	CheckIs("board: another answer", unit->UnitClass::MouseOverObject(bus, false), 7);
	wheels->Moving = true;
	int const sent = unit->CommandsSent;
	CheckIs("board: moving", unit->UnitClass::MouseOverObject(bus, false), 0x1F);
	CheckIs("board: moving, nothing asked", unit->CommandsSent, sent);
	unit->Answer = RadioCommand::AnswerPositive;
	// A transport without a locomotor: a COM error in the executable (FIX
	// UnitMouseNoLocomotor).
	if constexpr (Fixes::Enabled) {
		bus->Locomotor = nullptr;
		CheckIs("board: no locomotor", unit->UnitClass::MouseOverObject(bus, false), 3);
		bus->Locomotor = wheels;
	}
	wheels->Moving = false;

	// A deployed simple deployer.
	unit->Type->IsSimpleDeployer = true;
	unit->Deployed = true;
	CheckIs("deployer: attack, no DeployFire", unit->UnitClass::MouseOverObject(foe, false), 2);
	unit->Type->DeployFire = true;
	CheckIs("deployer: attack, out of range", unit->UnitClass::MouseOverObject(foe, false), 2);
	Check("deployer: range to the target", unit->LastCloseEnoughTarget == foe);
	CheckIs("deployer: range with the weapon chosen for nothing", unit->LastCloseEnoughWeapon, 1);
	Check("deployer: the weapon chosen for nothing", unit->LastSelectedFor == nullptr);
	unit->CloseEnough = true;
	CheckIs("deployer: attack, in range", unit->UnitClass::MouseOverObject(foe, false), 5);
	Keys(true, false, false);
	CheckIs("deployer: move", unit->UnitClass::MouseOverObject(foe, false), 2);
	Keys(false, false, false);
	unit->CloseEnough = false;
	unit->Type->DeployFire = false;
	unit->Type->IsSimpleDeployer = false;
	unit->Deployed = false;

	// A disguise with no house.
	unit->FireError = 5;
	foe->Disguised = true;
	foe->Disguise = new OverlayTypeClass;
	CheckIs("disguise: an overlay", unit->UnitClass::MouseOverObject(foe, false), 1);
	foe->Disguise = VehicleType();
	CheckIs("disguise: a vehicle", unit->UnitClass::MouseOverObject(foe, false), 2);
	foe->Disguise = nullptr;
	CheckIs("disguise: none", unit->UnitClass::MouseOverObject(foe, false), 2);
	foe->Disguised = false;
	unit->FireError = 0;

	// Deploying itself.
	ObjectClass * alone[1] = {unit};
	LentArray<ObjectClass *> selection(ObjectClass::CurrentObjects, alone, 1);
	CheckIs("deploy: nothing to deploy", unit->UnitClass::MouseOverObject(unit, false), 2);
	CheckIs("deploy: nothing to deploy, slot 197 not asked", unit->DeployAsked, 0);
	PlanningNodeClass::PlanningModeActive = true;
	unit->Type->IsSimpleDeployer = true;
	CheckIs("deploy: planning", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
	CheckIs("deploy: planning, slot 197 not asked", unit->DeployAsked, 0);
	PlanningNodeClass::PlanningModeActive = false;
	CheckIs("deploy: a simple deployer", unit->UnitClass::MouseOverObject(unit, false), 4);
	CheckIs("deploy: slot 197 asked", unit->DeployAsked, 1);
	unit->CanDeploy = false;
	CheckIs("deploy: a simple deployer that may not", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
	unit->CanDeploy = true;
	unit->Type->IsSimpleDeployer = false;
	unit->Type->DeployFire = true;
	CheckIs("deploy: DeployFire", unit->UnitClass::MouseOverObject(unit, false), 4);
	// LIBRARY Delta6 Deploy.SkipPassengerUnload= (Phobos 0.5): an empty
	// transport that fires on deploying shows that cursor.
	{
		char savedId[sizeof(unit->Type->ID)];
		std::memcpy(savedId, unit->Type->ID, sizeof(savedId));
		std::strcpy(unit->Type->ID, "D6VDMOUSE");
		unit->Type->Passengers = 2;
		CCINIClass ini;
		ini.WriteString("D6VDMOUSE", "Deploy.SkipPassengerUnload", "yes");
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Techno_Type(unit->Type, &ini);
		};
		read(Library::Id::Delta5);
		CheckIs("delta5 skip unload: an empty transport, no deploy", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
		read(Library::Id::Delta6);
		CheckIs("delta6 skip unload: an empty transport's DeployFire", unit->UnitClass::MouseOverObject(unit, false), 4);
		Library::Clear();
		unit->Type->Passengers = 0;
		std::memcpy(unit->Type->ID, savedId, sizeof(savedId));
	}
	unit->Type->DeployFire = false;

	Plot * const plot = new Plot; // never deleted
	unit->Type->DeploysInto = plot;
	Wheels * const own = new Wheels; // never deleted
	unit->Locomotor = own;
	unit->MarkLog.clear();
	int const deployAsked = unit->DeployAsked;
	CheckIs("deploy: into a building that fits", unit->UnitClass::MouseOverObject(unit, false), 4);
	Check("deploy: placement at the vehicle's cell", plot->LastCell.X == 5 && plot->LastCell.Y == 5);
	Check("deploy: placement for no house", plot->LastOwner == nullptr);
	Check("deploy: lifted and put back", unit->MarkLog == "UD");
	Check("deploy: the locomotor's marks too", own->Log == "UD");
	CheckIs("deploy: into a building, slot 197 asked", unit->DeployAsked, deployAsked + 1);
	plot->Fits = false;
	CheckIs("deploy: into a building that does not fit", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
	CheckIs("deploy: does not fit, slot 197 not asked", unit->DeployAsked, deployAsked + 1);
	plot->Fits = true;
	plot->Shape = Foundation::_3x3;
	unit->UnitClass::MouseOverObject(unit, false);
	Check("deploy: a 3x3 corner", plot->LastCell.X == 4 && plot->LastCell.Y == 4);
	plot->Shape = Foundation::_2x3;
	unit->UnitClass::MouseOverObject(unit, false);
	Check("deploy: a 2x3 corner", plot->LastCell.X == 4 && plot->LastCell.Y == 4);
	plot->Shape = Foundation::_2x2;
	unit->UnitClass::MouseOverObject(unit, false);
	Check("deploy: a 2x2 corner", plot->LastCell.X == 5 && plot->LastCell.Y == 5);
	// LIBRARY Delta4 (Phobos 0.4): a vehicle moving with a Teleport-like
	// locomotor, its destination (8, 5) reserved. gamemd's lift clears the
	// reservation (on this computer only); from Delta 4 it is put back.
	{
		Warper * const warp = new Warper; // never deleted
		warp->Rider = unit;
		warp->HeadScripted = true;
		warp->Heading = Centre(8, 5);
		unit->Locomotor = warp;
		for (int library = 0; library < 2; ++library) {
			Library::Clear();
			if (library == 1) {
				Library::Select(Library::Id::Delta4);
			}
			world->At(8, 5).OccupationFlags = 0x20;
			unit->UnitClass::MouseOverObject(unit, false);
			CheckIs(library == 0 ? "deploy, teleporting: gamemd, the destination's bit lost"
								 : "deploy, teleporting: Delta4, the destination's bit kept",
				static_cast<int>(world->At(8, 5).OccupationFlags), library == 0 ? 0 : 0x20);
		}
		Library::Clear();
		world->At(8, 5).OccupationFlags = 0;
		unit->Locomotor = own;
	}
	if constexpr (Fixes::Enabled) {
		unit->Locomotor = nullptr;
		unit->MarkLog.clear();
		CheckIs("deploy: no locomotor", unit->UnitClass::MouseOverObject(unit, false), 4);
		Check("deploy: no locomotor, the vehicle's marks", unit->MarkLog == "UD");
		unit->Locomotor = own;
	}
	unit->Type->DeploysInto = nullptr;

	// Unloading.
	unit->Type->Passengers = 2;
	int const unloadAsked = unit->DeployAsked;
	CheckIs("unload: empty", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
	CheckIs("unload: empty, slot 197 not asked", unit->DeployAsked, unloadAsked);
	Unit * const rider = Vehicle(me, 5, 5);
	rider->Type->SpeedType = 2;
	unit->Passengers.NumPassengers = 1;
	unit->Passengers.FirstPassenger = rider;
	CheckIs("unload: a passenger on clear ground", unit->UnitClass::MouseOverObject(unit, false), 4);
	rider->Type->SpeedType = 5;
	float & cost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[5];
	float const kept = cost;
	cost = 0.0f;
	CheckIs("unload: ground the passenger cannot cross", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
	world->At(5, 5).Land = LandType::Water;
	CheckIs("unload: water the passenger cannot cross", unit->UnitClass::MouseOverObject(unit, false), 4);
	world->At(5, 5).Land = LandType::Clear;
	cost = kept;
	rider->Type->SpeedType = 2;
	unit->Height = 10;
	CheckIs("unload: off the ground", unit->UnitClass::MouseOverObject(unit, false), 0x1E);
	unit->Type->SpeedType = 3;
	CheckIs("unload: off the ground, amphibious", unit->UnitClass::MouseOverObject(unit, false), 4);
	unit->Type->SpeedType = 0;
	unit->OnBridge = true;
	CheckIs("unload: on a bridge", unit->UnitClass::MouseOverObject(unit, false), 4);
	unit->OnBridge = false;
	unit->Height = 0;
	unit->Passengers.NumPassengers = 0;
	unit->Passengers.FirstPassenger = nullptr;
	unit->BunkerLinkedItem = bunker;
	CheckIs("unload: in a bunker", unit->UnitClass::MouseOverObject(unit, false), 4);
	unit->BunkerLinkedItem = nullptr;
	unit->Type->Passengers = 0;
}

// LIBRARY Delta4 (Phobos 0.4): the deploy cursor's lift puts the vehicle
// at the front of its cell's list on one computer only; from Delta 4 the
// order is put back.
void TestCursorOrder()
{
	world->Reset();
	Unit * const vehicle = Vehicle(me, 5, 5);
	Unit * const before = Vehicle(me, 5, 5);
	Unit * const after = Vehicle(me, 5, 5);
	CellClass & cell = world->At(5, 5);
	auto line = [&]() {
		cell.FirstObject = before;
		before->NextObject = vehicle;
		vehicle->NextObject = after;
		after->NextObject = nullptr;
	};
	// gamemd's lift and put-down, as CellClass's lists take them.
	auto lifted = [&]() {
		before->NextObject = after;
		cell.FirstObject = vehicle;
		vehicle->NextObject = before;
	};
	line();
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Delta4::Cursor_Lift(vehicle, true);
	lifted();
	Library::Delta4::Cursor_Lift(vehicle, false);
	Check("delta3: the vehicle left at the front", cell.FirstObject == vehicle && vehicle->NextObject == before
		&& before->NextObject == after && after->NextObject == nullptr);
	line();
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Delta4::Cursor_Lift(vehicle, true);
	lifted();
	Library::Delta4::Cursor_Lift(vehicle, false);
	Check("delta4: the cell's order put back", cell.FirstObject == before && before->NextObject == vehicle
		&& vehicle->NextObject == after && after->NextObject == nullptr);
	// Something else changed meanwhile: left as it is.
	line();
	Library::Delta4::Cursor_Lift(vehicle, true);
	cell.FirstObject = vehicle;
	vehicle->NextObject = after;
	before->NextObject = nullptr;
	Library::Delta4::Cursor_Lift(vehicle, false);
	Check("delta4: another list left alone", cell.FirstObject == vehicle && vehicle->NextObject == after
		&& after->NextObject == nullptr);
	Library::Clear();
	cell.FirstObject = nullptr;
	vehicle->NextObject = nullptr;
	after->NextObject = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	me = new HouseClass;   // never deleted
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

	TestKeys();
	TestFogPicture();
	TestTunnels();
	TestSmallHelpers();
	TestCanDeploy();
	TestTechnoCell();
	TestTechnoObject();
	TestFoot();
	TestUnitCell();
	TestUnitObject();
	TestCursorOrder();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
