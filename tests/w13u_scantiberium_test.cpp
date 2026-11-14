// TechnoClass::ScanForTiberium (slot 206; wave 13b, upper range), run by
// its qualified name on the wave 10a ground. Expected values by hand from
// the disassembly of 0x70F8F0: the object's own cell when it is ore land;
// otherwise ring by ring (1 .. range-1; each side from -ring to ring, top,
// bottom, left, right) the ore land cell holding the most ore, the first
// found on a tie, the first ring with any ore ending the search; the zero
// cell (0xB0EA50) when none is found. Unlike FootClass's 0x4DD0A0 no
// harvestable test is asked, and ore land with no ore (value 0) still beats
// the starting -1.
// VERIFIES 0x70F8F0
#include "w12n_common.h"

#include "overlaytype/overlaytypeclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

void TestScan()
{
	World & w = *world;
	w.Reset();

	// Overlay 1 is ore worth 7 a unit.
	static OverlayTypeClass overlays[2];
	for (int i = 0; i < 2; ++i) {
		overlays[i].ArrayIndex = i;
		OverlayTypeClass::Array.AddItem(&overlays[i]);
	}
	overlays[1].Tiberium = true;
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &overlays[1];
	ore.NumImages = 1;
	ore.Value = 7;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass ** const oldOres = TiberiumClass::Array.Items;
	int const oldOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = ores;
	TiberiumClass::Array.Count = 1;
	// Ore of `units` units on an ore land cell.
	auto const seed = [&](int x, int y, int units) {
		CellClass & cell = w.At(x, y);
		cell.Land = LandType::Tiberium;
		cell.OverlayTypeIndex = 1;
		cell.OverlayData = static_cast<unsigned char>(units - 1);
	};

	static UnitTypeClass type;
	FakeUnit scout;
	scout.Type = &type;
	Place(scout, Centre(5, 5));
	auto const scan = [&](int range) {
		CellStruct found{-7, -7};
		CellStruct const * const answer = scout.TechnoClass::ScanForTiberium(&found, range, 99);
		return answer == &found ? found : CellStruct{-9, -9};
	};
	auto const is = [](CellStruct const & cell, int x, int y) { return cell.X == x && cell.Y == y; };

	CellStruct got = scan(4);
	Check("no ore: the zero cell", is(got, 0, 0));

	// Its own cell of ore land: that cell (even with no ore on it).
	w.At(5, 5).Land = LandType::Tiberium;
	got = scan(4);
	Check("own cell of ore land: that cell", is(got, 5, 5));
	w.Reset();

	// The richest cell of the first ring with ore wins.
	seed(4, 4, 1); // 7
	seed(6, 5, 3); // 21
	seed(7, 5, 9); // ring 2, 63
	got = scan(4);
	Check("ring 1: the richest", is(got, 6, 5));

	// Equal values: the first in the walk. (5, 4) is on the top row with
	// i = 0; (6, 6) on the bottom row with i = 1.
	w.Reset();
	seed(6, 6, 2);
	seed(5, 4, 2);
	got = scan(4);
	Check("equal values: the top row's first", is(got, 5, 4));
	// The corner (4, 4) comes before both (top row, i = -1).
	seed(4, 4, 2);
	got = scan(4);
	Check("equal values: the corner first", is(got, 4, 4));
	// The left side (4, 5) at i = 0 comes after the top and bottom rows
	// of the same i: (5, 4) still first.
	w.Reset();
	seed(4, 5, 2);
	seed(5, 4, 2);
	got = scan(4);
	Check("equal values: top before left", is(got, 5, 4));
	// The right side's (6, 4) at i = -1 (right column, top) before the top
	// row's (5, 4) at i = 0.
	seed(6, 4, 2);
	got = scan(4);
	Check("equal values: right side at i -1 before top at i 0", is(got, 6, 4));

	// Ore land with no ore is worth 0: still taken over nothing, and lost
	// to any ore.
	w.Reset();
	w.At(6, 6).Land = LandType::Tiberium;
	got = scan(4);
	Check("bare ore land: taken", is(got, 6, 6));
	seed(4, 6, 1);
	got = scan(4);
	Check("bare ore land: loses to ore", is(got, 4, 6));

	// Ring 2 only when ring 1 has nothing; `range` excludes its ring.
	w.Reset();
	seed(7, 5, 2);
	got = scan(3);
	Check("ring 2 when ring 1 is bare", is(got, 7, 5));
	got = scan(2);
	Check("range 2: ring 1 only, nothing", is(got, 0, 0));
	got = scan(1);
	Check("range 1: no ring at all", is(got, 0, 0));
	got = scan(0);
	Check("range 0: nothing", is(got, 0, 0));
	// Ore that is not on ore land is not taken.
	w.At(7, 5).Land = LandType::Clear;
	got = scan(3);
	Check("ore value on other land: not taken", is(got, 0, 0));

	// The cell is the object's coordinates over 256: a corner of the cell.
	w.Reset();
	seed(8, 5, 1);
	scout.Location = CoordStruct{7 * 256 + 255, 5 * 256 + 1, 0};
	got = scan(2);
	Check("cell from the coordinates", is(got, 8, 5));

	w.Reset();
	scout.Type = nullptr;
	OverlayTypeClass::Array.Clear();
	TiberiumClass::Array.Items = oldOres;
	TiberiumClass::Array.Count = oldOreCount;
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestScan();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
