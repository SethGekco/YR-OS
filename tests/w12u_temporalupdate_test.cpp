// One frame of a temporal weapon: TemporalClass::Update (wave 12b, upper
// range).
// VERIFIES 0x71A760
//
// Expected values by hand from the disassembly. The fakes' slot 185 answers
// weapon 0 and their slot 289 counts its calls; the target's slot 238
// (Destroyed) is the fakes' recorder since wave 13a (the bodies, 0x44D760
// and 0x4D98C0, are tested in w13a_slots_test). The erased building's
// UnInit is a counter (ObjectClass's would list it for deletion).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "runtime/pending.h"
#include "temporal/temporalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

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
// The houses of the erasing owner and of its victims: RegisterDestruction
// (0x702D40) scores the destroyer's house and counts the loss on the
// victim's unchecked (FIX DestroyerNoOwner, VictimNoOwner), by the
// victim's house index (FIX KillCountHouseIndex).
HouseClass & House_Of(int index)
{
	static HouseTypeClass country;
	static HouseClass houses[2];
	houses[index].Type = &country;
	houses[index].ArrayIndex = index;
	return houses[index];
}

struct Armed
{
	explicit Armed(int damage)
	{
		gun.Damage = damage;
		type.Weapon[0].WeaponType = &gun;
		owner.Type = &type;
		owner.Owner = &House_Of(0);
		weapon.Owner = &owner;
	}
	~Armed()
	{
		owner.Type = nullptr;
		owner.Owner = nullptr;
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

// Library Delta 6 (Phobos 0.5) Temporal.ApplyVersus=, Temporal.ApplyMultiplier=:
// a step of the warp as a hit would be.
void TestRatios()
{
	WarheadTypeClass & warp = *new WarheadTypeClass("W12UWARP"); // kept
	warp.Verses[2] = 0.5;
	UnitTypeClass victimType;
	victimType.Armor = 2;
	FakeUnit victim;
	victim.Type = &victimType;
	victim.Owner = &House_Of(1);
	victim.ArmorMultiplier = 4.0;
	Armed a(40);
	a.gun.Warhead = &warp;
	a.owner.FirepowerMultiplier = 2.0;
	a.weapon.Target = &victim;
	victim.TemporalTargetingMe = &a.weapon;
	CCINIClass ini;
	ini.WriteString("CombatDamage", "Temporal.ApplyVersus", "yes");
	auto step = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(&warp, &ini);
		a.weapon.WarpRemaining = 1000;
		a.weapon.Update();
		return 1000 - a.weapon.WarpRemaining;
	};
	CheckIs("delta5 Temporal.ApplyVersus=yes: the Damage", step(Library::Id::Delta5), 40);
	CheckIs("delta6 [CombatDamage] ApplyVersus=yes: Verses 50%", step(Library::Id::Delta6), 20);
	CheckIs("delta6: WarpPerStep is the step", a.weapon.WarpPerStep, 20);
	ini.WriteString("CombatDamage", "Temporal.ApplyMultiplier", "yes");
	CheckIs("delta6 both: 40 x 2 / 4 x 0.5", step(Library::Id::Delta6), 10);
	ini.WriteString("W12UWARP", "Temporal.ApplyVersus", "no");
	CheckIs("delta6 the warhead's ApplyVersus=no: 40 x 2 / 4", step(Library::Id::Delta6), 20);
	ini.WriteString("W12UWARP", "Temporal.ApplyMultiplier", "no");
	CheckIs("delta6 the warhead's both no: the Damage", step(Library::Id::Delta6), 40);

	// A helper's share (GetWarpPerStep) is taken the same way.
	CCINIClass versus;
	versus.WriteString("CombatDamage", "Temporal.ApplyVersus", "yes");
	Armed b(10);
	b.gun.Warhead = &warp;
	b.weapon.Target = &victim;
	a.weapon.PrevTemporal = &b.weapon;
	b.weapon.NextTemporal = &a.weapon;
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&versus);
	Library::Read_Warhead_Type(&warp, &versus);
	a.weapon.WarpRemaining = 1000;
	a.weapon.Update();
	CheckIs("delta6 with a helper: 40 x 0.5 + 10 x 0.5", 1000 - a.weapon.WarpRemaining, 25);
	CheckIs("delta6 the helper's step", b.weapon.WarpPerStep, 5);
	warp.Verses[2] = 0.0;
	a.weapon.WarpRemaining = 1000;
	a.weapon.Update();
	CheckIs("delta6 Verses 0%: no warp", 1000 - a.weapon.WarpRemaining, 0);
	Library::Clear();
	a.weapon.PrevTemporal = nullptr;
	b.weapon.NextTemporal = nullptr;
	victim.TemporalTargetingMe = nullptr;
	victim.Type = nullptr;
	victim.Owner = nullptr;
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

	// A 3x3 building whose centre is 600 leptons off: beyond 512, within
	// the range's 512 + (3 + 3) * 64. Let go; Library Delta 4 (Phobos 0.4)
	// holds it, a smaller one still let go.
	{
		BuildingTypeClass * const big = new BuildingTypeClass; // kept
		big->Shape = Foundation::_3x3;
		FakeBuilding * const block = new FakeBuilding; // kept
		block->Type = big;
		block->Owner = &House_Of(1);
		block->Location = CoordStruct{1600 - 256, 1000 - 256, 0};
		CoordStruct centre;
		block->GetCoords(&centre);
		Check("open-topped building: its centre 600 off", centre.X == 1600 && centre.Y == 1000);
		a.owner.InOpenToppedTransport = true;
		auto const warp = [&]() {
			a.weapon.Target = block;
			a.weapon.PrevTemporal = nullptr;
			a.weapon.WarpRemaining = 100;
			a.weapon.Update();
			return a.weapon.Target == block && a.weapon.WarpRemaining == 95;
		};
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		Check("delta3 open-topped building: let go", !warp());
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Check("delta4 open-topped building: held within its range", warp());
		big->Shape = Foundation::_1x1;
		block->Location = CoordStruct{1600, 1000, 0};
		Check("delta4 open-topped building: 1x1 600 off, within 512 + 128", warp());
		block->Location = CoordStruct{1700, 1000, 0};
		Check("delta4 open-topped building: 1x1 700 off, let go", !warp());
		Library::Clear();
		a.weapon.Target = nullptr;
		a.owner.InOpenToppedTransport = false;
	}
	world.Rules.OpenToppedWarpDistance = 0;
}

void TestEraseUnit(World & world)
{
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
	target.Owner = &House_Of(1);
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
	// The experience twice: the erase's own (300 / (100 * 3)), then the
	// kill's through RegisterDestruction (the owner has a house, so the
	// kill scores): 2, elite (the cap).
	Check("erased: the owner elite (300 / (100 * 3), twice)", a.owner.Veterancy.IsElite());
	Check("erased: the foot destroyed by the owner", target.DestroyedCalls == 1 && target.LastDestroyedBy == &a.owner);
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
	bunkered.Owner = &House_Of(1);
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
	Check("erased in a bunker: destroyed by the owner", bunkered.DestroyedCalls == 1
		&& bunkered.LastDestroyedBy == &b.owner);
	while (AnimClass::Array.Count > anims) {
		AnimClass * const extra = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		AnimClass::Array.RemoveItem(AnimClass::Array.Count - 1);
		delete extra;
	}
	bunkered.Type = nullptr;
	bunker.Type = nullptr;
	target.Type = nullptr;
	bunkered.Owner = nullptr;
	target.Owner = nullptr;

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
	world.Rules.WarpAway = nullptr; // no animation type: one is made all the same
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 1; // counted by index (FIX KillCountHouseIndex)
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
	Check("building erased: destroyed by the owner", target.DestroyedCalls == 1 && target.LastDestroyedBy == &a.owner);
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
	Check("building erased in set-up: destroyed by the owner", kept.DestroyedCalls == 1
		&& kept.LastDestroyedBy == &b.owner);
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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestHandOver();
	TestRatios();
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
