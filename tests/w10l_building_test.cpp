// BuildingClass (wave 10b, lower range).
// VERIFIES 0x43CEA0 (BuildingClass::DrawIfVisible, slot 65)
//
// Expected values by hand from the disassembly. The building's screen
// position is asked of the (separately verified) GetRenderCoords and
// TacticalClass::CoordsToClient.
#include "w10a_world.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A building that records what slot 69 is asked to draw.
class Drawn : public FakeBuilding
{
public:
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		++Draws;
		LastPoint = *location;
		LastRect = *bounds;
	}
	mutable int Draws = 0;
	mutable Point2D LastPoint{0, 0};
	mutable RectangleStruct LastRect{0, 0, 0, 0};
};

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

void Test_DrawIfVisible()
{
	DSurface::ViewBounds = RectangleStruct{10, 20, 600, 300};
	Drawn building;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	// The picture's rectangle, relative to the battlefield's corner: on
	// the screen (110, 70) to (150, 100).
	building.RenderDimensions = RectangleStruct{100, 50, 40, 30};
	CoordStruct where;
	Point2D screen;
	world.Tactical.CoordsToClient(building.GetRenderCoords(&where), &screen);

	// With a game window the building must be flagged or forced, on the
	// map and out of limbo.
	int window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = reinterpret_cast<decltype(Game::hWnd)>(&window);
	building.InLimbo = false;
	building.IsOnMap = true;
	RectangleStruct bounds{0, 0, 640, 480};
	Check("draw: not flagged, not forced", !building.BuildingClass::DrawIfVisible(&bounds, false, 0) && building.Draws == 0
		&& Same(bounds, RectangleStruct{0, 0, 640, 480}));
	building.NeedsRedraw = true;
	building.IsOnMap = false;
	Check("draw: not on the map", !building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 0
		&& building.NeedsRedraw);
	building.IsOnMap = true;
	building.InLimbo = true;
	Check("draw: in limbo", !building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 0
		&& building.NeedsRedraw);
	building.InLimbo = false;

	// Flagged: the bounds are cut to the battlefield, the flag cleared,
	// slot 69 draws at the building's screen position.
	Check("draw: flagged", building.BuildingClass::DrawIfVisible(&bounds, false, 0) && building.Draws == 1
		&& !building.NeedsRedraw);
	Check("draw: the bounds are cut to the battlefield", Same(bounds, RectangleStruct{10, 20, 600, 300})
		&& Same(building.LastRect, bounds));
	Check("draw: at the screen position", building.LastPoint.X == screen.X && building.LastPoint.Y == screen.Y);
	Check("draw: not through slot 313", building.BuildingDraws == 0);

	// Forced, with bounds starting right of and below the battlefield's
	// corner: the position moves left and up by the difference.
	bounds = RectangleStruct{120, 80, 50, 50};
	Check("draw: forced", building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 2);
	Check("draw: moved by the bounds' corner", building.LastPoint.X == screen.X + 10 - 120
		&& building.LastPoint.Y == screen.Y + 20 - 80 && Same(building.LastRect, RectangleStruct{120, 80, 50, 50}));

	// Bounds that miss the picture: nothing drawn, but the flag is gone
	// and the bounds are cut all the same. Each side in turn (the edges
	// touching count as a miss).
	building.NeedsRedraw = true;
	bounds = RectangleStruct{150, 80, 50, 50};
	Check("draw: right of the picture", !building.BuildingClass::DrawIfVisible(&bounds, false, 0) && building.Draws == 2
		&& !building.NeedsRedraw);
	bounds = RectangleStruct{120, 100, 50, 50};
	Check("draw: below the picture", !building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 2);
	bounds = RectangleStruct{60, 80, 50, 50};
	Check("draw: left of the picture", !building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 2);
	bounds = RectangleStruct{120, 40, 50, 30};
	Check("draw: above the picture", !building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 2);
	bounds = RectangleStruct{60, 40, 51, 31};
	Check("draw: one pixel of overlap", building.BuildingClass::DrawIfVisible(&bounds, true, 0) && building.Draws == 3);

	// The low byte of `unknown` set: slot 313 instead, unless fogged.
	bounds = RectangleStruct{120, 80, 50, 50};
	Check("draw: through slot 313", building.BuildingClass::DrawIfVisible(&bounds, true, 0x101) && building.Draws == 3
		&& building.BuildingDraws == 1 && building.LastBuildingDrawPoint.X == screen.X - 110
		&& building.LastBuildingDrawPoint.Y == screen.Y - 60 && Same(building.LastBuildingDrawRect, bounds));
	Check("draw: only the low byte counts", building.BuildingClass::DrawIfVisible(&bounds, true, 0x100) && building.Draws == 4
		&& building.BuildingDraws == 1);
	building.IsFogged = true;
	Check("draw: fogged, nothing through slot 313, still true", building.BuildingClass::DrawIfVisible(&bounds, true, 1)
		&& building.Draws == 4 && building.BuildingDraws == 1);
	building.IsFogged = false;

	// Without a game window, and in Armageddon mode, the flags are not
	// looked at.
	Game::hWnd = nullptr;
	building.NeedsRedraw = false;
	building.IsOnMap = false;
	building.InLimbo = true;
	bounds = RectangleStruct{120, 80, 50, 50};
	Check("draw: no window", building.BuildingClass::DrawIfVisible(&bounds, false, 0) && building.Draws == 5);
	Game::hWnd = reinterpret_cast<decltype(Game::hWnd)>(&window);
	Unsorted::ArmageddonMode = true;
	Check("draw: Armageddon", building.BuildingClass::DrawIfVisible(&bounds, false, 0) && building.Draws == 6);
	Unsorted::ArmageddonMode = false;
	Game::hWnd = savedWindow;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_DrawIfVisible();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
