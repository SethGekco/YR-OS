// VERIFIES 0x6B1AB0 (VectorClass<SlaveControl *> constructor),
// VERIFIES 0x6AF1A0 (SlaveManagerClass constructor),
// VERIFIES 0x6AF4A0 (SlaveManagerClass destructor),
// VERIFIES 0x6B8880 (VectorClass<SpawnControl *> constructor),
// VERIFIES 0x6B6C90 (SpawnManagerClass constructor),
// VERIFIES 0x6B7010 (SpawnManagerClass destructor),
// VERIFIES 0x638A80 (TechnoClass::CreatePlanningToken),
// VERIFIES 0x6F3F40 (TechnoClass::Init, slot 9),
// VERIFIES 0x7178B0 (TechnoTypeClass::GetTurretWeapon),
// VERIFIES 0x70DC70 (TechnoClass::SetCurrentWeaponNumber),
// VERIFIES 0x7353C0 (UnitClass constructor),
// VERIFIES 0x413F80 (AircraftClass::Init, slot 9) and
// VERIFIES 0x413D20 (AircraftClass constructor).
// Expected values worked out by hand from the pseudocode and the
// disassembly.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "parasite/parasiteclass.h"
#include "planning/planningtokenclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "runtime/fixes.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "target/targetindex.h"
#include "temporal/temporalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Types whose CreateObject (slot 35) makes fakes and says for whom; the
// call numbered Refuse (from 1) answers null.
struct SlaveType : InfantryTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Owners.push_back(owner);
		if (static_cast<int>(Owners.size()) == Refuse) {
			return nullptr;
		}
		Made.push_back(new FakeInfantry);
		return Made.back();
	}
	void Drop()
	{
		for (FakeInfantry * one : Made) {
			delete one;
		}
		Made.clear();
		Owners.clear();
	}
	std::vector<FakeInfantry *> Made;
	std::vector<HouseClass *> Owners;
	int Refuse = 0;
};

struct SpawnType : AircraftTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Owners.push_back(owner);
		if (static_cast<int>(Owners.size()) == Refuse) {
			return nullptr;
		}
		Made.push_back(new FakeAircraft);
		return Made.back();
	}
	void Drop()
	{
		for (FakeAircraft * one : Made) {
			delete one;
		}
		Made.clear();
		Owners.clear();
	}
	std::vector<FakeAircraft *> Made;
	std::vector<HouseClass *> Owners;
	int Refuse = 0;
};

template<class T>
bool Listed(DynamicVectorClass<T *> const & list, T const * item)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == item) {
			return true;
		}
	}
	return false;
}

void TestManagers()
{
	bool const savedActive = Game::IsActive;
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass * const savedRules = RulesClass::Instance;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Game::IsActive = false;
	Unsorted::CurrentFrame = 500;

	// The node vectors' own constructors.
	{
		VectorClass<SlaveControl *> none(0, nullptr);
		Check("slave vector: empty", none.Items == nullptr && none.Capacity == 0 && none.IsInitialized && !none.IsAllocated);
		SlaveControl * buffer[2] = {};
		VectorClass<SlaveControl *> borrowed(2, buffer);
		Check("slave vector: the caller's block", borrowed.Items == buffer && borrowed.Capacity == 2 && !borrowed.IsAllocated);
		VectorClass<SlaveControl *> owned(3, nullptr);
		Check("slave vector: its own block", owned.Items != nullptr && owned.Capacity == 3 && owned.IsAllocated);
		VectorClass<SpawnControl *> noSpawns(0, nullptr);
		Check("spawn vector: empty", noSpawns.Items == nullptr && noSpawns.Capacity == 0 && noSpawns.IsInitialized
			&& !noSpawns.IsAllocated);
		SpawnControl * spawnBuffer[2] = {};
		VectorClass<SpawnControl *> borrowedSpawns(2, spawnBuffer);
		Check("spawn vector: the caller's block", borrowedSpawns.Items == spawnBuffer && !borrowedSpawns.IsAllocated);
		VectorClass<SpawnControl *> ownedSpawns(4, nullptr);
		Check("spawn vector: its own block", ownedSpawns.Items != nullptr && ownedSpawns.Capacity == 4 && ownedSpawns.IsAllocated);
	}

	static HouseClass house;
	static SlaveType slaveType;
	static SpawnType spawnType;
	FakeTechno owner;
	owner.Owner = &house;

	// The slave manager.
	{
		int const listed = SlaveManagerClass::Array.Count;
		slaveType.Refuse = 2;
		SlaveManagerClass * const manager = new SlaveManagerClass(&owner, &slaveType, 3, 40, 50);
		Check("slaves: the settings", manager->Owner == &owner && manager->SlaveType == &slaveType && manager->SlaveCount == 3
			&& manager->RegenRate == 40 && manager->ReloadRate == 50);
		Check("slaves: the manager's state", manager->RespawnTimer.StartTime == 500 && manager->RespawnTimer.TimeLeft == 10
			&& manager->State == 0 && manager->LastScanFrame == 0);
		Check("slaves: listed last", SlaveManagerClass::Array.Count == listed + 1
			&& SlaveManagerClass::Array.Items[listed] == manager);
		Check("slaves: made for the owner's house", slaveType.Owners.size() == 3 && slaveType.Owners[0] == &house
			&& slaveType.Owners[2] == &house);
		// A node whose slave could not be made is kept, with no slave.
		Check("slaves: a node each", manager->SlaveNodes.Count == 3 && slaveType.Made.size() == 2);
		if (manager->SlaveNodes.Count == 3 && slaveType.Made.size() == 2) {
			SlaveControl * const first = manager->SlaveNodes.Items[0];
			SlaveControl * const refused = manager->SlaveNodes.Items[1];
			SlaveControl * const last = manager->SlaveNodes.Items[2];
			Check("slaves: the nodes hold them in order", first->Slave == slaveType.Made[0] && refused->Slave == nullptr
				&& last->Slave == slaveType.Made[1]);
			Check("slaves: a node's state and timer", first->State == 0 && first->RespawnTimer.StartTime == 500
				&& first->RespawnTimer.TimeLeft == 0 && refused->RespawnTimer.StartTime == 500
				&& refused->RespawnTimer.TimeLeft == 0);
			Check("slaves: each is put in limbo and told its owner", slaveType.Made[0]->Limbos == 1
				&& slaveType.Made[0]->SlaveOwner == &owner && slaveType.Made[1]->Limbos == 1
				&& slaveType.Made[1]->SlaveOwner == &owner);
		}
		delete manager; // slot 8: the nodes go, the slaves stay
		Check("slaves: the destructor leaves the list", SlaveManagerClass::Array.Count == listed);
		Check("slaves: the slaves are not touched", slaveType.Made[0]->UnInits == 0 && slaveType.Made[0]->SlaveOwner == &owner);
		slaveType.Drop();
		slaveType.Refuse = 0;

		// No slaves asked for: no nodes; a manager that is not listed
		// leaves the others alone.
		SlaveManagerClass * const empty = new SlaveManagerClass(&owner, &slaveType, 0, 1, 2);
		Check("slaves: none", empty->SlaveNodes.Count == 0 && slaveType.Owners.empty()
			&& SlaveManagerClass::Array.Count == listed + 1);
		{
			SlaveManagerClass unlisted;
		}
		Check("slaves: an unlisted manager's destructor", SlaveManagerClass::Array.Count == listed + 1
			&& Listed(SlaveManagerClass::Array, empty));
		delete empty;
		Check("slaves: gone again", SlaveManagerClass::Array.Count == listed);
	}

	// The spawn manager.
	{
		int const listed = SpawnManagerClass::Array.Count;
		spawnType.Refuse = 2;
		rules.DMisl.Type = &spawnType;
		SpawnManagerClass * const manager = new SpawnManagerClass(&owner, &spawnType, 3, 60, 70);
		Check("spawns: the settings", manager->Owner == &owner && manager->SpawnType == &spawnType && manager->SpawnCount == 3
			&& manager->RegenRate == 60 && manager->ReloadRate == 70);
		Check("spawns: the manager's state", manager->UpdateTimer.StartTime == 500 && manager->UpdateTimer.TimeLeft == 20
			&& manager->SpawnTimer.StartTime == 500 && manager->SpawnTimer.TimeLeft == 0 && manager->Target == nullptr
			&& manager->NewTarget == nullptr && manager->Status == 0);
		Check("spawns: listed last", SpawnManagerClass::Array.Count == listed + 1
			&& SpawnManagerClass::Array.Items[listed] == manager);
		// Quirk: a node whose spawn could not be made is not listed.
		Check("spawns: only the made ones have nodes", manager->SpawnedNodes.Count == 2 && spawnType.Made.size() == 2
			&& spawnType.Owners.size() == 3 && spawnType.Owners[1] == &house);
		if (manager->SpawnedNodes.Count == 2 && spawnType.Made.size() == 2) {
			SpawnControl * const first = manager->SpawnedNodes.Items[0];
			SpawnControl * const last = manager->SpawnedNodes.Items[1];
			Check("spawns: the nodes hold them in order", first->Unit == spawnType.Made[0] && last->Unit == spawnType.Made[1]);
			Check("spawns: a node's state and timer", first->Status == 0 && first->SpawnTimer.StartTime == 500
				&& first->SpawnTimer.TimeLeft == 0);
			Check("spawns: one of the rules' rockets is a missile", first->IsSpawnMissile == 1 && last->IsSpawnMissile == 1);
			Check("spawns: each is put in limbo and told its owner", spawnType.Made[0]->Limbos == 1
				&& spawnType.Made[0]->SpawnOwner == &owner && spawnType.Made[1]->SpawnOwner == &owner);
		}
		delete manager; // no game: the spawns are not killed
		Check("spawns: the destructor leaves the list", SpawnManagerClass::Array.Count == listed);
		Check("spawns: outside a game the spawns are left alone", spawnType.Made[0]->UnInits == 0);
		spawnType.Drop();
		spawnType.Refuse = 0;

		// Each rocket of the rules; any other type is no missile.
		for (int which = 0; which < 4; ++which) {
			rules.V3Rocket.Type = which == 0 ? &spawnType : nullptr;
			rules.DMisl.Type = which == 1 ? &spawnType : nullptr;
			rules.CMisl.Type = which == 2 ? &spawnType : nullptr;
			SpawnManagerClass * const one = new SpawnManagerClass(&owner, &spawnType, 1, 0, 0);
			if (one->SpawnedNodes.Count != 1 || one->SpawnedNodes.Items[0]->IsSpawnMissile != (which < 3 ? 1 : 0)) {
				std::printf("FAIL spawns: missile test %d\n", which);
				++failures;
			}
			delete one;
			spawnType.Drop();
		}
		rules.V3Rocket.Type = nullptr;
		rules.DMisl.Type = nullptr;
		rules.CMisl.Type = nullptr;

		// During a game the destructor kills the spawns first (KillNodes):
		// with no nodes that is nothing.
		Game::IsActive = true;
		SpawnManagerClass * const empty = new SpawnManagerClass(&owner, &spawnType, 0, 0, 0);
		Check("spawns: none", empty->SpawnedNodes.Count == 0);
		delete empty;
		Game::IsActive = false;
		Check("spawns: gone again", SpawnManagerClass::Array.Count == listed);
	}

	// LIBRARY Delta6 InitialSpawnsNumber= (Phobos 0.5): 1 of 3 made, the
	// other nodes empty and dead, rebuilt after RegenRate.
	{
		UnitTypeClass & carrierType = *new UnitTypeClass("W9ACARRIER"); // kept
		FakeUnit carrier;
		carrier.Type = &carrierType;
		carrier.Owner = &house;
		CCINIClass keys;
		keys.WriteString("W9ACARRIER", "InitialSpawnsNumber", "1");
		Library::Select(Library::Id::Delta6);
		Library::Delta6::Read_Keys_Techno(&carrierType, &keys);
		SpawnManagerClass * const few = new SpawnManagerClass(&carrier, &spawnType, 3, 60, 70);
		Check("initial spawns: three nodes, one made", few->SpawnedNodes.Count == 3 && spawnType.Made.size() == 1);
		if (few->SpawnedNodes.Count == 3) {
			SpawnControl * const second = few->SpawnedNodes.Items[1];
			Check("initial spawns: the others empty and dead for RegenRate", second->Unit == nullptr
				&& second->Status == SpawnControl::Dead && second->SpawnTimer.TimeLeft == 60
				&& few->SpawnedNodes.Items[0]->Unit != nullptr);
		}
		delete few;
		spawnType.Drop();
		keys.WriteString("W9ACARRIER", "InitialSpawnsNumber", "5");
		Library::Delta6::Read_Keys_Techno(&carrierType, &keys);
		SpawnManagerClass * const full = new SpawnManagerClass(&carrier, &spawnType, 3, 60, 70);
		Check("initial spawns: above SpawnsNumber, full", full->SpawnedNodes.Count == 3 && spawnType.Made.size() == 3);
		delete full;
		spawnType.Drop();
		Library::Clear();
		keys.WriteString("W9ACARRIER", "InitialSpawnsNumber", "1");
		SpawnManagerClass * const before = new SpawnManagerClass(&carrier, &spawnType, 3, 60, 70);
		Check("initial spawns: gamemd, full", before->SpawnedNodes.Count == 3 && spawnType.Made.size() == 3);
		delete before;
		spawnType.Drop();
	}

	// SlaveManagerClass::Killed (0x6B0AE0, pinned in
	// tests/w8u_destructor_test.cpp) now makes its two slot calls for
	// real: a freed slave is handed to the killer's house (slot 245,
	// announced), and with nobody to go to it takes its own health as
	// damage from the rules' C4Warhead (slot 91).
	{
		HouseClass ** const savedHouses = HouseClass::ArrayItems;
		int const savedHouseCount = HouseClass::ArrayCount;
		int const savedInit = Unsorted::ScenarioInit;
		HouseClass::ArrayCount = 0;
		Unsorted::ScenarioInit = 0;
		static WarheadTypeClass c4;
		rules.C4Warhead = &c4;
		static HouseClass killerHouse;
		FakeTechno killer;
		killer.Owner = &killerHouse;
		SlaveManagerClass * const manager = new SlaveManagerClass(&owner, &slaveType, 1, 0, 0);
		FakeInfantry * const slave = slaveType.Made[0];
		slave->InLimbo = false;
		slave->Health = 37;
		Game::IsActive = true;
		manager->Killed(&killer, nullptr);
		Check("killed: the slave is handed to the killer's house", slave->OwningHousesSet == 1
			&& slave->LastOwningHouseSet == &killerHouse && slave->LastOwningHouseAnnounce && slave->DamagesReceived == 0);
		manager->Owner = &owner;
		manager->Killed(nullptr, nullptr);
		Check("killed: nobody to go to, it takes its health as damage", slave->OwningHousesSet == 1
			&& slave->DamagesReceived == 1 && slave->LastDamage == 37 && slave->LastDamageDistance == 0
			&& slave->LastDamageWarhead == &c4 && slave->LastDamageAttacker == nullptr && !slave->LastDamageIgnoredDefenses
			&& !slave->LastDamagePreventedEscape && slave->LastDamageHouse == nullptr);
		Game::IsActive = false;
		delete manager;
		slaveType.Drop();
		rules.C4Warhead = nullptr;
		Unsorted::ScenarioInit = savedInit;
		HouseClass::ArrayItems = savedHouses;
		HouseClass::ArrayCount = savedHouseCount;
	}

	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;
	Game::IsActive = savedActive;
}

void TestInit()
{
	bool const savedActive = Game::IsActive;
	RulesClass * const savedRules = RulesClass::Instance;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Game::IsActive = false;
	static InfantryTypeClass allied, soviet, third;
	rules.AlliedDisguise = &allied;
	rules.SovietDisguise = &soviet;
	rules.ThirdDisguise = &third;

	static HouseClass house, other;
	static SlaveType slaveType;
	static SpawnType spawnType;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon;
	weapon.Warhead = &warhead;
	weapon.Damage = 3;
	static UnitTypeClass type;
	type.TurretAnimData = TurretControl{11, 12, 13, 14, false};
	type.BarrelAnimData = TurretControl{21, 22, 23, 24, false};

	// The turret numbers by weapon.
	for (int i = 0; i < 18; ++i) {
		type.TurretWeapon[i] = 100 + i;
	}
	Check("turret weapon: by index", type.GetTurretWeapon(0) == 100 && type.GetTurretWeapon(17) == 117);
	{
		FakeUnit unit;
		unit.Type = &type;
		unit.SetCurrentWeaponNumber(3);
		Check("weapon number: picked", unit.CurrentWeaponNumber == 3 && unit.CurrentTurretNumber == 103);
		unit.SetCurrentWeaponNumber(17);
		Check("weapon number: the last", unit.CurrentWeaponNumber == 17 && unit.CurrentTurretNumber == 117);
		unit.SetCurrentWeaponNumber(18);
		Check("weapon number: past the end is weapon 0", unit.CurrentWeaponNumber == 0 && unit.CurrentTurretNumber == 100);
		unit.SetCurrentWeaponNumber(5);
		unit.SetCurrentWeaponNumber(-1);
		Check("weapon number: negative is weapon 0", unit.CurrentWeaponNumber == 0 && unit.CurrentTurretNumber == 100);
		type.IsChargeTurret = true;
		unit.SetCurrentWeaponNumber(4);
		Check("weapon number: not for a charge turret", unit.CurrentWeaponNumber == 0 && unit.CurrentTurretNumber == 100);
		type.IsChargeTurret = false;
	}

	// Without a type: only the owner flag.
	{
		FakeFoot bare;
		bare.Owner = &house;
		HouseClass::CurrentPlayer = &house;
		bare.IsTurretRotateSoundPlaying = 0; // the constructor's 1 put aside
		bare.TechnoClass::Init();
		Check("init: the player's own", bare.IsOwnedByCurrentPlayer && bare.PlanningToken == nullptr
			&& bare.IsTurretRotateSoundPlaying == 0);
		HouseClass::CurrentPlayer = &other;
		bare.TechnoClass::Init();
		Check("init: another house's", !bare.IsOwnedByCurrentPlayer);
		bare.Owner = nullptr;
		bare.IsOwnedByCurrentPlayer = true;
		bare.TechnoClass::Init();
		Check("init: without an owner the flag is left alone", bare.IsOwnedByCurrentPlayer);
	}

	// A plain type: a planning token, the recoil settings, the two turret
	// words; nothing else.
	{
		int const tokens = PlanningTokenClass::Array.Count;
		FakeUnit unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.TurretIsRotating = 7;
		unit.IsTurretRotateSoundPlaying = 0;
		unit.TechnoClass::Init();
		Check("init: a planning token of its own, listed", unit.PlanningToken != nullptr
			&& unit.PlanningToken->OwnerUnit == &unit && PlanningTokenClass::Array.Count == tokens + 1
			&& PlanningTokenClass::Array.Items[tokens] == unit.PlanningToken);
		PlanningTokenClass * const token = unit.PlanningToken;
		unit.TechnoClass::Init();
		Check("init: a token it has is kept", unit.PlanningToken == token && PlanningTokenClass::Array.Count == tokens + 1);
		Check("init: nothing a plain type does not have", unit.SpawnManager == nullptr && unit.SlaveManager == nullptr
			&& unit.CaptureManager == nullptr && unit.ParasiteImUsing == nullptr && unit.TemporalImUsing == nullptr
			&& unit.Airstrike == nullptr && !unit.Disguised);
		Check("init: the turret recoil is the type's", unit.TurretRecoil.Travel == 11 && unit.TurretRecoil.CompressFrames == 12
			&& unit.TurretRecoil.RecoverFrames == 13 && unit.TurretRecoil.HoldFrames == 14);
		Check("init: the barrel recoil is the type's", unit.BarrelRecoil.Travel == 21 && unit.BarrelRecoil.CompressFrames == 22
			&& unit.BarrelRecoil.RecoverFrames == 23 && unit.BarrelRecoil.HoldFrames == 24);
		Check("init: the turret words", unit.IsTurretRotateSoundPlaying == 1 && unit.TurretIsRotating == 0);
		// CreatePlanningToken by itself replaces the token.
		unit.CreatePlanningToken();
		Check("token: a new one each call", unit.PlanningToken != token && PlanningTokenClass::Array.Count == tokens + 2
			&& PlanningTokenClass::Array.Items[tokens + 1] == unit.PlanningToken);
		// The destructor destroys only the one the unit holds.
		PlanningTokenClass * const kept = unit.PlanningToken;
		unit.PlanningToken = token;
		token->Destroy();
		unit.PlanningToken = kept;
	}

	// The managers and the weapon's gifts.
	{
		type.Spawns = &spawnType;
		type.SpawnsNumber = 2;
		type.SpawnRegenRate = 31;
		type.SpawnReloadRate = 32;
		type.Enslaves = &slaveType;
		type.SlavesNumber = 1;
		type.SlaveRegenRate = 41;
		type.SlaveReloadRate = 42;
		type.Weapon[0].WeaponType = &weapon;
		warhead.MindControl = true;
		warhead.Parasite = true;
		warhead.Temporal = true;
		weapon.InfiniteMindControl = true;
		type.AirstrikeTeam = 1;
		type.CanDisguise = true;
		type.PermaDisguise = true;
		house.SideIndex = 1;
		FakeUnit unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.TechnoClass::Init();
		Check("init: a spawn manager with the type's settings", unit.SpawnManager != nullptr
			&& unit.SpawnManager->Owner == &unit && unit.SpawnManager->SpawnType == &spawnType
			&& unit.SpawnManager->SpawnCount == 2 && unit.SpawnManager->RegenRate == 31
			&& unit.SpawnManager->ReloadRate == 32 && unit.SpawnManager->SpawnedNodes.Count == 2);
		Check("init: a slave manager with the type's settings", unit.SlaveManager != nullptr
			&& unit.SlaveManager->Owner == &unit && unit.SlaveManager->SlaveType == &slaveType
			&& unit.SlaveManager->SlaveCount == 1 && unit.SlaveManager->RegenRate == 41
			&& unit.SlaveManager->ReloadRate == 42 && unit.SlaveManager->SlaveNodes.Count == 1);
		Check("init: a capture manager for the weapon's damage", unit.CaptureManager != nullptr
			&& unit.CaptureManager->Owner == &unit && unit.CaptureManager->MaxControlNodes == 3
			&& unit.CaptureManager->InfiniteMindControl);
		Check("init: a foot gets a parasite", unit.ParasiteImUsing != nullptr && unit.ParasiteImUsing->Owner == &unit);
		Check("init: a temporal weapon warping by the damage", unit.TemporalImUsing != nullptr
			&& unit.TemporalImUsing->Owner == &unit && unit.TemporalImUsing->WarpPerStep == 3);
		Check("init: an air strike", unit.Airstrike != nullptr && unit.Airstrike->Owner == &unit);
		Check("init: disguised as the side's infantry", unit.Disguised && unit.DisguisedAsHouse == &house
			&& unit.Disguise == &soviet);
		delete unit.ParasiteImUsing;
		unit.ParasiteImUsing = nullptr;
		// (The unit's destructor frees the managers, the temporal weapon,
		// the air strike and the token; the slaves and spawns are the
		// test's.)
	}
	slaveType.Drop();
	spawnType.Drop();
	type.Spawns = nullptr;
	type.Enslaves = nullptr;
	type.AirstrikeTeam = 0;
	warhead.MindControl = false;
	warhead.Temporal = false;

	// The other sides; one of the two disguise flags alone does nothing.
	for (int side = 0; side < 3; ++side) {
		house.SideIndex = side == 2 ? 5 : side;
		FakeUnit unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.TechnoClass::Init();
		InfantryTypeClass * const expected = side == 0 ? &allied : side == 1 ? &soviet : &third;
		if (unit.Disguise != expected) {
			std::printf("FAIL init: the disguise of side %d\n", side);
			++failures;
		}
		delete unit.ParasiteImUsing;
		unit.ParasiteImUsing = nullptr;
	}
	type.PermaDisguise = false;
	{
		FakeUnit unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.TechnoClass::Init();
		Check("init: CanDisguise alone is no disguise", !unit.Disguised && unit.Disguise == nullptr);
		delete unit.ParasiteImUsing;
		unit.ParasiteImUsing = nullptr;
	}
	type.CanDisguise = false;

	// A building gets no parasite; an airstrike team of 0 none.
	{
		static BuildingTypeClass buildingType;
		buildingType.Weapon[0].WeaponType = &weapon;
		FakeBuilding building;
		building.Type = &buildingType;
		building.Owner = &house;
		building.TechnoClass::Init();
		Check("init: a building with a parasite weapon", building.PlanningToken != nullptr && building.CaptureManager == nullptr
			&& building.TemporalImUsing == nullptr && building.Airstrike == nullptr);
		buildingType.Weapon[0].WeaponType = nullptr;
	}
	warhead.Parasite = false;
	type.Weapon[0].WeaponType = nullptr;

	HouseClass::CurrentPlayer = savedPlayer;
	RulesClass::Instance = savedRules;
	Game::IsActive = savedActive;
}

ClassID const LegsClass{0x11223344u, 0x5566, 0x7788, {1, 2, 3, 4, 5, 6, 7, 8}};
int legsMade = 0;

long MakeLegs(ClassID const & interfaceId, void ** out)
{
	FakeLocomotion * const legs = new FakeLocomotion;
	++legsMade;
	long const result = legs->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete legs;
	}
	return result;
}

void TestConstructors()
{
	bool const savedActive = Game::IsActive;
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass * const savedRules = RulesClass::Instance;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.FlightLevel = 900;
	Game::IsActive = false;
	Unsorted::CurrentFrame = 640;
	Platform_ClearComClasses();
	Platform_RegisterComClass(LegsClass, MakeLegs);

	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	HouseClass::CurrentPlayer = &house;

	// A vehicle.
	static UnitTypeClass type;
	type.ArrayIndex = 0;
	type.Locomotor = LegsClass;
	type.ROT = 5;
	type.InitialAmmo = -1;
	type.Ammo = 7;
	type.Strength = 300;
	type.Cloakable = true;
	type.TurretWeapon[0] = 4;
	{
		int const units = UnitClass::Array.Count;
		int const indexed = TargetIndex.IndexCount;
		legsMade = 0;
		FakeUnit unit(&type, &house);
		Check("unit: its own fields", unit.Type == &type && unit.CurrentFiringFrame == -1 && unit.FollowerCar == nullptr
			&& unit.FlagHouseIndex == -1 && !unit.IsFollowerCar && !unit.Unloading && !unit.IsHarvesting
			&& !unit.TerrainPalette && unit.unknown_int_6D4 == -1 && unit.DeathFrameCounter == -1
			&& unit.ElectricBolt == nullptr && !unit.Deployed && !unit.Deploying && !unit.Undeploying
			&& unit.NonPassengerCount == 0);
		Check("unit: the owner", unit.Owner == &house);
		Check("unit: listed last", UnitClass::Array.Count == units + 1 && UnitClass::Array.Items[units] == &unit);
		Check("unit: a locomotor of the type's class, linked, one reference", legsMade == 1 && unit.Locomotor != nullptr
			&& LocomotionClass::Of(unit.Locomotor)->LinkedTo == &unit && LocomotionClass::Of(unit.Locomotor)->RefCount == 1);
		Check("unit: both facings turn at the type's ROT", unit.PrimaryFacing.ROT.Raw == 0x0500
			&& unit.SecondaryFacing.ROT.Raw == 0x0500);
		Check("unit: ammo is the type's Ammo when InitialAmmo is -1", unit.Ammo == 7);
		Check("unit: Cloakable and the health", unit.Cloakable && unit.Health == 300 && unit.EstimatedHealth == 300);
		Check("unit: the reload timer is stamped", unit.ReloadTimer.StartTime == 640 && unit.ReloadTimer.TimeLeft == 0);
		Check("unit: the owner counts it", unit.CountedAsOwned);
		Check("unit: Init ran", unit.PlanningToken != nullptr && unit.IsOwnedByCurrentPlayer);
		Check("unit: not a veteran, no weapon picked", !unit.Veterancy.IsVeteran() && unit.CurrentTurretNumber != 4);
		Check("unit: entered in the target index", TargetIndex.IndexCount == indexed + 1);
		TargetIndex.Remove_Index(unit.Fetch_ID());
	}
	{
		// LIBRARY Delta6 (Phobos 0.5) DistributeTargetingFrame=: the
		// targeting timer at 0 to 15 from the scenario's generator (after
		// TechnoClass's own draw) instead of TechnoClass's 45; AIOnly=yes
		// (the default) skips a human player's; the type's key over
		// [General]'s; Delta 5 none.
		static ScenarioClass scenario;
		ScenarioClass * const savedScenario = ScenarioClass::Instance;
		ScenarioClass::Instance = &scenario;
		char savedId[sizeof(type.ID)];
		std::memcpy(savedId, type.ID, sizeof(savedId));
		std::strcpy(type.ID, "W9ADIST");
		struct DistCase
		{
			Library::Id Series;
			bool Human;
			char const * TypeKey;
			bool Spread;
			char const * What;
		};
		for (DistCase const c : {DistCase{Library::Id::Delta5, false, nullptr, false, "delta5 distribute: none"},
				 DistCase{Library::Id::Delta6, false, nullptr, true, "delta6 distribute: 0 to 15"},
				 DistCase{Library::Id::Delta6, true, nullptr, false, "delta6 distribute, AIOnly, a human's: none"},
				 DistCase{Library::Id::Delta6, false, "no", false, "delta6 distribute, the type's no: none"}}) {
			CCINIClass rules;
			rules.WriteString("General", "DistributeTargetingFrame", "yes");
			if (c.TypeKey != nullptr) {
				rules.WriteString("W9ADIST", "DistributeTargetingFrame", c.TypeKey);
			}
			Library::Clear();
			Library::Select(c.Series);
			Library::Read_General(&rules);
			Library::Read_Techno_Type(&type, &rules);
			house.IsHumanPlayer = c.Human;
			scenario.Random = Randomizer(77u);
			Randomizer copy(77u);
			copy.Random(); // TechnoClass's
			int const expected = copy.RandomRanged(0, 15);
			{
				FakeUnit made(&type, &house);
				if (c.Spread) {
					Check(c.What, made.TargetingTimer.StartTime == 640 && made.TargetingTimer.TimeLeft == expected
						&& expected >= 0 && expected <= 15);
				} else {
					Check(c.What, made.TargetingTimer.TimeLeft == 45);
				}
				TargetIndex.Remove_Index(made.Fetch_ID());
			}
		}
		Library::Clear();
		house.IsHumanPlayer = false;
		std::memcpy(type.ID, savedId, sizeof(savedId));
		ScenarioClass::Instance = savedScenario;
	}
	{
		// InitialAmmo given; a veteran by the country's list; a gunner
		// takes weapon 0.
		type.InitialAmmo = 2;
		type.Gunner = true;
		country.VeteranUnits.AddItem(&type);
		FakeUnit unit(&type, &house);
		Check("unit: InitialAmmo", unit.Ammo == 2);
		Check("unit: a veteran by the country's list", unit.Veterancy.IsVeteran());
		Check("unit: a gunner type takes weapon 0", unit.CurrentWeaponNumber == 0 && unit.CurrentTurretNumber == 4);
		country.VeteranUnits.RemoveItem(0);
		type.Gunner = false;
		TargetIndex.Remove_Index(unit.Fetch_ID());
	}
	{
		// An infiltrated war factory: Trainable and not Naval.
		house.WarFactoryInfiltrated = true;
		for (int which = 0; which < 3; ++which) {
			type.Trainable = which != 1;
			type.Naval = which == 2;
			FakeUnit unit(&type, &house);
			if (unit.Veterancy.IsVeteran() != (which == 0)) {
				std::printf("FAIL unit: infiltration case %d\n", which);
				++failures;
			}
			TargetIndex.Remove_Index(unit.Fetch_ID());
		}
		type.Trainable = false;
		type.Naval = false;
		house.WarFactoryInfiltrated = false;
	}
	{
		// Neither type nor owner: no locomotor, Init stops early.
		legsMade = 0;
		FakeUnit bare(nullptr, nullptr);
		Check("unit: bare", bare.Type == nullptr && bare.Owner == nullptr && bare.Locomotor == nullptr && legsMade == 0
			&& bare.PlanningToken == nullptr && !bare.CountedAsOwned && bare.ReloadTimer.StartTime == 640);
		TargetIndex.Remove_Index(bare.Fetch_ID());
		// A class nobody registered: no locomotor with the fixes (the
		// executable raises a COM error: FIX UnitNewNoLocomotor).
		if constexpr (Fixes::Enabled) {
			static UnitTypeClass orphan;
			orphan.ArrayIndex = 0;
			orphan.Locomotor = ClassID{9, 9, 9, {9, 9, 9, 9, 9, 9, 9, 9}};
			FakeUnit legless(&orphan, nullptr);
			Check("unit: an unknown locomotor class", legless.Locomotor == nullptr && legless.PlanningToken != nullptr);
			TargetIndex.Remove_Index(legless.Fetch_ID());
		}
	}

	// An aircraft.
	static AircraftTypeClass planeType;
	planeType.ArrayIndex = 0;
	planeType.Locomotor = LegsClass;
	planeType.ROT = 3;
	planeType.InitialAmmo = -1;
	planeType.Ammo = 6;
	planeType.Strength = 150;
	planeType.FlightLevel = -1;
	{
		int const planes = AircraftClass::Array.Count;
		int const indexed = TargetIndex.IndexCount;
		legsMade = 0;
		FakeAircraft plane(&planeType, &house);
		Check("aircraft: its own fields", plane.Type == &planeType && !plane.ShouldLoseAmmo && !plane.HasPassengers
			&& !plane.IsKamikaze && plane.DockNowHeadingTo == nullptr && !plane.unknown_bool_6D0 && !plane.unknown_bool_6D1
			&& !plane.IsLocked && plane.NumParadropsLeft == 5 && plane.IsCarryallNotLanding
			&& plane.IsReturningFromAttackRun);
		Check("aircraft: listed last", AircraftClass::Array.Count == planes + 1 && AircraftClass::Array.Items[planes] == &plane);
		Check("aircraft: a locomotor, linked, one reference", legsMade == 1 && plane.Locomotor != nullptr
			&& LocomotionClass::Of(plane.Locomotor)->LinkedTo == &plane && LocomotionClass::Of(plane.Locomotor)->RefCount == 1);
		Check("aircraft: Init ran", plane.PlanningToken != nullptr && plane.PrimaryFacing.ROT.Raw == 0x0300
			&& plane.SecondaryFacing.ROT.Raw == 0x0300 && plane.Ammo == 6 && plane.Health == 150
			&& plane.EstimatedHealth == 150 && plane.CountedAsOwned && !plane.Veterancy.IsVeteran());
		Check("aircraft: put at the rules' flight level", plane.Location.Z == 900);
		Check("aircraft: entered in the target index", TargetIndex.IndexCount == indexed + 1);
		TargetIndex.Remove_Index(plane.Fetch_ID());
	}
	{
		// Init by itself: the veteran list, InitialAmmo, the type's own
		// flight level.
		country.VeteranAircraft.AddItem(&planeType);
		planeType.InitialAmmo = 1;
		planeType.FlightLevel = 444;
		FakeAircraft plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		plane.AircraftClass::Init();
		Check("aircraft init: with a type", plane.Veterancy.IsVeteran() && plane.Ammo == 1 && plane.Location.Z == 444
			&& plane.Health == 150 && plane.CountedAsOwned);
		country.VeteranAircraft.RemoveItem(0);
		// (Without a type but with an owner the owner's count reads the
		// null type, in the original as here: not exercised.)
		FakeAircraft bare;
		bare.Health = 77;
		bare.AircraftClass::Init();
		Check("aircraft init: without a type or an owner", bare.Health == 77 && bare.Ammo == -1 && !bare.CountedAsOwned
			&& bare.PlanningToken == nullptr);
		FakeAircraft nobody;
		nobody.Type = &planeType;
		nobody.AircraftClass::Init();
		Check("aircraft init: without an owner", nobody.Health == 150 && !nobody.CountedAsOwned
			&& !nobody.Veterancy.IsVeteran());
	}
	{
		legsMade = 0;
		FakeAircraft bare(nullptr, nullptr);
		Check("aircraft: bare", bare.Type == nullptr && bare.Locomotor == nullptr && legsMade == 0
			&& bare.NumParadropsLeft == 5 && bare.PlanningToken == nullptr);
		TargetIndex.Remove_Index(bare.Fetch_ID());
	}

	Platform_ClearComClasses();
	HouseClass::CurrentPlayer = savedPlayer;
	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	TestManagers();
	TestInit();
	TestConstructors();
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("w9a_managers_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
