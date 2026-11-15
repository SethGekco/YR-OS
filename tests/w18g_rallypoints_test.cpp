// The rally lines of the player's selected factories (wave 18g), on the
// wave 10a world: a black line two pixels down, then two in the house's
// colour, from the factory's position to its ArchiveTarget's, dashed five
// on, three off from a phase of (0x7FFFFFFF - frame) % 15. Expected values
// by hand from the disassembly:
//  - the factory stands at the centre of cell (5, 3), (1408, 896, 0):
//    screen (15360 / 256, 34560 / 256) = (60, 135);
//  - the view is {5, 10, 640, 400} at TacticalPos {20, -100}, the height
//    factor 0.25 and the bridge height 416 for the length of the test.
// VERIFIES 0x6DA9D0
#include "w10a_world.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "object/objectclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

// What slot 19 was asked to draw.
struct Dash
{
	Point2D Start;
	Point2D End;
	int Color;
	bool Pattern[16];
	int Offset;
	bool Flag;
};

struct Dashes : XSurface
{
	Dashes() : XSurface(640, 480) {}
	int DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
		bool flag) override
	{
		Dash dash{*start, *end, color, {}, offset, flag};
		for (int i = 0; i < 16; ++i) {
			dash.Pattern[i] = pattern[i];
		}
		Drawn.push_back(dash);
		return 0;
	}
	std::vector<Dash> Drawn;
};

// A factory whose position and kind the test sets.
struct Factory : BuildingClass
{
	CoordStruct At{1408, 896, 0};
	bool Units = true;
	AbstractType Kind = AbstractType::Building;
	AbstractType WhatAmI() const override { return Kind; }
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = At;
		return result;
	}
	bool IsUnitFactory() const override { return Units; }
};

bool Same(Point2D const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

bool Line(Dash const & dash, int x0, int y0, int x1, int y1, int color)
{
	return Same(dash.Start, x0, y0) && Same(dash.End, x1, y1) && dash.Color == color;
}

} // namespace

int main()
{
	static World world;
	Dashes screen;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &screen;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{5, 10, 640, 400};
	world.Tactical.TacticalPos = Point2D{20, -100};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.25;
	int const savedBridge = InitialValues::g_b0ceb4;
	InitialValues::g_b0ceb4 = 416;
	// 5-6-5: red << 11 after >> 3, green << 5 after >> 2, blue >> 3.
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Unsorted::CurrentFrame = 1000;

	HouseClass player;
	HouseClass other;
	player.Color = ColorStruct{200, 100, 40}; // (25 << 11) | (25 << 5) | 5 = 52005
	HouseClass::CurrentPlayer = &player;
	int const own = 52005;

	// The target: cell (8, 2), level 2, a bridge head. Its centre
	// (2176, 640) at height 2 * 104 + 416 = 624: ProjectLeptons gives
	// (46080, 42240), so (180, 165 - 156); less TacticalPos (160, 109); in
	// the view (165, 121) with the two pixels.
	CellClass & target = world.At(8, 2);
	target.Level = 2;
	target.Flags = static_cast<unsigned>(CellFlag::BridgeHead);

	Factory factory;
	factory.Owner = &player;
	factory.IsAlive = true;
	factory.IsSelected = true;
	factory.ArchiveTarget = &target;
	ObjectClass::CurrentObjects.AddItem(&factory);

	// The start: (60 - 20 + 5, 135 + 100 + 10) + 2 = (45, 247).
	world.Tactical.DrawRallyPoints(false);
	Check("three lines", screen.Drawn.size() == 3);
	if (screen.Drawn.size() == 3) {
		Check("the black line two pixels down", Line(screen.Drawn[0], 45, 247, 165, 121, 0));
		Check("the house's colour one pixel down", Line(screen.Drawn[1], 45, 246, 165, 120, own));
		Check("the house's colour level", Line(screen.Drawn[2], 45, 245, 165, 119, own));
		// 0x7FFFFFFF = 7 and 1000 = 10 (mod 15): 12.
		Check("the phase", screen.Drawn[0].Offset == 12 && screen.Drawn[2].Offset == 12);
		Check("the flag passed on", !screen.Drawn[0].Flag && !screen.Drawn[1].Flag);
		bool const pattern[16] = {true, true, true, true, true, false, false, false,
			true, true, true, true, true, false, false, false};
		bool same = true;
		for (int i = 0; i < 16; ++i) {
			same = same && screen.Drawn[1].Pattern[i] == pattern[i];
		}
		Check("five on, three off", same);
	}

	// Frame 0: phase 7; the flag reaches every line.
	Unsorted::CurrentFrame = 0;
	screen.Drawn.clear();
	world.Tactical.DrawRallyPoints(true);
	Check("frame 0", screen.Drawn.size() == 3 && screen.Drawn[0].Offset == 7 && screen.Drawn[1].Flag
		&& screen.Drawn[2].Flag);
	Unsorted::CurrentFrame = 1000;

	// Without the bridge head the end is 416 leptons lower: 208, a rise of
	// 52, so (165, 225).
	target.Flags = 0;
	screen.Drawn.clear();
	world.Tactical.DrawRallyPoints(false);
	Check("no bridge", screen.Drawn.size() == 3 && Line(screen.Drawn[0], 45, 247, 165, 225, 0));
	target.Flags = static_cast<unsigned>(CellFlag::BridgeHead);

	// The clip writes back: a target at cell (10, 8) (centre (2688, 2176),
	// level 0) is straight below, at (60, 285): (45, 397) in the view. With
	// the view's bottom at 300 the first line ends at 299; the next two
	// start from the clipped end (298 and 297, not 396 and 395 clipped).
	CellClass & below = world.At(10, 8);
	factory.ArchiveTarget = &below;
	DSurface::ViewBounds = RectangleStruct{5, 10, 640, 290};
	screen.Drawn.clear();
	world.Tactical.DrawRallyPoints(false);
	Check("clipped: three lines", screen.Drawn.size() == 3);
	if (screen.Drawn.size() == 3) {
		Check("clipped: the black line", Line(screen.Drawn[0], 45, 247, 45, 299, 0));
		Check("clipped: the second line from the clipped end", Line(screen.Drawn[1], 45, 246, 45, 298, own));
		Check("clipped: the third", Line(screen.Drawn[2], 45, 245, 45, 297, own));
	}
	// Wholly below the view: nothing.
	DSurface::ViewBounds = RectangleStruct{5, 10, 640, 200};
	factory.At = CoordStruct{2688, 2176, 0};
	below.Level = 0;
	screen.Drawn.clear();
	world.Tactical.DrawRallyPoints(false);
	Check("outside the view: nothing", screen.Drawn.empty());
	factory.At = CoordStruct{1408, 896, 0};
	factory.ArchiveTarget = &target;
	DSurface::ViewBounds = RectangleStruct{5, 10, 640, 400};

	// The skips.
	auto count = [&]() {
		screen.Drawn.clear();
		world.Tactical.DrawRallyPoints(false);
		return screen.Drawn.size();
	};
	factory.Kind = AbstractType::Unit;
	Check("not a building", count() == 0);
	factory.Kind = AbstractType::Building;
	factory.IsAlive = false;
	Check("not alive", count() == 0);
	factory.IsAlive = true;
	factory.IsSelected = false;
	Check("not selected", count() == 0);
	factory.IsSelected = true;
	factory.Owner = &other;
	Check("another house's", count() == 0);
	factory.Owner = &player;
	factory.Units = false;
	Check("not a unit factory", count() == 0);
	factory.Units = true;
	factory.ArchiveTarget = nullptr;
	Check("no target", count() == 0);
	factory.ArchiveTarget = &target;
	Check("back again", count() == 3);

	// Two factories: the last selected draws first.
	Factory second;
	second.At = CoordStruct{1664, 640, 0}; // the centre of cell (6, 2)
	second.Owner = &player;
	second.IsAlive = true;
	second.IsSelected = true;
	second.ArchiveTarget = &target;
	ObjectClass::CurrentObjects.AddItem(&second);
	screen.Drawn.clear();
	world.Tactical.DrawRallyPoints(false);
	Check("two factories", screen.Drawn.size() == 6);
	if (screen.Drawn.size() == 6) {
		// (1664, 640): X = (49920 - 19200) / 256 = 120, Y = (24960 + 9600)
		// / 256 = 135: (105, 247) in the view with the two pixels.
		Check("the last one first", Line(screen.Drawn[0], 105, 247, 165, 121, 0));
		Check("then the first", Line(screen.Drawn[3], 45, 247, 165, 121, 0));
	}

	ObjectClass::CurrentObjects.Clear();
	target.Level = 0;
	target.Flags = 0;
	Retire(second);
	Retire(factory);
	HouseClass::CurrentPlayer = nullptr;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	InitialValues::g_b0ceb4 = savedBridge;
	TacticalClass::HeightToPixelFactor = savedFactor;
	DSurface::ViewBounds = savedView;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
