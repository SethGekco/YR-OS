// RadarClass::sub_654650 (wave 13b, upper range): the radar's pictures
// made anew. The picture maker (0x6547C0) is converted since wave 15g and
// runs here: its cell walk (0x654EA0) finds no cell (the map's cell array
// holds none where the walk starts), so the picture is black; its sizes and
// the scale are what these tests read. The foundation layout (0x6563B0,
// converted in wave 14b) is seen in FoundationTypePixels at that scale; the
// new surface is a real DSurface whose DirectDraw object (lent: the
// constructor asks it unchecked) makes no surface (no pixels). Expected
// values by hand and by a small Python model of the picture maker's
// chopped float arithmetic. FreePictures (0x655A90) deletes the two
// surfaces, frees the buffers and the tracked-object table, and nulls each
// pointer.
// VERIFIES 0x654650
// VERIFIES 0x655A90
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface that says when it is deleted.
struct Watched : BSurface
{
	Watched(int width, int height, bool * gone) : BSurface(width, height), Gone(gone) {}
	~Watched() override { *Gone = true; }
	bool * Gone;
};

void Test()
{
	RadarClass & radar = RadarClass::Instance;
	MapClass & map = MapClass::Instance;
	// The cell walk starts at index MapRect.Width * 512 + 1 = 1 and stops
	// at the first empty entry.
	static CellClass * noCells[4] = {};
	CellClass ** const savedCells = map.Cells.Items;
	map.Cells.Items = noCells;
	map.MapRect = RectangleStruct{0, 0, 0, 0};
	radar.unknown_11F0 = 600;
	radar.unknown_11F4 = 30;
	// A pixel the layout would clear.
	radar.RadarSizeFactor = 0.0f;
	radar.FoundationTypePixels[0].AddItem(Point2D{9, 9});
	auto laidOut = [&](int count) {
		DynamicVectorClass<Point2D> const & one = radar.FoundationTypePixels[0];
		return one.Count == count && one.Items[0].X == 0 && one.Items[0].Y == 0;
	};

	// No width (or no height): nothing.
	radar.unknown_rect_149C = RectangleStruct{5, 6, 0, 20};
	radar.sub_654650();
	radar.unknown_rect_149C = RectangleStruct{5, 6, 10, 0};
	radar.sub_654650();
	Check("empty: nothing", radar.unknown_1220 == nullptr && radar.FoundationTypePixels[0].Count == 1
		&& radar.unknown_rect_149C.X == 5 && radar.unknown_rect_149C.Y == 6);

	// A wide rectangle, 20 x 10: the scale 140 / 20 = 7 makes it 70 high
	// (under 108), so the picture is 140 x 70, centred down: (108 - 70) / 2
	// = 19. The 1 x 1 foundation: a side of 7 + 0.5 -> 7, 13 rows, 49 + 36
	// = 85 pixels.
	bool oldPictureGone = false;
	bool oldSurfaceGone = false;
	radar.unknown_rect_149C = RectangleStruct{5, 6, 20, 10};
	radar.unknown_1220 = new Watched(1, 1, &oldPictureGone);
	radar.unknown_121C = new Watched(1, 1, &oldSurfaceGone);
	radar.unknown_123C = static_cast<unsigned char *>(::operator new(3));
	radar.unknown_1274 = static_cast<unsigned char *>(::operator new(1));
	radar.sub_654650();
	Check("wide: the old picture freed and a new one made", oldPictureGone && radar.unknown_1220 != nullptr
		&& radar.unknown_1220->GetWidth() == 140 && radar.unknown_1220->GetHeight() == 70);
	Check("wide: the scale", radar.RadarSizeFactor == 7.0f);
	Check("wide: the colour buffer made for the 20 x 10 rectangle", radar.unknown_123C != nullptr
		&& radar.unknown_1240 == 20 && radar.unknown_1244 == 10 && radar.unknown_1274 != nullptr);
	Check("wide: the rectangle", radar.unknown_rect_149C.X == 600 && radar.unknown_rect_149C.Y == 49
		&& radar.unknown_rect_149C.Width == 140 && radar.unknown_rect_149C.Height == 70);
	Check("wide: a new surface of the picture's size", oldSurfaceGone && radar.unknown_121C != nullptr
		&& radar.unknown_121C->GetWidth() == 140 && radar.unknown_121C->GetHeight() == 70
		&& dynamic_cast<DSurface *>(radar.unknown_121C) != nullptr);
	Check("wide: laid out", laidOut(85));

	// A tall rectangle, 10 x 20: 140 / 10 = 14 makes it 280 high, so the
	// scale is 108 / 20 = 5.4, chopped to the float below (5.39999962);
	// the picture 10 * that = 53.9999962 -> 53 wide and 108 high, centred
	// across: 600 + (140 - 53) / 2 = 643. The foundation: 5.9 -> 5, 9 rows,
	// 25 + 16 = 41 pixels. (Python model.)
	radar.unknown_rect_149C = RectangleStruct{0, 0, 10, 20};
	radar.sub_654650();
	Check("tall: the picture", radar.unknown_1220->GetWidth() == 53 && radar.unknown_1220->GetHeight() == 108);
	Check("tall: the scale, chopped", radar.RadarSizeFactor == 0x1.599998p+2f);
	Check("tall: the colour buffer made anew", radar.unknown_1240 == 10 && radar.unknown_1244 == 20);
	Check("tall: the rectangle", radar.unknown_rect_149C.X == 643 && radar.unknown_rect_149C.Y == 30
		&& radar.unknown_rect_149C.Width == 53 && radar.unknown_rect_149C.Height == 108);
	Check("tall: the surface", radar.unknown_121C->GetWidth() == 53 && laidOut(41));

	delete radar.unknown_1220;
	radar.unknown_1220 = nullptr;
	delete radar.unknown_121C;
	radar.unknown_121C = nullptr;
	::operator delete(radar.unknown_123C);
	radar.unknown_123C = nullptr;
	::operator delete(radar.unknown_1274);
	radar.unknown_1274 = nullptr;
	radar.unknown_rect_149C = RectangleStruct{0, 0, 0, 0};
	map.Cells.Items = savedCells;
}

void TestFree()
{
	RadarClass & radar = RadarClass::Instance;
	bool surfaceGone = false;
	bool pictureGone = false;
	radar.unknown_121C = new Watched(2, 2, &surfaceGone);
	radar.unknown_1220 = new Watched(3, 3, &pictureGone);
	radar.unknown_123C = static_cast<unsigned char *>(::operator new(9));
	radar.unknown_1274 = static_cast<unsigned char *>(::operator new(4));
	RadarClass::TrackTable * const table = new RadarClass::TrackTable;
	table->Buckets = new DynamicVectorClass<RadarClass::TrackedObject>[4];
	table->BucketCount = 4;
	radar.unknown_1258 = table;
	radar.FreePictures();
	Check("free: the surfaces deleted", surfaceGone && pictureGone);
	Check("free: every pointer null", radar.unknown_121C == nullptr && radar.unknown_1220 == nullptr
		&& radar.unknown_123C == nullptr && radar.unknown_1258 == nullptr && radar.unknown_1274 == nullptr);
	// A table without buckets, and nothing else: fine.
	radar.unknown_1258 = new RadarClass::TrackTable;
	radar.FreePictures();
	Check("free: a table without buckets", radar.unknown_1258 == nullptr);
	radar.FreePictures();
	Check("free: again, nothing", radar.unknown_121C == nullptr && radar.unknown_1258 == nullptr);
}

} // namespace

int main()
{
	static FakeDirectDraw directDraw;
	Platform::DirectDraw = &directDraw;
	Test();
	TestFree();
	Platform::DirectDraw = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
