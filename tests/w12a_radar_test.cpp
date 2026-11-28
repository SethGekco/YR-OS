// The radar set up afresh for the playable area (wave 12a).
// VERIFIES 0x654490 (RadarClass::SetVisibleRect)
// VERIFIES 0x655990 (RadarClass::sub_655990)
//
// Expected values from a small Python model of 0x654490 (the cell walk of
// 0x578350 / 0x578290 and the usable-area test of 0x578460 over this 16 x 16
// world); the visible rectangle the map layer leaves, the 16-bit sums and
// the empty walk by hand. The radar's pictures (0x654650) are converted
// since wave 13b (w13u_radar_test pins them); the picture maker they call
// (0x6547C0) is converted since wave 15g and colours the cells through
// CellClass::GetRadarColors (0x47C060, converted in wave 15b; an ore
// cell's CellAnim records what was set before it was asked); the
// foundation layout after it
// (0x6563B0, converted in wave 14b) is seen in FoundationTypePixels.
#include "w10a_world.h"
#include "w15l_radartiles.h"
#include "w13s_ddraw.h"

#include "animtype/animtypeclass.h"
#include "graphics/shpstruct.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radarclass.h"
#include "techno/technoclass.h"

#include <functional>

using namespace W10a;

int main()
{
	// The radar's new picture (the DSurface constructor, 0x4BA5A0) asks
	// DirectDraw for a surface unchecked (a null DirectDraw object faults
	// in the executable): one that makes none is lent.
	static FakeDirectDraw directDraw;
	Platform::DirectDraw = &directDraw;
	static World world;
	MapClass & map = MapClass::Instance;
	RadarClass & radar = RadarClass::Instance;

	// The map layer cuts {1, 1, 20, 20} to MapRect {0, 0, 8, 12}: X and Y
	// up to 2, the width to 8 - 2 - 2, the height to 12 - 2 - 6.
	// a = 2 + 2 + 1 = 5, b = 8 - 2 + 2 = 8: unknown_1490 = 3, unknown_1494
	// = (5 + 3) - (8 - 3) = 3. The first usable cell of the walk is (5, 8)
	// (x + y = 13 > 12), so unknown_1498 = 13; the columns run 0 .. 6 (two
	// wide) and the rows 0 .. 9.
	map.MapRect = RectangleStruct{0, 0, 8, 12};
	radar.unknown_rect_149C = RectangleStruct{1, 2, 3, 4};
	radar.unknown_1498 = 77;
	radar.SetVisibleRect(RectangleStruct{1, 1, 20, 20});
	Check("visible rect: the map layer's cut", map.VisibleRect.X == 2 && map.VisibleRect.Y == 2
		&& map.VisibleRect.Width == 4 && map.VisibleRect.Height == 4);
	CheckIs("visible rect: unknown_1490", radar.unknown_1490, 3);
	CheckIs("visible rect: unknown_1494", radar.unknown_1494, 3);
	CheckIs("visible rect: unknown_1498 from the first usable cell", radar.unknown_1498, 13);
	Check("visible rect: the picture's rectangle", radar.unknown_rect_149C.X == 0 && radar.unknown_rect_149C.Y == 0
		&& radar.unknown_rect_149C.Width == 8 && radar.unknown_rect_149C.Height == 10);

	// No usable cell: MapRect {0, 0, 40, 12} leaves {2, 2, 36, 4}; the
	// walk starts at (1, 40), outside the world, and stops at once.
	// a = 5, b = 40: unknown_1490 = 35, unknown_1494 = (5 + 35) - (40 - 35)
	// = 35; the rest keeps its start values.
	map.MapRect = RectangleStruct{0, 0, 40, 12};
	radar.SetVisibleRect(RectangleStruct{0, 0, 40, 40});
	Check("empty walk: the map layer's cut", map.VisibleRect.X == 2 && map.VisibleRect.Y == 2
		&& map.VisibleRect.Width == 36 && map.VisibleRect.Height == 4);
	CheckIs("empty walk: unknown_1490", radar.unknown_1490, 35);
	CheckIs("empty walk: unknown_1494", radar.unknown_1494, 35);
	CheckIs("empty walk: unknown_1498", radar.unknown_1498, -1);
	Check("empty walk: the start rectangle", radar.unknown_rect_149C.X == 10000 && radar.unknown_rect_149C.Y == 10000
		&& radar.unknown_rect_149C.Width == 0 && radar.unknown_rect_149C.Height == 0);

	// The bucket function: X + 251 Y.
	RadarClass::TrackedObject key{nullptr, Point2D{7, 3}, nullptr};
	CheckIs("hash: X + 251 Y", RadarClass::TrackHash(key), 7 + 753);

	// sub_655990: the old table goes, a fresh one comes; SetVisibleRect on
	// the map's own visible rectangle; the pictures; no techno tracked.
	map.MapRect = RectangleStruct{0, 0, 8, 12};
	map.VisibleRect = RectangleStruct{2, 2, 4, 4};
	RadarClass::TrackTable * old = new RadarClass::TrackTable;
	old->Buckets = new DynamicVectorClass<RadarClass::TrackedObject>[4];
	old->Buckets[1].AddItem(RadarClass::TrackedObject{nullptr, Point2D{1, 2}, nullptr});
	radar.unknown_1258 = old;
	FakeTechno first(AbstractType::Infantry);
	FakeTechno second(AbstractType::Unit);
	first.IsRadarTracked = true;
	second.IsRadarTracked = true;
	// The picture maker (0x6547C0) is converted since wave 15g; it colours
	// the cells of the picture through CellClass::GetRadarColors (0x47C060,
	// converted in wave 15b): the clear ground shows (10, 20, 30) on both
	// halves of a cell (tests/w15l_radartiles.h). Cell (9, 9), under the
	// picture, holds ore whose CellAnim records, when the cell asks it for
	// its picture (slot 39), what was set before; its empty picture gives
	// black.
	W15l::RadarTiles tiles;
	tiles.Clear(ColorStruct{10, 20, 30});
	int coloured = 0;
	bool setBefore = false;
	bool trackedDuring = false;
	RadarClass::TrackTable * tableDuring = nullptr;
	struct Recorder : AnimTypeClass
	{
		SHPStruct * GetImage() const override
		{
			Asked();
			return const_cast<SHPStruct *>(&Shape);
		}
		std::function<void()> Asked;
		SHPStruct Shape{};
	};
	auto * const recorder = new Recorder; // never deleted (type destructors need the rules)
	recorder->Asked = [&]() {
		if (coloured++ == 0) {
			setBefore = radar.unknown_1498 == 13 && radar.unknown_rect_149C.X == 0 && radar.unknown_rect_149C.Y == 0
				&& radar.unknown_rect_149C.Width == 8 && radar.unknown_1220 == nullptr;
			trackedDuring = first.IsRadarTracked && second.IsRadarTracked;
			tableDuring = radar.unknown_1258;
		}
	};
	auto * const ore = new OverlayTypeClass;
	ore->Tiberium = true;       // +0x2A9
	ore->CellAnim = recorder;   // +0x29C
	OverlayTypeClass * oreList[1] = {ore};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, oreList, 1);
	world.At(9, 9).OverlayTypeIndex = 0;
	// The pixels of the clear ground in the radar's buffer.
	auto clearPixels = [&]() {
		int count = 0;
		int const size = radar.unknown_1240 * radar.unknown_1244;
		for (int i = 0; radar.unknown_123C != nullptr && i < size; ++i) {
			unsigned char const * const pixel = radar.unknown_123C + i * 3;
			count += pixel[0] == 10 && pixel[1] == 20 && pixel[2] == 30 ? 1 : 0;
		}
		return count;
	};
	radar.RadarSizeFactor = 0.0f;
	radar.FoundationTypePixels[0].AddItem(Point2D{9, 9});
	radar.unknown_1498 = 0;
	radar.sub_655990();
	RadarClass::TrackTable * const table = radar.unknown_1258;
	Check("reset: a table", table != nullptr && table->Buckets != nullptr);
	Check("reset: 256 buckets growing by 10, the bucket function", table->BucketCount == 256
		&& table->BucketGrowthStep == 10 && table->BucketHashFunction == &RadarClass::TrackHash);
	bool empty = true;
	for (int i = 0; i < 256; ++i) {
		DynamicVectorClass<RadarClass::TrackedObject> const & bucket = table->Buckets[i];
		empty = empty && bucket.Count == 0 && bucket.Items == nullptr && bucket.Capacity == 0
			&& bucket.CapacityIncrement == 10;
	}
	Check("reset: every bucket empty", empty);
	Check("reset: the map's own visible rectangle given to SetVisibleRect", radar.unknown_1490 == 3
		&& radar.unknown_1494 == 3 && map.VisibleRect.Width == 4);
	Check("reset: the pictures made after the table and the rectangle", setBefore && tableDuring == table);
	// The cells coloured: x + y from 13 (unknown_1498) to 22 (10 rows) and
	// x - y from -4 to 4 (columns -1 .. 7 of the 8 wide rectangle, a cell
	// two wide), within the 16 x 16 world: 45 by a Python count, two pixels
	// each but the five of column -1 (the right half only) and the five of
	// column 7 (the left half only): 80 pixels, two of them the ore's
	// black (by hand).
	CheckIs("reset: the ore cell asked once", coloured, 1);
	CheckIs("reset: the cells under the picture coloured", clearPixels(), 78);
	// The 8 x 10 rectangle: 140 / 8 = 17.5 makes it 175 high (108 or more),
	// so the scale is 108 / 10 = 10.8f, the picture 8 * 10.8 = 86.4 -> 86
	// wide and 108 high, centred across: (140 - 86) / 2 = 27 (by hand).
	Check("reset: the picture 86 x 108", radar.unknown_1220 != nullptr && radar.unknown_1220->GetWidth() == 86
		&& radar.unknown_1220->GetHeight() == 108);
	// 108 / 10 chopped to a float (the x87 rounds toward zero): 0x1.599998p+3,
	// one step below the nearest float 0x1.59999ap+3.
	Check("reset: the scale 108 / 10, chopped", radar.RadarSizeFactor == 0x1.599998p+3f);
	Check("reset: the picture's rectangle centred", radar.unknown_rect_149C.X == 27 && radar.unknown_rect_149C.Y == 0
		&& radar.unknown_rect_149C.Width == 86 && radar.unknown_rect_149C.Height == 108);
	// The 1 x 1 foundation at that scale: a side of 10.8 + 0.5 -> 11, the
	// diamond of 21 rows, 121 + 100 = 221 pixels, the first (0, 0) (by hand).
	Check("reset: the foundation layout redone at the new scale", radar.FoundationTypePixels[0].Count == 221
		&& radar.FoundationTypePixels[0].Items[0].X == 0 && radar.FoundationTypePixels[0].Items[0].Y == 0);
	Check("reset: the technos still tracked while the pictures were made", trackedDuring);
	Check("reset: no techno tracked any more", !first.IsRadarTracked && !second.IsRadarTracked);

	// Done twice: the first fresh table is freed and replaced.
	radar.sub_655990();
	Check("reset again: a fresh table", radar.unknown_1258 != nullptr && radar.unknown_1258->BucketCount == 256);
	CheckIs("reset again: the ore cell asked anew", coloured, 2);
	CheckIs("reset again: the cells coloured", clearPixels(), 78);
	world.At(9, 9).OverlayTypeIndex = -1;

	delete[] radar.unknown_1258->Buckets;
	delete radar.unknown_1258;
	radar.unknown_1258 = nullptr;
	delete radar.unknown_1220;
	radar.unknown_1220 = nullptr;
	delete radar.unknown_121C;
	radar.unknown_121C = nullptr;
	::operator delete(radar.unknown_123C);
	radar.unknown_123C = nullptr;
	::operator delete(radar.unknown_1274);
	radar.unknown_1274 = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
