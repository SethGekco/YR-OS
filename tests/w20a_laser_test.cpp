// The house-coloured laser beam (wave 20a): LaserDrawClass::DrawHouseColor
// on a surface that keeps every line asked of it (the colour a pointer
// argument showed is copied during the call).
//
// Expected values by hand from the disassembly. Colours are packed with
// the shifts R << 16, G << 8, B (nothing dropped), so a pixel reads as
// 0xRRGGBB. A solid line's colour is moved level/256 of the way to white,
// each channel c + ((255 - c) * level >> 8), level being the intensity
// times 255 truncated. The eighths are those of tests/w19m_laserdraw
// (+X 2, -Y 0, -X 6, the +X/-Y diagonal 1); the side steps are the
// table's (eighth 0: (-1, -1) and (1, 1); 1: (0, -1) and (0, 1); 2 and 6:
// (-1, 1) and (1, -1)). The screen ends go through the converted
// TacticalClass::CoordsToClient; HeightToPixelFactor 1.0 makes AdjustForZ
// of a small height the height itself: ZAdjust 5 from a height of 0 gives
// a start depth of 3, a target 10 high an end depth of -12.
// VERIFIES 0x5509F0
#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "laserdraw/laserdrawclass.h"
#include "library/library.h"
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

// One line asked of the surface: its slot (13 or 16) and arguments.
struct Line
{
	int Slot;
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	unsigned Pixel;    // slot 13
	ColorStruct Color; // slot 16: what the pointer showed during the call
	unsigned StartZ;
	unsigned EndZ;
	bool WriteDepth;
	float Intensity;
};

struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startZ, unsigned endZ, bool writeDepth) override
	{
		Lines.push_back(Line{13, clip, *start, *end, color, {}, startZ, endZ, writeDepth, 0.0f});
		return true;
	}
	bool DrawSubtractiveLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, unsigned startZ, unsigned endZ, bool writeDepth, bool, bool, bool,
		float intensity) override
	{
		Lines.push_back(Line{15, clip, *start, *end, 0, *color, startZ, endZ, writeDepth, intensity});
		return true;
	}
	bool DrawRGBMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, float intensity, unsigned startZ, unsigned endZ) override
	{
		Lines.push_back(Line{16, clip, *start, *end, 0, *color, startZ, endZ, false, intensity});
		return true;
	}
	std::vector<Line> Lines;
};

LineRecorder * canvas = nullptr;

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

bool Ends(Line const & line, Point2D const & start, Point2D const & end, unsigned startZ, unsigned endZ)
{
	return line.Clip == &DSurface::ViewBounds && line.Start == start && line.End == end && line.StartZ == startZ
		&& line.EndZ == endZ && !line.WriteDepth;
}

bool Solid(Line const & line, Point2D const & start, Point2D const & end, unsigned startZ, unsigned endZ,
	unsigned pixel)
{
	return line.Slot == 13 && Ends(line, start, end, startZ, endZ) && line.Pixel == pixel;
}

bool Additive(Line const & line, Point2D const & start, Point2D const & end, unsigned startZ, unsigned endZ,
	ColorStruct const & color, float intensity)
{
	return line.Slot == 16 && Ends(line, start, end, startZ, endZ) && line.Color == color
		&& line.Intensity == intensity;
}

CoordStruct const Source{1000, 1000, 0};
unsigned const StartZ = 3;
unsigned const EndZ = static_cast<unsigned>(-12);

LaserDrawClass * HouseBeam(CoordStruct target, ColorStruct inner, int thickness, bool supported)
{
	LaserDrawClass * const laser = new LaserDrawClass(Source, target, 5, 0, inner, ColorStruct{0, 0, 0},
		ColorStruct{0, 0, 0}, 8, false, false, 1.0f, 1.0f);
	laser->IsHouseColor = true;
	laser->IsSupported = supported;
	laser->Thickness = thickness;
	return laser;
}

std::vector<Line> const & Drawn(LaserDrawClass * laser)
{
	canvas->Lines.clear();
	laser->DrawHouseColor();
	return canvas->Lines;
}

// Detail 0, the inner colour at the sides halved, (100, 50, 20), then
// halved again, (50, 25, 10): every channel below 0x40, so one pair of
// the three. Fading at 0.5 the whole way: level 127 (127.5 truncated).
// The sides: 100 + 155 * 127 / 256 = 176, 50 + 205 * 127 / 256 = 151,
// 20 + 235 * 127 / 256 = 136; the core (200, 100, 40): 227, 176, 146.
void TestSolid()
{
	GameOptionsClass::Instance.DetailLevel = 0;
	CoordStruct const target{3000, 1000, 10}; // +X: eighth 2
	LaserDrawClass * const laser = HouseBeam(target, ColorStruct{200, 100, 40}, 3, false);
	laser->Fades = true;
	laser->StartIntensity = 0.5f;
	laser->EndIntensity = 0.5f;
	std::vector<Line> const & lines = Drawn(laser);
	Point2D const start = Screen(Source);
	Point2D const end = Screen(target);
	// Line 1 of an even eighth: x of the first copy, y of the second.
	Check("solid: one pair, then the core, nearly white by the level", lines.size() == 3
		&& Solid(lines[0], Plus(start, -1, 0), Plus(end, -1, 0), StartZ, EndZ, 0xB09788u)
		&& Solid(lines[1], Plus(start, 0, -1), Plus(end, 0, -1), StartZ, EndZ, 0xB09788u)
		&& Solid(lines[2], start, end, StartZ, EndZ, 0xE3B092u));
	delete laser;
}

// Detail 0, supported, white: the doubled colour (still white) for the
// first pair, the inner colour (white) for the second, its half (127) for
// the third, whose half (63) is below 0x40. Level 255: white stays
// 0xFFFFFF, 127 becomes 127 + 128 * 255 / 256 = 254. Along -X (eighth 6):
// line 1 moves x of the first copy by -1 and y of the second by -1, line
// 2 y of the first by +1 and x of the second by +1, line 3 as line 1.
void TestSupportedSolid()
{
	GameOptionsClass::Instance.DetailLevel = 0;
	CoordStruct const target{100, 1000, 0};
	LaserDrawClass * const laser = HouseBeam(target, ColorStruct{255, 255, 255}, 6, true);
	std::vector<Line> const & lines = Drawn(laser);
	Point2D const start = Screen(Source);
	Point2D const end = Screen(target);
	unsigned const endZ = static_cast<unsigned>(-2);
	Check("supported solid: three pairs and the core", lines.size() == 7
		&& Solid(lines[0], Plus(start, -1, 0), Plus(end, -1, 0), StartZ, endZ, 0xFFFFFFu)
		&& Solid(lines[1], Plus(start, 0, -1), Plus(end, 0, -1), StartZ, endZ, 0xFFFFFFu)
		&& Solid(lines[2], Plus(start, -1, 1), Plus(end, -1, 1), StartZ, endZ, 0xFFFFFFu)
		&& Solid(lines[3], Plus(start, 1, -1), Plus(end, 1, -1), StartZ, endZ, 0xFFFFFFu)
		&& Solid(lines[4], Plus(start, -2, 1), Plus(end, -2, 1), StartZ, endZ, 0xFEFEFEu)
		&& Solid(lines[5], Plus(start, 1, -2), Plus(end, 1, -2), StartZ, endZ, 0xFEFEFEu)
		&& Solid(lines[6], start, end, StartZ, endZ, 0xFFFFFFu));
	delete laser;
}

// Detail 1 at a frame rate that keeps up: additive lines at the
// intensity (1 without Fades). Supported, (200, 100, 40): the doubled
// (255, 200, 80) for the first pair and the core, then the inner colour
// and its halves; (25, 12, 5) would still not be below 8 everywhere, so
// all four pairs. On the +X/-Y diagonal (eighth 1, odd) both copies move
// every line: (0, -k) and (0, k).
void TestSupportedAdditive()
{
	GameOptionsClass::Instance.DetailLevel = 1;
	CoordStruct const target{2000, 0, 10};
	LaserDrawClass * const laser = HouseBeam(target, ColorStruct{200, 100, 40}, 4, true);
	std::vector<Line> const & lines = Drawn(laser);
	Point2D const start = Screen(Source);
	Point2D const end = Screen(target);
	ColorStruct const colors[4] = {{255, 200, 80}, {200, 100, 40}, {100, 50, 20}, {50, 25, 10}};
	bool ok = lines.size() == 9;
	for (int k = 1; ok && k <= 4; ++k) {
		Line const & first = lines[static_cast<std::size_t>(2 * k - 2)];
		Line const & second = lines[static_cast<std::size_t>(2 * k - 1)];
		ok = Additive(first, Plus(start, 0, -k), Plus(end, 0, -k), StartZ, EndZ, colors[k - 1], 1.0f)
			&& Additive(second, Plus(start, 0, k), Plus(end, 0, k), StartZ, EndZ, colors[k - 1], 1.0f);
	}
	ok = ok && Additive(lines[8], start, end, StartZ, EndZ, ColorStruct{255, 200, 80}, 1.0f);
	Check("supported additive: four pairs, the doubled colour first and for the core", ok);
	delete laser;
}

// Detail 1, not supported, (40, 20, 16): the sides (20, 10, 8), then
// (10, 5, 4), whose half (5, 2, 2) is below 8 everywhere: two pairs of
// five. Along -Y (eighth 0): line 1 x of the first copy -1, y of the
// second +1; line 2 y of the first -1, x of the second +1. Fading from 1
// to 0 over 10 frames, 4 gone: 6 / 10 on the x87 (chopped), stored as a
// float chopped too, the float just below 0.6.
void TestAdditiveFading()
{
	GameOptionsClass::Instance.DetailLevel = 1;
	CoordStruct const target{1000, 200, 10};
	LaserDrawClass * const laser = HouseBeam(target, ColorStruct{40, 20, 16}, 5, false);
	laser->Fades = true;
	laser->StartIntensity = 1.0f;
	laser->EndIntensity = 0.0f;
	laser->Duration = 10;
	laser->Progress.Value = 4;
	std::vector<Line> const & lines = Drawn(laser);
	Point2D const start = Screen(Source);
	Point2D const end = Screen(target);
	float const intensity = 0.599999964237213134765625f;
	Check("additive: two pairs, the core in the inner colour, at the fading intensity", lines.size() == 5
		&& Additive(lines[0], Plus(start, -1, 0), Plus(end, -1, 0), StartZ, EndZ, ColorStruct{20, 10, 8}, intensity)
		&& Additive(lines[1], Plus(start, 0, 1), Plus(end, 0, 1), StartZ, EndZ, ColorStruct{20, 10, 8}, intensity)
		&& Additive(lines[2], Plus(start, -1, -1), Plus(end, -1, -1), StartZ, EndZ, ColorStruct{10, 5, 4}, intensity)
		&& Additive(lines[3], Plus(start, 1, 1), Plus(end, 1, 1), StartZ, EndZ, ColorStruct{10, 5, 4}, intensity)
		&& Additive(lines[4], start, end, StartZ, EndZ, ColorStruct{40, 20, 16}, intensity));
	delete laser;
}

// No thickness: the core only; (8, 0, 0) at level 255 is 254 a channel.
// The frame rate decides between solid and additive at any detail but 0:
// below the minimum (which the question marks as reduced) solid, at it
// additive.
void TestCoreAndFrameRate()
{
	CoordStruct const target{3000, 1000, 10};
	Point2D const start = Screen(Source);
	Point2D const end = Screen(target);
	LaserDrawClass * const laser = HouseBeam(target, ColorStruct{8, 0, 0}, 0, false);

	GameOptionsClass::Instance.DetailLevel = 0;
	std::vector<Line> const & lines = Drawn(laser);
	Check("thickness 0: the core line only", lines.size() == 1 && Solid(lines[0], start, end, StartZ, EndZ, 0xFEFEFEu));

	unsigned const savedMinimum = Detail::MinFrameRate;
	unsigned const savedBuffer = Detail::BufferZoneWidth;
	unsigned const savedRate = FPSCounter::CurrentFrameRate;
	bool const savedReduced = FPSCounter::ReducedEffects;
	GameOptionsClass::Instance.DetailLevel = 1;
	Detail::MinFrameRate = 10;
	Detail::BufferZoneWidth = 3;
	FPSCounter::CurrentFrameRate = 5;
	FPSCounter::ReducedEffects = false;
	Drawn(laser);
	Check("slow: solid at detail 1, effects reduced", lines.size() == 1
		&& Solid(lines[0], start, end, StartZ, EndZ, 0xFEFEFEu) && FPSCounter::ReducedEffects);
	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 10;
	Drawn(laser);
	Check("at the minimum: additive", lines.size() == 1
		&& Additive(lines[0], start, end, StartZ, EndZ, ColorStruct{8, 0, 0}, 1.0f) && !FPSCounter::ReducedEffects);
	Detail::MinFrameRate = savedMinimum;
	Detail::BufferZoneWidth = savedBuffer;
	FPSCounter::CurrentFrameRate = savedRate;
	FPSCounter::ReducedEffects = savedReduced;

	// Draw hands a house-coloured beam over even in the dark half of a
	// blink; a beam whose time is up draws nothing.
	GameOptionsClass::Instance.DetailLevel = 0;
	laser->BlinkState = true;
	canvas->Lines.clear();
	laser->Draw();
	Check("Draw: a blinking house beam drawn anyway", lines.size() == 1
		&& Solid(lines[0], start, end, StartZ, EndZ, 0xFEFEFEu));
	laser->Duration = 0;
	canvas->Lines.clear();
	laser->Draw();
	Check("Draw: over, nothing", lines.empty());
	delete laser;
}

} // namespace

// LIBRARY Delta3 (Phobos 0.3): Thickness 4 of a dark colour, solid. Delta
// 2 stops after the first pair, its half colour's half all below 0x40;
// Delta 3 draws the four pairs, the outer ones in the first pair's colour.
void TestThick()
{
	GameOptionsClass::Instance.DetailLevel = 0;
	CoordStruct const target{3000, 1000, 10};
	std::size_t counts[2] = {};
	bool outerSame = false;
	int k = 0;
	for (Library::Id const id : {Library::Id::Delta2, Library::Id::Delta3}) {
		Library::Clear();
		Library::Select(id);
		LaserDrawClass * const laser = HouseBeam(target, ColorStruct{200, 100, 40}, 4, false);
		std::vector<Line> const lines = Drawn(laser);
		counts[k] = lines.size();
		if (k == 1 && lines.size() >= 8) {
			outerSame = lines[7].Pixel == lines[0].Pixel && lines[6].Pixel == lines[0].Pixel
				&& lines[7].Slot == 13;
		}
		delete laser;
		++k;
	}
	Library::Clear();
	Check("delta3 thickness 4: three pairs more than delta2's one", counts[1] == counts[0] + 6);
	Check("delta3: the outer pairs in the first pair's colour", outerSame);
}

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
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 16;
	Drawing::RedShiftRight = 0;
	Drawing::GreenShiftLeft = 8;
	Drawing::GreenShiftRight = 0;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 0;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	int const beams = LaserDrawClass::Array.Count;

	TestSolid();
	TestSupportedSolid();
	TestSupportedAdditive();
	TestAdditiveFading();
	TestCoreAndFrameRate();
	TestThick();
	Check("the beams gone again", LaserDrawClass::Array.Count == beams);

	GameOptionsClass::Instance.DetailLevel = savedDetail;
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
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
