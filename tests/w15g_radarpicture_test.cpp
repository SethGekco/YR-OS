// The radar picture (wave 15g): the cells' colours into the pixel buffer
// (sub_654EA0), the picture made from the buffer (sub_6547C0) and the cell
// or object under a radar point (CellAtRadarPoint). The cells' colours
// come from CellClass::GetRadarColors (0x47C060, converted in wave 15b):
// each cell stands on a tile of its own whose ground shows (x * 30, y * 30,
// 50) on both halves (tests/w15l_radartiles.h). Expected values by hand:
// the cell walk
// of a map 3 wide (0x578350 / 0x578290) visits (1, 3), (2, 2), (3, 1),
// (2, 3), (3, 2) and then (2, 4), which is left out so that the walk ends
// there; the averaging case uses powers of two only, so every product is
// exact; the pixel format is 5-6-5.
// VERIFIES 0x654EA0
// VERIFIES 0x6547C0
// VERIFIES 0x656750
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

bool PixelIs(unsigned char const * pixels, int index, Rgb expected)
{
	unsigned char const * const pixel = pixels + index * 3;
	return pixel[0] == expected.R && pixel[1] == expected.G && pixel[2] == expected.B;
}

// The real GetRadarColors gives both halves of a cell the same colour.
Rgb Left(int x, int y)
{
	return Rgb{x * 30, y * 30, 50};
}

Rgb Right(int x, int y)
{
	return Left(x, y);
}

unsigned short Pack(Rgb color)
{
	return static_cast<unsigned short>(((color.R >> 3) << 11) | ((color.G >> 2) << 5) | (color.B >> 3));
}

unsigned short PictureAt(BSurface & picture, int x, int y)
{
	unsigned short value = 0;
	std::memcpy(&value, static_cast<unsigned char *>(picture.Buffer.Block) + (y * picture.GetWidth() + x) * 2,
		sizeof value);
	return value;
}

// The radar's pixel buffer of `width` by `height`, every byte 0xEE.
void NewBuffer(RadarClass & radar, int width, int height)
{
	std::size_t const bytes = static_cast<std::size_t>(width * height * 3);
	radar.unknown_123C = static_cast<unsigned char *>(::operator new(bytes));
	std::memset(radar.unknown_123C, 0xEE, bytes);
	radar.unknown_1240 = width;
	radar.unknown_1244 = height;
}

void FreeBuffers(RadarClass & radar)
{
	::operator delete(radar.unknown_123C);
	radar.unknown_123C = nullptr;
	::operator delete(radar.unknown_1274);
	radar.unknown_1274 = nullptr;
	delete radar.unknown_1220;
	radar.unknown_1220 = nullptr;
}

void TestCells(RadarClass & radar)
{
	// The columns are x - y + 2 (VisibleRect.X 0, MapRect.Width 3), the
	// rows x + y - 4; the source rectangle 6 wide, the buffer 6 by 2.
	RectangleStruct const rect{0, 0, 6, 2};
	radar.unknown_1498 = 4;
	NewBuffer(radar, 6, 2);
	unsigned char const * const pixels = radar.unknown_123C;

	// The area's columns 1 to 4 and rows 0 and 1: (1, 3) at column 0 has
	// only its right half in (pixel 1); (3, 1) at column 4, the last, only
	// its left (pixel 4); the others both halves.
	RectangleStruct const area{1, 0, 4, 2};
	radar.sub_654EA0(&rect, &area);
	Check("cells: the first column's right half", PixelIs(pixels, 1, Right(1, 3)));
	Check("cells: a whole cell", PixelIs(pixels, 2, Left(2, 2)) && PixelIs(pixels, 3, Right(2, 2)));
	Check("cells: the last column's left half", PixelIs(pixels, 4, Left(3, 1)));
	Check("cells: the second row", PixelIs(pixels, 7, Left(2, 3)) && PixelIs(pixels, 8, Right(2, 3))
		&& PixelIs(pixels, 9, Left(3, 2)) && PixelIs(pixels, 10, Right(3, 2)));
	Check("cells: the rest untouched", PixelIs(pixels, 0, Rgb{0xEE, 0xEE, 0xEE})
		&& PixelIs(pixels, 5, Rgb{0xEE, 0xEE, 0xEE}) && PixelIs(pixels, 6, Rgb{0xEE, 0xEE, 0xEE})
		&& PixelIs(pixels, 11, Rgb{0xEE, 0xEE, 0xEE}));

	// The first row of the area's columns 1 to 3: (3, 1) at column 4 and
	// the second row's cells are outside and not coloured.
	std::memset(radar.unknown_123C, 0xEE, 36);
	RectangleStruct const narrow{1, 0, 3, 1};
	radar.sub_654EA0(&rect, &narrow);
	Check("cells, narrow: two coloured", PixelIs(pixels, 1, Right(1, 3)) && PixelIs(pixels, 2, Left(2, 2))
		&& PixelIs(pixels, 3, Right(2, 2)) && PixelIs(pixels, 4, Rgb{0xEE, 0xEE, 0xEE})
		&& PixelIs(pixels, 7, Rgb{0xEE, 0xEE, 0xEE}));

	// The cells below unknown_1498 (x + y 4) are passed over; the rows are
	// x + y - 5.
	std::memset(radar.unknown_123C, 0xEE, 36);
	radar.unknown_1498 = 5;
	radar.sub_654EA0(&rect, &area);
	Check("cells, from 5: two coloured", PixelIs(pixels, 1, Left(2, 3)) && PixelIs(pixels, 2, Right(2, 3))
		&& PixelIs(pixels, 3, Left(3, 2)) && PixelIs(pixels, 4, Right(3, 2)) && PixelIs(pixels, 7, Rgb{0xEE, 0xEE, 0xEE}));
	radar.unknown_1498 = 4;

	// Without the buffer nothing is written (the original writes through
	// the null block).
	FreeBuffers(radar);
	radar.sub_654EA0(&rect, &area);
	Check("cells: no buffer", radar.unknown_123C == nullptr);
}

void TestAverage(RadarClass & radar)
{
	// A picture of 2 by 1 over a source of 4 by 2 at scale 0.5: each
	// picture pixel is the mean of a 2 by 2 block (share 1 / 4; the third
	// column under the first pixel has weight 0), each component plus 0.5,
	// truncated.
	RectangleStruct rect{0, 0, 4, 2};
	RectangleStruct area{0, 0, 4, 2};
	NewBuffer(radar, 4, 2);
	unsigned char const source[8][3] = {
		{7, 3, 0}, {8, 4, 0}, {248, 0, 16}, {255, 0, 16},
		{7, 3, 0}, {8, 4, 1}, {255, 0, 16}, {255, 0, 16},
	};
	std::memcpy(radar.unknown_123C, source, sizeof source);
	auto * const picture = new BSurface(2, 1);
	radar.unknown_1220 = picture;
	radar.RadarSizeFactor = 0.5f;
	RectangleStruct made{-1, -1, -1, -1};
	RectangleStruct * const answer = radar.sub_6547C0(&made, &rect, &area, false);
	Check("average: the answer", answer == &made && made.X == 0 && made.Y == 0 && made.Width == 2 && made.Height == 1);
	// (7.5, 3.5, 0.25) + 0.5 -> (8, 4, 0): 8 >> 3 << 11 | 4 >> 2 << 5.
	Check("average: the first pixel", PictureAt(*picture, 0, 0) == 0x0820);
	// (253.25, 0, 16) + 0.5 -> (253, 0, 16): 31 << 11 | 2.
	Check("average: the second pixel", PictureAt(*picture, 1, 0) == 0xF802);
	Check("average: the scale kept, the bits made", radar.RadarSizeFactor == 0.5f && radar.unknown_1274 != nullptr
		&& radar.unknown_1274[0] == 0);
	// Only part of the picture: the area's columns 2 and 3 are picture
	// column 1 (and 2 + 1, cut to the width).
	picture->Fill(0);
	area = RectangleStruct{2, 0, 2, 2};
	radar.sub_6547C0(&made, &rect, &area, false);
	Check("average: a part", made.X == 1 && made.Width == 1 && made.Y == 0 && made.Height == 1
		&& PictureAt(*picture, 0, 0) == 0 && PictureAt(*picture, 1, 0) == 0xF802);
	FreeBuffers(radar);
}

void TestMade(RadarClass & radar)
{
	// No buffer and no picture, filled: the empty area becomes the
	// rectangle, the buffer is made for it (zero) and coloured, and the
	// picture is made: 140 / 6 = 23.33 makes the rectangle 46.67 high, so
	// the picture is 140 by 46.
	RectangleStruct rect{0, 0, 6, 2};
	RectangleStruct area{0, 0, 0, 0};
	radar.RadarSizeFactor = 0.0f;
	RectangleStruct made{};
	radar.sub_6547C0(&made, &rect, &area, true);
	Check("made: the area is the rectangle", area.X == 0 && area.Y == 0 && area.Width == 6 && area.Height == 2);
	Check("made: the buffer", radar.unknown_123C != nullptr && radar.unknown_1240 == 6 && radar.unknown_1244 == 2);
	Check("made: coloured", PixelIs(radar.unknown_123C, 0, Left(1, 3))
		&& PixelIs(radar.unknown_123C, 6, Rgb{0, 0, 0}));
	auto * const picture = static_cast<BSurface *>(radar.unknown_1220);
	Check("made: the picture 140 x 46", picture != nullptr && picture->GetWidth() == 140 && picture->GetHeight() == 46);
	Check("made: the whole picture", made.X == 0 && made.Y == 0 && made.Width == 140 && made.Height == 46);
	if (picture != nullptr) {
		// Pixels inside one source pixel take its colour: (0, 0) of source
		// pixel 0, (58, 10) of source pixel 2, the last of source pixel 11
		// (never coloured).
		Check("made: inside source pixels", PictureAt(*picture, 0, 0) == Pack(Left(1, 3))
			&& PictureAt(*picture, 58, 10) == Pack(Left(2, 2)) && PictureAt(*picture, 139, 45) == 0);
	}
	// The width's scale, 140 / 6 chopped to a float.
	Check("made: the scale", radar.RadarSizeFactor > 23.33f && radar.RadarSizeFactor < 23.34f);

	// A second call keeps the buffer and the picture; an area already set
	// is kept.
	unsigned char * const buffer = radar.unknown_123C;
	area = RectangleStruct{1, 0, 4, 2};
	std::memset(buffer, 0xEE, 36);
	radar.sub_6547C0(&made, &rect, &area, true);
	Check("made again: kept", radar.unknown_123C == buffer && radar.unknown_1220 == picture && area.X == 1
		&& area.Width == 4);
	Check("made again: coloured anew", PixelIs(buffer, 1, Right(1, 3)) && PixelIs(buffer, 2, Left(2, 2))
		&& PixelIs(buffer, 0, Rgb{0xEE, 0xEE, 0xEE}));
	FreeBuffers(radar);
}

void TestPoint(RadarClass & radar)
{
	// The point less the picture's corner (10, 20).
	radar.unknown_rect_149C = RectangleStruct{10, 20, 50, 50};
	radar.RadarSizeFactor = 2.0f;
	radar.unknown_1490 = 3;
	radar.unknown_1498 = 13;
	RadarClass::TrackTable * const savedTable = radar.unknown_1258;
	radar.unknown_1258 = nullptr;

	// No table: the cell from the scale: a = 20 / 2 - 3 = 7, b = 20 / 2 +
	// 13 = 23; X = (b + a) / 2 + 0.5 -> 15, Y = (b - a) / 2 + 0.5 -> 8.
	FakeTechno dummy;
	TechnoClass * object = &dummy;
	CellStruct cell{-1, -1};
	Point2D const point{30, 40};
	radar.CellAtRadarPoint(&point, &cell, &object);
	Check("point: no table, the computed cell", object == nullptr && cell.X == 15 && cell.Y == 8);
	// A negative row: x 90 -> a = 45 - 3 = 42, y 0 -> b = 13; Y = -29 / 2
	// + 0.5 = -14; X = 55 / 2 + 0.5 = 28.
	Point2D const right{100, 20};
	radar.CellAtRadarPoint(&right, &cell, &object);
	Check("point: a negative row", cell.X == 28 && cell.Y == -14);
	Point2D const odd{101, 20};
	radar.CellAtRadarPoint(&odd, &cell, &object);
	// x 91 -> a = 45.5 - 3 = 42.5, b = 13; X = 55.5 / 2 + 0.5 = 28.25 ->
	// 28; Y = -29.5 / 2 + 0.5 = -14.25 -> -14 (toward zero, not -15).
	Check("point: toward zero", cell.X == 28 && cell.Y == -14);

	// A table: the bucket of (20 - 5 * 20) & 0xFF = 176, searched from
	// the last entry; the first match's object, its place in cells
	// (toward zero).
	auto * table = new RadarClass::TrackTable;
	table->Buckets = new DynamicVectorClass<RadarClass::TrackedObject>[256];
	table->BucketCount = 256;
	radar.unknown_1258 = table;
	FakeTechno first;
	FakeTechno second;
	FakeTechno other;
	first.Location = CoordStruct{1000, 3000, 0};
	second.Location = CoordStruct{-300, 600, 0};
	other.Location = CoordStruct{5000, 5000, 0};
	table->Buckets[176].AddItem(RadarClass::TrackedObject{&first, Point2D{20, 20}, &first});
	table->Buckets[176].AddItem(RadarClass::TrackedObject{&second, Point2D{20, 20}, &second});
	table->Buckets[176].AddItem(RadarClass::TrackedObject{&other, Point2D{71, 30}, &other});
	radar.CellAtRadarPoint(&point, &cell, &object);
	Check("point: the last match", object == &second && cell.X == -1 && cell.Y == 2);
	// A point whose bucket holds only another place: the computed cell.
	Point2D const empty{31, 40};
	radar.CellAtRadarPoint(&empty, &cell, &object);
	Check("point: no match", object == nullptr && cell.X == 15 && cell.Y == 8);
	// The other entry: (71 - 150) & 0xFF = 177, not its bucket: not found.
	Point2D const misfiled{81, 50};
	radar.CellAtRadarPoint(&misfiled, &cell, &object);
	Check("point: only its bucket is searched", object == nullptr);

	delete[] table->Buckets;
	delete table;
	radar.unknown_1258 = savedTable;
}

} // namespace

int main()
{
	MapClass & map = MapClass::Instance;
	RadarClass & radar = RadarClass::Instance;
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	// The five cells of the walk; (2, 4) is left out.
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
	// Each cell on a tile of its own colour (GetRadarColors, 0x47C060,
	// converted in wave 15b); the theater 0 scales by 1.
	ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Theater = 0;
	W15l::RadarTiles tiles;
	for (int i = 0; i < 5; ++i) {
		Rgb const color = Left(places[i].X, places[i].Y);
		tiles.Give(cells[i], ColorStruct{static_cast<unsigned char>(color.R), static_cast<unsigned char>(color.G),
			static_cast<unsigned char>(color.B)});
	}

	TestCells(radar);
	TestAverage(radar);
	TestMade(radar);
	TestPoint(radar);
	ScenarioClass::Instance = savedScenario;

	map.Cells.Items = savedCells;
	map.MapRect = savedMapRect;
	map.VisibleRect = savedVisible;
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
