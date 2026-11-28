// The range ring (wave 14a, dialog pass): Game::DrawRadialIndicator on a
// surface that records its ellipse and line calls.
// VERIFIES 0x456980 (Game::DrawRadialIndicator)
//
// Expected values by hand: the half-width (2 + 0.5) / sqrt(2) * 60 =
// 106.07 -> 106, (2.7 + 0.5) / sqrt(2) * 60 = 135.76 -> 135; the colour
// (200, 100, 50) packed 5:6:5 is 0xCB26, moved 50/256 toward black (161,
// 81, 41) 0xA285; the angles (frame + i) * 0.005 (frame 314: 1.570 is
// within 0.001 of a quarter turn, straight up; frame 2199: 4.7118 of
// three quarters, straight down; frame 100: 0.5, tan 0.546, the ring's
// point (71.6, 39.1)). Points elsewhere are checked to lie on the ring
// (truncated) in the right quarter.
#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "shell/radialindicator.h"
#include "tactical/tacticalclass.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct EllipseCall
{
	int X;
	int Y;
	int RadiusX;
	int RadiusY;
	RectangleStruct Clip;
	unsigned Color;
};

struct LineCall
{
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	ColorStruct Color;
	unsigned StartZ;
	unsigned EndZ;
	bool WriteDepth;
	bool Red;
	bool Green;
	bool Blue;
	float Intensity;
};

struct Recorder : Surface
{
	Recorder() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return false; }
	bool DrawEllipse(int x, int y, int radiusX, int radiusY, RectangleStruct clip, unsigned color) override
	{
		Ellipses.push_back(EllipseCall{x, y, radiusX, radiusY, clip, color});
		return true;
	}
	bool DrawSubtractiveLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, unsigned startZ, unsigned endZ, bool writeDepth, bool red, bool green, bool blue,
		float intensity) override
	{
		Lines.push_back(LineCall{clip, *start, *end, *color, startZ, endZ, writeDepth, red, green, blue, intensity});
		return true;
	}
	void Clear()
	{
		Ellipses.clear();
		Lines.clear();
	}
	std::vector<EllipseCall> Ellipses;
	std::vector<LineCall> Lines;
};

struct Scene
{
	TacticalClass Tactical{};
	Recorder Temp;

	Scene()
	{
		Tactical.TacticalPos = Point2D{-128, -64}; // the spot (0, 0, 0) lands on (128, 64)
		TacticalClass::view_bound = RectangleStruct{0, 0, 600, 400};
		TacticalClass::Instance = &Tactical;
		DSurface::ViewBounds = RectangleStruct{10, 20, 600, 400};
		DSurface::Temp = &Temp;
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;
	}

	~Scene()
	{
		TacticalClass::Instance = nullptr;
		TacticalClass::view_bound = RectangleStruct{};
		DSurface::Temp = nullptr;
		DSurface::ViewBounds = RectangleStruct{};
		Drawing::RedShiftLeft = Drawing::RedShiftRight = 0;
		Drawing::GreenShiftLeft = Drawing::GreenShiftRight = 0;
		Drawing::BlueShiftLeft = Drawing::BlueShiftRight = 0;
		Unsorted::CurrentFrame = 0;
	}
};

CoordStruct const origin{0, 0, 0};
ColorStruct const tint{200, 100, 50};

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool Ellipse(EllipseCall const & call, int radiusX, int radiusY, unsigned color)
{
	return call.X == 138 && call.Y == 84 && call.RadiusX == radiusX && call.RadiusY == radiusY
		&& SameRect(call.Clip, DSurface::ViewBounds) && call.Color == color;
}

// A line from the centre (within ViewBounds: (128, 64)) with the fixed
// arguments, the colour as given and the intensity of its place.
bool Fixed(LineCall const & call, int index)
{
	float const intensities[4] = {0.05f, 0.2f, 0.4f, 1.0f};
	return call.Clip == &DSurface::ViewBounds && call.Start.X == 128 && call.Start.Y == 64 && call.Color == tint
		&& call.StartZ == 0xFFFFFE0Cu && call.EndZ == 0xFFFFFE0Cu && !call.WriteDepth && call.Red && call.Green
		&& call.Blue && std::fabs(call.Intensity - intensities[index]) < 1e-6f;
}

// The end on the ring of half sizes 106 by 53 (each coordinate truncated
// toward the centre), in the quarter of `signX` and `signY`.
bool OnRing(LineCall const & call, int signX, int signY)
{
	int const dx = call.End.X - call.Start.X;
	int const dy = call.End.Y - call.Start.Y;
	double const reach = (dx / 106.0) * (dx / 106.0) + (dy / 53.0) * (dy / 53.0);
	bool const quarterX = signX > 0 ? dx >= 0 : dx <= 0;
	bool const quarterY = signY > 0 ? dy > 0 : dy < 0;
	return quarterX && quarterY && reach > 0.9 && reach <= 1.0001;
}

void Rings()
{
	Scene scene;
	// Two cells, no line: two ellipses, the second one smaller.
	Game::DrawRadialIndicator(false, false, origin, tint, 2.0f, false, false);
	Check("ring", scene.Temp.Ellipses.size() == 2 && scene.Temp.Lines.empty()
		&& Ellipse(scene.Temp.Ellipses[0], 106, 53, 0xCB26) && Ellipse(scene.Temp.Ellipses[1], 105, 52, 0xCB26));

	// The radius forms.
	scene.Temp.Clear();
	Game::DrawRadialIndicator(false, false, origin, tint, 2.7f, false, false);
	Game::DrawRadialIndicator(false, false, origin, tint, 2.7f, false, true);
	Game::DrawRadialIndicator(false, false, origin, tint, 40.7f, true, false);
	Game::DrawRadialIndicator(false, false, origin, tint, 41.9f, true, true);
	Check("radius forms", scene.Temp.Ellipses.size() == 8 && Ellipse(scene.Temp.Ellipses[0], 135, 67, 0xCB26)
		&& Ellipse(scene.Temp.Ellipses[2], 106, 53, 0xCB26) && Ellipse(scene.Temp.Ellipses[4], 40, 20, 0xCB26)
		&& Ellipse(scene.Temp.Ellipses[5], 39, 19, 0xCB26) && Ellipse(scene.Temp.Ellipses[6], 41, 20, 0xCB26)
		&& Ellipse(scene.Temp.Ellipses[7], 40, 19, 0xCB26));

	// Darkened ellipses; the lines keep the colour as given (quirk). Frame
	// 314: the first line straight up by the half-height, the others just
	// past a quarter turn (left and up).
	scene.Temp.Clear();
	Unsorted::CurrentFrame = 314;
	Game::DrawRadialIndicator(true, true, origin, tint, 2.0f, false, false);
	auto const & lines = scene.Temp.Lines;
	Check("adjusted", scene.Temp.Ellipses.size() == 2 && Ellipse(scene.Temp.Ellipses[0], 106, 53, 0xA285)
		&& Ellipse(scene.Temp.Ellipses[1], 105, 52, 0xA285));
	Check("four lines", lines.size() == 4 && Fixed(lines[0], 0) && Fixed(lines[1], 1) && Fixed(lines[2], 2)
		&& Fixed(lines[3], 3));
	Check("straight up", lines.size() == 4 && lines[0].End.X == 128 && lines[0].End.Y == 11);
	Check("past a quarter", lines.size() == 4 && OnRing(lines[1], -1, -1) && OnRing(lines[2], -1, -1)
		&& OnRing(lines[3], -1, -1));

	// Frame 2199: straight down, then just past three quarters (right and
	// down).
	scene.Temp.Clear();
	Unsorted::CurrentFrame = 2199;
	Game::DrawRadialIndicator(true, false, origin, tint, 2.0f, false, false);
	Check("straight down", lines.size() == 4 && lines[0].End.X == 128 && lines[0].End.Y == 117);
	Check("past three quarters", lines.size() == 4 && OnRing(lines[1], 1, 1) && OnRing(lines[2], 1, 1)
		&& OnRing(lines[3], 1, 1));

	// Frame 100: 0.5 radians, right and up, (71, -39) from the centre;
	// frame 800: 4.0, left and down; 1257 turns once (6.285, just past 0).
	scene.Temp.Clear();
	Unsorted::CurrentFrame = 100;
	Game::DrawRadialIndicator(true, false, origin, tint, 2.0f, false, false);
	Check("first quarter", lines.size() == 4 && lines[0].End.X == 128 + 71 && lines[0].End.Y == 64 - 39
		&& OnRing(lines[3], 1, -1));
	scene.Temp.Clear();
	Unsorted::CurrentFrame = 800;
	Game::DrawRadialIndicator(true, false, origin, tint, 2.0f, false, false);
	Check("third quarter", lines.size() == 4 && OnRing(lines[0], -1, 1) && OnRing(lines[3], -1, 1));
	scene.Temp.Clear();
	Unsorted::CurrentFrame = 1257;
	Game::DrawRadialIndicator(true, false, origin, tint, 2.0f, false, false);
	Check("whole turn", lines.size() == 4 && lines[0].End.X - 128 >= 105 && lines[0].End.X - 128 <= 106
		&& lines[0].End.Y == 64);

	// Off the view: nothing.
	scene.Temp.Clear();
	scene.Tactical.TacticalPos = Point2D{2000, 2000};
	Game::DrawRadialIndicator(true, false, origin, tint, 2.0f, false, false);
	Check("off view", scene.Temp.Ellipses.empty() && scene.Temp.Lines.empty());
	scene.Tactical.TacticalPos = Point2D{-128, -64};
	if constexpr (Fixes::Enabled) {
		// FIX RadialNoView: no Temp surface, nothing drawn (the executable
		// reads through null).
		DSurface::Temp = nullptr;
		Game::DrawRadialIndicator(true, false, origin, tint, 2.0f, false, false);
		Check("no temp", scene.Temp.Ellipses.empty() && scene.Temp.Lines.empty());
	}
}

} // namespace

int main()
{
	Rings();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
