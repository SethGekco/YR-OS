// HouseClass::Nearest_Enemy_Unit (wave 21a, foundation pass), on the wave
// 10a ground. Expected values by hand from the disassembly of 0x500300:
// the spread table's order decides ties (offset (0, -1) is entry 2, (0, 1)
// entry 7), distances are whole leptons (256 a cell straight, 362 a cell
// diagonally). The vehicles stand on the bridge level (the cells'
// AltObject lists), the only level the search looks at, with
// Game::IsActive on (CellClass::GetUnit answers nothing otherwise).
// VERIFIES 0x500300
#include "w12n_common.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "unit/unitclass.h"

#include <cstdio>

using namespace W12n;

namespace {

struct Scene
{
	Scene()
	{
		Me.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		Friend.ArrayIndex = 2;
		Me.Allies = 1u << 2; // the friend
		Unindexed.ArrayIndex = -1;
	}
	HouseClass Me;
	HouseClass Enemy;
	HouseClass Friend;
	HouseClass Unindexed;
};

// `unit` of `owner` on the bridge level of cell (x, y), out of limbo.
void Stand(World & world, FakeUnit & unit, HouseClass & owner, int x, int y, int z = 0)
{
	unit.Owner = &owner;
	unit.InLimbo = false;
	unit.Location = Centre(x, y, z);
	unit.NextObject = world.At(x, y).AltObject;
	world.At(x, y).AltObject = &unit;
}

void Clear(World & world)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AltObject = nullptr;
			world.At(x, y).FirstObject = nullptr;
		}
	}
}

void TestNearest(World & world, Scene & scene)
{
	CoordStruct const here = Centre(5, 5);
	HouseClass & me = scene.Me;
	FakeUnit near;
	FakeUnit far;
	FakeUnit other;

	Game::IsActive = true;
	Check("nothing around: null", me.Nearest_Enemy_Unit(here) == nullptr);

	Stand(world, far, scene.Enemy, 7, 5);
	Check("an enemy two cells off", me.Nearest_Enemy_Unit(here) == &far);
	// On the ground level: not looked at.
	near.Owner = &scene.Enemy;
	near.InLimbo = false;
	near.Location = Centre(6, 5);
	world.At(6, 5).FirstObject = &near;
	Check("a nearer one on the ground level is not seen", me.Nearest_Enemy_Unit(here) == &far);
	world.At(6, 5).FirstObject = nullptr;
	Stand(world, near, scene.Enemy, 6, 6);
	Check("the nearer one (362 against 512)", me.Nearest_Enemy_Unit(here) == &near);
	near.InLimbo = true;
	Check("in limbo: passed over", me.Nearest_Enemy_Unit(here) == &far);
	near.InLimbo = false;
	near.Owner = &me;
	Check("its own: passed over", me.Nearest_Enemy_Unit(here) == &far);
	near.Owner = &scene.Friend;
	Check("an ally's: passed over", me.Nearest_Enemy_Unit(here) == &far);
	near.Owner = &scene.Unindexed;
	Check("a house without an index is no ally", me.Nearest_Enemy_Unit(here) == &near);
	near.Owner = &scene.Enemy;
	near.CloakState = 2;
	Check("cloaked: passed over", me.Nearest_Enemy_Unit(here) == &far);
	near.CloakState = 1;
	Check("cloaking (not yet cloaked): seen", me.Nearest_Enemy_Unit(here) == &near);
	near.CloakState = 0;
	// The height over the ground under it (slot 114; the fake answers its
	// Height field).
	near.Height = -21;
	Check("21 leptons below the ground: passed over", me.Nearest_Enemy_Unit(here) == &far);
	near.Height = -20;
	Check("20 below: seen", me.Nearest_Enemy_Unit(here) == &near);
	near.Height = 0;

	// Inside its own owner's base (WhichZone 0: within Radius of the base
	// centre): passed over, whoever asks.
	// The far one is 362 from that centre: beyond four times Radius 80
	// (320), outside the base.
	scene.Enemy.BaseCenter = CellStruct{6, 6};
	scene.Enemy.Radius = 80;
	Check("inside its owner's base: passed over", me.Nearest_Enemy_Unit(here) == &far);
	// With Radius 200 the far one lies within four times it: a zone of
	// the base too.
	scene.Enemy.Radius = 200;
	Check("both inside their owner's zones: none", me.Nearest_Enemy_Unit(here) == nullptr);
	scene.Enemy.Radius = 0;
	scene.Enemy.BaseCenter = CellStruct{0, 0};

	// Equal distances: the first in the spread table's order stays
	// (offset (0, -1) before (0, 1)).
	Clear(world);
	Stand(world, near, scene.Enemy, 5, 6);
	Stand(world, other, scene.Enemy, 5, 4);
	Check("a tie: the first in spread order", me.Nearest_Enemy_Unit(here) == &other);

	// Distance 0 stands for "none yet": a vehicle right at the position is
	// replaced by the next one found, however far.
	Clear(world);
	Stand(world, near, scene.Enemy, 5, 5);
	Check("alone at distance 0: found", me.Nearest_Enemy_Unit(here) == &near);
	Stand(world, far, scene.Enemy, 9, 5);
	Check("at distance 0, another four cells off: the other", me.Nearest_Enemy_Unit(here) == &far);
	// The position is taken to its cell toward zero: (-1, -1) leptons is
	// cell (0, 0), not (-1, -1). Cell (11, 0) is offset (11, 0) from the
	// first (entry 367 of the table), (12, 1) from the second (not in it).
	Clear(world);
	Stand(world, near, scene.Enemy, 11, 0);
	Check("a negative position rounds toward zero", me.Nearest_Enemy_Unit(CoordStruct{-1, -1, 0}) == &near);

	// No game running: nothing is seen.
	Game::IsActive = false;
	Check("no game: null", me.Nearest_Enemy_Unit(CoordStruct{-1, -1, 0}) == nullptr);
	Clear(world);
	near.NextObject = nullptr;
	far.NextObject = nullptr;
	other.NextObject = nullptr;
}

} // namespace

int main()
{
	static World world;
	Scene scene;
	TestNearest(world, scene);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_nearestenemy: all passed\n");
	return 0;
}
