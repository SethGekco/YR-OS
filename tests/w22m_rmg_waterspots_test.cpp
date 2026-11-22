// Wave 22b (middle range): MapClass::FindWaterSpots (map/mapwaterspots),
// one of the map's cell searches the random-map code's neighbourhood
// holds, on the wave 10a world (16 x 16 cells, 16 zone entries a row) with
// one movement zone table: every cell in zone 7 but those whose entry is
// set to 1 (zone 9). Expected values by hand from the pseudocode and
// disassembly.
// VERIFIES 0x583C60
#include "w10a_world.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <utility>
#include <vector>

namespace {

using W10a::Check;

CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

void SetPassability(int x, int y, int passability)
{
	MapClass::Instance.GetCellAt(At(x, y))->Passability = passability;
}

void SetZone(int x, int y, int entry)
{
	MapClass & map = MapClass::Instance;
	map.LevelAndPassability[map.GetLevelAndPassabilityIndex(At(x, y))].ZoneArrayIndex =
		static_cast<unsigned short>(entry);
}

void Clear()
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			SetPassability(x, y, 0);
			SetZone(x, y, 0);
		}
	}
}

bool Found(DynamicVectorClass<CellStruct> const & spots, std::vector<std::pair<int, int>> const & cells)
{
	if (spots.Count != static_cast<int>(cells.size())) {
		std::printf("%d spots:", spots.Count);
		for (int i = 0; i < spots.Count; ++i) {
			std::printf(" (%d, %d)", spots.Items[i].X, spots.Items[i].Y);
		}
		std::printf("\n");
		return false;
	}
	for (int i = 0; i < spots.Count; ++i) {
		if (spots.Items[i].X != cells[static_cast<std::size_t>(i)].first
			|| spots.Items[i].Y != cells[static_cast<std::size_t>(i)].second) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	MapClass & map = MapClass::Instance;
	static unsigned short zones[2] = {7, 9};
	map.MovementZones[2] = zones;
	MovementZone const zone = static_cast<MovementZone>(2);
	CellStruct const centre = At(8, 8);

	// Ring 1: for i -1, 0, 1 the east and west cells, then (but at the
	// corners) the south and north ones.
	Clear();
	SetPassability(7, 7, 4);  // west, i -1
	SetPassability(9, 8, 4);  // east, i 0
	SetPassability(7, 8, 3);  // west, i 0: a beach
	SetPassability(8, 9, 4);  // south, i 0
	SetPassability(8, 7, 4);  // north, i 0
	SetPassability(9, 9, 4);  // east, i 1 (a corner: found from the side)
	SetPassability(10, 8, 1); // ring 2, not water
	{
		DynamicVectorClass<CellStruct> spots;
		map.FindWaterSpots(&centre, 1, 100, zone, 7, &spots, 1, 1);
		Check("ring 1, in order", Found(spots, {{7, 7}, {9, 8}, {7, 8}, {8, 9}, {8, 7}, {9, 9}}));
	}
	// Another zone.
	{
		DynamicVectorClass<CellStruct> spots;
		map.FindWaterSpots(&centre, 1, 100, zone, 9, &spots, 1, 1);
		Check("zone 9: none", spots.Count == 0);
		SetZone(9, 8, 1);
		SetZone(8, 9, 1);
		map.FindWaterSpots(&centre, 1, 100, zone, 9, &spots, 1, 1);
		Check("zone 9: two", Found(spots, {{9, 8}, {8, 9}}));
		SetZone(9, 8, 0);
		SetZone(8, 9, 0);
	}
	// Blocks of 2 x 1: the cell to the right must be water too.
	{
		SetPassability(8, 8, 4);
		DynamicVectorClass<CellStruct> spots;
		map.FindWaterSpots(&centre, 1, 100, zone, 7, &spots, 2, 1);
		// (7, 7) + (8, 7), (7, 8) + (8, 8), (8, 9) + (9, 9); (9, 8) needs
		// (10, 8), (8, 7) (9, 7), (9, 9) (10, 9).
		Check("blocks 2 x 1", Found(spots, {{7, 7}, {7, 8}, {8, 9}}));
		SetPassability(8, 8, 0);
	}
	// Up to `most`: the ring is finished, then the search stops.
	{
		SetPassability(10, 8, 4); // ring 2, east, i 0
		DynamicVectorClass<CellStruct> spots;
		map.FindWaterSpots(&centre, 3, 5, zone, 7, &spots, 1, 1);
		Check("most 5: ring 1 has 6", spots.Count == 6);
		map.FindWaterSpots(&centre, 2, 100, zone, 7, &spots, 1, 1);
		Check("ring 2 after ring 1", spots.Count == 6 + 6 + 1 && spots.Items[12].X == 10 && spots.Items[12].Y == 8);
		DynamicVectorClass<CellStruct> none;
		map.FindWaterSpots(&centre, 0, 100, zone, 7, &none, 1, 1);
		Check("radius 0: nothing", none.Count == 0);
	}

	map.MovementZones[2] = nullptr;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
