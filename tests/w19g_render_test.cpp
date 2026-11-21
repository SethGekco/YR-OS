// TacticalClass::Render (wave 19g) on the wave 10a world: the early finish
// of the overlay pass, the scroll of the composite pass, the strips the
// tile pass redraws, a scroll longer than the view, and the psychic sensor
// question.
//
// Expected values by hand: the view is {0, 20, 640, 400} with view_bound
// {0, 0, 640, 400} and TacticalPos {-320, 0}; a LastTacticalPos of {-310,
// -5} is a scroll of dx = 10, dy = -5 (last less now), so
//  - the part that stays is copied from {0, 5, 630, 395} (view_bound moved
//    by -dy down) to {10, 0, 630, 395} (moved by dx right);
//  - the tile pass's strips: the left one {0, 20, 10, 400} (TacticalPos.X
//    < LastTacticalPos.X) and the bottom one {10, 20 - 5 + 400, 630, 5} =
//    {10, 415, 630, 5} (LastTacticalPos.Y < TacticalPos.Y), cut by the
//    view; the dirty area {100, 100, 10, 10} moves with the scroll
//    (ClearDirtyAreas: {110, 95, 10, 10}) and then down by the view's 20:
//    {110, 115, 10, 10}.
// The lasers (LaserDrawClass::DrawAll, 0x550240, real since wave 19b) are
// seen through the view stage's probe laser, recorded "lasers" when its
// line (0x5509F0, real since wave 20a) is drawn on the surface of the pass,
// which tells the stage (tests/w19g_view.h); the rad beams' frame (RadBeam::DrawAll,
// 0x6591B0, real since wave 19b) is counted by the view stage's probe beam
// (a frame drawn after the lasers is recorded after them); the fogged
// objects' drawing
// (0x4D1890, real since wave 19a) is seen through tests/w19a_fogprobe.h,
// which records the area of each run; the
// psychic sensor question (0x43B150, real since wave 19a) is seen through
// the player's one detector, which counts the times its power is asked;
// the surfaces record their locks, unlocks and copies.
// VERIFIES 0x6D3D10
#include "w10a_world.h"
#include "w19a_fogprobe.h"
#include "w19g_view.h"

#include "building/buildingclass.h"
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::string> events;

std::string Text(RectangleStruct const & rect)
{
	char buffer[64];
	std::snprintf(buffer, sizeof buffer, "{%d,%d,%d,%d}", rect.X, rect.Y, rect.Width, rect.Height);
	return buffer;
}

// A 16-bit surface that records what is done to it (and tells the view
// stage of the lines it is asked to draw).
class LogSurface : public W19gView::SeesLasers<BSurface>
{
public:
	LogSurface(char const * name, int width, int height) : W19gView::SeesLasers<BSurface>(width, height), Name(name) {}

	void * Lock(int x, int y) override
	{
		events.push_back(Name + " lock");
		return BSurface::Lock(x, y);
	}
	bool Unlock() override
	{
		events.push_back(Name + " unlock");
		return BSurface::Unlock();
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool,
		bool) override
	{
		LogSurface const * const from = dynamic_cast<LogSurface const *>(source);
		events.push_back(Name + " copy " + Text(*toRect) + " <- " + (from != nullptr ? from->Name : "?") + " "
			+ Text(*fromRect));
		return true;
	}

	std::string Name;
};

int Count(std::string const & what)
{
	int count = 0;
	for (std::string const & event : events) {
		count += event == what ? 1 : 0;
	}
	return count;
}

// Whether `wanted` happened in that order (other events between).
bool InOrder(std::vector<std::string> const & wanted)
{
	std::size_t at = 0;
	for (std::string const & event : events) {
		if (at < wanted.size() && event == wanted[at]) {
			++at;
		}
	}
	return at == wanted.size();
}

World * world = nullptr;
W19gView::Stage * beamStage = nullptr;
LogSurface * screen = nullptr;
LogSurface * tiles = nullptr;
LogSurface * composite = nullptr;
LogSurface * back = nullptr;

// The surfaces in their places, the view at rest and drawn.
void Place(Point2D last)
{
	Game::TileSurface = tiles;
	DSurface::Composite = composite;
	DSurface::Temp = back;
	TacticalClass & tactical = world->Tactical;
	tactical.TacticalPos = Point2D{-320, 0};
	tactical.LastTacticalPos = last;
	tactical.Redrawing = false;
	tactical.field_D7C = false;
	tactical.TacticalCoord1 = Point2D{1000, 2000};
	tactical.field_D6C = 1000;
	tactical.field_D70 = 2000;
	TacticalClass::RedrawAll = false;
	Drawing::DirtyAreas.Count = 0;
	events.clear();
}

void TestOverlayPass()
{
	TacticalClass & tactical = world->Tactical;
	// Pass 2 never scrolls or redraws the tiles: the overlays on the
	// surface it is given, locked once for the pass and once more by the
	// pixel effects; the position taken as drawn, the flags cleared.
	Place(Point2D{-300, 0});
	tactical.Redrawing = true;
	tactical.field_D7C = true;
	tactical.TacticalCoord1 = Point2D{1100, 2200};
	int const beams = beamStage->BeamFrames();
	tactical.Render(screen, false, 2);
	// The rad beams' frame, seen through the stage's probe: one drawn
	// after the lasers' entry is recorded right after it.
	if (beamStage->BeamFrames() != beams) {
		auto const lasers = std::find(events.begin(), events.end(), std::string("lasers"));
		bool const inPlace = lasers != events.end() && beamStage->BeamFramesAtLasers() == beams
			&& beamStage->BeamFrames() == beams + 1;
		events.insert(inPlace ? lasers + 1 : events.end(), inPlace ? "beams" : "beams out of place");
	}
	std::vector<std::string> const wanted{"screen lock", "lasers", "beams", "screen lock", "screen unlock",
		"screen unlock"};
	Check("overlay pass: the surface's locks and the seams", events == wanted);
	Check("overlay pass: Temp put back", DSurface::Temp == back);
	Check("overlay pass: the surfaces not swapped", Game::TileSurface == tiles && DSurface::Composite == composite);
	Check("overlay pass: the position taken as drawn",
		tactical.LastTacticalPos.X == -320 && tactical.LastTacticalPos.Y == 0);
	Check("overlay pass: the coordinate kept", tactical.field_D6C == 1100 && tactical.field_D70 == 2200);
	Check("overlay pass: Redrawing and field_D7C cleared", !tactical.Redrawing && !tactical.field_D7C);

	// Pass 1 at rest with nothing to redraw stops before the tiles but
	// still copies the view from the tile surface.
	Place(Point2D{-320, 0});
	tactical.Render(screen, false, 1);
	Check("tile pass at rest: only the copy",
		events == std::vector<std::string>{"back copy {0,20,640,400} <- tiles {0,20,640,400}"});
}

void TestScroll()
{
	TacticalClass & tactical = world->Tactical;
	// Pass 0 with a scroll of (10, -5): the part that stays copied to the
	// composite surface, the depth and alpha buffers moved, the composite
	// and tile surfaces swapped and Temp the old tile surface; it returns
	// before the position is taken.
	Place(Point2D{-310, -5});
	tactical.field_D7C = true; // or the scroll would be taken as drawn
	tactical.Render(screen, false, 0);
	Check("scroll: one copy", events == std::vector<std::string>{
		"composite copy {10,0,630,395} <- tiles {0,5,630,395}"});
	Check("scroll: the surfaces swapped", Game::TileSurface == composite && DSurface::Composite == tiles
		&& DSurface::Temp == tiles);
	Check("scroll: the position not taken", tactical.LastTacticalPos.X == -310 && tactical.LastTacticalPos.Y == -5);
	Check("scroll: no redraw of all", !TacticalClass::RedrawAll);

	// The same scroll at the composite pass with field_D7C clear and the
	// coordinate as drawn: nothing (the view was taken as drawn).
	Place(Point2D{-310, -5});
	tactical.Render(screen, false, 0);
	Check("scroll with the coordinate as drawn: nothing", events.empty() && Game::TileSurface == tiles);

	// Pass 1 with that scroll: the uncovered strips (left, then bottom)
	// and the dirty area, moved with the scroll, handed to the fogged
	// objects, the tile surface
	// locked in Temp for the passes and unlocked, the dirty areas emptied,
	// and the view copied from the tile surface.
	Place(Point2D{-310, -5});
	tactical.field_D7C = true;
	Drawing::DirtyAreas.AddItem(DirtyAreaStruct{RectangleStruct{100, 100, 10, 10}, false});
	tactical.Render(screen, false, 1);
	Check("tile pass: the strips and the dirty area", InOrder({"tiles lock", "fogged {0,20,10,400}",
		"fogged {10,415,630,5}", "fogged {110,115,10,10}", "tiles unlock",
		"back copy {0,20,640,400} <- tiles {0,20,640,400}"}));
	Check("tile pass: locks balanced", Count("tiles lock") == Count("tiles unlock"));
	Check("tile pass: no whole view", Count("fogged {0,20,640,400}") == 0);
	Check("tile pass: the dirty areas emptied", Drawing::DirtyAreas.Count == 0);
	Check("tile pass: Temp put back", DSurface::Temp == back);
	Check("tile pass: the visible cells forgotten", tactical.VisibleCellCount == 0);
	Check("tile pass: the position taken", tactical.LastTacticalPos.X == -320 && tactical.LastTacticalPos.Y == 0);
	Check("tile pass: no lasers", Count("lasers") == 0);
}

void TestLongScroll()
{
	TacticalClass & tactical = world->Tactical;
	// A scroll as long as the view (700 across) at pass 0: a redraw of
	// all, the depth buffer filled with the farthest depth, no copy.
	Place(Point2D{380, 0});
	unsigned short * const word = static_cast<unsigned short *>(ZBuffer::Instance->GetBuffer(0, 0));
	*word = 0;
	tactical.Render(screen, false, 0);
	Check("long scroll: a redraw of all", TacticalClass::RedrawAll);
	Check("long scroll: the depth filled", *static_cast<unsigned short *>(ZBuffer::Instance->GetBuffer(0, 0)) == 0xFFFF);
	Check("long scroll: no copy", events.empty() && Game::TileSurface == tiles);

	// The next pass redraws the whole view: the fogged objects of the view
	// at once.
	events.clear();
	tactical.Render(screen, false, 1);
	Check("long scroll, tile pass: the whole view",
		InOrder({"tiles lock", "fogged {0,20,640,400}", "tiles unlock"}) && Count("fogged {0,20,10,400}") == 0);
	Check("long scroll, tile pass: still a redraw of all", TacticalClass::RedrawAll);
	TacticalClass::RedrawAll = false;
}

void TestPsychic()
{
	TacticalClass & tactical = world->Tactical;
	// In a campaign a house is the player's when a human controls it: the
	// sensor is asked about the other house's techno only.
	static HouseClass * const mine = new HouseClass;
	static HouseClass * const theirs = new HouseClass;
	mine->IsHumanPlayer = true;
	theirs->IsHumanPlayer = false;
	theirs->IsInPlayerControl = false;
	static FakeUnit * const own = new FakeUnit;
	static FakeUnit * const other = new FakeUnit;
	own->Owner = mine;
	other->Owner = theirs;
	TechnoClass * items[2] = {own, other};
	// The player's one detector (never working): asked once per techno
	// the sensor question is put about (the other house is not allied).
	struct Detector : BuildingClass
	{
		mutable int Asked = 0;
		bool IsPowerOnline() const override
		{
			++Asked;
			return false;
		}
	};
	static Detector * const detector = new Detector;
	BuildingClass * detectors[1] = {detector};
	theirs->ArrayIndex = 1;
	HouseClass & player = *HouseClass::CurrentPlayer;
	player.PsychicDetectionBuildings.Items = detectors;
	player.PsychicDetectionBuildings.Count = 1;
	auto const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = static_cast<decltype(savedMode)>(0);
	{
		LentArray<TechnoClass *> lent(TechnoClass::Array, items, 2);
		Place(Point2D{-320, 0});
		detector->Asked = 0;
		tactical.Render(screen, false, 2);
	}
	SessionClass::Instance.GameMode = savedMode;
	player.PsychicDetectionBuildings.Items = nullptr;
	player.PsychicDetectionBuildings.Count = 0;
	Check("psychic: asked of the other house's techno only", detector->Asked == 1);
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	RectangleStruct const savedView = DSurface::ViewBounds;
	Surface * const savedTemp = DSurface::Temp;
	Surface * const savedComposite = DSurface::Composite;
	Surface * const savedTiles = Game::TileSurface;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	unsigned const savedRate = FPSCounter::CurrentFrameRate;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	FPSCounter::CurrentFrameRate = 1000; // the pixel effects run
	static LogSurface screenSurface("screen", 640, 420);
	static LogSurface tileSurface("tiles", 640, 420);
	static LogSurface compositeSurface("composite", 640, 420);
	static LogSurface backSurface("back", 640, 420);
	screen = &screenSurface;
	tiles = &tileSurface;
	composite = &compositeSurface;
	back = &backSurface;
	Game::TileSurface = tiles;
	// Depth and alpha buffers of the view's size (the dirty areas are
	// cleared in them).
	static ZBuffer depth(RectangleStruct{0, 0, 640, 400});
	ZBuffer::Instance = &depth;
	static ABuffer alpha(RectangleStruct{0, 0, 640, 400});
	ABuffer::Instance = &alpha;
	int windowStandIn = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &windowStandIn;

	FogProbe::Probe fog([](RectangleStruct const & area) { events.push_back("fogged " + Text(area)); });
	{
		W19gView::Stage stage([](std::string const & what) {
			if (what != "fogged") {
				events.push_back(what);
			}
		});
		beamStage = &stage;
		TestOverlayPass();
		TestScroll();
		TestLongScroll();
		TestPsychic();
	}

	Game::hWnd = savedWindow;
	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	Game::TileSurface = savedTiles;
	DSurface::Composite = savedComposite;
	DSurface::Temp = savedTemp;
	FPSCounter::CurrentFrameRate = savedRate;
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
