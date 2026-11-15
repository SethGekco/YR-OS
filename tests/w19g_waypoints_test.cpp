// TacticalClass::DrawWaypoints and the two cursor lookups it starts with
// (wave 19g), on the wave 10a world.
//
// Expected values:
//  - cursor 60's first frame 384 and count 1: the executable's table at
//    0x82D028 + 60 * 0x1C, read from re/gamemd-spawn.exe with a small
//    Python PE reader;
//  - the lines by hand: the view is {0, 20, 640, 400} at TacticalPos
//    {-320, 0}; a waypoint at the centre of cell (x, y) ((256 x + 128,
//    256 y + 128) leptons) projects to (30 (x - y), 15 (x + y) + 15)
//    pixels, so a path's line runs from (30 (x - y) + 320, 15 (x + y) +
//    15 + 20) less the start's AdjustForZ to the same point of the next
//    waypoint less its rise; the rise of a height h is h times
//    HeightToPixelFactor (sin 60 degrees times 60 / sqrt 2^17, 0.1435248
//    from Python), plus 1 from 728 up, plus 0.5, toward zero: 105 for 728
//    and 37 for 256;
//  - the first dash offset (0x7FFFFFFF - frame) % 15: 12 at frame 100 and
//    11 at frame 101 (2^31 - 1 is 7 modulo 15);
//  - the colours: colour 3 of the mouse palette as ColorMouseForPath
//    leaves it, WAYPOINT.PAL's colour 2 of the path's eight in 5-6-5:
//    {200, 100, 50} is 0xCB26 and {50, 100, 200} 0x3339.
// Every waypoint here is shrouded at the plain pass and mapped at the
// alpha pass, so no waypoint shape or number is drawn (those need the
// mouse shapes and the fonts).
// VERIFIES 0x6DAD60
// VERIFIES 0x5BE970
// VERIFIES 0x5BE990
#include "w10a_world.h"
#include "w19g_view.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mouseclass.h"
#include "map/waypointpathclass.h"
#include "tactical/tacticalclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

struct Line
{
	Point2D Start;
	Point2D End;
	int Color;
	bool Dashed;
	bool const * Pattern;
	int Offset;
	bool Alpha;
};
std::vector<Line> lines;

// A surface that records the lines drawn on it; a dashed line answers 7.
class LineSurface : public BSurface
{
public:
	LineSurface() : BSurface(640, 420) {}
	int DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
		bool alpha) override
	{
		lines.push_back(Line{*start, *end, color, true, pattern, offset, alpha});
		return 7;
	}
	bool DrawLine_(Point2D const * start, Point2D const * end, int color, bool alpha) override
	{
		lines.push_back(Line{*start, *end, color, false, nullptr, 0, alpha});
		return true;
	}
};

bool Is(Line const & line, int x0, int y0, int x1, int y1, int color, bool dashed, int offset, bool alpha)
{
	return line.Start.X == x0 && line.Start.Y == y0 && line.End.X == x1 && line.End.Y == y1 && line.Color == color
		&& line.Dashed == dashed && line.Offset == offset && line.Alpha == alpha;
}

WaypointClass At(int x, int y, int height)
{
	return WaypointClass{x * 256 + 128, y * 256 + 128, height};
}

void Check3Lines(char const * what, int dash, bool alpha)
{
	char name[96];
	std::snprintf(name, sizeof name, "%s: three lines", what);
	Check(name, lines.size() == 3);
	if (lines.size() != 3) {
		return;
	}
	// Path 0, not the selected one: (5, 5) to (6, 5), plain.
	std::snprintf(name, sizeof name, "%s: path 0 plain", what);
	Check(name, Is(lines[0], 320, 185, 350, 200, 0xCB26, false, 0, alpha));
	// Path 1, selected: (5, 6) to (6, 6) at 728, dashed from the frame's
	// offset; then (6, 6) (raised 105) to (7, 6) at 256 (raised 37),
	// dashed from the offset the first line answered.
	std::snprintf(name, sizeof name, "%s: path 1 first dashed", what);
	Check(name, Is(lines[1], 290, 200, 320, 110, 0x3339, true, dash, alpha));
	std::snprintf(name, sizeof name, "%s: path 1 second dashed", what);
	Check(name, Is(lines[2], 320, 110, 350, 193, 0x3339, true, 7, alpha));
	bool const dashes[16] = {true, true, true, true, true, false, false, false, true, true, true, true, true, false,
		false, false};
	bool same = lines[1].Pattern != nullptr;
	for (int i = 0; same && i < 16; ++i) {
		same = lines[1].Pattern[i] == dashes[i];
	}
	std::snprintf(name, sizeof name, "%s: five on, three off, twice", what);
	Check(name, same);
}

} // namespace

int main()
{
	static World theWorld;
	TacticalClass & tactical = theWorld.Tactical;
	RectangleStruct const savedView = DSurface::ViewBounds;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	tactical.TacticalPos = Point2D{-320, 0};
	static LineSurface surface;
	DSurface::Temp = &surface;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	FileSystem::WAYPOINT_PAL[2] = ColorStruct{200, 100, 50};
	FileSystem::WAYPOINT_PAL[10] = ColorStruct{50, 100, 200};

	CheckIs("cursor 60's first frame", MouseClass::GetCursorFrame(60), 384);
	CheckIs("cursor 60's frames", MouseClass::GetCursorCount(60), 1);

	{
		W19gView::Stage stage;
		HouseClass & player = *HouseClass::CurrentPlayer;
		player.EnsurePlanningPathExists(0);
		player.EnsurePlanningPathExists(1);
		player.PlanningPaths[0]->Waypoints.AddItem(At(5, 5, 0));
		player.PlanningPaths[0]->Waypoints.AddItem(At(6, 5, 0));
		player.PlanningPaths[1]->Waypoints.AddItem(At(5, 6, 0));
		player.PlanningPaths[1]->Waypoints.AddItem(At(6, 6, 728));
		player.PlanningPaths[1]->Waypoints.AddItem(At(7, 6, 256));
		player.SelectedPathIndex = 1;
		unsigned short * const colors = static_cast<unsigned short *>(WWMouseClass::MousePalette->PaletteData);
		for (int i = 1; i <= 8; ++i) {
			colors[i] = static_cast<unsigned short>(0x1000 + i);
		}

		// Armageddon: nothing, not even the shape fetched.
		TacticalClass::WaypointShape = nullptr;
		Unsorted::ArmageddonMode = true;
		tactical.DrawWaypoints(false);
		Unsorted::ArmageddonMode = false;
		Check("armageddon: nothing drawn", lines.empty() && TacticalClass::WaypointShape == nullptr);

		// The plain pass at frame 100 over shrouded ground.
		static char shapeStandIn[16];
		SHPStruct * const shape = reinterpret_cast<SHPStruct *>(shapeStandIn);
		TacticalClass::WaypointShape = shape;
		Unsorted::CurrentFrame = 100;
		tactical.DrawWaypoints(false);
		Check3Lines("plain", 12, false);
		bool restored = true;
		for (int i = 1; i <= 8; ++i) {
			restored = restored && colors[i] == 0x1000 + i;
		}
		Check("plain: the mouse colours put back", restored);
		Check("plain: the shape kept", TacticalClass::WaypointShape == shape);
		Check("plain: every path made", player.PlanningPaths[11] != nullptr);

		// The alpha pass at frame 101 over mapped ground.
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				theWorld.At(x, y).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
			}
		}
		lines.clear();
		Unsorted::CurrentFrame = 101;
		tactical.DrawWaypoints(true);
		Check3Lines("alpha", 11, true);

		// A line wholly outside the view is not drawn: path 0 moved 40
		// cells away.
		lines.clear();
		player.PlanningPaths[0]->Waypoints.Items[0] = At(45, 5, 0);
		player.PlanningPaths[0]->Waypoints.Items[1] = At(46, 5, 0);
		tactical.DrawWaypoints(true);
		Check("outside: path 1 only", lines.size() == 2 && lines[0].Dashed && lines[1].Dashed);
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				theWorld.At(x, y).AltFlags = 0;
			}
		}
		TacticalClass::WaypointShape = nullptr;
	}

	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
