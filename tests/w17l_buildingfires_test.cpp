// VERIFIES 0x43C0D0
// BuildingClass::CreateDamageFireAnims (wave 17b, lower range), run by its
// qualified name on the wave 10a ground in a game (the animations are put
// on the map). The pixel offsets go through the world's tactical matrix and
// the building's render coordinates, both asked here the same way; the
// random numbers are drawn again from a copy of the scenario's generator.
// Expected values otherwise by hand from the disassembly.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void Run(World & world)
{
	static BuildingTypeClass type;
	type.Shape = Foundation::_2x2; // 2 + 2 cells
	static FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	static AnimTypeClass burning;
	burning.End = 10;
	burning.LoopEnd = 8;
	burning.Rate = 3;
	static AnimTypeClass smoking;
	smoking.End = 0;
	smoking.LoopEnd = 0;
	smoking.Rate = 3;
	auto & types = world.Rules.DamageFireTypes;
	int const animsBefore = AnimClass::Array.Count;
	int const destroyedBefore = DestroyedObjects.Count;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 1;

	auto ready = [&]() {
		for (AnimClass *& fire : building.DamageFireAnims) {
			fire = nullptr;
		}
		for (Point2D & offset : type.DamageFireOffset) {
			offset = Point2D{0, 0};
		}
		DropAnims(animsBefore, destroyedBefore);
	};
	auto at = [&](Point2D const & offset) {
		Point2D pixel;
		TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &offset);
		CoordStruct render;
		building.GetRenderCoords(&render);
		return CoordStruct{pixel.X + render.X, pixel.Y + render.Y, render.Z};
	};

	// No fire types: nothing, no random number.
	types.Clear();
	ready();
	type.DamageFireOffset[0] = Point2D{10, 20};
	Randomizer const before = ScenarioClass::Instance->Random;
	building.BuildingClass::CreateDamageFireAnims();
	Check("no types: nothing", building.DamageFireAnims[0] == nullptr && AnimClass::Array.Count == animsBefore
		&& ScenarioClass::Instance->Random.Next1 == before.Next1 && ScenarioClass::Instance->Random.Next2 == before.Next2);

	// Two types; three offsets, then (0, 0) ends the walk.
	types.AddItem(&burning);
	types.AddItem(&smoking);
	ready();
	type.DamageFireOffset[0] = Point2D{10, 20};  // ((20 - 60) * 3 >> 1) - 10 = -70
	type.DamageFireOffset[1] = Point2D{-5, 59};  // (-3 >> 1) - 10 = -12 (rounded down)
	type.DamageFireOffset[2] = Point2D{30, 100}; // (120 >> 1) - 10 = 50, kept at 0
	type.DamageFireOffset[4] = Point2D{1, 1};    // after the (0, 0) at 3: never reached
	Randomizer copy = ScenarioClass::Instance->Random;
	int pick = copy.RandomRanged(0, 1);
	AnimTypeClass * expected[3];
	int frames[3] = {0, 0, 0};
	for (int i = 0; i < 3; ++i) {
		expected[i] = pick == 0 ? &burning : &smoking;
		if (expected[i] == &burning) {
			frames[i] = copy.RandomRanged(0, 9);
		}
		pick = (pick + 1) % 2;
	}
	building.BuildingClass::CreateDamageFireAnims();
	bool made = true;
	for (int i = 0; i < 3; ++i) {
		made = made && building.DamageFireAnims[i] != nullptr;
	}
	Check("three fires made, the walk ended at (0, 0)", made && building.DamageFireAnims[3] == nullptr
		&& building.DamageFireAnims[4] == nullptr && AnimClass::Array.Count == animsBefore + 3);
	if (made) {
		int const zs[3] = {-70, -12, 0};
		for (int i = 0; i < 3; ++i) {
			AnimClass const & fire = *building.DamageFireAnims[i];
			CoordStruct const where = at(type.DamageFireOffset[i]);
			Check("fire: the types in turn from the random one", fire.Type == expected[i]);
			Check("fire: one loop, flags 0x600", fire.AnimFlags == 0x600u && fire.RemainingIterations == 1);
			Check("fire: at the offset through the matrix plus the render coordinates",
				fire.Location.X == where.X && fire.Location.Y == where.Y);
			CheckIs("fire: ZAdjust", fire.ZAdjust, zs[i]);
			CheckIs("fire: a random frame below End (0 without one)", fire.Animation.Value, frames[i]);
		}
		Check("the generator drawn as many times", ScenarioClass::Instance->Random.Next1 == copy.Next1
			&& ScenarioClass::Instance->Random.Next2 == copy.Next2);
	}

	// A slot burning already ends the walk there.
	ready();
	type.DamageFireOffset[0] = Point2D{10, 20};
	type.DamageFireOffset[1] = Point2D{10, 20};
	type.DamageFireOffset[2] = Point2D{10, 20};
	AnimClass standing;
	building.DamageFireAnims[1] = &standing;
	building.BuildingClass::CreateDamageFireAnims();
	Check("burning slot: the walk ends", building.DamageFireAnims[0] != nullptr
		&& building.DamageFireAnims[1] == &standing && building.DamageFireAnims[2] == nullptr
		&& AnimClass::Array.Count == animsBefore + 1);
	building.DamageFireAnims[1] = nullptr;

	ready();
	types.Clear();
	Game::IsActive = savedActive;
	Unsorted::ScenarioInit = savedInit;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	Run(w);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
