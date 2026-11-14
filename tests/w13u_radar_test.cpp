// RadarClass::sub_654650 (wave 13b, upper range): the radar's pictures
// made anew. The picture maker (0x6547C0) is a pending seam and a handler
// here; the foundation layout (0x6563B0, converted in wave 14b) is seen
// in FoundationTypePixels (at scale 0 one pixel for the 1 x 1 shape); the
// new surface is a real DSurface without DirectDraw (no pixels). Expected
// values by hand from the disassembly. FreePictures (0x655A90) deletes the two surfaces,
// frees the buffers and the tracked-object table, and nulls each pointer.
// VERIFIES 0x654650
// VERIFIES 0x655A90
#include "graphics/surface.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"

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

int made = 0;
bool madeRight = false;
int pictureWidth = 0;
int pictureHeight = 0;

void Install()
{
	Pending::Install(0x6547C0, [](RadarClass * self, RectangleStruct * result, RectangleStruct * rect,
		RectangleStruct * area, bool fill) {
		++made;
		madeRight = rect == &self->unknown_rect_149C && area == rect && fill && rect->X == 0 && rect->Y == 0
			&& self->unknown_1220 == nullptr && self->unknown_123C == nullptr && self->unknown_1274 == nullptr;
		self->unknown_1220 = new BSurface(pictureWidth, pictureHeight);
		return result;
	});
}

void Test()
{
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_11F0 = 600;
	radar.unknown_11F4 = 30;
	// A pixel the layout would clear.
	radar.RadarSizeFactor = 0.0f;
	radar.FoundationTypePixels[0].AddItem(Point2D{9, 9});
	auto laidOut = [&] {
		DynamicVectorClass<Point2D> const & one = radar.FoundationTypePixels[0];
		return one.Count == 1 && one.Items[0].X == 0 && one.Items[0].Y == 0;
	};

	// No width (or no height): nothing.
	radar.unknown_rect_149C = RectangleStruct{5, 6, 0, 20};
	radar.sub_654650();
	radar.unknown_rect_149C = RectangleStruct{5, 6, 10, 0};
	radar.sub_654650();
	Check("empty: nothing", made == 0 && !laidOut() && radar.unknown_rect_149C.X == 5 && radar.unknown_rect_149C.Y == 6);

	// A small picture, 100 x 81: centred in 140 x 108, (140 - 100) / 2 =
	// 20 and (108 - 81) / 2 = 13 (rounded toward zero).
	bool oldPictureGone = false;
	bool oldSurfaceGone = false;
	radar.unknown_rect_149C = RectangleStruct{5, 6, 10, 20};
	radar.unknown_1220 = new Watched(1, 1, &oldPictureGone);
	radar.unknown_121C = new Watched(1, 1, &oldSurfaceGone);
	radar.unknown_123C = static_cast<unsigned char *>(::operator new(3));
	radar.unknown_1274 = static_cast<unsigned char *>(::operator new(1));
	pictureWidth = 100;
	pictureHeight = 81;
	radar.sub_654650();
	Check("small: made once, the old ones freed first", made == 1 && madeRight && oldPictureGone);
	Check("small: the rectangle", radar.unknown_rect_149C.X == 620 && radar.unknown_rect_149C.Y == 43
		&& radar.unknown_rect_149C.Width == 100 && radar.unknown_rect_149C.Height == 81);
	Check("small: a new surface of the picture's size", oldSurfaceGone && radar.unknown_121C != nullptr
		&& radar.unknown_121C->GetWidth() == 100 && radar.unknown_121C->GetHeight() == 81
		&& dynamic_cast<DSurface *>(radar.unknown_121C) != nullptr);
	Check("small: laid out", laidOut());
	radar.FoundationTypePixels[0].AddItem(Point2D{9, 9});

	// A large picture, 150 x 107: the left edge as it is, the top moved
	// by (108 - 107) / 2 = 0.
	pictureWidth = 150;
	pictureHeight = 107;
	radar.sub_654650();
	Check("large: the rectangle", made == 2 && madeRight && radar.unknown_rect_149C.X == 600
		&& radar.unknown_rect_149C.Y == 30 && radar.unknown_rect_149C.Width == 150 && radar.unknown_rect_149C.Height == 107);
	Check("large: the surface", radar.unknown_121C->GetWidth() == 150 && laidOut());

	delete radar.unknown_1220;
	radar.unknown_1220 = nullptr;
	delete radar.unknown_121C;
	radar.unknown_121C = nullptr;
	radar.unknown_rect_149C = RectangleStruct{0, 0, 0, 0};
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
	Install();
	Test();
	TestFree();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
