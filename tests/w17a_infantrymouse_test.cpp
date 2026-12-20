// InfantryClass::MouseOverObject (wave 17a): the action a soldier's cursor
// offers over an object. Expected values by hand from the disassembly.
// FootClass's answer comes first (TechnoClass's body, real since wave 13a):
// the soldier is scripted as in tests/w13a_mouseover_test.cpp (an enemy it
// may fire at: Attack; a friend: Select; itself, alone: Self_Deploy; the
// force keys), with its armed answer given call by call where a case needs
// TechnoClass to see it armed and this body not. Action names (YRpp):
// None 0, Move 1, NoMove 2, Enter 3, Self_Deploy 4, Attack 5, Select 7,
// ToggleSelect 8, Capture 9, Repair 11, Sabotage 16, GuardArea 26, Heal 27,
// Damage 28, GRepair 29, NoDeploy 30, NoEnter 31, NoGRepair 32,
// AreaAttack 52, IvanBomb 53, NoIvanBomb 54, DisarmBomb 57,
// AttackSupport 59, Demolish 64, Airstrike 71.
// VERIFIES 0x51E3B0
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "planning/planningtokenclass.h"
#include "platform/keyboard.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // the player
HouseClass * enemy = nullptr; // a computer house
HouseClass * houses[2] = {};

// A soldier whose answers to the cursor code's questions are scripted.
struct Soldier : FakeInfantry
{
	bool IsArmed() const override
	{
		if (ArmedAt < ArmedSeq.size()) {
			return ArmedSeq[ArmedAt++] == 'y';
		}
		return Armed;
	}
	bool IsControllable() const override { return Controllable; }
	bool CanBeSelected() const override { return true; }
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++Sent;
		LastCommand = command;
		LastTarget = target;
		return Answer;
	}
	WeaponStruct * GetWeapon(int index) override { return index == 0 || index == 1 ? &Weapons[index] : nullptr; }
	int SelectWeapon(AbstractClass * target) const override
	{
		LastSelectedFor = target;
		return 0;
	}
	bool IsCloseEnough(AbstractClass * target, int weaponIndex) const override
	{
		++CloseAsked;
		LastCloseTarget = target;
		LastCloseWeapon = weaponIndex;
		return CloseEnough;
	}
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		(void)target;
		(void)weaponIndex;
		(void)checkRange;
		return 0;
	}

	bool Armed = true;
	std::string ArmedSeq; // 'y' or 'n' per call while it lasts
	mutable std::size_t ArmedAt = 0;
	bool Controllable = true;
	RadioCommand Answer = RadioCommand::AnswerInvalid;
	int Sent = 0;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	TechnoClass * LastTarget = nullptr;
	WeaponStruct Weapons[2]{};
	mutable AbstractClass * LastSelectedFor = nullptr;
	bool CloseEnough = false;
	mutable int CloseAsked = 0;
	mutable AbstractClass * LastCloseTarget = nullptr;
	mutable int LastCloseWeapon = -9;
};

// A vehicle that may always be selected.
struct Wagon : FakeUnit
{
	bool CanBeSelected() const override { return true; }
};

unsigned char const FootFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object) | static_cast<unsigned char>(AbstractFlag::Foot);
unsigned char const BuildingFlags =
	static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);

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

// The objects live on (never deleted), as in the wave 13a test.
Wagon * Car(HouseClass * owner, int x, int y)
{
	Wagon * const unit = new Wagon;
	UnitTypeClass * const type = new UnitTypeClass;
	type->LegalTarget = true;
	type->Selectable = true;
	type->Strength = 100;
	unit->Type = type;
	unit->Owner = owner;
	unit->AbstractFlags = FootFlags;
	// A standing locomotor: the executable asks a transport's locomotor
	// unchecked (a COM error without one). Never deleted.
	unit->Locomotor = new Motor;
	Place(*unit, Centre(x, y));
	return unit;
}

FakeBuilding * Structure(HouseClass * owner, int x, int y)
{
	FakeBuilding * const building = new FakeBuilding;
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

// The player's soldier at (5, 5): a 50-damage gun, full health.
Soldier * Trooper(HouseClass * owner = nullptr)
{
	Soldier * const soldier = new Soldier;
	soldier->Type = new InfantryTypeClass;
	soldier->Type->LegalTarget = true;
	soldier->Type->Selectable = true;
	soldier->Type->Strength = 100;
	soldier->Owner = owner != nullptr ? owner : me;
	soldier->AbstractFlags = FootFlags;
	Place(*soldier, Centre(5, 5));
	soldier->Weapons[0].WeaponType = Weapon(50);
	// The stand-in locomotor: the executable asks a foot's locomotor
	// unchecked (FootClass::MouseOverObject and the slots under it raise a
	// COM error without one). Never deleted.
	soldier->Locomotor = new StandInLocomotor;
	return soldier;
}

// Bare ground, every cell mapped, no keys; the player's house in control
// in a campaign; yellow at half health, capture at half health.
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
	world->Rules.unknown_double_16F8 = 0.5;
	world->Rules.EngineerCaptureLevel = 0.5f;
	PlanningNodeClass::PlanningModeActive = false;
	Game::IsActive = false;
}

int Ask(Soldier * soldier, ObjectClass const * object, bool ignoreForce = false)
{
	soldier->ArmedAt = 0;
	return soldier->MouseOverObject(object, ignoreForce);
}

void TestStart()
{
	Fresh();
	Soldier * const soldier = Trooper();
	FakeBuilding * const own = Structure(me, 7, 7);
	if constexpr (Fixes::Enabled) {
		// The executable asks the null object for its position (FootClass,
		// 0x4DDED0): it faults; the fix answers TechnoClass's None.
		CheckIs("none: FootClass's answer (fix)", Ask(soldier, nullptr), 0);
	}
	Keys(false, false, true);
	CheckIs("force select: toggle", Ask(soldier, own), 8);
	CheckIs("force select ignored: select", Ask(soldier, own, true), 7);
	Keys(false, false, false);
	CheckIs("a friend: select", Ask(soldier, own), 7);
}

// --- Engineers -------------------------------------------------------------

void TestEngineer()
{
	Fresh();
	Soldier * const engineer = Trooper();
	engineer->Type->Engineer = true;
	FakeBuilding * const foe = Structure(enemy, 8, 8);

	BombClass * const bomb = new BombClass; // never deleted
	foe->AttachedBomb = bomb;
	foe->BombVisible = true;
	CheckIs("engineer: a visible bomb, disarm", Ask(engineer, foe), 57);
	// Library Delta 4 (Phobos 0.4): only with a BombDisarm= weapon, the
	// primary or the secondary.
	{
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		CheckIs("delta4 engineer: no weapon, no disarm cursor", Ask(engineer, foe) != 57, true);
		WeaponTypeClass * const kit = Weapon(1);
		engineer->Weapons[1].WeaponType = kit;
		CheckIs("delta4 engineer: a weapon without BombDisarm=, none", Ask(engineer, foe) != 57, true);
		kit->Warhead->BombDisarm = true;
		CheckIs("delta4 engineer: a secondary BombDisarm= weapon, disarm", Ask(engineer, foe), 57);
		engineer->Weapons[1].WeaponType = nullptr;
		engineer->Weapons[0].WeaponType = kit;
		CheckIs("delta4 engineer: a primary BombDisarm= weapon, disarm", Ask(engineer, foe), 57);
		engineer->Weapons[0].WeaponType = nullptr;
		Library::Clear();
	}
	foe->BombVisible = false;
	CheckIs("engineer: a hidden bomb; Attack becomes NoMove", Ask(engineer, foe), 2);
	foe->AttachedBomb = nullptr;
	engineer->Owner = enemy;
	foe->BombVisible = true;
	foe->AttachedBomb = bomb;
	CheckIs("engineer: not the player's, no disarming", Ask(engineer, foe) != 57, true);
	foe->AttachedBomb = nullptr;
	foe->BombVisible = false;
	engineer->Owner = me;

	// Repairable buildings of the player's.
	FakeBuilding * const own = Structure(me, 8, 8);
	own->Type->Repairable = true;
	CheckIs("repair: full health, GRepair", Ask(engineer, own), 29);
	own->Health = 50;
	CheckIs("repair: at yellow exactly, NoGRepair", Ask(engineer, own), 32);
	own->Type->Grinding = true;
	CheckIs("repair: at yellow, a grinder: Repair", Ask(engineer, own), 11);
	own->Type->Grinding = false;
	own->Health = 100;
	own->Type->Hospital = true;
	CheckIs("repair: a hospital, the engineer healthy", Ask(engineer, own), 29);
	engineer->Health = 40;
	CheckIs("repair: a hospital, the engineer below yellow: Enter", Ask(engineer, own), 3);
	engineer->Health = 100;
	own->Type->Hospital = false;

	// Library Delta 4 (Phobos 0.4): a building that takes the engineer in
	// (here at yellow, the "no repair" level in this world): Enter; Force
	// Move enters one that needs repair.
	engineer->Answer = RadioCommand::AnswerPositive;
	own->Health = 50;
	CheckIs("repair: no repair needed, a building that takes it: gamemd NoGRepair", Ask(engineer, own), 32);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	CheckIs("delta4 repair: no repair needed, a building that takes it: Enter", Ask(engineer, own), 3);
	Check("delta4 repair: asked QueryCanEnter of it", engineer->LastCommand == RadioCommand::QueryCanEnter
		&& engineer->LastTarget == own);
	engineer->Answer = RadioCommand::AnswerNegative;
	CheckIs("delta4 repair: no repair needed, refused: NoGRepair", Ask(engineer, own), 32);
	engineer->Answer = RadioCommand::AnswerPositive;
	own->Health = 100;
	CheckIs("delta4 repair: repair needed: GRepair", Ask(engineer, own), 29);
	Keys(true, false, false);
	CheckIs("delta4 repair: repair needed, Force Move: Enter", Ask(engineer, own), 3);
	engineer->Answer = RadioCommand::AnswerNegative;
	CheckIs("delta4 repair: repair needed, Force Move, refused: GRepair", Ask(engineer, own), 29);
	Keys(false, false, false);
	Library::Clear();
	engineer->Answer = RadioCommand::AnswerInvalid;

	// A bridge repair hut: GRepair when a linked bridge is down, else
	// NoGRepair. Low bridge overlays: 0x4A + 26 is a destroyed section.
	// The bridge tile sets far from the bare ground's tiles.
	int const savedSet = IsometricTileTypeClass::BridgeSet;
	int const savedWood = IsometricTileTypeClass::WoodBridgeSet;
	IsometricTileTypeClass::BridgeSet = 100;
	IsometricTileTypeClass::WoodBridgeSet = 100;
	own->Type->BridgeRepairHut = true;
	CheckIs("hut: no bridge", Ask(engineer, own), 32);
	world->At(9, 8).OverlayTypeIndex = 0x4A + 26;
	CheckIs("hut: a destroyed bridge beside", Ask(engineer, own), 29);
	world->At(9, 8).OverlayTypeIndex = -1;
	IsometricTileTypeClass::BridgeSet = savedSet;
	IsometricTileTypeClass::WoodBridgeSet = savedWood;
	own->Type->BridgeRepairHut = false;

	// An enemy's: captured at or below the capture level, else damaged.
	foe->Type->Repairable = true;
	foe->Type->Capturable = true;
	CheckIs("capture: above the level, Damage", Ask(engineer, foe), 28);
	foe->Health = 50;
	CheckIs("capture: at the level, Capture", Ask(engineer, foe), 9);
	foe->Health = 100;
	foe->Type->Capturable = false;
	CheckIs("enemy repairable, not capturable: on (Attack, NoMove)", Ask(engineer, foe), 2);

	// A passive country's garrisonable building: treated as a friend's.
	foe->Type->CanBeOccupied = true;
	enemy->Type->MultiplayPassive = true;
	CheckIs("passive: GRepair", Ask(engineer, foe), 29);
	enemy->Type->MultiplayPassive = false;
	foe->Type->CanBeOccupied = false;
	foe->Type->Repairable = false;
}

// --- Garrisons, healers, thieves -------------------------------------------

void TestGarrison()
{
	Fresh();
	Soldier * const soldier = Trooper();
	soldier->Type->Occupier = true;
	FakeBuilding * const house = Structure(me, 8, 8);
	house->Type->CanBeOccupied = true;
	house->Type->MaxNumberOccupants = 5;
	CheckIs("garrison: Capture", Ask(soldier, house), 9);
	Keys(false, true, false);
	CheckIs("garrison: force fire keeps out (TechnoClass's Attack)", Ask(soldier, house), 5);
	Keys(false, true, true);
	CheckIs("garrison: force fire with force select held: Capture", Ask(soldier, house), 9);
	Keys(false, false, false);
	CheckIs("garrison: force keys ignored", Ask(soldier, house, true), 9);
}

void TestHealer()
{
	Fresh();
	Soldier * const medic = Trooper();
	medic->Weapons[0].WeaponType = Weapon(-50);
	Wagon * const foe = Car(enemy, 8, 8);
	Soldier * const friendly = Trooper();
	friendly->Location = Centre(6, 6);
	Wagon * const truck = Car(me, 7, 7);

	CheckIs("healer: an enemy, AttackSupport", Ask(medic, foe), 59);
	CheckIs("healer: itself, GuardArea", Ask(medic, medic), 26);
	CheckIs("healer: a healthy soldier, Select", Ask(medic, friendly), 7);
	friendly->Health = 40;
	CheckIs("healer: a soldier below yellow, Heal", Ask(medic, friendly), 27);
	friendly->Health = 50;
	CheckIs("healer: a soldier at yellow, Select", Ask(medic, friendly), 7);
	Keys(true, false, false);
	CheckIs("healer: force move stays Move", Ask(medic, friendly), 1);
	Keys(false, false, false);
	CheckIs("healer: a vehicle, Select", Ask(medic, truck), 7);
	truck->Type->Passengers = 2;
	medic->Answer = RadioCommand::AnswerPositive;
	CheckIs("healer: a transport, on to Enter", Ask(medic, truck), 3);
	me->IsHumanPlayer = false;
	CheckIs("healer: not the player's, on (Select)", Ask(medic, friendly) != 27, true);
	me->IsHumanPlayer = true;
}

void TestThief()
{
	Fresh();
	Soldier * const thief = Trooper();
	thief->Type->VehicleThief = true;
	Wagon * const foe = Car(enemy, 8, 8);
	Wagon * const own = Car(me, 7, 7);
	CheckIs("thief: an enemy vehicle, Capture", Ask(thief, foe), 9);
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::HarvesterImmune);
	CheckIs("thief: harvesters immune, a vehicle not listed: Capture", Ask(thief, foe), 9);
	{
		// The list is compared with the object itself (the quirk).
		UnitTypeClass * listed[2] = {foe->Type, reinterpret_cast<UnitTypeClass *>(foe)};
		LentArray<UnitTypeClass *> harvesters(world->Rules.HarvesterUnit, listed, 1);
		CheckIs("thief: its type listed, still Capture", Ask(thief, foe), 9);
	}
	{
		UnitTypeClass * listed[1] = {reinterpret_cast<UnitTypeClass *>(foe)};
		LentArray<UnitTypeClass *> harvesters(world->Rules.HarvesterUnit, listed, 1);
		CheckIs("thief: the object itself listed, Select", Ask(thief, foe), 7);
	}
	ScenarioClass::Instance->SpecialFlags = 0;
	foe->Type->IsTrain = true;
	CheckIs("thief: a train, Select", Ask(thief, foe), 7);
	foe->Type->IsTrain = false;
	CheckIs("thief: the player's own vehicle, Select", Ask(thief, own), 7);
	foe->Type->NonVehicle = true;
	CheckIs("thief: not a vehicle (IsStrange), Attack", Ask(thief, foe), 5);
}

// --- Buildings to walk into ------------------------------------------------

void TestHospitalArmory()
{
	Fresh();
	Soldier * const soldier = Trooper();
	FakeBuilding * const hospital = Structure(me, 8, 8);
	hospital->Type->Hospital = true;

	CheckIs("hospital: healthy, NoEnter", Ask(soldier, hospital), 31);
	CheckIs("hospital: healthy, not asked", soldier->Sent, 0);
	soldier->Health = 40;
	soldier->Answer = RadioCommand::AnswerPositive;
	CheckIs("hospital: hurt, taken: Enter", Ask(soldier, hospital), 3);
	Check("hospital: asked QueryCanEnter of it", soldier->Sent == 1 && soldier->LastCommand == RadioCommand::QueryCanEnter
		&& soldier->LastTarget == hospital);
	soldier->Answer = RadioCommand::AnswerNegative;
	CheckIs("hospital: refused, NoEnter", Ask(soldier, hospital), 31);
	soldier->Answer = RadioCommand::AnswerInvalid;
	CheckIs("hospital: another answer, Select", Ask(soldier, hospital), 7);
	soldier->Answer = RadioCommand::AnswerPositive;
	Keys(false, true, false);
	CheckIs("hospital: force fire, Attack", Ask(soldier, hospital), 5);
	Keys(false, false, false);
	soldier->Type->Deployer = true;
	soldier->SequenceAnim = Sequence::DeployedIdle;
	int const sent = soldier->Sent;
	CheckIs("hospital: deployed, not asked (Select)", Ask(soldier, hospital), 7);
	CheckIs("hospital: deployed, no command", soldier->Sent, sent);
	soldier->Type->Deployer = false;
	soldier->SequenceAnim = Sequence::Ready;
	soldier->Health = 100;
	hospital->Type->Hospital = false;

	FakeBuilding * const armory = Structure(me, 9, 9);
	armory->Type->Armory = true;
	CheckIs("armory: taken, Enter", Ask(soldier, armory), 3);
	Keys(false, true, false);
	CheckIs("armory: force fire does not keep out", Ask(soldier, armory), 3);
	Keys(false, false, false);
	soldier->Veterancy = VeterancyStruct(2.0f);
	CheckIs("armory: elite, NoEnter", Ask(soldier, armory), 31);
	soldier->Veterancy = VeterancyStruct(0.0f);
	FakeBuilding * const theirs = Structure(enemy, 10, 10);
	theirs->Type->Armory = true;
	CheckIs("armory: an enemy's, Attack", Ask(soldier, theirs), 5);
}

// --- Attack variants -------------------------------------------------------

void TestAttacks()
{
	Fresh();
	Soldier * const soldier = Trooper();
	FakeBuilding * const target = Structure(enemy, 8, 8);
	Wagon * const tank = Car(enemy, 9, 9);

	// C4.
	soldier->Type->C4 = true;
	CheckIs("C4: not CanC4, Attack", Ask(soldier, target), 5);
	target->Type->CanC4 = true;
	CheckIs("C4: Sabotage", Ask(soldier, target), 16);
	target->Type->InvisibleInGame = true;
	CheckIs("C4: InvisibleInGame, Attack", Ask(soldier, target), 5);
	target->Type->InvisibleInGame = false;
	CheckIs("C4: a vehicle, Attack", Ask(soldier, tank), 5);
	soldier->Type->C4 = false;

	// The weapon's cursors.
	WeaponTypeClass * const gun = soldier->Weapons[0].WeaponType;
	gun->SabotageCursor = true;
	CheckIs("sabotage cursor: Demolish", Ask(soldier, target), 64);
	Check("the weapon chosen for the target", soldier->LastSelectedFor == target);
	CheckIs("sabotage cursor: a vehicle, Demolish", Ask(soldier, tank), 64);
	tank->BunkerLinkedItem = target;
	CheckIs("sabotage cursor: a bunkered vehicle, Select", Ask(soldier, tank), 7);
	tank->BunkerLinkedItem = nullptr;
	gun->SabotageCursor = false;
	gun->MigAttackCursor = true;
	CheckIs("MiG cursor: a C4 target, Airstrike", Ask(soldier, target), 71);
	CheckIs("MiG cursor: a vehicle, Attack", Ask(soldier, tank), 5);
	// LIBRARY Delta6 AirstrikeTargets= (Phobos 0.5): by the gun's warhead.
	{
		CCINIClass ini;
		std::strcpy(gun->Warhead->ID, "W17ASTRIKE");
		ini.WriteString("W17ASTRIKE", "AirstrikeTargets", "units");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Warhead_Type(gun->Warhead, &ini);
		CheckIs("delta6, MiG cursor, AirstrikeTargets=units: a vehicle, Airstrike", Ask(soldier, tank), 71);
		CheckIs("delta6, MiG cursor, AirstrikeTargets=units: a C4 target, Attack", Ask(soldier, target), 5);
		Library::Clear();
		gun->Warhead->ID[0] = '\0';
	}
	gun->MigAttackCursor = false;
	target->Type->CanC4 = false;

	// An Ivan.
	soldier->Type->Ivan = true;
	CheckIs("Ivan: not Bombable, NoIvanBomb", Ask(soldier, tank), 54);
	tank->Type->Bombable = true;
	CheckIs("Ivan: Bombable, IvanBomb", Ask(soldier, tank), 53);
	BombClass * const bomb = new BombClass; // never deleted
	tank->AttachedBomb = bomb;
	CheckIs("Ivan: bombed already, NoIvanBomb", Ask(soldier, tank), 54);
	tank->AttachedBomb = nullptr;
	soldier->Type->Ivan = false;

	// Immune: NoMove.
	tank->Type->Immune = true;
	CheckIs("immune: NoMove", Ask(soldier, tank), 2);
	tank->Type->Immune = false;
}

// --- Deployers -------------------------------------------------------------

void TestDeployer()
{
	Fresh();
	Soldier * const soldier = Trooper();
	soldier->Type->Deployer = true;
	soldier->SequenceAnim = Sequence::Deployed;
	Wagon * const foe = Car(enemy, 8, 8);

	Keys(true, false, false);
	CheckIs("deployed: Move, NoMove", Ask(soldier, foe), 2);
	Keys(false, false, false);
	CheckIs("deployed: no DeployFire, NoMove", Ask(soldier, foe), 2);
	soldier->Type->DeployFire = true;
	CheckIs("deployed: out of range, NoMove", Ask(soldier, foe), 2);
	Check("deployed: range asked of the foe with weapon 0", soldier->LastCloseTarget == foe && soldier->LastCloseWeapon == 0);
	soldier->CloseEnough = true;
	CheckIs("deployed: in range, Attack", Ask(soldier, foe), 5);

	ObjectClass * alone[1] = {soldier};
	LentArray<ObjectClass *> selection(ObjectClass::CurrentObjects, alone, 1);
	CheckIs("deployed, itself: an undeploy delay, NoDeploy", Ask(soldier, soldier), 30);
	soldier->Type->UndeployDelay = -1;
	CheckIs("deployed, itself: no delay, Self_Deploy", Ask(soldier, soldier), 4);
	soldier->Weapons[1].WeaponType = Weapon(10);
	soldier->Weapons[1].WeaponType->AreaFire = true;
	CheckIs("deployed, itself: an AreaFire deploy weapon, AreaAttack", Ask(soldier, soldier), 52);
	soldier->Weapons[1].WeaponType = nullptr;
	PlanningNodeClass::PlanningModeActive = true;
	CheckIs("deployed, itself: planning, NoDeploy", Ask(soldier, soldier), 30);
	PlanningNodeClass::PlanningModeActive = false;

	soldier->Type->UndeployDelay = 0;
	soldier->SequenceAnim = Sequence::Undeploy;
	CheckIs("undeploying, itself, a delay: NoDeploy", Ask(soldier, soldier), 30);
	soldier->SequenceAnim = Sequence::Ready;
	CheckIs("standing, itself, a delay: Self_Deploy", Ask(soldier, soldier), 4);

	soldier->Type->Deployer = false;
	CheckIs("not a deployer, itself: NoMove", Ask(soldier, soldier), 2);
	soldier->Controllable = false;
	CheckIs("not a deployer, not controllable: None", Ask(soldier, soldier), 0);
	soldier->Controllable = true;
	PlanningNodeClass::PlanningModeActive = true;
	CheckIs("not a deployer, planning: NoDeploy", Ask(soldier, soldier), 30);
	PlanningNodeClass::PlanningModeActive = false;
}

// --- Transports ------------------------------------------------------------

void TestTransport()
{
	Fresh();
	Soldier * const soldier = Trooper();
	Wagon * const truck = Car(me, 8, 8);
	truck->Type->Passengers = 2;

	soldier->Answer = RadioCommand::AnswerPositive;
	CheckIs("transport: taken, Enter", Ask(soldier, truck), 3);
	Check("transport: asked QueryCanEnter of it", soldier->LastCommand == RadioCommand::QueryCanEnter
		&& soldier->LastTarget == truck);
	soldier->Answer = RadioCommand::AnswerNegative;
	CheckIs("transport: refused, NoEnter", Ask(soldier, truck), 31);
	soldier->Answer = RadioCommand::AnswerInvalid;
	CheckIs("transport: another answer, Select", Ask(soldier, truck), 7);
	soldier->Answer = RadioCommand::AnswerPositive;

	soldier->Type->BalloonHover = true;
	int sent = soldier->Sent;
	CheckIs("transport: a balloon soldier, NoEnter", Ask(soldier, truck), 31);
	CheckIs("transport: a balloon soldier asks nothing", soldier->Sent, sent);
	soldier->Type->BalloonHover = false;

	Motor * const motor = new Motor; // never deleted
	motor->Moving = true;
	truck->Locomotor = motor;
	CheckIs("transport: moving, NoEnter", Ask(soldier, truck), 31);
	motor->Moving = false;
	CheckIs("transport: standing, Enter", Ask(soldier, truck), 3);
	// Without a locomotor: E_POINTER in the executable; FIX
	// InfantryNullLocomotor takes it as standing.
	if constexpr (Fixes::Enabled) {
		truck->Locomotor = nullptr;
		CheckIs("transport: no locomotor, Enter (fix)", Ask(soldier, truck), 3);
		truck->Locomotor = motor;
	}

	TeamTypeClass * const teamType = new TeamTypeClass; // never deleted
	TeamClass * const team = new TeamClass;             // never deleted
	team->Type = teamType;
	truck->Team = team;
	sent = soldier->Sent;
	CheckIs("transport: in a team not Loadable, NoEnter", Ask(soldier, truck), 31);
	CheckIs("transport: the team's not asked", soldier->Sent, sent);
	teamType->Loadable = true;
	CheckIs("transport: in a Loadable team, Enter", Ask(soldier, truck), 3);
	truck->Team = nullptr;

	soldier->Controllable = false;
	CheckIs("transport: not controllable, Select", Ask(soldier, truck), 7);
	soldier->Controllable = true;
	truck->Type->Passengers = 0;
	CheckIs("transport: no room, Select", Ask(soldier, truck), 7);
}

// --- Infiltrators, grinders, the rest ---------------------------------------

void TestInfiltrate()
{
	Fresh();
	Soldier * const spy = Trooper();
	spy->Type->Infiltrate = true;
	spy->Armed = false;
	FakeBuilding * const lab = Structure(enemy, 8, 8);
	static CellStruct footprint[2] = {{0, 0}, {0x7FFF, 0x7FFF}}; // one cell, searched around
	lab->Type->FoundationData = footprint;

	lab->Type->Capturable = true;
	CheckIs("infiltrator: a capturable building, Capture", Ask(spy, lab), 9);
	spy->Type->Agent = true;
	CheckIs("agent: capturable only, NoMove", Ask(spy, lab), 2);
	lab->Type->Spyable = true;
	CheckIs("agent: a spyable building, Capture", Ask(spy, lab), 9);
	spy->Type->Agent = false;
	lab->Type->Capturable = false;
	lab->Type->Spyable = false;

	// Armed for TechnoClass, then asked again here.
	spy->ArmedSeq = "yn";
	CheckIs("infiltrator: unarmed at last, None then NoMove", Ask(spy, lab), 2);
	spy->ArmedSeq = "yyn";
	CheckIs("infiltrator: unarmed the second time, AttackSupport", Ask(spy, lab), 59);
	spy->ArmedSeq = "yyy";
	CheckIs("infiltrator: armed, Attack", Ask(spy, lab), 5);
	spy->Type->Infiltrate = false;
	spy->ArmedSeq = "yn";
	CheckIs("soldier: unarmed here, AttackSupport", Ask(spy, lab), 59);
	spy->ArmedSeq.clear();
}

void TestGrinderAndRest()
{
	Fresh();
	Soldier * const soldier = Trooper();
	FakeBuilding * const grinder = Structure(me, 8, 8);
	grinder->Type->Grinding = true;
	CheckIs("grinder: the player's, Repair", Ask(soldier, grinder), 11);
	FakeBuilding * const theirs = Structure(enemy, 9, 9);
	theirs->Type->Grinding = true;
	soldier->Armed = false;
	CheckIs("grinder: an enemy's, NoEnter", Ask(soldier, theirs), 31);

	// Nothing: NoMove for a soldier that takes orders.
	theirs->Type->Grinding = false;
	theirs->Type->Selectable = false;
	CheckIs("nothing: NoMove", Ask(soldier, theirs), 2);
	soldier->Controllable = false;
	CheckIs("nothing, not controllable: None", Ask(soldier, theirs), 0);
	soldier->Controllable = true;
	me->IsHumanPlayer = false;
	CheckIs("nothing, not the player's: None", Ask(soldier, theirs), 0);
	me->IsHumanPlayer = true;
	soldier->Armed = true;

	// A disguise with no house: NoMove, or Move as an overlay.
	Wagon * const mirage = Car(enemy, 10, 10);
	mirage->Disguised = true;
	mirage->DisguisedAsHouse = nullptr;
	mirage->Disguise = mirage->Type;
	CheckIs("disguise: as a vehicle, NoMove", Ask(soldier, mirage), 2);
	OverlayTypeClass * const rock = new OverlayTypeClass; // never deleted
	mirage->Disguise = rock;
	CheckIs("disguise: as an overlay, Move", Ask(soldier, mirage), 1);
	mirage->DisguisedAsHouse = enemy;
	CheckIs("disguise: with a house, Attack", Ask(soldier, mirage), 5);
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	me->Type = new HouseTypeClass;    // never deleted
	enemy->Type = new HouseTypeClass; // never deleted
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

	TestStart();
	TestEngineer();
	TestGarrison();
	TestHealer();
	TestThief();
	TestHospitalArmory();
	TestAttacks();
	TestDeployer();
	TestTransport();
	TestInfiltrate();
	TestGrinderAndRest();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_infantrymouse: all passed\n");
	return 0;
}
