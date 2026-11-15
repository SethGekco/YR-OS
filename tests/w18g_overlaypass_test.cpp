// Render's overlay pass (wave 18g) on the wave 10a world: the diamond of
// cells under an area, the overlays and then their shadows, and the pass
// over the given areas, the visible cells and the dirty areas.
//
// Expected values by hand from the disassembly; the cell under an area's
// corner by a small Python model of IsoTransformMatrix in floats (the
// rows 4.2666683 / 8.5333366 of 0x408888CE / 0x410888CE):
//  - the view is {0, 20, 640, 400} at TacticalPos {-320, 0};
//  - every overlay is type 3 (plain: no ore, wall, crate or rubble), a
//    60 x 30 picture whose two frames (the overlay, then its shadow) are
//    one pixel at (30, 5): for cell (x, y) the containing rectangle and
//    ShapeRect are {30 (x - y) + 320, 15 (x + y) + 40, 1, 1} (the centre
//    on the screen), the pixel drawn is {30 (x - y) + 320, 15 (x + y) +
//    25} (the corner, moved down by 20 and 15, less the frame's 10), and
//    the point passed is that pixel 10 lower less the clip's corner;
//  - cell A (5, 5): rectangle (320, 190), pixel (320, 175), point (320,
//    185); cell B (7, 6): (350, 235), (350, 220), (350, 230); cell C (1, 1)
//    is off the map's diamond (x + y <= MapRect.Width 4).
// The pixel transform: the whole view's corner (0, 20) is (-320, 0) on
// the map's side: (-1365.3, 1365.3), cell (0, 5), so the diamond starts
// at (-4, 3) with 47 rows of 14: A is row 11, B row 14 (drawn first, the
// rows run from the last). The area {296, 170, 48, 32}: (-24, 150) gives
// (1177.6, 1382.4), cell (4, 5), A row 7 of 23.
// VERIFIES 0x6D6D10
// VERIFIES 0x6D3290
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "overlaytype/overlaytypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

ShapeSpy::Spy * spy = nullptr;
ShapeSpy::Sprite * sprite = nullptr;

// One draw expected: the frame (0 the overlay, 1 the shadow), the pixel
// and the point passed, relative to the clip's corner.
struct Want
{
	int Frame;
	int PixelX;
	int PixelY;
	int WhereX;
	int WhereY;
};

bool Drew(char const * what, std::vector<Want> const & want, Point2D origin)
{
	std::vector<ShapeSpy::Drawn> const got = spy->Draws(origin);
	bool ok = got.size() == want.size();
	for (std::size_t i = 0; ok && i < got.size(); ++i) {
		ok = got[i].Shape == sprite->Get() && got[i].Frame == want[i].Frame && got[i].Pixel.X == want[i].PixelX
			&& got[i].Pixel.Y == want[i].PixelY && got[i].Where.X == want[i].WhereX && got[i].Where.Y == want[i].WhereY;
	}
	if (!ok) {
		std::printf("  %s: %zu drawn\n", what, got.size());
		for (ShapeSpy::Drawn const & drawn : got) {
			std::printf("    frame %d pixel (%d, %d) where (%d, %d)\n", drawn.Frame, drawn.Pixel.X, drawn.Pixel.Y,
				drawn.Where.X, drawn.Where.Y);
		}
	}
	Check(what, ok);
	return ok;
}

// Lends a vector of dirty areas for the length of a scope.
struct LentDirty
{
	explicit LentDirty(std::vector<DirtyAreaStruct> & items)
		: Items(Drawing::DirtyAreas.Items), Count(Drawing::DirtyAreas.Count),
		  Capacity(Drawing::DirtyAreas.Capacity), Allocated(Drawing::DirtyAreas.IsAllocated)
	{
		Drawing::DirtyAreas.Items = items.data();
		Drawing::DirtyAreas.Count = static_cast<int>(items.size());
		Drawing::DirtyAreas.Capacity = static_cast<int>(items.size());
		Drawing::DirtyAreas.IsAllocated = false;
	}
	~LentDirty()
	{
		Drawing::DirtyAreas.Items = Items;
		Drawing::DirtyAreas.Count = Count;
		Drawing::DirtyAreas.Capacity = Capacity;
		Drawing::DirtyAreas.IsAllocated = Allocated;
	}
	DirtyAreaStruct * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

// A, B and C as they draw (see the header).
Want const OverA{0, 320, 175, 320, 185};
Want const OverB{0, 350, 220, 350, 230};
Want const ShadowA{1, 320, 175, 320, 185};
Want const ShadowB{1, 350, 220, 350, 230};

Want At(Want want, Point2D origin)
{
	want.WhereX -= origin.X;
	want.WhereY -= origin.Y;
	return want;
}

void TestArea(World & world)
{
	TacticalClass & tactical = world.Tactical;

	// The whole view: B's row first, the overlays before the shadows, C
	// never (off the diamond, though under the view).
	spy->Clear();
	tactical.DrawOverlaysIn(&DSurface::ViewBounds);
	Point2D const view{0, 20};
	Drew("whole view", {At(OverB, view), At(OverA, view), At(ShadowB, view), At(ShadowA, view)}, view);

	// An area over A only: B's rectangle lies outside it.
	RectangleStruct const area{296, 170, 48, 32};
	spy->Clear();
	tactical.DrawOverlaysIn(&area);
	Point2D const corner{296, 170};
	Drew("A's area", {At(OverA, corner), At(ShadowA, corner)}, corner);

	// The area is cut by the view: {296, 0, 48, 180} becomes {296, 20, 48,
	// 160}, which ends above A's rectangle (190): nothing. (Its corner
	// (-24, -20) on the map's side is (-273.1, -68.3), both raised to 0:
	// cell (0, 0), so the diamond starts at (-4, -2).)
	RectangleStruct const above{296, 0, 48, 180};
	spy->Clear();
	tactical.DrawOverlaysIn(&above);
	Check("cut by the view: nothing", spy->Count() == 0);
	// Down to 191 it holds A's rectangle (A is row 16 of 33 from (-4, -2));
	// the clip passed is the cut one.
	RectangleStruct const down{296, 0, 48, 191};
	spy->Clear();
	tactical.DrawOverlaysIn(&down);
	Point2D const cutCorner{296, 20};
	Drew("cut by the view", {At(OverA, cutCorner), At(ShadowA, cutCorner)}, cutCorner);
}

void TestPass(World & world)
{
	TacticalClass & tactical = world.Tactical;
	RectangleStruct const area{296, 170, 48, 32};
	RectangleStruct const none{0, 0, 0, 0};

	// Two dirty areas: [0] over B, {338, 198, 22, 44} moved down by 20
	// (its corner (18, 198) on the map's side: (1766.4, 1612.8), cell
	// (6, 6), B row 7 of 23); [1] over A, {300, 150, 40, 40} moved to
	// {300, 170, ...} ((-20, 150): (1194.7, 1365.3), cell (4, 5)); [2] off
	// the view, skipped.
	std::vector<DirtyAreaStruct> dirty(3);
	dirty[0].Rect = RectangleStruct{338, 198, 22, 44};
	dirty[1].Rect = RectangleStruct{300, 150, 40, 40};
	dirty[2].Rect = RectangleStruct{700, 0, 10, 10};
	Point2D const atB{338, 218};
	Point2D const atA{300, 170};

	// A visible: its box {30 (5 - 5) + 320 - 30, 20 + 15 (5 + 5), 60, 30}
	// = {290, 170, 60, 30} ((-30, 150): (1152.0, 1408.0), cell (4, 5)).
	tactical.VisibleCells[0] = &world.At(5, 5);
	tactical.VisibleCellCount = 1;
	Point2D const box{290, 170};

	{
		LentDirty lent(dirty);
		// Not whole: the first area (the second is empty), A's box, then
		// the dirty areas from the last.
		spy->Clear();
		tactical.RedrawOverlays(&area, &none, false);
		std::vector<ShapeSpy::Drawn> const got = spy->Draws();
		Check("not whole: eight draws", got.size() == 8);
		if (got.size() == 8) {
			auto const where = [&](std::size_t i) { return got[i].Where; };
			// Draws() was read with no origin: the point is less 0.
			Check("the first area", got[0].Frame == 0 && where(0).X == 320 && where(0).Y == 185 && got[1].Frame == 1);
			Check("A's box", got[2].Frame == 0 && got[2].Pixel.X == 320 && got[2].Pixel.Y == 175
				&& got[3].Frame == 1);
			Check("the last dirty area (A) first", got[4].Pixel.X == 320 && got[5].Pixel.X == 320);
			Check("then B's", got[6].Frame == 0 && got[6].Pixel.X == 350 && got[6].Pixel.Y == 220
				&& got[7].Frame == 1 && got[7].Pixel.X == 350);
		}
		// Each clip by itself.
		spy->Clear();
		tactical.RedrawOverlays(&none, &area, false);
		std::vector<ShapeSpy::Drawn> const second = spy->Draws(Point2D{296, 170});
		Check("the second area", second.size() == 8 && second[0].Where.X == 24 && second[0].Where.Y == 15);
		std::vector<ShapeSpy::Drawn> const boxed = spy->Draws(box);
		Check("A's box: the point within it", boxed.size() == 8 && boxed[2].Where.X == 30 && boxed[2].Where.Y == 15);
		std::vector<ShapeSpy::Drawn> const lastFirst = spy->Draws(atA);
		Check("dirty [1]: the point within it", lastFirst.size() == 8 && lastFirst[4].Where.X == 20
			&& lastFirst[4].Where.Y == 15);
		std::vector<ShapeSpy::Drawn> const firstLast = spy->Draws(atB);
		Check("dirty [0]: the point within it", firstLast.size() == 8 && firstLast[6].Where.X == 12
			&& firstLast[6].Where.Y == 12);

		// Whole: the view, no cell boxes, then the dirty areas.
		spy->Clear();
		tactical.RedrawOverlays(&none, &none, true);
		Point2D const view{0, 20};
		std::vector<ShapeSpy::Drawn> const whole = spy->Draws(view);
		Check("whole: the view and two dirty areas", whole.size() == 8);
		if (whole.size() == 8) {
			Check("whole: the view first", whole[0].Pixel.X == 350 && whole[1].Pixel.X == 320 && whole[2].Frame == 1
				&& whole[3].Frame == 1);
			Check("whole: then the dirty areas", whole[4].Pixel.X == 320 && whole[6].Pixel.X == 350);
		}
	}

	// No dirty areas, no visible cells, both areas empty: nothing.
	std::vector<DirtyAreaStruct> empty;
	LentDirty lent(empty);
	tactical.VisibleCellCount = 0;
	spy->Clear();
	tactical.RedrawOverlays(&none, &none, false);
	Check("nothing to redraw", spy->Count() == 0);
	tactical.VisibleCells[0] = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	world.Tactical.TacticalPos = Point2D{-320, 0};

	ShapeSpy::Spy theSpy;
	spy = &theSpy;
	ShapeSpy::Sprite picture(60, 30, 2);
	picture.Frame(0, 30, 5, 1, 1);
	picture.Frame(1, 30, 5, 1, 1);
	sprite = &picture;
	theSpy.Watch(picture);
	ShapeSpy::Palette palette;

	static OverlayTypeClass overlays[4];
	OverlayTypeClass * items[4];
	for (int i = 0; i < 4; ++i) {
		overlays[i].ArrayIndex = i;
		items[i] = &overlays[i];
	}
	overlays[3].Image = picture.Get();
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, items, 4);

	CellClass * const cells[3] = {&world.At(5, 5), &world.At(7, 6), &world.At(1, 1)};
	for (CellClass * cell : cells) {
		cell->OverlayTypeIndex = 3;
		cell->OverlayData = 0;
		cell->LightConvert = palette.Get();
	}

	TestArea(world);
	TestPass(world);

	for (CellClass * cell : cells) {
		cell->LightConvert = nullptr;
	}
	overlays[3].Image = nullptr;
	world.Reset();
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
