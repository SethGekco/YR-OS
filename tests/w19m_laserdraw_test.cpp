// The laser beams' drawing (wave 19b, middle range): LaserDrawClass::
// DrawAll and Draw, on a surface that keeps every line asked of it.
//
// Expected values by hand from the disassembly. The screen ends go through
// the converted TacticalClass::CoordsToClient (pinned by its own tests);
// HeightToPixelFactor 1.0 makes AdjustForZ of a small height the height
// itself. The direction's eighth is worked out by hand for each beam
// (the facing is (atan2 - pi/2) * -32767/pi: 16383 straight along +X,
// 0 along -Y, 32766 or 32767 along +Y, -16383 (0xC001) along -X, 8191 on
// the +X/-Y diagonal), and the outer steps are the table's. Colours are
// packed with 5-6-5 shifts. The random outer channels are replayed from a
// copy of the global randomizer taken before the draw. The house-coloured
// beam (0x5509F0) is real since wave 20a (its own test is
// tests/w20a_laser_test.cpp): DrawAll is seen handing it over by its
// lines (one pair of side lines and the core line, all nearly white).
// VERIFIES 0x550240
// VERIFIES 0x550260
#include "fakes.h"

#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "laserdraw/laserdrawclass.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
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

// One line asked of the surface: its slot (13, 15 or 16) and arguments.
struct Line
{
	int Slot;
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	unsigned Pixel;          // slot 13
	ColorStruct const * Ptr; // slots 15 and 16
	ColorStruct Color;       // what Ptr pointed at during the call
	unsigned StartZ;
	unsigned EndZ;
	bool WriteDepth;
	bool Red;
	bool Green;
	bool Blue;
	float Intensity;
};

struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startZ, unsigned endZ, bool writeDepth) override
	{
		Lines.push_back(Line{13, clip, *start, *end, color, nullptr, {}, startZ, endZ, writeDepth, false, false, false,
			0.0f});
		return true;
	}
	bool DrawSubtractiveLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, unsigned startZ, unsigned endZ, bool writeDepth, bool red, bool green, bool blue,
		float intensity) override
	{
		Lines.push_back(Line{15, clip, *start, *end, 0, color, *color, startZ, endZ, writeDepth, red, green, blue,
			intensity});
		return true;
	}
	bool DrawRGBMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, float intensity, unsigned startZ, unsigned endZ) override
	{
		Lines.push_back(Line{16, clip, *start, *end, 0, color, *color, startZ, endZ, false, false, false, false,
			intensity});
		return true;
	}
	std::vector<Line> Lines;
};

LineRecorder * canvas = nullptr;

void Pack565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

Point2D Screen(CoordStruct const & coords)
{
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

Point2D Plus(Point2D const & point, int x, int y)
{
	return Point2D{point.X + x, point.Y + y};
}

bool Same(ColorStruct const & color, int red, int green, int blue)
{
	return color.R == red && color.G == green && color.B == blue;
}

bool Ends(Line const & line, Point2D const & start, Point2D const & end, unsigned startZ, unsigned endZ)
{
	return line.Clip == &DSurface::ViewBounds && line.Start == start && line.End == end && line.StartZ == startZ
		&& line.EndZ == endZ && !line.WriteDepth;
}

ColorStruct const Inner{200, 100, 50};
ColorStruct const NoColor{0, 0, 0};
unsigned const InnerPixel = (25u << 11) | (25u << 5) | 6u; // 200 >> 3, 100 >> 2, 50 >> 3

LaserDrawClass * Beam(CoordStruct source, CoordStruct target, ColorStruct outer, ColorStruct spread, bool blinks,
	bool fades)
{
	return new LaserDrawClass(source, target, 5, 0, Inner, outer, spread, 8, blinks, fades, 1.0f, 0.5f);
}

// The low detail level: solid lines, inner first; the outer steps by the
// beam's eighth.
void TestDetailZero()
{
	GameOptionsClass::Instance.DetailLevel = 0;
	CoordStruct const source{1000, 1000, 0};
	struct Case
	{
		char const * What;
		CoordStruct Target;
		int First[2];
		int Second[2];
	};
	Case const cases[5] = {
		{"along +X (eighth 2)", {3000, 1000, 10}, {1, 0}, {0, 1}},
		{"along -Y (eighth 0)", {1000, 200, 10}, {0, -1}, {1, 0}},
		{"along +Y (eighth 4)", {1000, 3000, 10}, {-1, 0}, {0, 1}},
		{"along -X (eighth 6)", {100, 1000, 10}, {0, -1}, {-1, 0}},
		{"+X/-Y diagonal (eighth 1)", {2000, 0, 10}, {0, -1}, {0, 1}},
	};
	for (Case const & c : cases) {
		LaserDrawClass * const laser = Beam(source, c.Target, ColorStruct{0, 40, 0}, NoColor, false, false);
		canvas->Lines.clear();
		laser->Draw();
		Point2D const start = Screen(source);
		Point2D const end = Screen(c.Target);
		// ZAdjust 5 less AdjustForZ(0) less 2; the end -10 - 2.
		unsigned const startZ = 3;
		unsigned const endZ = static_cast<unsigned>(-12);
		unsigned const outerPixel = 10u << 5; // 40 >> 2
		std::vector<Line> const & lines = canvas->Lines;
		bool ok = lines.size() == 3 && lines[0].Slot == 13 && lines[1].Slot == 13 && lines[2].Slot == 13;
		ok = ok && Ends(lines[0], start, end, startZ, endZ) && lines[0].Pixel == InnerPixel;
		ok = ok && Ends(lines[1], Plus(start, c.First[0], c.First[1]), Plus(end, c.First[0], c.First[1]), startZ, endZ)
			&& lines[1].Pixel == outerPixel;
		ok = ok && Ends(lines[2], Plus(start, c.Second[0], c.Second[1]), Plus(end, c.Second[0], c.Second[1]), startZ,
			endZ) && lines[2].Pixel == outerPixel;
		Check(c.What, ok);
		delete laser;
	}

	// Without an outer colour, the inner line only.
	LaserDrawClass * const plain = Beam(source, CoordStruct{3000, 1000, 0}, NoColor, ColorStruct{9, 9, 9}, false, false);
	canvas->Lines.clear();
	plain->Draw();
	Check("detail 0: no outer colour, one line", canvas->Lines.size() == 1 && canvas->Lines[0].Slot == 13
		&& canvas->Lines[0].Pixel == InnerPixel && canvas->Lines[0].EndZ == static_cast<unsigned>(-2));
	delete plain;
}

// The outer colour moved at random: red, green, blue drawn in that order
// within the spread, clamped.
void TestSpread()
{
	GameOptionsClass::Instance.DetailLevel = 0;
	CoordStruct const source{1000, 1000, 0};
	CoordStruct const target{3000, 1000, 0};
	ColorStruct const outer{250, 5, 128};
	ColorStruct const spread{30, 30, 0};
	for (int round = 0; round < 6; ++round) {
		LaserDrawClass * const laser = Beam(source, target, outer, spread, false, false);
		Randomizer twin = Randomizer::Global;
		int const red = twin.RandomRanged(-30, 30);
		int const green = twin.RandomRanged(-30, 30);
		int const blue = twin.RandomRanged(0, 0);
		auto clamp = [](int value) { return value < 0 ? 0 : (value > 255 ? 255 : value); };
		int const r = clamp(250 + red);
		int const g = clamp(5 + green);
		int const b = clamp(128 + blue);
		unsigned const pixel = (static_cast<unsigned>(r >> 3) << 11) | (static_cast<unsigned>(g >> 2) << 5)
			| static_cast<unsigned>(b >> 3);
		canvas->Lines.clear();
		laser->Draw();
		Check("spread: the outer lines in the moved colour", canvas->Lines.size() == 3
			&& canvas->Lines[1].Pixel == pixel && canvas->Lines[2].Pixel == pixel);
		// The global generator moved by the three draws.
		Check("spread: three draws", Randomizer::Global.Random() == twin.Random());
		delete laser;
	}
}

void TestDetailOne()
{
	GameOptionsClass::Instance.DetailLevel = 1;
	CoordStruct const source{1000, 1000, 0};
	CoordStruct const target{3000, 1000, 10};
	Point2D const start = Screen(source);
	Point2D const end = Screen(target);
	unsigned const startZ = 3;
	unsigned const endZ = static_cast<unsigned>(-12);

	// Blinking: soft lines, inner first at the fading intensity, every
	// channel; the outer ones at 1. Fades: (1 - 0.5) * (8 - 2) / 8 + 0.5.
	LaserDrawClass * const blink = Beam(source, target, ColorStruct{0, 40, 0}, NoColor, true, true);
	blink->Progress.Value = 2;
	canvas->Lines.clear();
	blink->Draw();
	std::vector<Line> const & lines = canvas->Lines;
	bool ok = lines.size() == 3 && lines[0].Slot == 15 && lines[1].Slot == 15 && lines[2].Slot == 15;
	ok = ok && Ends(lines[0], start, end, startZ, endZ) && lines[0].Ptr == &blink->InnerColor
		&& lines[0].Red && lines[0].Green && lines[0].Blue && lines[0].Intensity == 0.875f;
	ok = ok && Ends(lines[1], Plus(start, 1, 0), Plus(end, 1, 0), startZ, endZ) && Same(lines[1].Color, 0, 40, 0)
		&& lines[1].Red && lines[1].Green && lines[1].Blue && lines[1].Intensity == 1.0f;
	ok = ok && Ends(lines[2], Plus(start, 0, 1), Plus(end, 0, 1), startZ, endZ) && Same(lines[2].Color, 0, 40, 0)
		&& lines[2].Intensity == 1.0f;
	Check("blinks: three soft lines, inner first", ok);

	// The dark half of a blink: nothing.
	blink->BlinkState = true;
	canvas->Lines.clear();
	blink->Draw();
	Check("blinks: dark, nothing", canvas->Lines.empty());
	delete blink;

	// Not blinking, with an outer colour: additive lines, outer first, at
	// the intensity (1 without Fades).
	LaserDrawClass * const glow = Beam(source, target, ColorStruct{0, 40, 0}, NoColor, false, false);
	canvas->Lines.clear();
	glow->Draw();
	ok = lines.size() == 3 && lines[0].Slot == 16 && lines[1].Slot == 16 && lines[2].Slot == 16;
	ok = ok && Ends(lines[0], Plus(start, 1, 0), Plus(end, 1, 0), startZ, endZ) && Same(lines[0].Color, 0, 40, 0)
		&& lines[0].Intensity == 1.0f;
	ok = ok && Ends(lines[1], Plus(start, 0, 1), Plus(end, 0, 1), startZ, endZ) && Same(lines[1].Color, 0, 40, 0);
	ok = ok && Ends(lines[2], start, end, startZ, endZ) && lines[2].Ptr == &glow->InnerColor
		&& lines[2].Intensity == 1.0f;
	Check("additive: outer lines first, then the inner", ok);
	delete glow;

	// Without an outer colour: one soft line over the inner colour's
	// non-zero channels.
	LaserDrawClass * const soft = Beam(source, target, NoColor, NoColor, false, true);
	soft->InnerColor = ColorStruct{200, 0, 50};
	soft->Progress.Value = 6; // (0.5) * 2 / 8 + 0.5
	canvas->Lines.clear();
	soft->Draw();
	Check("soft: one line, red and blue", lines.size() == 1 && lines[0].Slot == 15
		&& Ends(lines[0], start, end, startZ, endZ) && lines[0].Ptr == &soft->InnerColor && lines[0].Red
		&& !lines[0].Green && lines[0].Blue && lines[0].Intensity == 0.625f);
	delete soft;
}

void TestDrawAll()
{
	GameOptionsClass::Instance.DetailLevel = 0;
	int const before = LaserDrawClass::Array.Count;
	CoordStruct const source{1000, 1000, 0};
	LaserDrawClass * const first = Beam(source, CoordStruct{3000, 1000, 0}, NoColor, NoColor, false, false);
	LaserDrawClass * const second = Beam(source, CoordStruct{1000, 3000, 0}, NoColor, NoColor, false, false);
	second->InnerColor = ColorStruct{8, 0, 0};
	LaserDrawClass * const house = Beam(source, CoordStruct{100, 1000, 0}, NoColor, NoColor, false, false);
	house->IsHouseColor = true;
	LaserDrawClass * const over = Beam(source, CoordStruct{100, 1000, 0}, NoColor, NoColor, false, false);
	over->Duration = 0; // over: nothing
	canvas->Lines.clear();
	LaserDrawClass::DrawAll();
	std::vector<Line> const & lines = canvas->Lines;
	Check("draw all: from the last", lines.size() == 5 && lines[3].Pixel == (1u << 11) && lines[4].Pixel == InnerPixel);
	// The house-coloured beam (along -X: eighth 6, whose side steps are
	// (-1, 1) and (1, -1); the first line moves x, the second y): the
	// inner colour halved, (100, 50, 25), for the sides, then halved again
	// below 0x40 everywhere, so one pair; each colour moved 255/256 of the
	// way to white, 254 a channel, 0xFFFF in 5-6-5.
	Point2D const start = Screen(source);
	Point2D const end = Screen(CoordStruct{100, 1000, 0});
	unsigned const startZ = 3;
	unsigned const endZ = static_cast<unsigned>(-2);
	Check("draw all: the house-coloured beam to its own drawing (0x5509F0)", lines.size() == 5
		&& lines[0].Slot == 13 && lines[1].Slot == 13 && lines[2].Slot == 13
		&& Ends(lines[0], Plus(start, -1, 0), Plus(end, -1, 0), startZ, endZ) && lines[0].Pixel == 0xFFFFu
		&& Ends(lines[1], Plus(start, 0, -1), Plus(end, 0, -1), startZ, endZ) && lines[1].Pixel == 0xFFFFu
		&& Ends(lines[2], start, end, startZ, endZ) && lines[2].Pixel == 0xFFFFu);
	delete over;
	delete house;
	delete second;
	delete first;
	Check("draw all: the beams gone again", LaserDrawClass::Array.Count == before);
}

} // namespace

int main()
{
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{-100, -100};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 1.0;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	static LineRecorder recorder;
	canvas = &recorder;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &recorder;
	Pack565();

	TestDetailZero();
	TestSpread();
	TestDetailOne();
	TestDrawAll();

	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedView;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
