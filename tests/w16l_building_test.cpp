// BuildingClass helpers of wave 16b (lower range).
// VERIFIES 0x4575B0
// VERIFIES 0x449BC0
// VERIFIES 0x4504F0
// VERIFIES 0x4503F0
// VERIFIES 0x450590
// VERIFIES 0x454930
// VERIFIES 0x454730
// VERIFIES 0x4528A0
// VERIFIES 0x458330
// VERIFIES 0x458200
//
// Expected values by hand from the disassembly. The animations are made
// by the converted PlayAnim (0x451890), separately verified; the world is
// the wave 10a one.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "laserdraw/laserdrawclass.h"
#include "object/pointerexpirednotification.h"
#include "radar/radareventclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "trigger/destroyedobjects.h"

#include <cstdio>
#include <cstdlib>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// The animations made since leave AnimClass::Array; those the code has
// not deleted are freed (AnimClass has no converted destructor).
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

AnimTypeClass * typeItems[3];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[3];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

// Three animation types lent to AnimTypeClass's array.
struct Types
{
	Types()
		: Alpha(Named(0, "ALPHA")), Beta(Named(1, "BETA")), Gamma(Named(2, "GAMMA")),
		  OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 3;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass & Alpha;
	AnimTypeClass & Beta;
	AnimTypeClass & Gamma;
	AnimTypeClass ** OldItems;
	int OldCount;
};

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged,
	char const * garrisoned = "")
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
	std::strcpy(data.Garrisoned, garrisoned);
}

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[16];
	static int used = 0;
	if (used == 16) {
		std::printf("FreshType: out of types\n");
		std::abort();
	}
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	return type;
}

// A building that records Sell (slot 104), answers GetFireError (slot
// 240) and Fire (slot 243) as told and fires from a fixed muzzle (slot 44).
class Probe : public FakeBuilding
{
public:
	void Sell(int control) override
	{
		++Sells;
		LastSell = control;
		SoldAtLevel = static_cast<signed char>(UpgradeLevel);
	}
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		++FireErrorAsks;
		LastErrorTarget = target;
		LastErrorWeapon = weaponIndex;
		LastErrorRange = checkRange;
		return FireError;
	}
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		++Fires;
		LastFireTarget = target;
		LastFireWeapon = weaponIndex;
		return Shot;
	}
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		(void)weaponIndex;
		(void)base;
		*result = CoordStruct{100, 200, 300};
		return result;
	}
	int Sells = 0;
	int LastSell = -1;
	int SoldAtLevel = -1;
	int FireErrorAsks = 0;
	AbstractClass * LastErrorTarget = nullptr;
	int LastErrorWeapon = -1;
	bool LastErrorRange = false;
	int FireError = 0;
	int Fires = 0;
	AbstractClass * LastFireTarget = nullptr;
	int LastFireWeapon = -1;
	BulletClass * Shot = nullptr;
};

void Stand(FakeBuilding & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.HasPower = true;
	building.StuffEnabled = true;
}

void Test_SellUpgradesAndSelf()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.Balance = 1000;
	BuildingTypeClass & type = FreshType();
	BuildingTypeClass & first = FreshType();
	BuildingTypeClass & second = FreshType();
	first.Soylent = 300; // a Soylent type refunds that times the country (1.0)
	second.Soylent = 200;
	first.SuperWeapon = -1;
	second.SuperWeapon = -1;
	Probe building;
	Stand(building, type, house);

	// No upgrades: only the sale.
	building.SellUpgradesAndSelf();
	Check("sell: no upgrades, sold once with 1", building.Sells == 1 && building.LastSell == 1 && house.Balance == 1000);

	// Two upgrades: both refunded at full price, last first, then the sale.
	building.Upgrades[0] = &first;
	building.Upgrades[1] = &second;
	building.UpgradeLevel = 2;
	house.RecheckPower = false;
	house.RecheckRadar = false;
	building.SellUpgradesAndSelf();
	Check("sell: both upgrades refunded", house.Balance == 1500);
	Check("sell: the upgrades gone before the sale", building.UpgradeLevel == 0 && building.Upgrades[0] == nullptr
		&& building.Upgrades[1] == nullptr && building.Sells == 2 && building.SoldAtLevel == 0);
	Check("sell: power and radar rechecked", house.RecheckPower && house.RecheckRadar);

	// A level read as a signed byte: 0x80 is negative, nothing refunded.
	house.RecheckPower = false;
	building.UpgradeLevel = 0x80;
	building.SellUpgradesAndSelf();
	Check("sell: a negative level refunds nothing", house.Balance == 1500 && building.Sells == 3
		&& building.UpgradeLevel == 0x80 && !house.RecheckPower);
	building.UpgradeLevel = 0;
	Retire(building);
}

void Test_CanUndeploy()
{
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	Probe building;
	Stand(building, type, house);
	FakeInfantry archive;
	int const oldMode = SessionClass::Instance.GameMode;
	bool const oldRedeploy = SessionClass::Instance.Config.MCVRedeploy;

	// UnitTypeClass is the upper range's; only the pointer's presence is
	// read, so any non-null address stands in.
	int stand = 0;
	UnitTypeClass * const mcv = reinterpret_cast<UnitTypeClass *>(&stand);

	Check("undeploy: nothing to undeploy into", !building.CanUndeploy());
	type.UndeploysInto = mcv;
	Check("undeploy: not a construction yard, yes", building.CanUndeploy());
	type.ConstructionYard = true;

	SessionClass::Instance.GameMode = 1;
	SessionClass::Instance.Config.MCVRedeploy = true;
	building.ArchiveTarget = &archive;
	house.IsHumanPlayer = true;
	building.MindControlledBy = nullptr;
	Check("undeploy: a yard in a skirmish with all conditions", building.CanUndeploy());
	SessionClass::Instance.GameMode = 0;
	Check("undeploy: never in a campaign", !building.CanUndeploy());
	SessionClass::Instance.GameMode = 1;
	building.ArchiveTarget = nullptr;
	Check("undeploy: no ArchiveTarget, no", !building.CanUndeploy());
	building.ArchiveTarget = &archive;
	house.IsHumanPlayer = false;
	house.IsInPlayerControl = true; // counts in a campaign only
	Check("undeploy: a computer owner, no", !building.CanUndeploy());
	house.IsHumanPlayer = true;
	SessionClass::Instance.Config.MCVRedeploy = false;
	Check("undeploy: MCVRedeploy off, no", !building.CanUndeploy());
	SessionClass::Instance.Config.MCVRedeploy = true;
	building.MindControlledBy = &archive;
	Check("undeploy: mind controlled, no", !building.CanUndeploy());
	building.MindControlledBy = nullptr;
	building.ArchiveTarget = nullptr;
	type.UndeploysInto = nullptr;
	type.ConstructionYard = false;
	SessionClass::Instance.GameMode = oldMode;
	SessionClass::Instance.Config.MCVRedeploy = oldRedeploy;
	Retire(building);
}

void Test_DelayedFire()
{
	Types types;
	Cleanup cleanup;
	world.Rules.ConditionYellow = 0.5;
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	type.DelayedFireDelay = 3;
	Probe building;
	Stand(building, type, house);
	Name(type, BuildingAnimSlot::Active, "ALPHA", "ALPHA");
	Name(type, BuildingAnimSlot::Special, "BETA", "GAMMA");
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Active, false, false, 0);
	Check("delayed: the Active animation is there", building.Anims[3] != nullptr);

	// The start: stage, delay and coordinates set, Active gone, Special
	// played (healthy: its Anim name).
	building.StartDelayedFire(1, CoordStruct{2, 77, 88});
	Check("start: stage, delay, coordinates", building.PrismStage == 1 && building.DelayBeforeFiring == 3
		&& Same(building.PrismTargetCoords, CoordStruct{2, 77, 88}));
	Check("start: Active gone, Special played", building.Anims[3] == nullptr && building.Anims[10] != nullptr
		&& building.Anims[10]->Type == &types.Beta);

	// Damaged (health 50 of 100 is not above 0.5): the Damaged name.
	building.Health = 50;
	building.StartDelayedFire(2, CoordStruct{9, 9, 9});
	Check("start: damaged, the Damaged name", building.Anims[10] != nullptr && building.Anims[10]->Type == &types.Gamma
		&& building.PrismStage == 2);
	building.Health = 100;

	// An empty Special name plays nothing.
	building.Anims[10] = nullptr; // the Cleanup frees it
	Name(type, BuildingAnimSlot::Special, "", "");
	building.StartDelayedFire(1, CoordStruct{0, 0, 0});
	Check("start: no Special name, nothing played", building.Anims[10] == nullptr);

	// The countdown: nothing until it reaches 0.
	FakeInfantry target;
	TypedFakeBullet bullet;
	building.Shot = &bullet;
	building.Target = &target;
	building.PrismStage = 1;
	building.DelayBeforeFiring = 2;
	building.PrismTargetCoords = CoordStruct{1, 0, 0}; // weapon 1
	building.UpdateDelayedFire();
	Check("update: counting down", building.DelayBeforeFiring == 1 && building.PrismStage == 1 && building.Fires == 0);

	// Stage 1: weapon PrismTargetCoords.X at the target; three supporting
	// prisms at 50 make (50 * 3 + 100) * 256 / 100 = 640.
	world.Rules.PrismSupportModifier = 50;
	building.SupportingPrisms = 3;
	building.UpdateDelayedFire();
	Check("update: asked with range", building.FireErrorAsks == 1 && building.LastErrorTarget == &target
		&& building.LastErrorWeapon == 1 && building.LastErrorRange);
	Check("update: fired weapon 1", building.Fires == 1 && building.LastFireTarget == &target && building.LastFireWeapon == 1);
	Check("update: the support multiplier", bullet.DamageMultiplier == 640 && building.SupportingPrisms == 0);
	Check("update: stage and delay over", building.PrismStage == 0 && building.DelayBeforeFiring == 0);

	// No support: the bullet keeps its multiplier.
	bullet.DamageMultiplier = 256;
	building.PrismStage = 1;
	building.DelayBeforeFiring = 0; // goes to -1, then to 0
	building.UpdateDelayedFire();
	Check("update: no support, the multiplier stays", building.Fires == 2 && bullet.DamageMultiplier == 256
		&& building.DelayBeforeFiring == 0);

	// A fire error: no shot, the stage ends.
	building.FireError = 4;
	building.PrismStage = 1;
	building.SupportingPrisms = 2;
	building.UpdateDelayedFire();
	Check("update: a fire error, no shot", building.Fires == 2 && building.PrismStage == 0
		&& building.SupportingPrisms == 2);
	building.FireError = 0;

	// No target: nothing asked.
	building.Target = nullptr;
	building.PrismStage = 1;
	building.UpdateDelayedFire();
	Check("update: no target", building.FireErrorAsks == 3 && building.PrismStage == 0);

	// No bullet: the support count stays.
	building.Target = &target;
	building.Shot = nullptr;
	building.PrismStage = 1;
	building.UpdateDelayedFire();
	Check("update: no bullet, support kept", building.Fires == 3 && building.SupportingPrisms == 2 && building.PrismStage == 0);

	// An unknown stage just ends.
	building.PrismStage = 5;
	building.UpdateDelayedFire();
	Check("update: an unknown stage ends", building.PrismStage == 0 && building.Fires == 3);

	// Stage 0 does nothing at all.
	building.DelayBeforeFiring = 7;
	building.UpdateDelayedFire();
	Check("update: no stage, no countdown", building.DelayBeforeFiring == 7);

	// Stage 2: a support beam (FireLaser 0x44ABD0) to the coordinates.
	int const lasers = LaserDrawClass::Array.Count;
	building.PrismStage = 2;
	building.DelayBeforeFiring = 1;
	building.PrismTargetCoords = CoordStruct{1000, 2000, 30};
	building.UpdateDelayedFire();
	Check("update: stage 2 draws a beam", LaserDrawClass::Array.Count == lasers + 1 && building.PrismStage == 0
		&& building.Fires == 3);
	if (LaserDrawClass::Array.Count == lasers + 1) {
		LaserDrawClass * const laser = LaserDrawClass::Array.Items[lasers];
		Check("update: the beam from the muzzle to the coordinates", Same(laser->Source, CoordStruct{100, 200, 300})
			&& Same(laser->Target, CoordStruct{1000, 2000, 30}));
		delete laser;
	}
	building.Target = nullptr;
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	Retire(building);
}

void Test_UpdateOverpowered()
{
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	Probe building;
	Stand(building, type, house);
	FakeInfantry a;
	FakeInfantry b;
	FakeInfantry c;
	FakeInfantry d;
	a.Target = &building;
	b.Target = &building;
	c.Target = &house; // aiming elsewhere
	d.Target = &building;

	// Full power (no drain): one overpowerer on a powered building.
	building.Overpowerers.AddItem(&a);
	building.Overpowerers.AddItem(&c);
	building.UpdateOverpowered();
	Check("overpower: the one aiming elsewhere leaves", building.Overpowerers.Count == 1
		&& building.Overpowerers.Items[0] == &a);
	Check("overpower: one, full power, powered", building.IsOverpowered);

	building.HasPower = false;
	building.UpdateOverpowered();
	Check("overpower: one, unpowered, no", !building.IsOverpowered);
	building.HasPower = true;

	// Low power: drain above output.
	house.PowerOutput = 50;
	house.PowerDrain = 100;
	building.UpdateOverpowered();
	Check("overpower: one, low power, no", !building.IsOverpowered);

	// Three: overpowered whatever the power.
	building.HasPower = false;
	building.Overpowerers.AddItem(&b);
	building.Overpowerers.AddItem(&d);
	building.UpdateOverpowered();
	Check("overpower: three, yes", building.IsOverpowered && building.Overpowerers.Count == 3);

	// None left: no (the flag is written either way).
	a.Target = nullptr;
	b.Target = nullptr;
	d.Target = nullptr;
	house.PowerOutput = 100;
	building.HasPower = true;
	building.UpdateOverpowered();
	Check("overpower: none left, no", building.Overpowerers.Count == 0 && !building.IsOverpowered);
	building.Overpowerers.Clear();
	Retire(building);
}

void Test_PowerAnims()
{
	Types types;
	Cleanup cleanup;
	world.Rules.ConditionYellow = 0.5;
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	Probe building;
	Stand(building, type, house);
	Name(type, BuildingAnimSlot::LowPower, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Active, "BETA", "GAMMA");
	Name(type, BuildingAnimSlot::Special, "GAMMA", "ALPHA");
	Name(type, BuildingAnimSlot::Idle, "ALPHA", "ALPHA");
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)].PoweredSpecial = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Special)].PoweredSpecial = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::SpecialTwo)].PoweredSpecial = true; // no name
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Idle, false, false, 0);
	AnimClass * const idle = building.Anims[18];

	// Power on: the low-power animation goes, every named PoweredSpecial
	// slot plays its Anim.
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::LowPower, false, false, 0);
	building.ShowPowerOnAnims();
	Check("power on: low power gone", building.Anims[19] == nullptr);
	Check("power on: the PoweredSpecial slots", building.Anims[3] != nullptr && building.Anims[3]->Type == &types.Beta
		&& building.Anims[10] != nullptr && building.Anims[10]->Type == &types.Gamma);
	Check("power on: an unnamed slot stays empty, others untouched", building.Anims[11] == nullptr
		&& building.Anims[18] == idle);

	// Power off: low power plays, the PoweredSpecial ones go.
	building.ShowPowerOffAnims();
	Check("power off: the low-power animation", building.Anims[19] != nullptr && building.Anims[19]->Type == &types.Alpha);
	Check("power off: the PoweredSpecial animations gone", building.Anims[3] == nullptr && building.Anims[10] == nullptr);
	Check("power off: others untouched", building.Anims[18] == idle);

	// Damaged: the Damaged names.
	building.Health = 40;
	building.ShowPowerOffAnims();
	Check("power off damaged: the Damaged name", building.Anims[19] != nullptr && building.Anims[19]->Type == &types.Beta);
	building.ShowPowerOnAnims();
	Check("power on damaged: the Damaged names", building.Anims[19] == nullptr && building.Anims[3] != nullptr
		&& building.Anims[3]->Type == &types.Gamma && building.Anims[10] != nullptr
		&& building.Anims[10]->Type == &types.Alpha);

	// No low-power name: nothing played.
	building.Health = 100;
	Name(type, BuildingAnimSlot::LowPower, "", "");
	building.ShowPowerOffAnims();
	Check("power off: no name, nothing", building.Anims[19] == nullptr && building.Anims[3] == nullptr);
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	Retire(building);
}

void Test_GarrisonAnims()
{
	Types types;
	Cleanup cleanup;
	world.Rules.ConditionYellow = 0.5;
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	Probe building;
	Stand(building, type, house);
	Name(type, BuildingAnimSlot::Idle, "ALPHA", "BETA", "GAMMA");
	Name(type, BuildingAnimSlot::Active, "BETA", "GAMMA", "ALPHA");
	Name(type, BuildingAnimSlot::ActiveTwo, "GAMMA", "ALPHA", "");
	Name(type, BuildingAnimSlot::ActiveFour, "ALPHA", "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Special, "ALPHA", "ALPHA", "BETA");
	auto const play = [&](BuildingAnimSlot slot) {
		building.BuildingClass::PlayAnim("ALPHA", slot, false, false, 0);
		return building.Anims[static_cast<int>(slot)];
	};
	play(BuildingAnimSlot::Idle);
	play(BuildingAnimSlot::Active);
	play(BuildingAnimSlot::ActiveTwo);
	AnimClass * const special = play(BuildingAnimSlot::Special);
	auto const typeOf = [&](BuildingAnimSlot slot) {
		AnimClass const * const anim = building.Anims[static_cast<int>(slot)];
		return anim != nullptr ? anim->Type : nullptr;
	};

	// Occupied and healthy: the Garrisoned names; ActiveTwo has none and
	// keeps its animation; ActiveFour has no animation and gets none.
	FakeInfantry occupant;
	building.Occupants.AddItem(&occupant);
	AnimClass * const two = building.Anims[static_cast<int>(BuildingAnimSlot::ActiveTwo)];
	building.UpdateGarrisonAnims();
	Check("garrison: Idle's Garrisoned", typeOf(BuildingAnimSlot::Idle) == &types.Gamma);
	Check("garrison: Active's Garrisoned", typeOf(BuildingAnimSlot::Active) == &types.Alpha
		&& building.Anims[3] != nullptr && !building.IsDamaged);
	Check("garrison: an empty Garrisoned name, nothing", building.Anims[4] == two);
	Check("garrison: no animation, none made", building.Anims[6] == nullptr);
	Check("garrison: other slots untouched", building.Anims[10] == special);

	// Empty: the plain names.
	building.Occupants.Clear();
	building.UpdateGarrisonAnims();
	Check("garrison: empty, the plain names", typeOf(BuildingAnimSlot::Idle) == &types.Alpha
		&& typeOf(BuildingAnimSlot::Active) == &types.Beta && typeOf(BuildingAnimSlot::ActiveTwo) == &types.Gamma);

	// Damaged (and occupied): the Damaged names come first.
	building.Health = 50;
	building.Occupants.AddItem(&occupant);
	building.UpdateGarrisonAnims();
	Check("garrison: damaged, the Damaged names", typeOf(BuildingAnimSlot::Idle) == &types.Beta
		&& typeOf(BuildingAnimSlot::Active) == &types.Gamma && typeOf(BuildingAnimSlot::ActiveTwo) == &types.Alpha
		&& building.IsDamaged);
	building.Occupants.Clear();
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	Retire(building);
}

void Test_GarrisonOwner()
{
	world.Rules.ConditionYellow = 0.5;
	world.Rules.ConditionRed = 0.25;
	// (The side is kept: its destructor announces it to rules this world
	// does not fill. It only leaves SideClass's list at the end.)
	int const sides = SideClass::Array.Count;
	SideClass * const civilianSide = new SideClass("Civilian");
	int const side = SideClass::FindIndex("Civilian");
	HouseTypeClass civilianType;
	civilianType.SideIndex = side;
	HouseTypeClass playerType;
	playerType.SideIndex = side + 1;
	HouseClass player;
	player.Type = &playerType;
	HouseClass civilian;
	civilian.Type = &civilianType;
	HouseClass * houses[2] = {&player, &civilian};
	HouseClass ** const oldItems = HouseClass::ArrayItems;
	int const oldCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;

	BuildingTypeClass & type = FreshType();
	Probe building;
	Stand(building, type, player);
	FakeInfantry occupant;
	occupant.Owner = &player;

	// Only a type of TechLevel -1.
	type.TechLevel = 0;
	building.UpdateGarrisonOwner();
	Check("garrison owner: a buildable type, nothing", building.OwningHousesSet == 0);
	type.TechLevel = -1;

	// Empty and the player's: back to the civilians, not announced.
	building.UpdateGarrisonOwner();
	Check("garrison owner: empty, to the civilians", building.OwningHousesSet == 1
		&& building.LastOwningHouseSet == &civilian && !building.LastOwningHouseAnnounce);
	// Occupied and the player's: nothing.
	building.Occupants.AddItem(&occupant);
	building.UpdateGarrisonOwner();
	Check("garrison owner: occupied and the player's, nothing", building.OwningHousesSet == 1);
	// Occupied and the civilians': to the first occupant's owner.
	building.Owner = &civilian;
	building.UpdateGarrisonOwner();
	Check("garrison owner: occupied, to the occupant's owner", building.OwningHousesSet == 2
		&& building.LastOwningHouseSet == &player && !building.LastOwningHouseAnnounce);
	// Empty and the civilians': nothing.
	building.Occupants.Clear();
	building.UpdateGarrisonOwner();
	Check("garrison owner: empty and the civilians', nothing", building.OwningHousesSet == 2);

	// No civilian house: an empty building goes to nobody (null).
	HouseClass::ArrayCount = 1;
	building.Owner = &player;
	building.UpdateGarrisonOwner();
	Check("garrison owner: no civilian house, to null", building.OwningHousesSet == 3
		&& building.LastOwningHouseSet == nullptr);
	HouseClass::ArrayCount = 2;

	// The current player's (a campaign: IsHumanPlayer): a radar event of
	// kind 15 at the building's cell.
	player.IsHumanPlayer = true;
	int const events = RadarEventClass::Array.Count;
	building.UpdateGarrisonOwner();
	CellStruct cell;
	building.GetMapCoords(&cell);
	Check("garrison owner: the player hears of it", building.OwningHousesSet == 4 && RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 15 && RadarEventClass::Array.Items[events]->MapCoords == cell);
	while (RadarEventClass::Array.Count > events) {
		RadarEventClass * const event = RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
		--RadarEventClass::Array.Count;
		delete event;
	}
	player.IsHumanPlayer = false;

	// Red health: the occupants are thrown out first (none here: only the
	// firing occupant's index is reset).
	building.FiringOccupantIndex = 3;
	building.Health = 30;
	building.UpdateGarrisonOwner();
	Check("garrison owner: yellow, nobody thrown out", building.FiringOccupantIndex == 3);
	building.Health = 20;
	building.UpdateGarrisonOwner();
	Check("garrison owner: red, thrown out", building.FiringOccupantIndex == 0 && building.OwningHousesSet == 6);

	HouseClass::ArrayItems = oldItems;
	HouseClass::ArrayCount = oldCount;
	if (SideClass::Array.Count == sides + 1 && SideClass::Array.Items[sides] == civilianSide) {
		--SideClass::Array.Count;
	}
	Retire(building);
}

void Test_PsychicDetection()
{
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	type.PsychicDetectionRadius = 2;
	Probe building;
	Stand(building, type, house);
	CoordStruct here;
	building.GetCoords(&here);
	FakeInfantry other;

	other.Location = CoordStruct{here.X + 512, here.Y, here.Z};
	Check("psychic: 512 away, in", building.IsInPsychicDetectionRange(&other));
	// The game's square root (0x4CAC40, separately verified) works in
	// single precision from a table: 513 * 513 comes out 512.999,
	// truncated 512, so 513 away is still in; 514 is 513.996, out.
	other.Location = CoordStruct{here.X + 513, here.Y, here.Z};
	Check("psychic: 513 away, in (the table square root)", building.IsInPsychicDetectionRange(&other));
	other.Location = CoordStruct{here.X, here.Y + 514, here.Z};
	Check("psychic: 514 away, out", !building.IsInPsychicDetectionRange(&other));
	// 300, 400, 0: 500.
	other.Location = CoordStruct{here.X - 300, here.Y + 400, here.Z};
	Check("psychic: 300 by 400, in", building.IsInPsychicDetectionRange(&other));
	// 300, 300, 300: sqrt(270000) = 519.6, truncated 519: out.
	other.Location = CoordStruct{here.X + 300, here.Y - 300, here.Z + 300};
	Check("psychic: 300, 300, 300, out", !building.IsInPsychicDetectionRange(&other));
	// 362, 362, 0: sqrt(262088) = 511.95, truncated 511: in.
	other.Location = CoordStruct{here.X + 362, here.Y + 362, here.Z};
	Check("psychic: 362 by 362, in", building.IsInPsychicDetectionRange(&other));
	type.PsychicDetectionRadius = 0;
	Check("psychic: radius 0, only the same place", !building.IsInPsychicDetectionRange(&other));
	other.Location = here;
	Check("psychic: radius 0, same place, in", building.IsInPsychicDetectionRange(&other));
	Retire(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // building and infantry types die announcing themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	Test_SellUpgradesAndSelf();
	Test_CanUndeploy();
	Test_DelayedFire();
	Test_UpdateOverpowered();
	Test_PowerAnims();
	Test_PsychicDetection();
	Test_GarrisonAnims();
	Test_GarrisonOwner();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
