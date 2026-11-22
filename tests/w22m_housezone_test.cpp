// Wave 22b (middle range): HouseClass::ZoneCenterCell (0x4FFDD0), the
// middle cell of each of the five zones round a base. The W10a world's
// cells are flat: the centre of cell (7, 7) is (1920, 1920, 0). Expected
// values by hand from the disassembly: the offsets are three times Radius
// leptons, chosen so that the sine and cosine tables' last bits cannot
// move a result across a cell's edge; the cell is the position divided by
// 256 toward zero (so -600 leptons is cell -2, not -3).
// VERIFIES 0x4FFDD0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"

#include <memory>

using namespace W10a;

namespace {

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

CellStruct Zone(HouseClass const & house, int zone)
{
	CellStruct result{-99, -99};
	CellStruct const * const answer = house.ZoneCenterCell(&result, zone);
	Check("answers `result`", answer == &result);
	return result;
}

void TestZones()
{
	auto house = std::make_unique<HouseClass>();
	house->BaseCenter = CellStruct{7, 7};
	house->BaseSpawnCell = CellStruct{3, 4};
	house->Radius = 0x100; // 768 leptons out

	Check("zone 0: the base centre", Same(Zone(*house, 0), 7, 7));
	// North: y 1920 - 768 = 1152 (cell 4.5); east: x 2688 (10.5); south
	// (CoordAlong, 0x8000): y 2688; west: x 1152.
	Check("zone 1: north", Same(Zone(*house, 1), 7, 4));
	Check("zone 2: east", Same(Zone(*house, 2), 10, 7));
	Check("zone 3: south", Same(Zone(*house, 3), 7, 10));
	Check("zone 4: west", Same(Zone(*house, 4), 4, 7));
	Check("zone 5: the zero cell", Same(Zone(*house, 5), 0, 0));
	Check("zone -1: the zero cell", Same(Zone(*house, -1), 0, 0));

	// The spawn cell stands in for an unset centre, for zone 0 and as the
	// others' middle: the centre of (3, 4) is (896, 1152).
	house->BaseCenter = CellStruct{0, 0};
	Check("spawn: zone 0", Same(Zone(*house, 0), 3, 4));
	Check("spawn: zone 1", Same(Zone(*house, 1), 3, 1)); // y 384
	Check("spawn: zone 2", Same(Zone(*house, 2), 6, 4)); // x 1664
	Check("spawn: zone 3", Same(Zone(*house, 3), 3, 7)); // y 1920
	Check("spawn: zone 4", Same(Zone(*house, 4), 0, 4)); // x 128

	// No centre at all: the zero position is the middle; 600 leptons out,
	// the negative sides round toward zero.
	house->BaseSpawnCell = CellStruct{0, 0};
	house->Radius = 200;
	Check("none: zone 0, the zero cell", Same(Zone(*house, 0), 0, 0));
	Check("none: zone 1, y -600", Same(Zone(*house, 1), 0, -2));
	Check("none: zone 2, x 600", Same(Zone(*house, 2), 2, 0));
	Check("none: zone 3, y 600", Same(Zone(*house, 3), 0, 2));
	Check("none: zone 4, x -600", Same(Zone(*house, 4), -2, 0));

	// No radius: every zone's middle is the centre's cell.
	house->BaseCenter = CellStruct{7, 7};
	house->Radius = 0;
	for (int zone = 1; zone <= 4; ++zone) {
		Check("radius 0: the centre's cell", Same(Zone(*house, zone), 7, 7));
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	TestZones();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
