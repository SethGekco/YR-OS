// BombClass::Detonate (wave 13b, lower range) on the wave 10a ground.
// VERIFIES 0x438720
//
// Expected values by hand from the disassembly. The rules' IvanWarhead is
// left null: MapClass::DamageArea then answers Missed at once and
// SelectDamageAnimation null, so the explosion made is an animation
// without a type, which removes itself in its constructor (it is the one
// object the call adds to DestroyedObjects). The two bridge functions
// (0x574000, 0x574C20, converted in wave 14a and pinned in
// w14a_bridgedestroy_test) are seen by what they do: with one explosion
// type listed, a low bridge overlay within two cells of the hut is blown
// up over the three cells across its section, by hand from that
// function's disassembly; a concrete one is laid there so that the
// concrete call shows.
#include "alpha2_rail.h"
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/structures.h"
#include "trigger/destroyedobjects.h"

#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

// The cells under the bridge explosions (animations of `type`) made since
// `before`, in order; a {-1, -1} for an animation of another type. Taken
// off and deleted.
std::vector<CellStruct> Booms(int before, AnimTypeClass const * type)
{
	std::vector<CellStruct> cells;
	for (int i = before; i < AnimClass::Array.Count; ++i) {
		AnimClass const * const anim = AnimClass::Array.Items[i];
		cells.push_back(anim->Type == type ? CellStruct{static_cast<short>(anim->Location.X / 256),
												 static_cast<short>(anim->Location.Y / 256)}
										   : CellStruct{-1, -1});
	}
	while (AnimClass::Array.Count > before) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		anim->Limbo();
		--AnimClass::Array.Count;
		delete anim;
	}
	return cells;
}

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
// shows a wooden bridge. A concrete bridge overlay (0xCD, along X) lies at
// (8, 4): the concrete call blows up the section across from it, (8, 4)
// to (8, 6). The wooden call blows up a wooden overlay at (4, 4) the same
// way (0x4A along X: (4, 4) to (4, 6); 0x65 along Y: (4, 4) to (6, 4));
// with only a wooden tile near it finds no bridge and does nothing.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): with no low bridge
// near, a rail tile within two (here the rail set at 200) and no concrete
// one sends the concrete call with a rail bridge in hand: from the hut (a
// high bridge's owner cell) north to the start of the rail set's bridge
// at (6, 3), which sets the view's flag. Without the library, or with a
// concrete tile near, the concrete set's start is looked for and none is
// found.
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
	int const savedSet = IsometricTileTypeClass::WoodBridgeSet;
	IsometricTileTypeClass::WoodBridgeSet = 40;
	// One explosion type (as in w10l_cell_test), the animations put on the
	// map.
	static AnimTypeClass boom;
	boom.LoopCount = 1;
	boom.End = 4;
	boom.LoopEnd = 4;
	boom.MiddleFrameIndex = 2;
	AnimTypeClass * boomItems[1] = {&boom};
	LentArray<AnimTypeClass *> lentBooms(world->Rules.BridgeExplosions, boomItems, 1);
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	world->At(8, 4).OverlayTypeIndex = 0xCD;

	std::vector<CellStruct> const concrete{{8, 4}, {8, 5}, {8, 6}};
	std::vector<CellStruct> const woodX{{4, 4}, {4, 5}, {4, 6}};
	std::vector<CellStruct> const woodY{{4, 4}, {5, 4}, {6, 4}};
	std::vector<CellStruct> const none;
	auto run = [&](char const * what, std::vector<CellStruct> const & expected) {
		Plant(bomb, hut, nullptr, &house);
		int const destroyed = DestroyedObjects.Count;
		int const before = AnimClass::Array.Count;
		bomb.Detonate();
		Exploded(destroyed); // the Ivan explosion first: it leaves the list
		Check(what, Booms(before, &boom) == expected && Cleared(bomb));
	};

	run("hut: concrete", concrete);
	world->At(8, 8).IsoTileTypeIndex = 40 + 15;
	run("hut: the last wooden tile, two away (wooden: no wooden bridge found)", none);
	world->At(8, 8).IsoTileTypeIndex = 40 + 16;
	run("hut: past the wooden tiles", concrete);
	world->At(8, 8).IsoTileTypeIndex = 39;
	run("hut: before them", concrete);
	world->At(8, 8).IsoTileTypeIndex = 0xFFFF;
	world->At(9, 6).IsoTileTypeIndex = 40;
	run("hut: three away", concrete);
	world->At(9, 6).IsoTileTypeIndex = 0xFFFF;
	world->At(4, 4).OverlayTypeIndex = 0x4A;
	run("hut: the first wooden overlay", woodX);
	world->At(4, 4).OverlayTypeIndex = 0x65;
	run("hut: the last", woodY);
	world->At(4, 4).OverlayTypeIndex = 0x66;
	run("hut: past them", concrete);
	world->At(4, 4).OverlayTypeIndex = 0x49;
	run("hut: before them", concrete);
	world->At(4, 4).OverlayTypeIndex = -1;

	// Library Alpha 2: the rail bridge.
	{
		world->At(8, 4).OverlayTypeIndex = -1;
		// The pieces as wave 11a's test numbers them (the middle pieces
		// away from the start piece 1).
		int const savedTopRight1 = IsometricTileTypeClass::BridgeTopRight1;
		int const savedMiddle1 = IsometricTileTypeClass::BridgeMiddle1;
		int const savedMiddle2 = IsometricTileTypeClass::BridgeMiddle2;
		int const savedConcrete = IsometricTileTypeClass::BridgeSet;
		IsometricTileTypeClass::BridgeTopRight1 = 1;
		IsometricTileTypeClass::BridgeMiddle1 = 3;
		IsometricTileTypeClass::BridgeMiddle2 = 8;
		IsometricTileTypeClass::BridgeSet = 100;
		unsigned const savedFlags = world->At(6, 6).Flags;
		world->At(6, 6).Flags = 0x80u | 0x100u; // BridgeOwner, BridgeHead
		world->At(6, 3).IsoTileTypeIndex = 200;  // TopRight1 of the rail set
		world->At(6, 3).SubTileIndex = 12;
		world->At(5, 5).IsoTileTypeIndex = 205;  // a rail tile near
		auto const started = [&](char const * what, bool expected) {
			world->Tactical.field_D7C = false;
			Plant(bomb, hut, nullptr, &house);
			int const destroyed = DestroyedObjects.Count;
			bomb.Detonate();
			Exploded(destroyed);
			Check(what, world->Tactical.field_D7C == expected && Cleared(bomb));
			Check("hut: no rail bridge in hand afterwards", Library::Alpha2::Work_Set(true, 100) == 100);
		};
		started("hut: a rail bridge without the library, none found", false);
		Alpha2Rail::Choose(200);
		started("hut alpha2: a rail bridge, its start found", true);
		world->At(5, 7).IsoTileTypeIndex = 100; // a concrete tile near too
		started("hut alpha2: a concrete tile near, the concrete set's start looked for", false);
		world->At(5, 7).IsoTileTypeIndex = 0xFFFF;
		world->At(5, 5).IsoTileTypeIndex = 0xFFFF;
		started("hut alpha2: no rail tile near, the concrete set's start looked for", false);
		world->At(5, 5).IsoTileTypeIndex = 205;
		world->At(4, 4).OverlayTypeIndex = 0x4A; // wooden
		Plant(bomb, hut, nullptr, &house);
		{
			int const destroyed = DestroyedObjects.Count;
			int const before = AnimClass::Array.Count;
			bomb.Detonate();
			Exploded(destroyed);
			Check("hut alpha2: a wooden bridge near goes first", Booms(before, &boom) == woodX && Cleared(bomb));
		}
		world->At(4, 4).OverlayTypeIndex = -1;
		Library::Clear();
		world->At(5, 5).IsoTileTypeIndex = 0xFFFF;
		world->At(6, 3).IsoTileTypeIndex = 0xFFFF;
		world->At(6, 3).SubTileIndex = 0;
		world->At(6, 6).Flags = savedFlags;
		IsometricTileTypeClass::BridgeTopRight1 = savedTopRight1;
		IsometricTileTypeClass::BridgeMiddle1 = savedMiddle1;
		IsometricTileTypeClass::BridgeMiddle2 = savedMiddle2;
		IsometricTileTypeClass::BridgeSet = savedConcrete;
		world->Tactical.field_D7C = false;
		world->At(8, 4).OverlayTypeIndex = 0xCD;
	}

	// Not a hut: no bridge.
	hutType.BridgeRepairHut = false;
	run("not a hut: no bridge", none);

	world->At(8, 4).OverlayTypeIndex = -1;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	IsometricTileTypeClass::WoodBridgeSet = savedSet;
	hut.Type = nullptr;
	hut.InLimbo = true;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World ground;
	world = &ground;
	TestPlain();
	TestHut();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
