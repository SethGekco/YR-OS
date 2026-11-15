// Render's shroud pass (wave 18g) on the wave 10a world: the diamond of
// cells under an area whose shroud and fog are drawn, the alpha shapes
// over it, and the pass over the visible cells, the given areas and the
// dirty areas that mark the alpha layer.
//
// Expected values by hand from the disassembly; the cell under an area's
// corner by a small Python model of IsoTransformMatrix in floats (rows
// 4.2666683 / 8.5333366):
//  - the view is {0, 20, 640, 400} at TacticalPos {-320, 0}; a cell (x,
//    y)'s 60 x 30 box is {30 (x - y) + 290, 15 (x + y) + 20, 60, 30}, and
//    its shroud point is the box's corner;
//  - nothing is mapped, so every cell is covered: frame 15 of SHROUD.SHP,
//    here one pixel 0x33 at the frame area's corner, written at the point
//    when the point lies in the clip (a word of the alpha buffer, row y -
//    20 for screen row y); the call itself shows in the cell's Visibility
//    (TacticalClass::GetOcclusion's -2 replaces 5);
//  - one alpha shape, one pixel 0x40 on the screen at (305, 180): inside
//    cell A (5, 5)'s box at (15, 10), within its diamond. A word of 0x7F
//    blended with it becomes 0x40; blended twice, 0x40 * 0x40 / 127 = 32.
// VERIFIES 0x6D71E0
// VERIFIES 0x6D3660
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "alphashape/alphashapeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

int const W = 640;
int const H = 400;
int const Pad = 64;

// The alpha buffer's surface: one word for each pixel of the view.
struct AlphaWords : Surface
{
	AlphaWords() : Surface(W, H), Words(static_cast<std::size_t>(Pad + W * H + Pad), 0) {}
	void * Lock(int x, int y) override { return &Words[static_cast<std::size_t>(Pad + y * W + x)]; }
	bool Unlock() override { return true; }
	std::vector<unsigned short> Words;
};

AlphaWords * words = nullptr;
ABuffer * buffer = nullptr;

// Every word 0x7F, the ring at its start.
void Fresh()
{
	for (std::size_t i = 0; i < words->Words.size(); ++i) {
		words->Words[i] = 0x7F;
	}
	buffer->Surface = words;
	buffer->Bounds = RectangleStruct{0, 0, W, H};
	buffer->BufferPosition = 0;
	buffer->BufferHead = &words->Words[Pad];
	buffer->BufferTail = &words->Words[Pad + W * H];
	buffer->BufferSize = W * H * 2;
	buffer->Width = W;
	buffer->Height = H;
}

// The word for screen pixel (x, y), as the drawers place it (row y - 20).
unsigned short & Screen(int x, int y)
{
	return words->Words[static_cast<std::size_t>(Pad + (y - 20) * W + x)];
}

// The words no longer 0x7F.
int Written()
{
	int count = 0;
	for (unsigned short word : words->Words) {
		count += word != 0x7F ? 1 : 0;
	}
	return count;
}

World * world = nullptr;

// The cells looked at, their Visibility set to 5.
CellStruct const Watched[] = {{5, 5}, {4, 4}, {4, 5}, {3, 5}, {4, 6}, {5, 4}, {6, 5}, {5, 6}, {3, 3}, {1, 1}, {7, 5}};

void Mark()
{
	for (CellStruct const & cell : Watched) {
		world->At(cell.X, cell.Y).Visibility = 5;
	}
}

bool Asked(int x, int y)
{
	return world->At(x, y).Visibility != 5;
}

// The point of cell (x, y): its box's corner.
int CornerX(int x, int y)
{
	return 30 * (x - y) + 290;
}

int CornerY(int x, int y)
{
	return 15 * (x + y) + 20;
}

void TestArea()
{
	TacticalClass & tactical = world->Tactical;

	// {282, 160, 28, 20}: its corner (-38, 140) on the map's side is
	// (1032.5, 1356.8), cell (4, 5); the diamond starts at (2, 5), 18 rows
	// of 4. The boxes it touches: A (5, 5) {290, 170}, (4, 4) {290, 140},
	// (4, 5) {260, 155}, (3, 5) {230, 140} and (4, 6) {230, 170}; only A's
	// corner (290, 170) lies in it.
	RectangleStruct const area{282, 160, 28, 20};
	Fresh();
	Mark();
	tactical.DrawShroudIn(&area);
	Check("area: the cells under it asked", Asked(5, 5) && Asked(4, 4) && Asked(4, 5) && Asked(3, 5) && Asked(4, 6));
	Check("area: not the others", !Asked(5, 4) && !Asked(6, 5) && !Asked(5, 6) && !Asked(3, 3) && !Asked(1, 1));
	Check("area: A's shroud at its corner, nothing else", Screen(CornerX(5, 5), CornerY(5, 5)) == 0x33 && Written() == 1);
	Check("area: the alpha shape outside it", Screen(305, 180) == 0x7F);

	// {286, 166, 40, 24} holds A's corner, (6, 5)'s (320, 185) and the
	// alpha shape: ((-34, 146): (1100.8, 1390.9), cell (4, 5) again).
	RectangleStruct const both{286, 166, 40, 24};
	Fresh();
	tactical.DrawShroudIn(&both);
	Check("two corners and the alpha shape", Screen(290, 170) == 0x33 && Screen(320, 185) == 0x33
		&& Screen(305, 180) == 0x40 && Written() == 3);

	// Cut by the view: {286, 0, 40, 171} is {286, 20, 40, 151} on it,
	// which holds A's corner (row 170) but not (6, 5)'s; the alpha shapes
	// get the area itself, which ends above (305, 180). (Its corner (-34,
	// -20) on the map's side is (-315.7, -25.6), both raised to 0: cell
	// (0, 0), the diamond from (-2, 0), A row 12 of 28.)
	Fresh();
	RectangleStruct const tall{286, 0, 40, 171};
	tactical.DrawShroudIn(&tall);
	Check("cut by the view: A's corner", Screen(290, 170) == 0x33);
	Check("cut by the view: (6, 5)'s corner is below it", Screen(320, 185) == 0x7F && Screen(305, 180) == 0x7F);

	// Without a window: no shroud, the alpha shapes still.
	void * const window = Game::hWnd;
	Game::hWnd = nullptr;
	Fresh();
	Mark();
	tactical.DrawShroudIn(&both);
	Check("no window: no shroud", !Asked(5, 5) && Screen(290, 170) == 0x7F);
	Check("no window: the alpha shape", Screen(305, 180) == 0x40 && Written() == 1);
	Game::hWnd = window;
}

void TestPass()
{
	TacticalClass & tactical = world->Tactical;
	RectangleStruct const none{0, 0, 0, 0};
	RectangleStruct const first{282, 160, 28, 20};
	// {350, 190, 20, 20} holds (7, 5)'s corner (350, 200) only ((30, 170):
	// (1578.7, 1322.7), cell (6, 5), the diamond from (4, 5)).
	RectangleStruct const second{350, 190, 20, 20};
	tactical.VisibleCells[0] = &world->At(5, 5);
	tactical.VisibleCellCount = 1;
	DynamicVectorClass<DirtyAreaStruct> & dirtyAreas = Drawing::DirtyAreas;
	DirtyAreaStruct * const savedItems = dirtyAreas.Items;
	int const savedCount = dirtyAreas.Count;
	dirtyAreas.Items = nullptr;
	dirtyAreas.Count = 0;

	// Not whole: A by itself (its centre (0, 165) on the screen, less
	// TacticalPos, 30 left and 15 up, 20 down: its corner), the alpha
	// shape through the cell's diamond once, then the two areas.
	Fresh();
	Mark();
	tactical.RedrawShroud(&first, &second, &DSurface::ViewBounds, false);
	Check("visible: A's shroud", Asked(5, 5) && Screen(290, 170) == 0x33);
	Check("visible: the alpha shape once, through the cell", Screen(305, 180) == 0x40);
	Check("the first area", Asked(3, 5) && Asked(4, 6));
	Check("the second area", Asked(7, 5) && Screen(350, 200) == 0x33 && Written() == 3);

	// The visible cells' clip is the one given: a clip below A's corner.
	Fresh();
	Mark();
	RectangleStruct const lower{0, 175, 640, 100};
	tactical.RedrawShroud(&none, &none, &lower, false);
	Check("the clip given: A asked, its corner outside", Asked(5, 5) && Screen(290, 170) == 0x7F);
	Check("the clip given: the alpha shape inside", Screen(305, 180) == 0x40 && Written() == 1);

	// Without a window the visible cells' shroud goes, their alpha shapes
	// stay.
	void * const window = Game::hWnd;
	Game::hWnd = nullptr;
	Fresh();
	Mark();
	tactical.RedrawShroud(&none, &none, &DSurface::ViewBounds, false);
	Check("no window: A not asked", !Asked(5, 5) && Screen(305, 180) == 0x40 && Written() == 1);
	Game::hWnd = window;

	// Whole: the whole view, no visible cell (the alpha shape once, by the
	// area: twice would make it 32), no areas.
	Fresh();
	Mark();
	tactical.RedrawShroud(&first, &second, &DSurface::ViewBounds, true);
	Check("whole: the view's cells", Asked(5, 5) && Asked(1, 1) == false && Screen(290, 170) == 0x33
		&& Screen(CornerX(7, 6), CornerY(7, 6)) == 0x33);
	Check("whole: the alpha shape once", Screen(305, 180) == 0x40);

	// The dirty areas, cut by the clip {0, 20, 640, 160}: [0] marks the
	// alpha layer, {300, 150, 20, 20} moved by the view's corner and cut:
	// {300, 170, 20, 10}. BlitRect fills it with 0x7F where it locks the
	// buffer, at (300, 170) as given (rows 170 .. 179, not less 20), and
	// DrawShroudIn draws over it (A's box meets it; no corner, and not the
	// alpha shape, lie in it). [1] does not mark it: untouched.
	std::vector<DirtyAreaStruct> dirty(2);
	dirty[0].Rect = RectangleStruct{300, 150, 20, 20};
	dirty[0].alphabool10 = true;
	dirty[1].Rect = RectangleStruct{400, 100, 10, 10};
	dirty[1].alphabool10 = false;
	dirtyAreas.Items = dirty.data();
	dirtyAreas.Count = 2;
	tactical.VisibleCellCount = 0;
	Fresh();
	Mark();
	auto const word = [](int x, int row) -> unsigned short & {
		return words->Words[static_cast<std::size_t>(Pad + row * W + x)];
	};
	word(310, 175) = 0x11; // in the blit
	word(310, 185) = 0x12; // below it: the clip cut it off
	word(405, 105) = 0x22; // in [1]'s rectangle
	RectangleStruct const clip{0, 20, 640, 160};
	tactical.RedrawShroud(&none, &none, &clip, false);
	Check("dirty: the alpha layer blitted", word(310, 175) == 0x7F);
	Check("dirty: cut by the clip", word(310, 185) == 0x12);
	Check("dirty: an unmarked one left alone", word(405, 105) == 0x22);
	Check("dirty: drawn over", Asked(5, 5) && !Asked(3, 5) && Screen(305, 180) == 0x7F && Written() == 2);

	dirtyAreas.Items = savedItems;
	dirtyAreas.Count = savedCount;
	tactical.VisibleCells[0] = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	world = &theWorld;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	theWorld.Tactical.TacticalPos = Point2D{-320, 0};
	ScenarioClass::Instance->SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FogOfWar);
	int windowStandIn = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &windowStandIn;

	// SHROUD.SHP: 16 frames of one pixel at the corner; frame 15's 0x33.
	ShapeSpy::Sprite shroud(60, 30, 16);
	shroud.Bytes[static_cast<std::size_t>(shroud.PixelsAt(15))] = 0x33;
	bool const savedFetched = CellClass::ShroudShapesFetched;
	SHPStruct * const savedShroud = CellClass::ShroudShape;
	SHPStruct * const savedFog = CellClass::ShroudFogShape;
	CellClass::ShroudShapesFetched = true;
	CellClass::ShroudShape = shroud.Get();
	CellClass::ShroudFogShape = shroud.Get();

	static AlphaWords theWords;
	static ABuffer theBuffer{};
	words = &theWords;
	buffer = &theBuffer;
	ABuffer * const savedBuffer = ABuffer::Instance;
	ABuffer::Instance = &theBuffer;

	// The alpha shape: one pixel 0x40, its rectangle (-15, 160) on the map
	// side of the view: (305, 180) on the screen.
	ShapeSpy::Sprite image(1, 1, 1);
	image.Bytes[static_cast<std::size_t>(image.PixelsAt(0))] = 0x40;
	auto * const shape = new AlphaShapeClass;
	shape->AlphaImage = image.Get();
	shape->Rect = RectangleStruct{-15, 160, 1, 1};

	TestArea();
	TestPass();

	delete shape;
	ABuffer::Instance = savedBuffer;
	CellClass::ShroudShapesFetched = savedFetched;
	CellClass::ShroudShape = savedShroud;
	CellClass::ShroudFogShape = savedFog;
	Game::hWnd = savedWindow;
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
