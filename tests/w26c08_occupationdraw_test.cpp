// TacticalClass::DrawOccupationFlags (wave 26, w26c08): the cells'
// occupation drawn for debugging, on the wave 10a world. Expected values
// by hand from the disassembly: the view {0, 20, 640, 400} at TacticalPos
// {-320, 0}; a flat cell (x, y) has its centre on the view at
// (30 (x - y) + 320, 15 (x + y + 1)), so its point is
// (30 (x - y) + 318, 15 (x + y + 1) + 18), and its tile rectangle
// {30 (x - y) + 290, 15 (x + y + 1) + 20, 60, 30}. The cell walk of the
// world (MapRect width 4) visits (4, 4), (5, 5), (6, 6) and (6, 4) among
// its 84 cells (a small Python model of CellIteratorNext). Yellow is
// 0xFFE0 in 5-6-5.
// VERIFIES 0x6DB620
// VERIFIES 0x6DB6D0 (part of 0x6DB620)
#include "w10a_world.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"

#include <cstdio>

using namespace W10a;

namespace {

unsigned short Pixel(BSurface & surface, int x, int y)
{
	unsigned short const * const bits = static_cast<unsigned short const *>(surface.Lock(0, 0));
	unsigned short const value = bits[y * 640 + x];
	surface.Unlock();
	return value;
}

int YellowCount(BSurface & surface)
{
	int count = 0;
	for (int y = 0; y < 420; ++y) {
		for (int x = 0; x < 640; ++x) {
			if (Pixel(surface, x, y) == 0xFFE0) {
				++count;
			}
		}
	}
	return count;
}

// The 4-by-4 square with its top left corner at (x, y) all yellow, and the
// pixels just outside it at its left and top not.
bool Square(BSurface & surface, int x, int y)
{
	for (int dy = 0; dy < 4; ++dy) {
		for (int dx = 0; dx < 4; ++dx) {
			if (Pixel(surface, x + dx, y + dy) != 0xFFE0) {
				return false;
			}
		}
	}
	return Pixel(surface, x - 1, y) != 0xFFE0 && Pixel(surface, x, y - 1) != 0xFFE0
		&& Pixel(surface, x + 4, y + 3) != 0xFFE0 && Pixel(surface, x + 3, y + 4) != 0xFFE0;
}

void TestDraw(World & world)
{
	TacticalClass & tactical = world.Tactical;
	BSurface surface(640, 420);
	surface.Fill(0);
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;

	// Nothing occupied: nothing drawn.
	tactical.DrawOccupationFlags();
	Check("nothing occupied: nothing drawn", YellowCount(surface) == 0);

	// Cell (5, 5), point (318, 183): bit 2 right (328, 183), bit 4 down
	// (318, 189), bit 3 left (308, 183), bit 5 at the point; bits 0 and 1
	// nothing.
	CellClass & ground = world.At(5, 5);
	ground.OccupationFlags = 0x3F;
	// Cell (6, 6), point (318, 213), the bridge's: 60 higher, bit 4 66
	// higher (quirk kept): (328, 153), (318, 147), (308, 153), bit 7 at
	// (318, 153).
	CellClass & bridge = world.At(6, 6);
	bridge.AltOccupationFlags = 0x9F;
	// Cell (4, 4): bits 0 and 1 only.
	CellClass & low = world.At(4, 4);
	low.OccupationFlags = 0x3;
	low.AltOccupationFlags = 0x3;
	tactical.DrawOccupationFlags();
	Check("ground: four squares", Square(surface, 328, 183) && Square(surface, 318, 189) && Square(surface, 308, 183)
		&& Square(surface, 318, 183));
	Check("bridge: four squares, bit 4 66 up", Square(surface, 328, 153) && Square(surface, 318, 147)
		&& Square(surface, 308, 153) && Square(surface, 318, 153));
	Check("eight squares in all", YellowCount(surface) == 8 * 16);

	// Each of 0xE0 alone draws the point's square; the ground's flags
	// draw nothing for the bridge and the other way round.
	for (unsigned bit : {0x20u, 0x40u, 0x80u}) {
		surface.Fill(0);
		ground.OccupationFlags = bit;
		bridge.AltOccupationFlags = bit;
		tactical.DrawOccupationFlags();
		Check("0xE0: one square each", Square(surface, 318, 183) && Square(surface, 318, 153)
			&& YellowCount(surface) == 2 * 16);
	}

	// Cell (6, 4), point (378, 183), tile {350, 185, 60, 30}: drawn while
	// the view overlaps its tile, not when the view ends at 300. Cell
	// (5, 5)'s tile {290, 185, 60, 30} still overlaps that view: its
	// squares are drawn whole, past the view's edge.
	surface.Fill(0);
	ground.OccupationFlags = 0x1C;
	bridge.AltOccupationFlags = 0;
	CellClass & aside = world.At(6, 4);
	aside.OccupationFlags = 0xFF;
	aside.AltOccupationFlags = 0xFF;
	tactical.DrawOccupationFlags();
	Check("in the view: (6, 4) drawn", Square(surface, 388, 183) && Square(surface, 378, 189)
		&& Square(surface, 368, 183) && Square(surface, 378, 183) && Square(surface, 388, 123)
		&& Square(surface, 378, 117) && Square(surface, 368, 123) && Square(surface, 378, 123)
		&& YellowCount(surface) == 11 * 16);
	surface.Fill(0);
	DSurface::ViewBounds = RectangleStruct{0, 20, 300, 400};
	tactical.DrawOccupationFlags();
	Check("out of the view: (6, 4) not drawn, (5, 5) whole", Square(surface, 328, 183) && Square(surface, 318, 189)
		&& Square(surface, 308, 183) && YellowCount(surface) == 3 * 16);
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};

	// The point moves with TacticalPos and with the view's Y only.
	surface.Fill(0);
	aside.OccupationFlags = 0;
	aside.AltOccupationFlags = 0;
	ground.OccupationFlags = 0x20;
	tactical.TacticalPos = Point2D{-300, 10};
	DSurface::ViewBounds = RectangleStruct{5, 30, 640, 400};
	tactical.DrawOccupationFlags();
	Check("moved: (298, 183)", Square(surface, 298, 183) && YellowCount(surface) == 16);
	tactical.TacticalPos = Point2D{-320, 0};
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};

	ground.OccupationFlags = 0;
	low.OccupationFlags = 0;
	low.AltOccupationFlags = 0;
	DSurface::Temp = savedTemp;
}

} // namespace

int main()
{
	static World theWorld;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	theWorld.Tactical.TacticalPos = Point2D{-320, 0};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	TestDraw(theWorld);

	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c08_occupationdraw: ok\n");
	return 0;
}
