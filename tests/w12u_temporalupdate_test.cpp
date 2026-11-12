// One frame of a temporal weapon: TemporalClass::Update (wave 12b, upper
// range).
// VERIFIES 0x71A760
//
// Expected values by hand from the disassembly. The fakes' slot 185 answers
// weapon 0 and their slot 289 counts its calls; the target's slot 238 is
// reached through the seams for BuildingClass's (0x44D760) and FootClass's
// (0x4D98C0) bodies, recorded by handlers here. The erased building's
// UnInit is a counter (ObjectClass's would list it for deletion).
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/pending.h"
#include "temporal/temporalclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

struct Destroyed
{
	int Calls = 0;
	void * Self = nullptr;
	ObjectClass * Killer = nullptr;
};

struct Erasable : FakeBuilding
{
	void UnInit() override { ++Gone; }
	int Gone = 0;
};

int PassengersFreed = 0;

struct Passenger : FakeUnit
{
	~Passenger() override { ++PassengersFreed; }
};

// A weapon owned by a unit whose primary weapon deals `damage`.
struct Armed
{
	explicit Armed(int damage)
	{
		gun.Damage = damage;
		type.Weapon[0].WeaponType = &gun;
		owner.Type = &type;
		weapon.Owner = &owner;
	}
	~Armed()
	{
		owner.Type = nullptr;
		weapon.Owner = nullptr;
		weapon.Target = nullptr;
		weapon.PrevTemporal = nullptr;
		weapon.NextTemporal = nullptr;
	}
	WeaponTypeClass gun;
	UnitTypeClass type;
	FakeUnit owner;
	TemporalClass weapon;
};

void TestHandOver()
{
	Armed a(5);
	Armed b(3);
	FakeUnit target;
	a.weapon.Target = &target;
	a.weapon.NextTemporal = &b.weapon;
	b.weapon.PrevTemporal = &a.weapon;
	a.weapon.WarpRemaining = 50;
	target.TemporalTargetingMe = &a.weapon;
	target.BeingWarpedOut = true;
	a.weapon.Update();
	Check("hand over: the target let go", target.TemporalTargetingMe == nullptr && !target.BeingWarpedOut);
	Check("hand over: the weapon detached", a.weapon.Target == nullptr && a.weapon.NextTemporal == nullptr
		&& b.weapon.PrevTemporal == nullptr);
	Check("hand over: both owners idle", a.owner.EnterIdles == 1 && b.owner.EnterIdles == 1);
	CheckIs("hand over: no warp dealt", a.weapon.WarpRemaining, 50);

	// Without a follower the weapon at work warps on.
	FakeUnit alone;
	Armed c(5);
	c.weapon.Target = &alone;
	alone.TemporalTargetingMe = &c.weapon;
	c.weapon.WarpRemaining = 50;
	c.weapon.Update();
	Check("at work alone: warps", c.weapon.WarpRemaining == 45 && c.weapon.WarpPerStep == 5
		&& c.weapon.Target == &alone);
}

void TestOpenTopped(World & world)
{
	world.Rules.OpenToppedWarpDistance = 2;
	Armed a(5);
	Armed helper(3);
	FakeUnit target;
	a.owner.InOpenToppedTransport = true;
	a.owner.Location = CoordStruct{1000, 1000, 0};
	a.weapon.Target = &target;
	a.weapon.PrevTemporal = &helper.weapon;
	helper.weapon.NextTemporal = &a.weapon;
	helper.weapon.Target = &target;
	a.weapon.WarpRemaining = 40;
	target.TemporalTargetingMe = &a.weapon;

	// 300, 400 and 0 apart: 500 leptons, within 2 cells.
	target.Location = CoordStruct{1300, 1400, 0};
	a.weapon.Update();
	Check("open-topped within reach: warps with the helper", a.weapon.WarpRemaining == 40 - 5 - 3
		&& a.weapon.Target == &target && helper.weapon.WarpPerStep == 3);

	// 300, 400 and 300 apart: 583 leptons, beyond 512. The last of the
	// chain hands the target to its helper.
	target.Location = CoordStruct{1300, 1400, 300};
	a.weapon.Update();
	Check("open-topped beyond reach: let go", a.weapon.Target == nullptr && a.weapon.PrevTemporal == nullptr
		&& target.TemporalTargetingMe == &helper.weapon && helper.weapon.NextTemporal == nullptr
		&& helper.weapon.WarpRemaining == 32);
	CheckIs("open-topped beyond reach: no warp dealt", a.weapon.WarpRemaining, 32);
	helper.weapon.Target = nullptr;

	// Not in an open-topped transport: no distance kept.
	a.owner.InOpenToppedTransport = false;
	a.weapon.Target = &target;
	target.Location = CoordStruct{9000, 9000, 0};
	a.weapon.Update();
	CheckIs("in no transport: warps at any distance", a.weapon.WarpRemaining, 27);
	world.Rules.OpenToppedWarpDistance = 0;
}

void TestEraseUnit(World & world)
{
	Destroyed foot;
	Pending::Handler footSeam(0x4D98C0, [&foot](FootClass * self, ObjectClass * killer) {
		++foot.Calls;
		foot.Self = self;
		foot.Killer = killer;
	});
	AnimTypeClass warp;
	warp.End = 10;
	warp.LoopEnd = 8;
	warp.LoopCount = 1;
	world.Rules.WarpAway = &warp;
	world.Rules.VeteranRatio = 3.0;
	world.Rules.VeteranCap = 2.0;

	Armed a(5);
	a.type.Trainable = true;
	a.type.Cost = 100;
	UnitTypeClass targetType;
	targetType.Cost = 300;
	FakeUnit target;
	target.Type = &targetType;
	target.Location = CoordStruct{1892, 1842, 40};
	a.weapon.Target = &target;
	a.weapon.WarpRemaining = 5;
	target.TemporalTargetingMe = &a.weapon;
	int const anims = AnimClass::Array.Count;
	a.weapon.Update();

	AnimClass * const made = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	// (Where it stands is the animation's own business: its Unlimbo does
	// not place it on this test's map.)
	Check("erased: a WarpAway animation, one loop, flags 0x600", made != nullptr && made->Type == &warp
		&& made->LoopDelay == 0 && made->AnimFlags == 0x600u && !made->Reverse);
	Check("erased: the owner a veteran (300 / (100 * 3))", a.owner.Veterancy.IsVeteran());
	Check("erased: the foot destroyed by the owner", foot.Calls == 1 && foot.Self == static_cast<FootClass *>(&target)
		&& foot.Killer == &a.owner);
	CheckIs("erased: the target removed", target.UnInits, 1);
	CheckIs("erased: the owner sent idle twice", a.owner.EnterIdles, 2);
	Check("erased: the weapon let go of everything", a.weapon.Target == nullptr && a.weapon.WarpRemaining == 0);
	if (made != nullptr) {
		AnimClass::Array.RemoveItem(AnimClass::Array.FindItemIndex(made));
		delete made;
	}

	// An untrainable owner gains nothing; a unit in a bunker leaves it.
	Armed b(9);
	FakeUnit bunkered;
	bunkered.Type = &targetType;
	BuildingTypeClass bunkerType;
	Erasable bunker;
	bunker.Type = &bunkerType;
	bunker.BunkerLinkedItem = &bunkered;
	bunkered.BunkerLinkedItem = &bunker;
	b.weapon.Target = &bunkered;
	b.weapon.WarpRemaining = 9;
	b.weapon.Update();
	Check("erased untrained: no experience", !b.owner.Veterancy.IsVeteran() && !b.owner.Veterancy.IsElite());
	Check("erased in a bunker: the bunker cleared", bunker.BunkerLinkedItem == nullptr
		&& bunkered.BunkerLinkedItem == nullptr);
	CheckIs("erased in a bunker: destroyed", foot.Calls, 2);
	while (AnimClass::Array.Count > anims) {
		AnimClass * const extra = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		AnimClass::Array.RemoveItem(AnimClass::Array.Count - 1);
		delete extra;
	}
	bunkered.Type = nullptr;
	bunker.Type = nullptr;
	target.Type = nullptr;

	// Nothing left to erase: only the clean-up, the owner idle twice.
	Armed c(5);
	c.weapon.WarpRemaining = 3;
	c.weapon.Update();
	Check("nothing targeted: no animation", AnimClass::Array.Count == anims);
	CheckIs("nothing targeted: the owner idle twice", c.owner.EnterIdles, 2);
	world.Rules.WarpAway = nullptr;
}

void TestEraseBuilding(World & world)
{
	Destroyed building;
	Pending::Handler buildingSeam(0x44D760, [&building](BuildingClass * self, ObjectClass * killer) {
		++building.Calls;
		building.Self = self;
		building.Killer = killer;
	});
	world.Rules.WarpAway = nullptr; // no animation type: one is made all the same
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	Armed a(5);
	BuildingTypeClass type;
	Erasable target;
	target.Type = &type;
	target.Owner = &house;
	house.RecheckTechTree = false;
	Passenger * const first = new Passenger;
	Passenger * const second = new Passenger;
	target.Passengers.AddPassenger(first);
	target.Passengers.AddPassenger(second);
	a.weapon.Target = &target;
	a.weapon.WarpRemaining = 1;
	PassengersFreed = 0;
	int const anims = AnimClass::Array.Count;
	a.weapon.Update();
	Check("building erased: destroyed by the owner", building.Calls == 1
		&& building.Self == static_cast<BuildingClass *>(&target) && building.Killer == &a.owner);
	CheckIs("building erased: its passengers deleted", PassengersFreed, 2);
	Check("building erased: no passengers left", target.Passengers.FirstPassenger == nullptr
		&& target.Passengers.NumPassengers == 0);
	CheckIs("building erased: removed", target.Gone, 1);
	Check("building erased: the house rechecks its tech tree", house.RecheckTechTree);
	while (AnimClass::Array.Count > anims) {
		AnimClass * const extra = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		AnimClass::Array.RemoveItem(AnimClass::Array.Count - 1);
		delete extra;
	}

	// During scenario set-up the passengers stay.
	Armed b(5);
	Erasable kept;
	kept.Type = &type;
	kept.Owner = &house;
	Passenger * const stays = new Passenger;
	kept.Passengers.AddPassenger(stays);
	b.weapon.Target = &kept;
	b.weapon.WarpRemaining = 1;
	PassengersFreed = 0;
	Unsorted::ScenarioInit = 1;
	b.weapon.Update();
	Unsorted::ScenarioInit = 0;
	Check("building erased in set-up: the passenger kept", PassengersFreed == 0 && kept.Passengers.NumPassengers == 1);
	CheckIs("building erased in set-up: destroyed", building.Calls, 2);
	kept.Passengers.RemoveFirstPassenger();
	delete stays;
	while (AnimClass::Array.Count > anims) {
		AnimClass * const extra = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		AnimClass::Array.RemoveItem(AnimClass::Array.Count - 1);
		delete extra;
	}
	target.Type = nullptr;
	kept.Type = nullptr;
	target.Owner = nullptr;
	kept.Owner = nullptr;
	house.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestHandOver();
	TestOpenTopped(world);
	TestEraseUnit(world);
	TestEraseBuilding(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
