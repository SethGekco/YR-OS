// VERIFIES 0x435BE0 (BuildingLightClass::DrawIt)
//
// A building light's circle and beam (wave 19a, foundation pass). The
// circle is seen through SpotlightClass::Draw: every picture of
// SpotlightClass::SurfaceCache is a surface that notes its index when Draw
// locks it (and fails the lock), so the picture says the MovementRadius
// DrawIt gave (RadiusScale: 80..89 are pictures 64..73; below 80 the
// table entry times the size 16 / 64). The beam is seen as the
// DrawMultiplyingLine_AZ calls on a recording DSurface::Temp. Expected
// values by hand from the disassembly: rules radii 1000 (location) and
// 2000 (movement), so the stray step is (d - 1000) / 100 past 1000; the
// owner at (2560, 2560, 0), TacticalPos (-100, -20), ViewBounds' corner
// (10, 5), HeightToPixelFactor 0.5 (AdjustForZ 400 = 200, 430 = 215, 250
// = 125). A pixel is (30 (X - Y) / 256, 15 (X + Y) / 256 - AdjustForZ(Z))
// toward zero, less TacticalPos, plus the corner. Distances are kept
// clear of the step's limits (the table square root). With the beam's
// half-width w = 0 the table asin is 0 and both ends are the light's
// Location exactly; with w = 204 at 1550 the ends are checked within a
// pixel of the exact trigonometry (1550 cos a = 1536.5, 1550 sin a = 204).
#include "buildinglight/buildinglightclass.h"
#include "fakes.h"
#include "game/fpscounter.h"
#include "graphics/surface.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Line
{
	RectangleStruct Clip;
	Point2D Start;
	Point2D End;
	unsigned Brightening;
	unsigned StartZ;
	unsigned EndZ;
	bool WriteDepth;
};

// DSurface::Temp: notes the beam's lines; its lock answers a buffer (so
// SpotlightClass::Draw goes on to lock the picture).
struct Screen : Surface
{
	Screen() : Surface(1280, 1024) {}
	void * Lock(int, int) override
	{
		++Locks;
		return Pixels;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	bool DrawMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		unsigned multiplier, unsigned startZ, unsigned endZ, bool writeDepth) override
	{
		Lines.push_back(Line{*clip, *start, *end, multiplier, startZ, endZ, writeDepth});
		return true;
	}
	std::vector<Line> Lines;
	int Locks = 0;
	int Unlocks = 0;
	unsigned short Pixels[4] = {};
};

std::vector<int> pictures; // the pictures Draw locked, in order

struct Picture : Surface
{
	Picture() : Surface(256, 128) {}
	void * Lock(int, int) override
	{
		pictures.push_back(Index);
		return nullptr;
	}
	bool Unlock() override { return true; }
	int Index = 0;
};

// The owner: a building at `At` whose power the test sets.
struct Tower : FakeBuilding
{
	bool Powered = true;
	CoordStruct At{2560, 2560, 0};
	bool IsPowerOnline() const override { return Powered; }
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		*coords = At;
		return coords;
	}
};

Screen * screen = nullptr;

void Clear()
{
	screen->Lines.clear();
	pictures.clear();
}

bool Is(Point2D const & point, int x, int y)
{
	return point.X == x && point.Y == y;
}

bool Near(Point2D const & point, int x, int y)
{
	return std::abs(point.X - x) <= 1 && std::abs(point.Y - y) <= 1;
}

// One draw; true when the circle was the one picture `picture` (-1: no
// circle) and the spotlight is gone again.
bool Drew(BuildingLightClass const & light, int picture)
{
	Clear();
	int const before = SpotlightClass::Array.Count;
	light.DrawIt(nullptr, nullptr);
	bool const circle = picture < 0 ? pictures.empty() : pictures.size() == 1 && pictures[0] == picture;
	return circle && SpotlightClass::Array.Count == before;
}

// Both lines from the owner's pixel 430 leptons up: (2560, 2560, 430) is
// (0, 300 - 215), moved to (110, 110).
bool Beam(int brightening, int x1, int y1, int x2, int y2, bool exact)
{
	if (screen->Lines.size() != 2) {
		return false;
	}
	bool ok = true;
	for (Line const & line : screen->Lines) {
		ok = ok && Is(line.Start, 110, 110) && line.Brightening == static_cast<unsigned>(brightening)
			&& line.StartZ == static_cast<unsigned>(-200) && line.EndZ == static_cast<unsigned>(-125)
			&& !line.WriteDepth && line.Clip.X == 0 && line.Clip.Y == 0 && line.Clip.Width == 1280
			&& line.Clip.Height == 1024;
	}
	if (exact) {
		return ok && Is(screen->Lines[0].End, x1, y1) && Is(screen->Lines[1].End, x2, y2);
	}
	return ok && Near(screen->Lines[0].End, x1, y1) && Near(screen->Lines[1].End, x2, y2);
}

} // namespace

int main()
{
	static RulesClass rules;
	static ScenarioClass scenario;
	static TacticalClass tactical;
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	Surface * const savedTemp = DSurface::Temp;
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedBound = TacticalClass::view_bound;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	RulesClass::Instance = &rules;
	ScenarioClass::Instance = &scenario;
	TacticalClass::Instance = &tactical;
	rules.SpotlightLocationRadius = 1000;
	rules.SpotlightMovementRadius = 2000;
	rules.SpotlightRadius = 0;
	scenario.SpecialFlags = 0;
	tactical.TacticalPos = Point2D{-100, -20};
	TacticalClass::view_bound = RectangleStruct{0, 0, 1280, 1024};
	TacticalClass::HeightToPixelFactor = 0.5;
	DSurface::ViewBounds = RectangleStruct{10, 5, 1200, 1000};
	Screen temp;
	screen = &temp;
	DSurface::Temp = &temp;
	static Picture cache[74];
	for (int i = 0; i < 74; ++i) {
		cache[i].Index = i;
		SpotlightClass::SurfaceCache[i] = &cache[i];
	}
	FPSCounter::CurrentFrameRate = 60;

	Tower * const tower = new Tower;
	tower->IsAlive = true;
	BuildingLightClass light;
	light.OwnerObject = tower;
	light.BehaviourMode = SpotlightBehaviour::Sweep;

	// 900 from the owner: step 0, circle radius 80 (picture 64); w = 0, so
	// both ends are the Location (3460, 2560, 0): (105, 352) moved to
	// (215, 377); the brightening 0x4B.
	light.Location = CoordStruct{3460, 2560, 0};
	Check("sweeping at 900: the circle", Drew(light, 64));
	Check("sweeping at 900: the beam", Beam(0x4B, 215, 377, 215, 377, true));
	Check("the screen unlocked after the circle", temp.Locks == temp.Unlocks && temp.Locks > 0);

	// Following at 900 (not past the location radius): radius 80.
	light.BehaviourMode = SpotlightBehaviour::Follow;
	Check("following at 900", Drew(light, 64));

	// Following at 1550: step 5, radius 85 (picture 69); the stray step
	// x 5.97 is 29, so a SpotlightRadius of -29 keeps w = 0: both ends
	// (4110, 2560, 0), (181, 390) moved to (291, 415); 0x4B - 30.
	light.Location = CoordStruct{4110, 2560, 0};
	rules.SpotlightRadius = -29;
	Check("following at 1550: radius 85", Drew(light, 69));
	Check("following at 1550: the beam", Beam(0x4B - 30, 291, 415, 291, 415, true));
	// Sweeping there: radius 80 whatever the distance.
	light.BehaviourMode = SpotlightBehaviour::Sweep;
	Check("sweeping at 1550", Drew(light, 64));
	// Circling: like sweeping.
	light.BehaviourMode = SpotlightBehaviour::Circle;
	Check("circling at 1550", Drew(light, 64));

	// The beam turned: SpotlightRadius 175, w = 204; the ends about
	// (4096.5, 2764) and (4096.5, 2356): (156, 401) and (203, 378), moved
	// to (266, 426) and (313, 403).
	rules.SpotlightRadius = 175;
	light.BehaviourMode = SpotlightBehaviour::Sweep;
	Check("the turned beam: circle", Drew(light, 64));
	Check("the turned beam", Beam(0x4B - 30, 266, 426, 313, 403, false));
	Check("the two ends differ", screen->Lines.size() == 2 && !Is(screen->Lines[0].End, screen->Lines[1].End.X,
		screen->Lines[1].End.Y));

	// Nearer than w: the circle without the beam.
	rules.SpotlightRadius = 1000;
	light.Location = CoordStruct{3460, 2560, 0};
	Check("inside the beam's width: the circle", Drew(light, 64));
	Check("inside the beam's width: no beam", screen->Lines.empty());
	rules.SpotlightRadius = 0;

	// Following far (2950): step 19, 99 held to 89 (picture 73).
	light.BehaviourMode = SpotlightBehaviour::Follow;
	light.Location = CoordStruct{2560 + 2950, 2560, 0};
	Check("following far: 89", Drew(light, 73));
	// A movement radius below the location radius makes the step negative:
	// (1550 - 1000) / -10 = -55, radius 25: RadiusScale 54 x 16 / 64 =
	// picture 13; at 1900, -90 gives -10, held to 0: 5 x 16 / 64 = 1.
	rules.SpotlightMovementRadius = 900;
	light.Location = CoordStruct{4110, 2560, 0};
	Check("a negative step", Drew(light, 13));
	light.Location = CoordStruct{4460, 2560, 0};
	Check("a negative radius held to 0", Drew(light, 1));
	if constexpr (Fixes::Enabled) {
		// Fixed (SpotlightDrawStrayStepZero): radii fewer than ten apart
		// give step 0, radius 80 (the executable divides by zero).
		rules.SpotlightMovementRadius = 1005;
		Check("no step (fixed)", Drew(light, 64));
		rules.SpotlightMovementRadius = 2000;
	}

	// Fog of war: IsLocationFogged answers false, so it is drawn.
	light.Location = CoordStruct{3460, 2560, 0};
	light.BehaviourMode = SpotlightBehaviour::Sweep;
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	Check("fog of war", Drew(light, 64) && screen->Lines.size() == 2);
	scenario.SpecialFlags = 0;

	if constexpr (Fixes::Enabled) {
		// Fixed (SpotlightDrawNoTempSurface): without DSurface::Temp the
		// circle (Draw's own guard draws nothing) and no beam (the
		// executable calls through null).
		DSurface::Temp = nullptr;
		Check("without Temp (fixed)", Drew(light, -1));
		DSurface::Temp = &temp;
		Check("without Temp (fixed): no beam", screen->Lines.empty());
	}

	// Nothing at all: no behaviour, no owner, an owner that is not a
	// building, dead, without power, fogged.
	light.BehaviourMode = SpotlightBehaviour::None;
	Check("no behaviour", Drew(light, -1) && screen->Lines.empty());
	light.BehaviourMode = SpotlightBehaviour::Sweep;
	light.OwnerObject = nullptr;
	Check("no owner", Drew(light, -1) && screen->Lines.empty());
	FakeUnit * const unit = new FakeUnit;
	unit->IsAlive = true;
	light.OwnerObject = unit;
	Check("a unit owner", Drew(light, -1) && screen->Lines.empty());
	light.OwnerObject = tower;
	tower->IsAlive = false;
	Check("a dead owner", Drew(light, -1) && screen->Lines.empty());
	tower->IsAlive = true;
	tower->Powered = false;
	Check("without power", Drew(light, -1) && screen->Lines.empty());
	tower->Powered = true;
	tower->IsFogged = true;
	Check("a fogged owner", Drew(light, -1) && screen->Lines.empty());
	tower->IsFogged = false;
	Check("drawn again", Drew(light, 64) && screen->Lines.size() == 2);

	light.OwnerObject = nullptr;
	for (Surface *& surface : SpotlightClass::SurfaceCache) {
		surface = nullptr;
	}
	FPSCounter::CurrentFrameRate = 0;
	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedView;
	TacticalClass::view_bound = savedBound;
	TacticalClass::HeightToPixelFactor = savedFactor;
	RulesClass::Instance = savedRules;
	ScenarioClass::Instance = savedScenario;
	TacticalClass::Instance = savedTactical;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_buildinglightdraw: all passed\n");
	return 0;
}
