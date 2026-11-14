// VERIFIES 0x565BC0 (MapClass::InitCells (?))
// VERIFIES 0x578AC0 (MapClass::CountRedraw (?))
// VERIFIES 0x5866C0 (MapClass::FogUnrevealedCells (?))
// VERIFIES 0x56BD40 (MapClass::PlaceRandomCrate (?))
//
// Wave 14b, middle range: four MapClass members. Expected values by hand
// from the disassembly. The cells the fog walk visits are the cell
// iterator's (verified elsewhere), walked here too; the random cells are a
// copy of the scenario's randomizer drawn in the same order (the
// randomizer is verified elsewhere). The crate setup follows
// w10m_base_test's PlacePowerupCrate test.
#include "w10a_world.h"

#include "overlay/overlayclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

void TestInitCells()
{
	MapClass & map = MapClass::Instance;
	CellClass first;
	CellClass second;
	CellClass * items[3] = {&first, nullptr, &second};
	CellClass ** const savedItems = map.Cells.Items;
	int const savedCapacity = map.Cells.Capacity;
	map.Cells.Items = items;
	map.Cells.Capacity = 3;

	first.MapCoords = CellStruct{5, 6};
	first.Level = 4;
	first.OverlayTypeIndex = 7;
	first.Intensity_Terrain = 300;
	first.Flags = 0xFFFFFFFFu;
	first.AltFlags = 0xFFFFFFFFu;
	first.OccupationFlags = 0x12345678u;
	first.AltOccupationFlags = 0x9ABCDEF0u;
	second.Flags = 0x400003u;
	second.IsoTileTypeIndex = 3;
	int const firstId = first.UniqueID;
	map.unknown_134 = 99;

	map.InitCells();
	Check("init: +0x134 cleared", map.unknown_134 == 0);
	Check("init: the cell made afresh", first.MapCoords.X == 0 && first.MapCoords.Y == 0 && first.Level == 0
		&& first.OverlayTypeIndex == -1 && first.Intensity_Terrain == 1000 && first.IsoTileTypeIndex == 0xFFFF);
	Check("init: a new id", first.UniqueID != firstId);
	Check("init: the upper bits kept", first.Flags == 0xFF800000u && first.AltFlags == 0xFFFFFFE0u
		&& first.OccupationFlags == 0x12345600u && first.AltOccupationFlags == 0x9ABCDE00u);
	Check("init: the second cell too", second.Flags == 0 && second.IsoTileTypeIndex == 0xFFFF);

	// Entries past the capacity are not looked at.
	second.Level = 2;
	map.Cells.Capacity = 2;
	map.InitCells();
	Check("init: within the capacity only", second.Level == 2);

	map.Cells.Items = savedItems;
	map.Cells.Capacity = savedCapacity;
}

void TestCountRedraw()
{
	MapClass & map = MapClass::Instance;
	unsigned char const saved = map.Redraws;
	map.Redraws = 5;
	map.CountRedraw();
	Check("redraw: counted", map.Redraws == 6);
	map.Redraws = 0xFF;
	map.CountRedraw();
	Check("redraw: a byte, wraps", map.Redraws == 0);
	map.Redraws = saved;
}

void TestFog()
{
	world.Reset();
	MapClass & map = MapClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	unsigned const savedFlags = scenario.SpecialFlags;
	scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);

	// The cells the walk visits; every other one of them uncovered.
	std::vector<CellClass *> visited;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		visited.push_back(cell);
	}
	Check("fog: the walk visits cells", visited.size() > 4);
	for (std::size_t i = 0; i < visited.size(); i += 2) {
		visited[i]->Flags |= static_cast<unsigned>(CellFlag::EdgeRevealed);
	}
	// A cell the walk does not visit stays as it is.
	CellClass & outside = world.At(0, 0);
	bool outsideVisited = false;
	for (CellClass * cell : visited) {
		outsideVisited = outsideVisited || cell == &outside;
	}
	Check("fog: (0, 0) is not walked", !outsideVisited);

	// Mid-walk iterator state is reset first.
	map.CellIterator_NextCell = nullptr;
	map.CellIterator_CurrentY = 0;
	map.FogUnrevealedCells();
	// All cells are at level 0: FogCell fogs the cell itself only.
	bool right = true;
	for (std::size_t i = 0; i < visited.size(); ++i) {
		bool const fogged = (visited[i]->Flags & static_cast<unsigned>(CellFlag::Fogged)) != 0;
		right = right && fogged == (i % 2 == 1);
	}
	Check("fog: the cells never uncovered fogged, the others not", right);
	Check("fog: an unwalked cell untouched", (outside.Flags & static_cast<unsigned>(CellFlag::Fogged)) == 0);

	// Without fog of war FogCell does nothing.
	world.Reset();
	scenario.SpecialFlags = savedFlags & ~static_cast<unsigned>(ScenarioFlag::FogOfWar);
	map.FogUnrevealedCells();
	bool none = true;
	for (CellClass * cell : visited) {
		none = none && (cell->Flags & static_cast<unsigned>(CellFlag::Fogged)) == 0;
	}
	Check("fog: no fog of war, nothing", none);
	scenario.SpecialFlags = savedFlags;
	world.Reset();
}

void TestRandomCrate()
{
	world.Reset();
	World::Forget();
	MapClass & map = MapClass::Instance;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	static OverlayTypeClass crateType;
	static OverlayTypeClass other;
	static OverlayTypeClass * overlayItems[2] = {&crateType, &other};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 2);
	crateType.ArrayIndex = 0;
	other.ArrayIndex = 1;
	world.Rules.WoodCrateImg = &crateType;
	world.Rules.WaterCrateImg = &crateType;
	world.Rules.CrateRegen = 1.0;
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{1, 1};
	}
	int const savedOverlays = OverlayClass::Array.Count;
	LTRBStruct const savedBounds = map.MapCoordBounds;
	Randomizer & random = ScenarioClass::Instance->Random;

	// Every crate in use: false, nothing drawn.
	map.MapCoordBounds = LTRBStruct{6, 6, 2, 2};
	Randomizer before = random;
	Check("crate: none free, false", !map.PlaceRandomCrate());
	Check("crate: none free, nothing drawn", random.Random() == before.Random());

	// The first free crate goes to the drawn cell: X then Y, each Left/Top
	// plus RandomRanged(0, Right/Bottom - 1); the place near it is the cell
	// itself on clear ground.
	map.Crates[3].Location = CellStruct{0, 0};
	map.Crates[9].Location = CellStruct{0, 0};
	Randomizer copy = random;
	int const x = 6 + copy.RandomRanged(0, 1);
	int const y = 6 + copy.RandomRanged(0, 1);
	Check("crate: put", map.PlaceRandomCrate());
	Check("crate: the first free crate, at the drawn cell", map.Crates[3].Location.X == x
		&& map.Crates[3].Location.Y == y && map.Crates[9].Location.X == 0);
	// (Whether the cell shows it is OverlayClass::Mark's doing, as in
	// w10m_base_test.)
	Check("crate: an overlay of the wood crate made", OverlayClass::Array.Count == savedOverlays + 1
		&& OverlayClass::Array.Items[OverlayClass::Array.Count - 1]->Type == &crateType);

	// A cell that cannot take the crate (an overlay there), the only one
	// in the bounds: 1000 tries, then false.
	map.MapCoordBounds = LTRBStruct{7, 7, 1, 1};
	world.At(7, 7).OverlayTypeIndex = 1;
	copy = random;
	for (int i = 0; i < 2000; ++i) {
		copy.RandomRanged(0, 0);
	}
	Check("crate: every try failed", !map.PlaceRandomCrate() && map.Crates[9].Location.X == 0);
	Check("crate: two draws a try, 1000 tries", random.Random() == copy.Random());
	world.At(7, 7).OverlayTypeIndex = -1;

	while (OverlayClass::Array.Count > savedOverlays) {
		OverlayClass * const overlay = OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
		OverlayClass::Array.RemoveItem(OverlayClass::Array.Count - 1);
		delete overlay;
	}
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
		crate.CrateTimer = CDTimerClass{};
	}
	map.MapCoordBounds = savedBounds;
	world.Rules.WoodCrateImg = nullptr;
	world.Rules.WaterCrateImg = nullptr;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestInitCells();
	TestCountRedraw();
	TestFog();
	TestRandomCrate();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
