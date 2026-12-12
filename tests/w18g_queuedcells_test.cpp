// The radar's queued cells drawn into its pixel buffer and picture (wave
// 18g): RadarClass::DrawQueuedCells. The map is the one of
// w15g_radarpicture_test: 3 wide (MapRect {0, 0, 3, 8}, VisibleRect {0, 0,
// 3, 3}), cells (1, 3), (2, 2), (3, 1), (2, 3), (3, 2) on tiles of their
// own colour (x * 30, y * 30, 50) (tests/w15l_radartiles.h; the real
// GetRadarColors gives both halves that colour). The usable area is 3 <
// x + y <= 11, x - y < 3, y - x < 3. The buffer is 6 by 2 (every byte
// 0xEE), the picture 12 by 4 at scale 2, so sub_6547C0 (converted, wave
// 15g) answers {2 X, 2 Y, 2 (X + W) + 1 - 2 X, 2 (Y + 1) + 1 - 2 Y}, cut
// to 12 x 4, for a cell's pixels {X, Y, W, 1}. Expected values by hand.
// VERIFIES 0x655250
#include "fakes.h"
#include "w15l_radartiles.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Rgb
{
	int R;
	int G;
	int B;
};

Rgb Colour(int x, int y)
{
	return Rgb{x * 30, y * 30, 50};
}

Rgb const Untouched{0xEE, 0xEE, 0xEE};

bool PixelIs(RadarClass const & radar, int index, Rgb expected)
{
	unsigned char const * const pixel = radar.unknown_123C + index * 3;
	return pixel[0] == expected.R && pixel[1] == expected.G && pixel[2] == expected.B;
}

bool RectIs(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// The buffer back to 0xEE, the queue to `cells` (in that order), the
// answer field to a value the call must overwrite.
void Prepare(RadarClass & radar, std::vector<CellStruct> const & cells)
{
	std::memset(radar.unknown_123C, 0xEE, 36);
	radar.unknown_cells_1224.Clear();
	for (CellStruct const & cell : cells) {
		radar.unknown_cells_1224.AddItem(cell);
	}
	radar.unknown_rect_1248 = RectangleStruct{-7, -7, -7, -7};
}

void TestTwoCells(RadarClass & radar)
{
	// Columns 2 - y + x, rows x + y - 4. From the last: (3, 2) at column 3,
	// row 1 colours pixels 9 and 10 and draws {6, 2, 5, 2} (bottom 5 cut
	// to 4); (1, 3) at column 0, row 0, two wide, colours 0 and 1 and
	// draws {0, 0, 5, 3}; (0, 2) is outside the usable area (x + y 2).
	// The union: {6, 2, 5, 2} grows left by 6 and up by 2: {0, 0, 11, 4}.
	radar.unknown_1490 = 2;
	radar.unknown_1498 = 4;
	Prepare(radar, {CellStruct{0, 2}, CellStruct{1, 3}, CellStruct{3, 2}});
	radar.DrawQueuedCells();
	Check("two cells: (1, 3) on pixels 0 and 1", PixelIs(radar, 0, Colour(1, 3)) && PixelIs(radar, 1, Colour(1, 3)));
	Check("two cells: (3, 2) on pixels 9 and 10", PixelIs(radar, 9, Colour(3, 2)) && PixelIs(radar, 10, Colour(3, 2)));
	bool rest = true;
	for (int index : {2, 3, 4, 5, 6, 7, 8, 11}) {
		rest = rest && PixelIs(radar, index, Untouched);
	}
	Check("two cells: the rest untouched", rest);
	Check("two cells: the union drawn", RectIs(radar.unknown_rect_1248, 0, 0, 11, 4));
	Check("two cells: the queue cleared", radar.unknown_cells_1224.Count == 0);
	Check("two cells: the bits made", radar.unknown_1274 != nullptr);
}

void TestFirstColumn(RadarClass & radar)
{
	// Columns 1 - y + x. From the last: (2, 2) at column 1, row 0 colours
	// pixels 1 and 2 and draws {2, 0, 5, 3}; (1, 3) at column -1 becomes
	// column 0, one wide, and its second colour goes one pixel right, on
	// pixel 1 (over (2, 2)'s), pixel 0 left as it was; it draws {0, 0, 3,
	// 3}. The union: {0, 0, 7, 3}.
	radar.unknown_1490 = 1;
	radar.unknown_1498 = 4;
	Prepare(radar, {CellStruct{1, 3}, CellStruct{2, 2}});
	radar.DrawQueuedCells();
	Check("first column: pixel 0 untouched", PixelIs(radar, 0, Untouched));
	Check("first column: pixel 1 from the first cell, drawn last", PixelIs(radar, 1, Colour(1, 3)));
	Check("first column: pixel 2", PixelIs(radar, 2, Colour(2, 2)) && PixelIs(radar, 3, Untouched));
	Check("first column: the union drawn", RectIs(radar.unknown_rect_1248, 0, 0, 7, 3));
}

void TestLastColumn(RadarClass & radar)
{
	// Columns 4 - y + x; the last column is 2 * 3 - 1 = 5. From the last:
	// (3, 2) at column 5, row 1, one wide, its first colour on pixel 11
	// alone; it draws {10, 2, 2, 2} (right 13 cut to 12). (2, 2) at column
	// 4, row 0, two wide, on pixels 4 and 5; it draws {8, 0, 4, 3}. The
	// union: {8, 0, 4, 4}.
	radar.unknown_1490 = 4;
	radar.unknown_1498 = 4;
	Prepare(radar, {CellStruct{2, 2}, CellStruct{3, 2}});
	radar.DrawQueuedCells();
	Check("last column: one pixel", PixelIs(radar, 11, Colour(3, 2)) && PixelIs(radar, 10, Untouched));
	Check("last column: a whole cell", PixelIs(radar, 4, Colour(2, 2)) && PixelIs(radar, 5, Colour(2, 2)));
	Check("last column: the union drawn", RectIs(radar.unknown_rect_1248, 8, 0, 4, 4));
}

void TestCut(RadarClass & radar)
{
	// A buffer row of 5 (unknown_1240; the block is larger): (3, 2) at
	// column 3 - 2 + 3 = 4, row 1, two wide, is cut to one pixel at 4, its
	// first colour on 5 + 4 = 9. It draws {8, 2, 3, 2}.
	radar.unknown_1240 = 5;
	radar.unknown_1490 = 3;
	radar.unknown_1498 = 4;
	Prepare(radar, {CellStruct{3, 2}});
	radar.DrawQueuedCells();
	Check("cut: one pixel", PixelIs(radar, 9, Colour(3, 2)) && PixelIs(radar, 10, Untouched)
		&& PixelIs(radar, 8, Untouched));
	Check("cut: drawn", RectIs(radar.unknown_rect_1248, 8, 2, 3, 2));
	radar.unknown_1240 = 6;
}

void TestOutside(RadarClass & radar)
{
	// Columns 6 - y + x: (2, 2) at 6 and (3, 1) at 8 lie right of the
	// buffer: nothing coloured, nothing drawn, the answer all zero.
	radar.unknown_1490 = 6;
	radar.unknown_1498 = 4;
	Prepare(radar, {CellStruct{2, 2}, CellStruct{3, 1}});
	radar.DrawQueuedCells();
	bool rest = true;
	for (int index = 0; index < 12; ++index) {
		rest = rest && PixelIs(radar, index, Untouched);
	}
	Check("outside: untouched", rest);
	Check("outside: nothing drawn", RectIs(radar.unknown_rect_1248, 0, 0, 0, 0));
	Check("outside: the queue cleared", radar.unknown_cells_1224.Count == 0);

	// An empty queue: the answer all zero as well.
	Prepare(radar, {});
	radar.DrawQueuedCells();
	Check("empty: nothing drawn", RectIs(radar.unknown_rect_1248, 0, 0, 0, 0));
}

} // namespace

int main()
{
	MapClass & map = MapClass::Instance;
	RadarClass & radar = RadarClass::Instance;

	static CellClass cells[5];
	static std::vector<CellClass *> pointers(0x40000, nullptr);
	CellStruct const places[5] = {{1, 3}, {2, 2}, {3, 1}, {2, 3}, {3, 2}};
	for (int i = 0; i < 5; ++i) {
		cells[i].MapCoords = places[i];
		pointers[static_cast<std::size_t>(places[i].Y * 0x200 + places[i].X)] = &cells[i];
	}
	CellClass ** const savedCells = map.Cells.Items;
	RectangleStruct const savedMapRect = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	map.Cells.Items = pointers.data();
	map.MapRect = RectangleStruct{0, 0, 3, 8};
	map.VisibleRect = RectangleStruct{0, 0, 3, 3};
	ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Theater = 0;
	W15l::RadarTiles tiles;
	for (int i = 0; i < 5; ++i) {
		Rgb const color = Colour(places[i].X, places[i].Y);
		tiles.Give(cells[i], ColorStruct{static_cast<unsigned char>(color.R), static_cast<unsigned char>(color.G),
			static_cast<unsigned char>(color.B)});
	}

	// The buffer 6 by 2 and the picture 12 by 4 at scale 2.
	radar.unknown_123C = static_cast<unsigned char *>(::operator new(36));
	radar.unknown_1240 = 6;
	radar.unknown_1244 = 2;
	radar.unknown_1220 = new BSurface(12, 4);
	radar.RadarSizeFactor = 2.0f;

	TestTwoCells(radar);
	TestFirstColumn(radar);
	TestLastColumn(radar);
	TestCut(radar);
	TestOutside(radar);

	::operator delete(radar.unknown_123C);
	radar.unknown_123C = nullptr;
	::operator delete(radar.unknown_1274);
	radar.unknown_1274 = nullptr;
	delete radar.unknown_1220;
	radar.unknown_1220 = nullptr;
	radar.unknown_cells_1224.Clear();
	ScenarioClass::Instance = savedScenario;
	map.Cells.Items = savedCells;
	map.MapRect = savedMapRect;
	map.VisibleRect = savedVisible;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
