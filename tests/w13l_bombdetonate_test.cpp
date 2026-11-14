// BombClass::Detonate (wave 13b, lower range) on the wave 10a ground.
// VERIFIES 0x438720
//
// Expected values by hand from the disassembly. The rules' IvanWarhead is
// left null: MapClass::DamageArea then answers Missed at once and
// SelectDamageAnimation null, so the explosion made is an animation
// without a type, which removes itself in its constructor (it is the one
// object the call adds to DestroyedObjects). The two bridge functions
// (0x574000, 0x574C20) are pending calls the test answers.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/pending.h"
#include "runtime/structures.h"
#include "trigger/destroyedobjects.h"

#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

struct Bridges
{
	std::vector<CellStruct> Concrete;
	std::vector<CellStruct> Wooden;
};

// A bomb on `target`, planted by `owner`.
void Plant(BombClass & bomb, ObjectClass & target, TechnoClass * owner, HouseClass * house)
{
	bomb.Target = &target;
	bomb.Owner = owner;
	bomb.OwnerHouse = house;
	bomb.Harmless = false;
	bomb.ShouldPlayTickingSound = 1;
	target.AttachedBomb = &bomb;
	target.BombVisible = true;
}

bool Cleared(BombClass const & bomb)
{
	return bomb.Harmless && bomb.Owner == nullptr && bomb.Target == nullptr && bomb.OwnerHouse == nullptr
		&& bomb.ShouldPlayTickingSound == 0;
}

// The animation the last explosion made: added to DestroyedObjects by its
// own constructor. Taken back off and deleted.
bool Exploded(int destroyedBefore)
{
	if (DestroyedObjects.Count != destroyedBefore + 1) {
		return false;
	}
	AbstractClass * const object = DestroyedObjects.Items[destroyedBefore];
	bool const anim = object->WhatAmI() == AbstractType::Anim && static_cast<AnimClass *>(object)->Type == nullptr
		&& static_cast<AnimClass *>(object)->AnimFlags == 0x2600 && static_cast<AnimClass *>(object)->LoopDelay == 0;
	DestroyedObjects.Count = destroyedBefore;
	delete static_cast<AnimClass *>(object);
	return anim;
}

void TestPlain()
{
	HouseClass house;
	FakeTechno owner;
	FakeObject target;
	target.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	target.InLimbo = false;
	BombClass bomb;

	// No target, or harmless: nothing.
	bomb.Owner = &owner;
	bomb.ShouldPlayTickingSound = 1;
	bomb.Detonate();
	Check("no target: nothing", bomb.Owner == &owner && !bomb.Harmless && bomb.ShouldPlayTickingSound == 1);
	Plant(bomb, target, &owner, &house);
	bomb.Harmless = true;
	bomb.Detonate();
	Check("harmless: nothing", bomb.Target == &target && target.AttachedBomb == &bomb && target.BombVisible);

	// On the map: the blast and an explosion.
	Plant(bomb, target, &owner, &house);
	int const destroyed = DestroyedObjects.Count;
	bomb.Detonate();
	Check("goes off: the target forgets it", target.AttachedBomb == nullptr && !target.BombVisible);
	Check("goes off: cleared", Cleared(bomb));
	Check("goes off: an explosion", Exploded(destroyed));

	// In limbo: no blast, no explosion.
	Plant(bomb, target, &owner, &house);
	target.InLimbo = true;
	bomb.Detonate();
	Check("in limbo: the target forgets it", target.AttachedBomb == nullptr && !target.BombVisible);
	Check("in limbo: cleared", Cleared(bomb));
	Check("in limbo: no explosion", DestroyedObjects.Count == destroyed);
	target.InLimbo = true;
}

// A bomb on a bridge repair hut at (6, 6): wooden when a cell within two
// shows a wooden bridge.
void TestHut()
{
	HouseClass house;
	BuildingTypeClass hutType;
	hutType.BridgeRepairHut = true;
	FakeBuilding hut;
	hut.Type = &hutType;
	hut.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	hut.InLimbo = false;
	BombClass bomb;
	Bridges bridges;
	Pending::Handler concrete(0x574000, [&](MapClass * self, CellStruct const * cell) {
		Check("concrete: on the map", self == &MapClass::Instance);
		bridges.Concrete.push_back(*cell);
	});
	Pending::Handler wooden(0x574C20, [&](MapClass * self, CellStruct const * cell) {
		Check("wooden: on the map", self == &MapClass::Instance);
		bridges.Wooden.push_back(*cell);
	});
	int const savedSet = IsometricTileTypeClass::WoodBridgeSet;
	IsometricTileTypeClass::WoodBridgeSet = 40;

	auto run = [&](char const * what, bool wood) {
		bridges = Bridges{};
		Plant(bomb, hut, nullptr, &house);
		int const destroyed = DestroyedObjects.Count;
		bomb.Detonate();
		Exploded(destroyed);
		bool const ok = wood ? bridges.Wooden.size() == 1 && bridges.Concrete.empty() && bridges.Wooden[0] == CellStruct{6, 6}
							 : bridges.Concrete.size() == 1 && bridges.Wooden.empty() && bridges.Concrete[0] == CellStruct{6, 6};
		Check(what, ok && Cleared(bomb));
	};

	run("hut: concrete", false);
	world->At(8, 8).IsoTileTypeIndex = 40 + 15;
	run("hut: the last wooden tile, two away", true);
	world->At(8, 8).IsoTileTypeIndex = 40 + 16;
	run("hut: past the wooden tiles", false);
	world->At(8, 8).IsoTileTypeIndex = 39;
	run("hut: before them", false);
	world->At(8, 8).IsoTileTypeIndex = 0xFFFF;
	world->At(9, 6).IsoTileTypeIndex = 40;
	run("hut: three away", false);
	world->At(9, 6).IsoTileTypeIndex = 0xFFFF;
	world->At(4, 4).OverlayTypeIndex = 0x4A;
	run("hut: the first wooden overlay", true);
	world->At(4, 4).OverlayTypeIndex = 0x65;
	run("hut: the last", true);
	world->At(4, 4).OverlayTypeIndex = 0x66;
	run("hut: past them", false);
	world->At(4, 4).OverlayTypeIndex = 0x49;
	run("hut: before them", false);
	world->At(4, 4).OverlayTypeIndex = -1;

	// Not a hut: no bridge.
	hutType.BridgeRepairHut = false;
	bridges = Bridges{};
	Plant(bomb, hut, nullptr, &house);
	int const destroyed = DestroyedObjects.Count;
	bomb.Detonate();
	Exploded(destroyed);
	Check("not a hut: no bridge", bridges.Concrete.empty() && bridges.Wooden.empty() && Cleared(bomb));

	IsometricTileTypeClass::WoodBridgeSet = savedSet;
	hut.Type = nullptr;
	hut.InLimbo = true;
}

} // namespace

int main()
{
	static World ground;
	world = &ground;
	TestPlain();
	TestHut();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
