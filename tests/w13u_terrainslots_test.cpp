// TerrainClass's slots 60, 94, 95 and 107 (wave 13b, upper range) on the
// wave 10a world. Expected values by hand from the disassembly of
// 0x71C110 (the type's occupation bits by theater set on the cell under
// the position), 0x71C5B0 (a wooden tree that neither burns nor crumbles
// catches fire: a scenario draw, an animation when AnimClass can be made,
// IsBurning), 0x71C6B0 (a burning tree goes out; a dead one disappears,
// is marked Change and starts crumbling: the stage from 0, 2 frames at
// rate 2) and 0x71C4D0 (7 at the first foundation cell that cannot hold
// the object as speed type 1, or 5 when it is WaterBound; 0 when all can).
// The bodies are called by their qualified names on Concrete<TerrainClass>
// (tests/fakes.h), whose Disappear and Mark record.
// VERIFIES 0x71C110
// VERIFIES 0x71C5B0
// VERIFIES 0x71C6B0
// VERIFIES 0x71C4D0
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "fakes.h"
#include "ground/groundtype.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "target/targetindex.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * theWorld = nullptr;

void Forget(TerrainClass * object)
{
	int const index = TerrainClass::Array.FindItemIndex(object);
	if (index != -1) {
		TerrainClass::Array.RemoveItem(index);
	}
	TargetIndex.Remove_Index(object->Fetch_ID());
}

// A tree whose foundation is three cells: its own, the one east and the
// one south-east.
struct WideTree : FakeTerrain
{
	using FakeTerrain::FakeTerrain;
	CellStruct * GetFoundationData(bool) const override
	{
		static CellStruct cells[4] = {{0, 0}, {1, 0}, {1, 1}, {0x7FFF, 0x7FFF}};
		return cells;
	}
};

void TestOccupation()
{
	theWorld->Reset();
	TerrainTypeClass type;
	type.TemperateOccupationBits = 1 | 4;
	type.SnowOccupationBits = 2;
	CellStruct const zero{0, 0};
	FakeTerrain tree(&type, zero);
	CellClass & cell = theWorld->At(4, 1);
	cell.OccupationFlags = 0x1;
	int const savedTheater = theWorld->Scenario.Theater;
	theWorld->Scenario.Theater = 0;
	tree.TerrainClass::MarkAllOccupationBits(CoordStruct{4 * 256 + 200, 1 * 256 + 3, 0});
	Check("occupation: temperate bits 1 and 4 -> 0x4 and 0x10, the rest kept", cell.OccupationFlags == (0x1 | 0x4 | 0x10));
	cell.OccupationFlags = 0;
	theWorld->Scenario.Theater = 1;
	tree.TerrainClass::MarkAllOccupationBits(CoordStruct{4 * 256 + 200, 1 * 256 + 3, 900});
	Check("occupation: snow bit 2 -> 0x8", cell.OccupationFlags == 0x8);
	// Another theater reads the temperate bits.
	cell.OccupationFlags = 0;
	theWorld->Scenario.Theater = 2;
	tree.TerrainClass::MarkAllOccupationBits(CoordStruct{4 * 256, 1 * 256 + 255, 0});
	Check("occupation: urban uses the temperate bits", cell.OccupationFlags == (0x4 | 0x10));
	// The slot 61 twin undoes it.
	tree.TerrainClass::UnmarkAllOccupationBits(CoordStruct{4 * 256, 1 * 256, 0});
	Check("occupation: unmarked again", cell.OccupationFlags == 0);
	theWorld->Scenario.Theater = savedTheater;
	Forget(&tree);
}

void TestFit()
{
	theWorld->Reset();
	float & clearTrack = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	float & clearFloat = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[5];
	float & waterTrack = GroundType::Array[static_cast<int>(LandType::Water)].Cost[1];
	float & waterFloat = GroundType::Array[static_cast<int>(LandType::Water)].Cost[5];
	float const saved[4] = {clearTrack, clearFloat, waterTrack, waterFloat};
	clearTrack = 1.0f;
	clearFloat = 0.0f;
	waterTrack = 0.0f;
	waterFloat = 1.0f;

	TerrainTypeClass type;
	CellStruct const zero{0, 0};
	WideTree tree(&type, zero);
	for (int y = 4; y <= 7; ++y) {
		for (int x = 4; x <= 7; ++x) {
			theWorld->At(x, y).Land = LandType::Clear;
		}
	}
	CellClass & here = theWorld->At(5, 5);
	Check("fit: three clear cells", tree.TerrainClass::IsCellOccupied(&here, FacingType(0), 0, nullptr, false) == 0);
	// The third cell (6, 6) is water: a land tree does not fit.
	theWorld->At(6, 6).Land = LandType::Water;
	Check("fit: water under the third cell", tree.TerrainClass::IsCellOccupied(&here, FacingType(0), 0, nullptr, false) == 7);
	// A WaterBound tree asks as speed type 5: the clear cells refuse it.
	type.WaterBound = true;
	Check("fit: water-bound on clear ground", tree.TerrainClass::IsCellOccupied(&here, FacingType(0), 0, nullptr, false) == 7);
	for (int y = 5; y <= 6; ++y) {
		for (int x = 5; x <= 6; ++x) {
			theWorld->At(x, y).Land = LandType::Water;
		}
	}
	Check("fit: water-bound on water", tree.TerrainClass::IsCellOccupied(&here, FacingType(0), 0, nullptr, false) == 0);
	// Only the destination's coordinates are read: the other cell (5, 6)
	// of the square is not in the foundation.
	theWorld->At(5, 6).Land = LandType::Clear;
	Check("fit: a cell outside the foundation", tree.TerrainClass::IsCellOccupied(&here, FacingType(0), 0, nullptr, false) == 0);
	// An overlay on the second cell (6, 5) is in the way.
	theWorld->At(6, 5).OverlayTypeIndex = 3;
	Check("fit: an overlay", tree.TerrainClass::IsCellOccupied(&here, FacingType(0), 0, nullptr, false) == 7);
	theWorld->At(6, 5).OverlayTypeIndex = -1;
	for (int y = 4; y <= 7; ++y) {
		for (int x = 4; x <= 7; ++x) {
			theWorld->At(x, y).Land = LandType::Clear;
		}
	}
	clearTrack = saved[0];
	clearFloat = saved[1];
	waterTrack = saved[2];
	waterFloat = saved[3];
	Forget(&tree);
}

void TestFire()
{
	theWorld->Reset();
	TerrainTypeClass type;
	type.Armor = 6;
	type.Strength = 100;
	CellStruct const zero{0, 0};
	FakeTerrain tree(&type, zero);
	AnimTypeClass fireA;
	AnimTypeClass fireB;
	RulesClass & rules = theWorld->Rules;
	rules.TreeFire.AddItem(&fireA);
	rules.TreeFire.AddItem(&fireB);

	// Not wooden, an ore tree, burning or crumbling: nothing, no draw.
	Randomizer twin = theWorld->Scenario.Random;
	type.Armor = 5;
	Check("ignite: not wood", !tree.TerrainClass::Ignite() && !tree.IsBurning);
	type.Armor = 6;
	type.SpawnsTiberium = true;
	Check("ignite: an ore tree", !tree.TerrainClass::Ignite() && !tree.IsBurning);
	type.SpawnsTiberium = false;
	tree.IsCrumbling = true;
	Check("ignite: crumbling", !tree.TerrainClass::Ignite() && !tree.IsBurning);
	tree.IsCrumbling = false;
	Check("ignite: no draw yet", theWorld->Scenario.Random.Random() == twin.Random());

	int const anims = AnimClass::Array.Count;
	tree.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 40};
	Randomizer peek = theWorld->Scenario.Random;
	int const draw = peek.Random();
	Check("ignite: wood catches fire", tree.TerrainClass::Ignite() && tree.IsBurning);
	twin.Random(); // the draw
	Check("ignite: one draw", theWorld->Scenario.Random.Random() == twin.Random());
	if constexpr (GameNewWorks<AnimClass>) {
		Check("ignite: an animation made", AnimClass::Array.Count == anims + 1);
		if (AnimClass::Array.Count == anims + 1) {
			AnimClass * const fire = AnimClass::Array.Items[anims];
			Check("ignite: the fire by the draw's low bit", fire->Type == ((draw & 1) != 0 ? &fireB : &fireA));
			Check("ignite: owned by the tree", fire->OwnerObject == &tree);
			Check("ignite: drawn 20 lower", fire->ZAdjust == -0x14);
			delete fire;
			Check("ignite: the fire deleted again", AnimClass::Array.Count == anims);
		}
	} else {
		Check("ignite: no animation while AnimClass is abstract", AnimClass::Array.Count == anims);
	}
	Check("ignite: burning already", !tree.TerrainClass::Ignite());

	// Extinguish: a living tree just stops burning.
	tree.Health = 10;
	tree.TerrainClass::Extinguish();
	Check("extinguish: alive, out", !tree.IsBurning && !tree.IsCrumbling && tree.Disappears == 0 && tree.Marks == 0);
	// Not burning: nothing.
	tree.Health = 0;
	tree.TerrainClass::Extinguish();
	Check("extinguish: not burning", !tree.IsCrumbling && tree.Disappears == 0);
	// Burning and crumbling: only the fire goes.
	tree.IsBurning = true;
	tree.IsCrumbling = true;
	tree.TerrainClass::Extinguish();
	Check("extinguish: crumbling already", !tree.IsBurning && tree.Disappears == 0);
	// Burning and dead: gone for good, marked Change, crumbling from 0.
	tree.IsCrumbling = false;
	tree.IsBurning = true;
	tree.Animation.Value = 5;
	tree.Animation.Rate = 9;
	Unsorted::CurrentFrame = 777;
	tree.TerrainClass::Extinguish();
	Check("extinguish: dead: disappears for good", tree.Disappears == 1 && tree.LastDisappearPermanent);
	Check("extinguish: dead: marked Change", tree.Marks == 1 && tree.LastMark == MarkType::Change);
	Check("extinguish: dead: crumbling", tree.IsCrumbling && !tree.IsBurning);
	Check("extinguish: dead: the stage restarted", tree.Animation.Value == 0 && tree.Animation.Rate == 2
		&& tree.Animation.Timer.StartTime == 777 && tree.Animation.Timer.TimeLeft == 2);
	Unsorted::CurrentFrame = 100;

	rules.TreeFire.Clear();
	Forget(&tree);
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	TestOccupation();
	TestFit();
	TestFire();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
