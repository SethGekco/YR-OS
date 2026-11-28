// The rad beams' frame (wave 19b, upper range): RadBeam::DrawAll and the
// update, measuring and segment code of its two drawn kinds, and the
// Vector3D<int> division they use.
//
// Expected values by hand from the disassembly. The table root (0x4CAC40)
// and table sine (0x4CACB0) are converted and pinned by their own tests;
// the roots and sines used below were printed once from them (500, 90 and
// 518.55181884765625 for 250000, 8100 and 268900; the sines in the segment
// checks are quoted where used). The screen points of the expected line
// ends go through the converted TacticalClass::CoordsToClient (pinned by
// its own tests); HeightToPixelFactor 1.0 makes AdjustForZ of a height
// the height itself (for the small heights here). Colours are packed with
// 5-6-5 shifts.
// VERIFIES 0x6591B0
// VERIFIES 0x659650
// VERIFIES 0x659A30
// VERIFIES 0x659AC0
// VERIFIES 0x659CA0
// VERIFIES 0x659E30
// VERIFIES 0x659EE0
// VERIFIES 0x659FF0
// VERIFIES 0x65A1B0
#include "fakes.h"

#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "radbeam/radbeam.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"
#include "runtime/fixes.h"

#include <climits>
#include <cmath>
#include <cstdint>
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

void CheckIs(char const * what, long long got, long long wanted)
{
	if (got != wanted) {
		std::printf("FAIL %s: %lld, wanted %lld\n", what, got, wanted);
		++failures;
	}
}

bool Same(CoordStruct const & coords, int x, int y, int z)
{
	return coords.X == x && coords.Y == y && coords.Z == z;
}

struct Line
{
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	unsigned Color;
	unsigned StartDepth;
	unsigned EndDepth;
	bool WriteDepth;
};

// A surface that keeps every line asked of it.
struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startDepth, unsigned endDepth, bool writeDepth) override
	{
		Lines.push_back(Line{clip, *start, *end, color, startDepth, endDepth, writeDepth});
		return true;
	}
	std::vector<Line> Lines;
};

// A techno whose position a following beam asks.
class Follower : public FakeTechno
{
public:
	Follower() : FakeTechno(AbstractType::Unit) {}
	CoordStruct * GetTargetCoords(CoordStruct * result) const override
	{
		++TargetAsks;
		*result = Target;
		return result;
	}
	CoordStruct * GetCenterCoords(CoordStruct * result) const override
	{
		++CentreAsks;
		*result = Centre;
		return result;
	}
	CoordStruct Target{};
	CoordStruct Centre{};
	mutable int TargetAsks = 0;
	mutable int CentreAsks = 0;
};

Point2D Screen(int x, int y, int z)
{
	CoordStruct const coords{x, y, z};
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

bool IsLine(Line const & line, Point2D const & start, Point2D const & end, unsigned color, unsigned startDepth,
	unsigned endDepth)
{
	return line.Clip == &DSurface::ViewBounds && line.Start == start && line.End == end && line.Color == color
		&& line.StartDepth == startDepth && line.EndDepth == endDepth && !line.WriteDepth;
}

// A beam made the executable's way (operator new, the constructor) and
// given the fields a test sets.
RadBeam * Beam(RadBeamType type)
{
	return new RadBeam(type);
}

void TestDivide()
{
	CoordStruct coords{7, -7, 9};
	CoordStruct & answer = (coords /= 2);
	Check("divide: each component toward zero, the coordinates answered", Same(coords, 3, -3, 4) && &answer == &coords);
	coords /= 0;
	Check("divide: by zero leaves them", Same(coords, 3, -3, 4));
	// FIX RadBeamQuotientWraps: the executable's idiv traps here (SIGFPE by
	// default); the fix wraps the quotient.
	if constexpr (Fixes::Enabled) {
		CoordStruct low{INT_MIN, 6, -6};
		low /= -1;
		Check("divide: by -1, the most negative wrapping", Same(low, INT_MIN, -6, 6));
	}
}

void TestMeasureEruption()
{
	RadBeam beam(RadBeamType::Eruption);
	beam.SourceLocation = CoordStruct{10, 20, 30};
	beam.TargetLocation = CoordStruct{310, 420, 30};
	beam.unknown_18 = 30.0;
	beam.MeasureEruption();
	// 500 / 30 = 16.67: 16 segments; 300 / 16 = 18.75, 400 / 16 = 25.
	Check("measure: the line, its length, 16 segments, the step toward zero", beam.unknown_5C == 300
		&& beam.unknown_60 == 400 && beam.unknown_64 == 0 && beam.unknown_68 == 500.0 && beam.unknown_8C == 16
		&& Same(beam.AnotherLocation, 18, 25, 0) && !beam.unknown_8);

	// Shorter than a step: no segments, the step is the line.
	beam.TargetLocation = CoordStruct{13, 16, 30};
	beam.MeasureEruption();
	Check("measure: no segments, the step the whole line", beam.unknown_68 == 5.0 && beam.unknown_8C == 0
		&& Same(beam.AnotherLocation, 3, -4, 0));
}

void TestAdvanceEruption()
{
	RadBeam beam(RadBeamType::Eruption);
	auto reset = [&beam](int frame) {
		beam.Period = 8;
		beam.unknown_7C = frame;
		beam.Amplitude = 25.0;
		beam.unknown_50 = 3;
		beam.unknown_48 = 0.5;
		beam.unknown_5C = 300;
		beam.unknown_60 = 400;
		beam.unknown_64 = 0;
		beam.AnotherLocation = CoordStruct{10, 0, 0};
		beam.unknown_18 = 30.0;
	};
	// Frame 2 of 8: below half the period, the rise is 4 (4 / 8 * 25);
	// the line grows by 3 * 2 * 0.5 = 3 steps of (10, 0, 0).
	reset(2);
	beam.AdvanceEruption();
	// 518.55 / 30 = 17.3: 17 segments; 330 / 17 = 19, 400 / 17 = 23.
	Check("advance: rising, the line grown three steps", beam.unknown_80 == 12.5 && beam.unknown_5C == 330
		&& beam.unknown_60 == 400 && beam.unknown_64 == 0 && beam.unknown_68 == 518.55181884765625
		&& beam.unknown_8C == 17 && Same(beam.AndAnotherLocation, 19, 23, 0) && beam.unknown_7C == 2);

	// Frame 5: from half the period, 8 - (10 % 8) = 6, 6 / 8 * 25; the
	// line grows by 3 * 5 * 0.5 = 7.5, truncated to 7 steps.
	reset(5);
	beam.AdvanceEruption();
	CheckIs("advance: falling, the line grown seven steps", beam.unknown_5C, 370);
	Check("advance: falling lift", beam.unknown_80 == 18.75);
	// sqrt(370^2 + 400^2) = 544.9 (the table root): 18 segments.
	Check("advance: falling, measured again", beam.unknown_68 == Math::sqrt(296900.0) && beam.unknown_8C == 18
		&& Same(beam.AndAnotherLocation, 20, 22, 0));

	// FIX EruptionZeroPeriod: a period of 0 divides by zero in the
	// executable's idiv (SIGFPE by default); the fix takes the remainder as
	// 0 and the lift 0 / 0, a NaN.
	if constexpr (Fixes::Enabled) {
		reset(0);
		beam.Period = 0;
		beam.AdvanceEruption();
		Check("advance: a period of 0 does not trap", std::isnan(beam.unknown_80) && beam.unknown_5C == 300);
	}
}

void TestPrepareBeamSegments()
{
	RadBeam beam(RadBeamType::RadBeam);
	beam.SourceLocation = CoordStruct{5, 6, 7};
	beam.Color = ColorStruct{200, 100, 40};
	beam.unknown_68 = 90.0;
	beam.unknown_18 = 20.0;
	beam.unknown_5C = 90;
	beam.unknown_60 = -45;
	beam.unknown_64 = 9;
	beam.unknown_7C = 3;
	beam.Period = 4;
	beam.Amplitude = 40.0;
	beam.unknown_88 = 7;
	beam.PrepareBeamSegments();
	// 90 / 20 = 4.5: 4 segments; -45 / 4 = -11 toward zero; 3 / 4 * 40.
	Check("prepare: the count, the step, the start, the colour, the lift", beam.unknown_8C == 4
		&& Same(beam.AndAnotherLocation, 22, -11, 2) && beam.unknown_9C == 5 && beam.unknown_A0 == 6
		&& beam.unknown_A4 == 7 && beam.unknown_C0 == 200 && beam.unknown_C1 == 100 && beam.unknown_C2 == 40
		&& beam.unknown_80 == 30.0 && beam.unknown_88 == 7);
	beam.unknown_68 = 10.0;
	beam.PrepareBeamSegments();
	Check("prepare: no segments, the step the whole line", beam.unknown_8C == 0
		&& Same(beam.AndAnotherLocation, 90, -45, 9));
}

void TestSegments()
{
	RadBeam beam(RadBeamType::Eruption);
	beam.SourceLocation = CoordStruct{100, 200, 50};
	beam.AndAnotherLocation = CoordStruct{10, -20, 0};
	beam.Color = ColorStruct{200, 100, 40};

	// Eruption, segment 0 of 2: angles 0 and 90 degrees (sines 0 and 1):
	// the far end 40 up; the factor 40 * 0.5 / 80 + 0.5 = 0.75.
	beam.unknown_88 = 0;
	beam.unknown_8C = 2;
	beam.unknown_80 = 40.0;
	beam.Amplitude = 80.0;
	beam.CalculateEruptionSegment();
	Check("eruption segment 0: the ends", beam.unknown_9C == 100 && beam.unknown_A0 == 200 && beam.unknown_A4 == 50
		&& beam.unknown_A8 == 110 && beam.unknown_AC == 180 && beam.unknown_B0 == 90);
	Check("eruption segment 0: the colour dimmed to three quarters", beam.unknown_B8 == 0.75
		&& beam.unknown_C0 == 150 && beam.unknown_C1 == 75 && beam.unknown_C2 == 30);

	// Segment 1 of 4: 45 and 90 degrees (0.70710676908493042 and 1): the
	// near end 28.28 up (truncated after the add), the far end 40; with
	// the amplitude 40 the factor is 1.
	beam.unknown_88 = 1;
	beam.unknown_8C = 4;
	beam.Amplitude = 40.0;
	beam.CalculateEruptionSegment();
	Check("eruption segment 1 of 4: the ends", beam.unknown_9C == 110 && beam.unknown_A0 == 180
		&& beam.unknown_A4 == 78 && beam.unknown_A8 == 120 && beam.unknown_AC == 160 && beam.unknown_B0 == 90);
	Check("eruption segment 1 of 4: the full colour", beam.unknown_B8 == 1.0 && beam.unknown_C0 == 200
		&& beam.unknown_C1 == 100 && beam.unknown_C2 == 40);

	// The RadBeam kind: a length of 400 (not below 360) spans 800 degrees.
	// Segment 1 of 4: 200 and 400 degrees (sines -0.34194004535675049 and
	// 0.64265698194503784) times 10: 46.58 and 56.43; the factor
	// 6 * 0.5 / 12 + 0.5.
	beam.unknown_68 = 400.0;
	beam.unknown_80 = 10.0;
	beam.Amplitude = 12.0;
	beam.CalculateBeamSegment();
	Check("beam segment, long: the ends", beam.unknown_9C == 110 && beam.unknown_A0 == 180 && beam.unknown_A4 == 46
		&& beam.unknown_A8 == 120 && beam.unknown_AC == 160 && beam.unknown_B0 == 56);
	Check("beam segment, long: the colour", beam.unknown_B8 == 0.75 && beam.unknown_C0 == 150 && beam.unknown_C1 == 75
		&& beam.unknown_C2 == 30);

	// A length below 360 spans 720 degrees. Segment 1 of 3: 240 and 480
	// degrees (sines -0.865897536277771 and 0.865897536277771) times 10:
	// 41.34 and 58.66; the factor 8 * 0.5 / 16 + 0.5.
	beam.unknown_68 = 100.0;
	beam.unknown_8C = 3;
	beam.Amplitude = 16.0;
	beam.CalculateBeamSegment();
	Check("beam segment, short: the ends", beam.unknown_A4 == 41 && beam.unknown_B0 == 58 && beam.unknown_B8 == 0.75);
	// Segment 0 of 3: the far lift -8.66: its magnitude sets the factor.
	beam.unknown_88 = 0;
	beam.CalculateBeamSegment();
	Check("beam segment, a lift down: the magnitude", beam.unknown_A4 == 50 && beam.unknown_B0 == 41
		&& beam.unknown_B8 == 0.75 && beam.unknown_C0 == 150);

	// The ends wrap in 32 bits.
	beam.SourceLocation = CoordStruct{0x7FFFFFF0, 0, 0};
	beam.AndAnotherLocation = CoordStruct{0x10, 0, 0};
	beam.unknown_80 = 0.0;
	beam.unknown_88 = 1;
	beam.CalculateEruptionSegment();
	Check("segment: the ends wrap", beam.unknown_9C == INT_MIN && beam.unknown_A8 == INT_MIN + 0x10);
}

// 5-6-5: red >> 3 << 11, green >> 2 << 5, blue >> 3.
void Pack565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

void TestUpdateBeam(LineRecorder & canvas)
{
	// Drawing: from (0, 0, 0) to (90, 0, 0) in steps of 20: 4 segments of
	// (22, 0, 0); drawn while 20 * n < 90: five lines. Frame 0: no lift,
	// the colour halved (100, 50, 20): 12 << 11 | 12 << 5 | 2.
	RadBeam beam(RadBeamType::RadBeam);
	beam.TargetLocation = CoordStruct{90, 0, 0};
	beam.unknown_18 = 20.0;
	beam.Color = ColorStruct{200, 100, 40};
	beam.Amplitude = 40.0;
	beam.Period = 15;
	beam.unknown_C = 7;
	canvas.Lines.clear();
	bool const done = beam.UpdateBeam();
	Check("update beam: measured on the first frame", beam.unknown_8 && beam.unknown_5C == 90 && beam.unknown_60 == 0
		&& beam.unknown_64 == 0 && beam.unknown_68 == 90.0);
	Check("update beam: four segments of 22, five drawn", beam.unknown_8C == 4
		&& Same(beam.AndAnotherLocation, 22, 0, 0) && beam.unknown_88 == 5 && beam.unknown_80 == 0.0);
	Check("update beam: the last segment", beam.unknown_9C == 88 && beam.unknown_A8 == 110 && beam.unknown_A4 == 0
		&& beam.unknown_B0 == 0 && beam.unknown_B8 == 0.5 && beam.unknown_C0 == 100 && beam.unknown_C1 == 50
		&& beam.unknown_C2 == 20);
	CheckIs("update beam: five lines", static_cast<long long>(canvas.Lines.size()), 5);
	unsigned const color = 12u << 11 | 12u << 5 | 2u;
	for (int i = 0; i < 5 && i < static_cast<int>(canvas.Lines.size()); ++i) {
		// Depths: 7 - 0 - 2 and -2 - 0.
		Check("update beam: a segment's line", IsLine(canvas.Lines[i], Screen(22 * i, 0, 0), Screen(22 * (i + 1), 0, 0),
			color, 5u, static_cast<unsigned>(-2)));
	}
	Check("update beam: a frame counted, not done", !done && beam.unknown_7C == 1);

	// A packed word with its top bit set is sign-extended: red 255,
	// halved to 127, >> 3 is 15; shifted 12 left it is 0xF000.
	beam.Color = ColorStruct{255, 0, 0};
	beam.unknown_7C = 0;
	canvas.Lines.clear();
	Drawing::RedShiftLeft = 12;
	beam.UpdateBeam();
	Drawing::RedShiftLeft = 11;
	Check("update beam: the colour word sign-extended", !canvas.Lines.empty()
		&& canvas.Lines[0].Color == 0xFFFFF000u);

	// Off the view: nothing drawn.
	RadBeam far(RadBeamType::RadBeam);
	far.SourceLocation = CoordStruct{256 * 100, 0, 0};
	far.TargetLocation = CoordStruct{256 * 100 + 90, 0, 0};
	far.unknown_18 = 20.0;
	far.Period = 15;
	canvas.Lines.clear();
	far.UpdateBeam();
	Check("update beam: clipped away, nothing drawn", canvas.Lines.empty() && far.unknown_88 == 5);

	// Not drawing: the frame count only; done at the period.
	RadBeam quiet(RadBeamType::RadBeam);
	quiet.unknown_9 = false;
	quiet.unknown_7C = 14;
	quiet.Period = 15;
	canvas.Lines.clear();
	Check("update beam: done at the period", quiet.UpdateBeam() && quiet.unknown_7C == 15 && canvas.Lines.empty()
		&& quiet.unknown_8);

	// Following the owner (+0x58): an object's target coordinates, else
	// its centre; the line measured again. The frame count bounces.
	Follower owner;
	owner.Target = CoordStruct{0, 300, 400};
	owner.Centre = CoordStruct{90, 0, 0};
	RadBeam follow(RadBeamType::RadBeam);
	follow.unknown_8 = true;
	follow.unknown_9 = false;
	follow.unknown_58 = true;
	follow.Owner = &owner;
	follow.Period = 15;
	Check("update beam: following, never done", !follow.UpdateBeam() && owner.TargetAsks == 1 && owner.CentreAsks == 0
		&& Same(follow.TargetLocation, 0, 300, 400) && follow.unknown_68 == 500.0 && follow.unknown_60 == 300
		&& follow.unknown_7C == 1 && follow.unknown_54 == 1);
	owner.AbstractFlags &= static_cast<unsigned char>(~static_cast<unsigned>(AbstractFlag::Object));
	follow.UpdateBeam();
	owner.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Object);
	Check("update beam: not an object, its centre", owner.CentreAsks == 1 && Same(follow.TargetLocation, 90, 0, 0)
		&& follow.unknown_68 == 90.0 && follow.unknown_7C == 2);
	follow.Owner = nullptr;
	follow.unknown_7C = 14;
	follow.UpdateBeam();
	Check("update beam: at the period the count turns", follow.unknown_7C == 15 && follow.unknown_54 == -1);
	follow.UpdateBeam();
	Check("update beam: then counts down", follow.unknown_7C == 14 && follow.unknown_54 == -1);
	follow.unknown_7C = 1;
	follow.UpdateBeam();
	Check("update beam: at 0 it turns again", follow.unknown_7C == 0 && follow.unknown_54 == 1);
	follow.unknown_7C = 1;
	follow.unknown_54 = -3;
	follow.UpdateBeam();
	Check("update beam: below 0 it is kept at 0", follow.unknown_7C == 0 && follow.unknown_54 == 3);
}

void TestUpdateEruption(LineRecorder & canvas)
{
	// First frame: measured (90 long, 4 segments of 22), then moved on by
	// 1 * 0 * 1.0 = 0 steps; frame 0 of 8 has no lift; 4 lines.
	RadBeam beam(RadBeamType::Eruption);
	beam.TargetLocation = CoordStruct{90, 0, 0};
	beam.unknown_18 = 20.0;
	beam.Color = ColorStruct{200, 100, 40};
	beam.Amplitude = 40.0;
	beam.Period = 8;
	beam.unknown_50 = 1;
	beam.unknown_48 = 1.0;
	beam.unknown_C = 7;
	canvas.Lines.clear();
	Check("update eruption: not done on the first frame", !beam.UpdateEruption() && beam.unknown_7C == 1);
	Check("update eruption: measured", beam.unknown_8 && Same(beam.AnotherLocation, 22, 0, 0) && beam.unknown_8C == 4
		&& Same(beam.AndAnotherLocation, 22, 0, 0) && beam.unknown_88 == 4 && beam.unknown_80 == 0.0);
	CheckIs("update eruption: four lines", static_cast<long long>(canvas.Lines.size()), 4);
	unsigned const color = 12u << 11 | 12u << 5 | 2u;
	for (int i = 0; i < 4 && i < static_cast<int>(canvas.Lines.size()); ++i) {
		Check("update eruption: a segment's line", IsLine(canvas.Lines[i], Screen(22 * i, 0, 0),
			Screen(22 * (i + 1), 0, 0), color, 5u, static_cast<unsigned>(-2)));
	}

	// Second frame: not measured again; the line grows by one step of 22
	// (1 * 1 * 1.0): 112 long, 5 segments (112 / 20 = 5.6).
	canvas.Lines.clear();
	beam.UpdateEruption();
	Check("update eruption: grown, five segments", beam.unknown_5C == 112 && beam.unknown_8C == 5
		&& beam.unknown_88 == 5 && canvas.Lines.size() == 5 && beam.unknown_80 == 10.0 && beam.unknown_7C == 2);

	// Not drawing: the count only, done at the period.
	RadBeam quiet(RadBeamType::Eruption);
	quiet.unknown_8 = true;
	quiet.unknown_9 = false;
	quiet.unknown_7C = 2;
	quiet.Period = 3;
	canvas.Lines.clear();
	Check("update eruption: done at the period", quiet.UpdateEruption() && quiet.unknown_7C == 3
		&& canvas.Lines.empty());

	// No segments: nothing drawn, the number cleared.
	RadBeam tiny(RadBeamType::Eruption);
	tiny.TargetLocation = CoordStruct{3, 4, 0};
	tiny.unknown_18 = 20.0;
	tiny.Period = 8;
	tiny.unknown_88 = 9;
	canvas.Lines.clear();
	tiny.UpdateEruption();
	Check("update eruption: no segments", tiny.unknown_8C == 0 && tiny.unknown_88 == 0 && canvas.Lines.empty());
}

bool SameState(Randomizer const & a, Randomizer const & b)
{
	return a.Next1 == b.Next1 && a.Next2 == b.Next2 && a.Disabled == b.Disabled;
}

// A RadBeam-kind beam that only counts frames.
RadBeam * Counter(int frame, int period)
{
	RadBeam * const beam = Beam(RadBeamType::RadBeam);
	beam->unknown_8 = true;
	beam->unknown_9 = false;
	beam->unknown_7C = frame;
	beam->Period = period;
	return beam;
}

void Empty()
{
	for (int i = 0; i < RadBeam::Array.Count; ++i) {
		delete RadBeam::Array.Items[i];
	}
	RadBeam::Array.Count = 0;
}

void TestDrawAll()
{
	Empty();
	// The RadBeam kind's step: 10 / (rate / asked)^3, truncated, kept to
	// 10..100.
	struct Rate
	{
		unsigned Rate;
		int Asked;
		double Step;
	};
	Rate const rates[] = {
		{30, 30, 10.0},  // 10
		{15, 30, 80.0},  // 10 / 0.125
		{20, 30, 33.0},  // 33.75
		{60, 30, 10.0},  // 1.25, raised to 10
		{3, 30, 100.0},  // 10000, cut to 100
		{30, 0, 10.0},   // 1 / infinity: 0, raised
		{0, 0, 10.0},    // NaN: _ftol's 0, raised
	};
	for (Rate const & rate : rates) {
		FPSCounter::CurrentFrameRate = rate.Rate;
		Game::Network::RequestedFPS = rate.Asked;
		RadBeam * const beam = Counter(0, 100);
		RadBeam::Array.AddItem(beam);
		RadBeam::DrawAll();
		Check("draw all: the step from the frame rate", beam->unknown_18 == rate.Step && beam->unknown_7C == 1);
		Empty();
	}

	// An eruption still drawing stops when a roll (0..99) falls below the
	// chance: with the generator disabled the roll is 0. At the asked
	// rate the chance is 0: it goes on; at half of it (cube 0.125) one of
	// one drawing: (1 - 0.125) * 1 / 1 = 87%: it stops.
	Randomizer const savedRandom = Randomizer::Global;
	Randomizer::Global.Disabled = true;
	FPSCounter::CurrentFrameRate = 30;
	Game::Network::RequestedFPS = 30;
	RadBeam * const erupting = Beam(RadBeamType::Eruption);
	erupting->unknown_8 = true; // measured: a line of 0, no segments
	erupting->unknown_18 = 20.0;
	erupting->Period = 100;
	RadBeam::Array.AddItem(erupting);
	RadBeam::DrawAll();
	Check("draw all: at the asked rate an eruption goes on", erupting->unknown_9 && erupting->unknown_7C == 1);
	FPSCounter::CurrentFrameRate = 15;
	RadBeam::DrawAll();
	Check("draw all: at half the rate it stops", !erupting->unknown_9 && erupting->unknown_7C == 2);
	Empty();

	// One roll per drawing eruption; none for the others.
	Randomizer::Global = Randomizer(4242);
	Randomizer twin(4242);
	FPSCounter::CurrentFrameRate = 30;
	RadBeam * const drawingOne = Beam(RadBeamType::Eruption);
	drawingOne->unknown_8 = true;
	drawingOne->unknown_18 = 20.0;
	drawingOne->Period = 100;
	RadBeam * const quietOne = Beam(RadBeamType::Eruption);
	quietOne->unknown_8 = true;
	quietOne->unknown_9 = false;
	quietOne->Period = 100;
	RadBeam::Array.AddItem(drawingOne);
	RadBeam::Array.AddItem(quietOne);
	RadBeam::Array.AddItem(Counter(0, 100));
	RadBeam::DrawAll();
	twin.RandomRanged(0, 99);
	// Two eruptions, one drawing: 0.5 - 1 is not above 0: no chance.
	Check("draw all: one roll for the one drawing eruption", SameState(Randomizer::Global, twin) && drawingOne->unknown_9);
	Empty();
	Randomizer::Global = savedRandom;

	// Finished beams are untied, taken out and freed; the others stay in
	// order; a Temporal beam is left alone.
	Follower firer;
	Follower owner;
	Follower other;
	Follower plain;
	RadBeam * const keep = Counter(0, 100);
	RadBeam * const doneBeam = Counter(14, 15);
	RadBeam * const temporal = Beam(RadBeamType::Temporal);
	temporal->unknown_7C = 5;
	temporal->Period = 1;
	RadBeam * const doneEruption = Beam(RadBeamType::Eruption);
	doneEruption->unknown_8 = true;
	doneEruption->unknown_9 = false;
	doneEruption->Period = 1;
	doneBeam->unknown_0 = &firer;
	firer.FiringRadBeam = doneBeam;
	doneBeam->Owner = &owner;
	owner.FiringRadBeam = doneBeam;
	doneEruption->unknown_0 = &other;
	other.FiringRadBeam = keep; // another beam: left
	doneEruption->Owner = &plain;
	plain.FiringRadBeam = doneEruption;
	std::uintptr_t const plainWas = reinterpret_cast<std::uintptr_t>(doneEruption);
	plain.AbstractFlags &= static_cast<unsigned char>(~static_cast<unsigned>(AbstractFlag::Techno)); // not a techno: left
	RadBeam::Array.AddItem(keep);
	RadBeam::Array.AddItem(doneBeam);
	RadBeam::Array.AddItem(temporal);
	RadBeam::Array.AddItem(doneEruption);
	RadBeam::DrawAll();
	plain.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	Check("draw all: the finished taken out, the others in order", RadBeam::Array.Count == 2
		&& RadBeam::Array.Items[0] == keep && RadBeam::Array.Items[1] == temporal);
	Check("draw all: untied from its firer and its owner", firer.FiringRadBeam == nullptr
		&& owner.FiringRadBeam == nullptr);
	Check("draw all: a techno naming another beam, and an owner not a techno, left",
		other.FiringRadBeam == keep && reinterpret_cast<std::uintptr_t>(plain.FiringRadBeam) == plainWas);
	plain.FiringRadBeam = nullptr;
	other.FiringRadBeam = nullptr;
	Check("draw all: the Temporal kind untouched, the kept one counted", temporal->unknown_7C == 5
		&& keep->unknown_7C == 1);
	Empty();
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
	LineRecorder canvas;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &canvas;
	Pack565();

	TestDivide();
	TestMeasureEruption();
	TestAdvanceEruption();
	TestPrepareBeamSegments();
	TestSegments();
	TestUpdateBeam(canvas);
	TestUpdateEruption(canvas);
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
