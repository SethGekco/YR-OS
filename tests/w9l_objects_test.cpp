// The Init bodies of InfantryClass and BuildingClass and BuildingClass's
// cloak test (wave 9b, lower range).
// VERIFIES 0x517CC0 (InfantryClass::Init, slot 9)
// VERIFIES 0x442C40 (BuildingClass::Init, slot 9)
// VERIFIES 0x457770 (BuildingClass::IsReadyToCloak, slot 168)
// VERIFIES 0x523340 (InfantryClass::WhatAmI)
// VERIFIES 0x5232F0 (InfantryClass::Size)
// VERIFIES 0x51FAF0 (InfantryClass::GetType)
// VERIFIES 0x5220F0 (InfantryClass::GoBerzerk, slot 325)
// VERIFIES 0x521C10 (InfantryClass::Panic, slot 326)
// VERIFIES 0x521C40 (InfantryClass::UnPanic, slot 327)
// VERIFIES 0x521C60 (InfantryClass::PlayIdleAnim, slot 328)
// VERIFIES 0x521B20 (InfantryClass::vt_entry_548, slot 338)
// VERIFIES 0x521B40 (InfantryClass::vt_entry_54C, slot 339)
// VERIFIES 0x522510 (InfantryClass::IsInDeploySequence)
// VERIFIES 0x5224E0 (InfantryClass::IsDeployer)
// VERIFIES 0x522D00 (InfantryClass::QueueHarvest)
// VERIFIES 0x522D20 (InfantryClass::QueueGuard)
// VERIFIES 0x522FC0 (InfantryClass::IsHarvesting)
// VERIFIES 0x46AFB0 (BulletClass::Save, slot 6)
// VERIFIES 0x46B260 (BulletClass::SetWeaponType)
// VERIFIES 0x46B270 (BulletClass::GetWeaponType)
// VERIFIES 0x424C90 (AnimClass::SetAttachedBullet)
// VERIFIES 0x424CA0 (AnimClass::SetOwnerHouse)
// VERIFIES 0x4142F0 (AircraftClass::AddRef)
// VERIFIES 0x414300 (AircraftClass::Release)
// VERIFIES 0x465910 (BuildingTypeClass::CanUseWaypoint, slot 40)
// VERIFIES 0x465920 (BuildingTypeClass::CanAttackMove, slot 41)
//
// Expected values by hand from the pseudocode. The types are Insignificant
// so that HouseClass::AddTracking only flags the object as counted.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<CellClass *> & Cells()
{
	static std::vector<CellClass *> cells(0x40000, nullptr);
	return cells;
}

void Put(CellClass & cell, int x, int y)
{
	cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	Cells()[y * 0x200 + x] = &cell;
}

void TestInfantryInit()
{
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	static InfantryTypeClass type;
	type.Insignificant = true;
	type.Strength = 75;
	type.InitialAmmo = -1;
	type.Ammo = 4;
	type.Cloakable = true;
	type.Trainable = false;
	static InfantryTypeClass other;

	{
		FakeInfantry soldier;
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.Health = 1;
		soldier.InfantryClass::Init();
		Check("infantry Init: the owner counts it", soldier.CountedAsOwned);
		Check("infantry Init: TechnoClass's part ran (a planning token)", soldier.PlanningToken != nullptr);
		Check("infantry Init: health from the type's Strength", soldier.Health == 75 && soldier.EstimatedHealth == 75);
		Check("infantry Init: InitialAmmo -1 takes Ammo", soldier.Ammo == 4);
		Check("infantry Init: Cloakable from the type", soldier.Cloakable);
		Check("infantry Init: a rookie", !soldier.Veterancy.IsVeteran());
	}
	{
		// The country's veteran list.
		country.VeteranInfantry.AddItem(&other);
		country.VeteranInfantry.AddItem(&type);
		type.InitialAmmo = 2;
		type.Cloakable = false;
		FakeInfantry soldier;
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.Cloakable = true;
		soldier.InfantryClass::Init();
		Check("infantry Init: a type of the country's VeteranInfantry starts veteran", soldier.Veterancy.IsVeteran());
		Check("infantry Init: InitialAmmo when it is not -1", soldier.Ammo == 2);
		Check("infantry Init: Cloakable is cleared too", !soldier.Cloakable);
		country.VeteranInfantry.Count = 0;
	}
	{
		// A spy in the barracks: Trainable types only.
		house.BarracksInfiltrated = true;
		FakeInfantry plain;
		plain.Type = &type;
		plain.Owner = &house;
		plain.InfantryClass::Init();
		Check("infantry Init: an infiltrated barracks does not train an untrainable type", !plain.Veterancy.IsVeteran());
		type.Trainable = true;
		FakeInfantry trained;
		trained.Type = &type;
		trained.Owner = &house;
		trained.InfantryClass::Init();
		Check("infantry Init: an infiltrated barracks trains a Trainable type", trained.Veterancy.IsVeteran());
		house.BarracksInfiltrated = false;
		type.Trainable = false;
	}
	{
		// No owner: no tracking, no rank, the type's numbers all the same.
		FakeInfantry stray;
		stray.Type = &type;
		stray.InfantryClass::Init();
		Check("infantry Init: without an owner only the type's numbers", !stray.CountedAsOwned && stray.Health == 75
			&& !stray.Veterancy.IsVeteran());
		// No type and no owner: nothing.
		FakeInfantry bare;
		bare.Health = 9;
		bare.Ammo = 7;
		bare.InfantryClass::Init();
		Check("infantry Init: without a type nothing is set", bare.Health == 9 && bare.Ammo == 7 && bare.PlanningToken == nullptr);
	}
}

void TestBuildingInit()
{
	static HouseTypeClass country;
	country.ArrayIndex = 6;
	static HouseClass house;
	house.Type = &country;
	static UnitTypeClass vehicle;
	static BuildingTypeClass type;
	type.Insignificant = true;
	type.Strength = 500;
	type.InitialAmmo = 3;
	type.Ammo = 9;
	type.ROT = 7;
	int const labs = BuildingClass::SecretLabs.Count;

	{
		FakeBuilding building;
		building.Type = &type;
		building.Owner = &house;
		building.AI_Sellable = true;
		building.OwnerCountryIndex = -1;
		building.BuildingClass::Init();
		Check("building Init: the owner's country index and the tracking", building.OwnerCountryIndex == 6
			&& building.CountedAsOwned);
		Check("building Init: health, ammo and the facing's rate", building.Health == 500 && building.EstimatedHealth == 500
			&& building.Ammo == 3 && building.PrimaryFacing.ROT.Raw == 0x700);
		Check("building Init: no build-up shape clears AI_Sellable", !building.AI_Sellable && !building.HasBuildUp);
		Check("building Init: not a secret lab", BuildingClass::SecretLabs.Count == labs);
		Check("building Init: a rookie", !building.Veterancy.IsVeteran());
	}
	{
		// A type with a build-up shape that may be freed: dropped again.
		type.Buildup = static_cast<SHPStruct *>(::operator new(32));
		type.FreeBuildup = true;
		type.SecretLab = true;
		type.InitialAmmo = -1;
		FakeBuilding building;
		building.Type = &type;
		building.Owner = &house;
		building.AI_Sellable = true;
		building.BuildingClass::Init();
		Check("building Init: a build-up shape sets HasBuildUp and is dropped", building.HasBuildUp && building.AI_Sellable
			&& type.Buildup == nullptr);
		Check("building Init: InitialAmmo -1 takes Ammo", building.Ammo == 9);
		Check("building Init: a SecretLab type joins the list", BuildingClass::SecretLabs.Count == labs + 1
			&& BuildingClass::SecretLabs.Items[labs] == &building);
		BuildingClass::SecretLabs.Count = labs;
		type.FreeBuildup = false;
		type.SecretLab = false;
	}
	{
		// The war factory's spy: Trainable, not Naval, unpacking into a
		// vehicle.
		house.WarFactoryInfiltrated = true;
		type.Trainable = true;
		FakeBuilding fixedOne;
		fixedOne.Type = &type;
		fixedOne.Owner = &house;
		fixedOne.BuildingClass::Init();
		Check("building Init: a building that unpacks into nothing is not trained", !fixedOne.Veterancy.IsVeteran());
		type.UndeploysInto = &vehicle;
		type.Naval = true;
		FakeBuilding naval;
		naval.Type = &type;
		naval.Owner = &house;
		naval.BuildingClass::Init();
		Check("building Init: nor a naval one", !naval.Veterancy.IsVeteran());
		type.Naval = false;
		FakeBuilding deployed;
		deployed.Type = &type;
		deployed.Owner = &house;
		deployed.BuildingClass::Init();
		Check("building Init: a deployed vehicle of an infiltrated war factory starts veteran", deployed.Veterancy.IsVeteran());
		house.WarFactoryInfiltrated = false;
		type.UndeploysInto = nullptr;
		type.Trainable = false;
	}
	{
		FakeBuilding bare;
		bare.Health = 9;
		bare.BuildingClass::Init();
		Check("building Init: without type and owner nothing is set", bare.Health == 9 && !bare.CountedAsOwned
			&& BuildingClass::SecretLabs.Count == labs);
	}
}

void TestBuildingCloak()
{
	static HouseClass house;
	static HouseClass enemy;
	house.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	static BuildingTypeClass type; // the default foundation: one cell
	static UnitTypeClass sensing;
	sensing.Sensors = true;
	static UnitTypeClass blind;
	static InfantryTypeClass scout;
	scout.Sensors = true;
	static CellClass base, corner, beyond;
	Put(base, 20, 20);
	Put(corner, 21, 21);
	Put(beyond, 22, 20);

	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.InLimbo = false;
	building.Location = CoordStruct{20 * 256, 20 * 256, 0};
	Check("the test building stands on one cell", type.GetFoundationWidth() == 1 && type.GetFoundationHeight(false) == 1);

	building.Cloakable = false;
	Check("building cloak: TechnoClass's test comes first", !building.BuildingClass::IsReadyToCloak());
	building.Cloakable = true;
	Check("building cloak: nobody around", building.BuildingClass::IsReadyToCloak());

	{
		FakeUnit watcher;
		watcher.Type = &sensing;
		watcher.Owner = &enemy;
		watcher.Location = CoordStruct{21 * 256 + 128, 21 * 256 + 128, 0};
		corner.FirstObject = &watcher;
		Check("building cloak: a sensing enemy on the ring refuses", !building.BuildingClass::IsReadyToCloak());
		watcher.Owner = &house;
		Check("building cloak: a sensing unit of the same house does not", building.BuildingClass::IsReadyToCloak());
		watcher.Owner = &enemy;
		watcher.Type = &blind;
		Check("building cloak: an enemy without sensors does not", building.BuildingClass::IsReadyToCloak());
		watcher.Type = &sensing;
		corner.FirstObject = nullptr;
		beyond.FirstObject = &watcher;
		Check("building cloak: two cells away is out of reach", building.BuildingClass::IsReadyToCloak());
		beyond.FirstObject = nullptr;
	}
	{
		// On its own cell the building is the nearest techno: the cell's
		// infantry is looked at instead.
		FakeInfantry soldier;
		soldier.Type = &scout;
		soldier.Owner = &enemy;
		soldier.Location = CoordStruct{20 * 256 + 128, 20 * 256 + 128, 0};
		base.FirstObject = &building;
		building.NextObject = &soldier;
		bool const savedActive = Game::IsActive;
		Game::IsActive = false; // the cell's typed lookups answer nothing outside a game
		Check("building cloak: outside a game the cell's infantry is not found", building.BuildingClass::IsReadyToCloak());
		Game::IsActive = true;
		Check("building cloak: sensing infantry inside the foundation refuses", !building.BuildingClass::IsReadyToCloak());
		soldier.Owner = &house;
		Check("building cloak: its own infantry does not", building.BuildingClass::IsReadyToCloak());
		Game::IsActive = savedActive;
		base.FirstObject = nullptr;
		building.NextObject = nullptr;
	}
}

// A stream that keeps what is written to it.
class Sink : public IStream
{
public:
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 1; }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		Bytes += count;
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned long Bytes = 0;
};

void TestSmallSlots()
{
	static InfantryTypeClass type;
	{
		FakeInfantry soldier;
		soldier.Type = &type;
		InfantryClass & infantry = soldier;
		Check("infantry WhatAmI", infantry.WhatAmI() == AbstractType::Infantry);
		Check("infantry Size", infantry.Size() == 0x6F0);
		Check("infantry GetType", infantry.GetType() == &type);

		soldier.GoBerzerk();
		Check("GoBerzerk: PermanentBerzerk", soldier.PermanentBerzerk);

		// Panic: 300 frames unless Fearless or the soldier has ability 13.
		type.Fearless = true;
		soldier.PanicDurationLeft = 7;
		soldier.Panic();
		Check("Panic: not a Fearless type", soldier.PanicDurationLeft == 7);
		soldier.UnPanic();
		Check("UnPanic: nor is its count cleared", soldier.PanicDurationLeft == 7);
		type.Fearless = false;
		soldier.Panic();
		Check("Panic: 300 frames", soldier.PanicDurationLeft == 300);
		soldier.UnPanic();
		Check("UnPanic: the panic ends", soldier.PanicDurationLeft == 0);

		soldier.PlayIdleAnim(1);
		Check("PlayIdleAnim: number 1 is Idle2", soldier.AnimsPlayed == 1 && soldier.LastAnimPlayed == Sequence::Idle2
			&& !soldier.LastAnimForced && !soldier.LastAnimRandomStart);
		soldier.PlayIdleAnim(0);
		soldier.PlayIdleAnim(2);
		Check("PlayIdleAnim: any other is Idle1", soldier.AnimsPlayed == 3 && soldier.LastAnimPlayed == Sequence::Idle1);

		for (Sequence moving : {Sequence::Walk, Sequence::Crawl, Sequence::Swim}) {
			soldier.SequenceAnim = moving;
			soldier.vt_entry_548();
			Check("vt_entry_548: a moving sequence ends", soldier.SequenceAnim == Sequence::Nothing);
		}
		soldier.SequenceAnim = Sequence::Down;
		soldier.vt_entry_548();
		Check("vt_entry_548: any other stays", soldier.SequenceAnim == Sequence::Down);

		soldier.unknown_bool_6E4 = false;
		soldier.vt_entry_54C();
		Check("vt_entry_54C: nothing without the flag", soldier.AnimsPlayed == 3);
		soldier.unknown_bool_6E4 = true;
		soldier.vt_entry_54C();
		Check("vt_entry_54C: the flag starts Deploy and is cleared", !soldier.unknown_bool_6E4 && soldier.AnimsPlayed == 4
			&& soldier.LastAnimPlayed == Sequence::Deploy && !soldier.LastAnimForced);

		bool deployed = true;
		for (Sequence sequence : {Sequence::Deploy, Sequence::Deployed, Sequence::DeployedFire, Sequence::DeployedIdle}) {
			soldier.SequenceAnim = sequence;
			deployed = deployed && soldier.IsInDeploySequence();
		}
		Check("IsInDeploySequence: the four deployed sequences", deployed);
		soldier.SequenceAnim = Sequence::Ready;
		Check("IsInDeploySequence: not Ready", !soldier.IsInDeploySequence());
		type.Deployer = false;
		Check("IsDeployer: no", !soldier.IsDeployer());
		type.Deployer = true;
		Check("IsDeployer: the type's flag", soldier.IsDeployer());
		type.Deployer = false;

		soldier.CurrentMission = Mission::Guard;
		soldier.QueuedMission = Mission::None;
		Check("IsHarvesting: no", !soldier.IsHarvesting());
		soldier.QueueHarvest();
		Check("QueueHarvest: Harvest is queued", soldier.QueuedMission == Mission::Harvest);
		soldier.QueuedMission = Mission::None;
		soldier.CurrentMission = Mission::Harvest;
		soldier.QueueHarvest();
		Check("QueueHarvest: not when it is the current mission", soldier.QueuedMission == Mission::None);
		Check("IsHarvesting: yes", soldier.IsHarvesting());
		soldier.QueueGuard();
		Check("QueueGuard: Guard is queued", soldier.QueuedMission == Mission::Guard);
	}
	{
		TypedFakeBullet bullet;
		Sink sink;
		BulletClass & base = bullet;
		Check("bullet Save: the image goes to the stream", base.Save(&sink, 0) >= 0 && sink.Bytes == 4 + 0x160);
		WeaponTypeClass * const weapon = reinterpret_cast<WeaponTypeClass *>(static_cast<std::uintptr_t>(0x7770));
		Check("bullet GetWeaponType: none at first", bullet.GetWeaponType() == nullptr);
		bullet.SetWeaponType(weapon);
		Check("bullet SetWeaponType / GetWeaponType", bullet.WeaponType == weapon && bullet.GetWeaponType() == weapon);

		FakeAnim anim;
		static HouseClass house;
		anim.SetAttachedBullet(&bullet);
		anim.SetOwnerHouse(&house);
		Check("anim SetAttachedBullet / SetOwnerHouse", anim.AttachedBullet == &bullet && anim.Owner == &house);
		anim.SetAttachedBullet(nullptr);
	}
	{
		FakeAircraft plane;
		AircraftClass & base = plane;
		Check("aircraft AddRef / Release answer 1", base.AddRef() == 1 && base.Release() == 1);
	}
	{
		static BuildingTypeClass building;
		TechnoTypeClass & base = building;
		Check("a building type takes no waypoints and no attack moves", !base.CanUseWaypoint() && !base.CanAttackMove());
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	CellClass ** const savedItems = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = Cells().data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(Cells().size());

	TestInfantryInit();
	TestBuildingInit();
	TestBuildingCloak();
	TestSmallSlots();

	MapClass::Instance.Cells.Items = savedItems;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
