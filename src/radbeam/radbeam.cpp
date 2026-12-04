#include "radbeam/radbeam.h"

#include <climits>
#include <csignal>

#include "abstract/abstractclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

// gamemd 0x659090 RadBeam::Array initializer (?)
// gamemd 0x6590D0 RadBeam::Array exit routine (?)
DynamicVectorClass<RadBeam *> RadBeam::Array;

// gamemd 0x6593F0 RadBeam::RadBeam(RadBeamType) (?)
RadBeam::RadBeam(RadBeamType type)
	: Type(type)
{
	// The executable stores, in order: +0x18's low dword, +0x00, +0x04,
	// +0x08 (0), +0x09 (1), +0x0C, +0x10 (the type), +0x1C, the colour
	// bytes, both locations, +0x40, +0x48, +0x3C, +0x44, +0x4C, +0x50,
	// +0x54 (1), +0x58, +0x7C, +0xC0 to +0xC2. The member initializers
	// give the same values.
}

// gamemd 0x659110 RadBeam::Allocate(RadBeamType)
RadBeam * RadBeam::Allocate(RadBeamType type)
{
	// operator new(0xC8) and the constructor; a failed allocation would
	// store through null below in the original.
	RadBeam * const beam = new RadBeam(type);
	Array.AddItem(beam); // inlined; a failure to grow leaves it out
	// dec; neg; sbb; and 10; add 10: 10 for kind 1, 20 otherwise (fild,
	// fstp: exact).
	beam->unknown_18 = (type == RadBeamType::RadBeam) ? 10.0 : 20.0; // +0x18
	return beam;
}

// gamemd 0x659470 RadBeam::SetColor(ColorStruct const &)
void RadBeam::SetColor(ColorStruct const & color)
{
	Color = color; // +0x20; a word and a byte
}

// gamemd 0x659490 RadBeam::SetZAdjust(int) (?)
void RadBeam::SetZAdjust(int adjust)
{
	unknown_C = adjust; // +0x0C
}

// gamemd 0x6594A0 RadBeam::SetCoordsSource(CoordStruct const &)
void RadBeam::SetCoordsSource(CoordStruct const & location)
{
	SourceLocation = location; // +0x24
}

// gamemd 0x6594C0 RadBeam::SetCoordsTarget(CoordStruct const &)
void RadBeam::SetCoordsTarget(CoordStruct const & location)
{
	TargetLocation = location; // +0x30
}

// gamemd 0x6594E0 RadBeam::SetPeriod(int) (?)
void RadBeam::SetPeriod(int period)
{
	Period = period; // +0x3C
}

// gamemd 0x6594F0 RadBeam::SetAmplitude(double) (?)
void RadBeam::SetAmplitude(double amplitude)
{
	Amplitude = amplitude; // +0x40; both dwords copied
}

// gamemd 0x659510 RadBeam::SetUnknown48(double) (?)
void RadBeam::SetUnknown48(double value)
{
	unknown_48 = value; // +0x48
}

// gamemd 0x659530 RadBeam::SetUnknown50(int) (?)
void RadBeam::SetUnknown50(int value)
{
	unknown_50 = value; // +0x50
}

// gamemd 0x659540 RadBeam::SetUnknown54(int) (?)
void RadBeam::SetUnknown54(int value)
{
	unknown_54 = value; // +0x54
}

// gamemd 0x659550 RadBeam::SetUnknown58(bool) (?)
void RadBeam::SetUnknown58(bool value)
{
	unknown_58 = value; // +0x58
}

namespace {

// The executable's integer arithmetic wraps (32-bit two's complement); it
// is done on unsigned words here so that C++ never overflows.
int WrapAdd(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

int WrapSub(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
}

int WrapMul(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

// idiv: the quotient toward zero. The executable traps on the most
// negative int over -1 (#DE, a crash); that is raised as SIGFPE here, since
// the C++ division would be undefined (see FIX RadBeamQuotientWraps in
// operator/= 0x65A1B0). Callers rule out a zero divisor first, as the
// executable does.
int Quotient(int value, int divisor)
{
	if (divisor == -1 && value == INT_MIN) {
		if constexpr (!Fixes::Enabled) {
			std::raise(SIGFPE);
		}
		return INT_MIN;
	}
	return value / divisor;
}

// fcomp/fnstsw/test 0x01 (C0): `a` below `b`, or either NaN.
bool BelowOrUnordered(double a, double b)
{
	return !(a >= b);
}

// pi / 180 (0x839530, the double nearest it, bits 0x3F91DF46A2529D39).
constexpr double DegreesToRadians = 0x1.1df46a2529d39p-6;

// The length of a line in leptons: the game's table root (0x4CAC40) of the
// sum of the squares, worked out in wrapping ints (fild of the sum).
double LineLength(int x, int y, int z)
{
	int const sum = WrapAdd(WrapAdd(WrapMul(x, x), WrapMul(y, y)), WrapMul(z, z));
	return Math::sqrt(static_cast<double>(sum)); // 0x4CAC40
}

// The line from the source to the target (+0x5C) and its length (+0x68),
// as the executable has it inline (through the Vector3D<int> constructor
// 0x41C230 in UpdateBeam).
void MeasureLine(RadBeam & beam)
{
	beam.unknown_5C = WrapSub(beam.TargetLocation.X, beam.SourceLocation.X); // +0x30, +0x24
	beam.unknown_60 = WrapSub(beam.TargetLocation.Y, beam.SourceLocation.Y);
	beam.unknown_64 = WrapSub(beam.TargetLocation.Z, beam.SourceLocation.Z);
	beam.unknown_68 = LineLength(beam.unknown_5C, beam.unknown_60, beam.unknown_64);
}

// The line (+0x5C) over `count` segments, each component toward zero; the
// line itself when there are none (the inline form of 0x65A1B0's body).
CoordStruct SegmentStep(RadBeam const & beam, int count)
{
	CoordStruct step{beam.unknown_5C, beam.unknown_60, beam.unknown_64};
	if (count != 0) {
		step.X = Quotient(step.X, count);
		step.Y = Quotient(step.Y, count);
		step.Z = Quotient(step.Z, count);
	}
	return step;
}

// A colour byte packed into the display's pixel format (Drawing's shifts,
// each count taken mod 32 as the shift instructions do).
unsigned Channel(unsigned char value, int right, int left)
{
	return (static_cast<unsigned>(value) >> (right & 31)) << (left & 31);
}

// The segment worked out last (+0x9C to +0xC2) drawn: its colour packed
// (blue, green, red; the low word sign-extended, as movswl hands it on),
// both ends put on the screen through the tactical view (the answers not
// looked at), the line clipped to a copy of the view's rectangle and,
// when some of it is left, drawn on DSurface::Temp through the depth
// buffer: the near end's depth the beam's Z adjustment (+0x0C) less the
// end's lift for its height less 2, the far end's -2 less its lift.
void DrawSegment(RadBeam const & beam)
{
	unsigned const packed = Channel(beam.unknown_C2, Drawing::BlueShiftRight, Drawing::BlueShiftLeft) // 0x8A0DDC, 0x8A0DD8
		| Channel(beam.unknown_C1, Drawing::GreenShiftRight, Drawing::GreenShiftLeft)          // 0x8A0DE4, 0x8A0DE0
		| Channel(beam.unknown_C0, Drawing::RedShiftRight, Drawing::RedShiftLeft);             // 0x8A0DD4, 0x8A0DD0
	int const color = static_cast<short>(packed & 0xFFFFu);
	// The ends are the three ints at +0x9C and at +0xA8, handed on as
	// coordinates.
	CoordStruct const nearEnd{beam.unknown_9C, beam.unknown_A0, beam.unknown_A4};
	CoordStruct const farEnd{beam.unknown_A8, beam.unknown_AC, beam.unknown_B0};
	Point2D start{};
	Point2D end{};
	TacticalClass::Instance->CoordsToClient(&nearEnd, &start); // 0x887324; 0x6D2140
	TacticalClass::Instance->CoordsToClient(&farEnd, &end);
	RectangleStruct clip = DSurface::ViewBounds; // 0x886FA0, copied
	if (Line_In_Bounds(&start, &end, &clip)) {   // 0x7BC2B0
		int const nearDepth = WrapSub(WrapSub(beam.unknown_C, TacticalClass::AdjustForZ(beam.unknown_A4)), 2); // 0x6D20E0
		int const farDepth = WrapSub(-2, TacticalClass::AdjustForZ(beam.unknown_B0));
		DSurface::Temp->DrawLineColor_AZ(&DSurface::ViewBounds, &start, &end, static_cast<unsigned>(color),
			static_cast<unsigned>(nearDepth), static_cast<unsigned>(farDepth), false); // 0x887314, slot 13
	}
}

// A segment's two ends and colour, shared by the two kinds (0x659AC0 and
// 0x659FF0 differ only in the angle): segment `index` of +0x8C runs from
// the source plus `index` segment steps (+0x90) to the source plus one
// more, in wrapping ints; each end's height is lifted by the sine of
// angle(index) times the lift (+0x80), truncated after the add; the far
// lift's magnitude (truncated) gives the colour factor (+0xB8): half of it
// over the amplitude, plus a half; each colour byte (+0x20) times the
// factor, truncated, is the segment's (+0xC0, low byte).
template<class Angle>
void CalculateSegment(RadBeam & beam, Angle angle)
{
	int const index = beam.unknown_88;
	double const nearLift = FPU::Chop_Multiply(Math::sin(angle(index)), beam.unknown_80); // 0x4CACB0; +0x80
	// The multiplier is the index through a double and _ftol: the index.
	CoordStruct const & step = beam.AndAnotherLocation; // +0x90
	beam.unknown_9C = WrapAdd(beam.SourceLocation.X, WrapMul(step.X, index));
	beam.unknown_A0 = WrapAdd(beam.SourceLocation.Y, WrapMul(step.Y, index));
	beam.unknown_A4 = WrapAdd(beam.SourceLocation.Z, WrapMul(step.Z, index));
	beam.unknown_A4 = FPU::Ftol(FPU::Chop_Add(static_cast<double>(beam.unknown_A4), nearLift)); // 0x7C5F00

	int const next = WrapAdd(index, 1);
	double const farLift = FPU::Chop_Multiply(Math::sin(angle(next)), beam.unknown_80);
	beam.unknown_A8 = WrapAdd(beam.SourceLocation.X, WrapMul(step.X, next));
	beam.unknown_AC = WrapAdd(beam.SourceLocation.Y, WrapMul(step.Y, next));
	beam.unknown_B0 = WrapAdd(beam.SourceLocation.Z, WrapMul(step.Z, next));
	beam.unknown_B0 = FPU::Ftol(FPU::Chop_Add(static_cast<double>(beam.unknown_B0), farLift));

	// cdq/xor/sub: the magnitude, the most negative int staying itself.
	int lift = FPU::Ftol(farLift);
	if (lift < 0) {
		lift = WrapSub(0, lift);
	}
	double const factor = FPU::Chop_Add(
		FPU::Chop_Divide(FPU::Chop_Multiply(static_cast<double>(lift), 0.5), beam.Amplitude), 0.5); // 0x7E1738; +0x40
	beam.unknown_B8 = factor;
	beam.unknown_C0 = static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(beam.Color.R), factor)));
	beam.unknown_C1 = static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(beam.Color.G), factor)));
	beam.unknown_C2 = static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(beam.Color.B), factor)));
}

bool IsTechno(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0; // +0x14
}

bool IsObject(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0; // +0x14
}

} // namespace

// gamemd 0x65A1B0 Vector3D<int>::operator/=(int) (?)
CoordStruct & operator/=(CoordStruct & coords, int divisor)
{
	// FIX RadBeamQuotientWraps: the executable's idiv traps on the most
	// negative int over -1 (here, in UpdateBeam 0x659650 and in the segment
	// steps of 0x659A30, 0x659E30 and 0x659EE0); this wraps the quotient.
	if (divisor != 0) {
		coords.X = Quotient(coords.X, divisor);
		coords.Y = Quotient(coords.Y, divisor);
		coords.Z = Quotient(coords.Z, divisor);
	}
	return coords;
}

// gamemd 0x6591B0 RadBeam::DrawAll() (?)
void RadBeam::DrawAll()
{
	// The Eruption beams, and those of them still drawing (+0x09). The
	// count is read once; the loops below go by index from it.
	int const last = Array.Count - 1; // 0xB04A70
	int eruptions = 0;
	int drawing = 0;
	for (int i = last; i >= 0; --i) {
		RadBeam const * const beam = Array.Items[i]; // 0xB04A64
		if (beam->Type == RadBeamType::Eruption) { // +0x10
			++eruptions;
			if (beam->unknown_9) {
				++drawing;
			}
		}
	}
	// How fast the game runs against the rate asked for, cubed; the share
	// of eruption beams still drawing beyond it, spread over the drawing
	// ones (zero when none is beyond, or for a NaN); its inverse sets the
	// RadBeam kind's step. Divisions by zero give the x87's infinities and
	// NaNs (no eruption beams, no requested rate).
	double const pace = FPU::Chop_Divide(static_cast<double>(FPSCounter::CurrentFrameRate), // 0xABCD44, unsigned
		static_cast<double>(Game::Network::RequestedFPS)); // 0xA8B558
	double const cube = FPU::Chop_Multiply(pace, FPU::Chop_Multiply(pace, pace));
	double const excess = FPU::Chop_Subtract(
		FPU::Chop_Divide(static_cast<double>(drawing), static_cast<double>(eruptions)), cube);
	double const spread = excess > 0.0 ? FPU::Chop_Multiply(static_cast<double>(eruptions), excess) : 0.0; // 0x7E2800
	double const stopChance = FPU::Chop_Divide(spread, static_cast<double>(drawing));
	double const slowness = FPU::Chop_Divide(1.0, cube); // 0x7E1718

	for (int i = last; i >= 0; --i) {
		// Read again each time: a beam taken out moves those above it down,
		// not those still to come.
		RadBeam * const beam = Array.Items[i];
		bool done = false;
		if (beam->Type == RadBeamType::RadBeam) {
			int step = FPU::Ftol(FPU::Chop_Multiply(slowness, 10.0)); // 0x7E44A8; 0x7C5F00
			if (step < 10) {
				step = 10;
			} else if (step > 100) {
				step = 100;
			}
			beam->unknown_18 = static_cast<double>(step); // +0x18
			done = beam->UpdateBeam(); // 0x659650
		} else if (beam->Type == RadBeamType::Eruption) {
			if (beam->unknown_9) {
				int const roll = Randomizer::Global.RandomRanged(0, 99); // 0x886B88; 0x65C7E0
				if (roll < FPU::Ftol(FPU::Chop_Multiply(stopChance, 100.0))) { // 0x7E2AC0
					beam->unknown_9 = false;
				}
			}
			done = beam->UpdateEruption(); // 0x659CA0
		} else {
			continue;
		}
		if (!done) {
			continue;
		}

		// The beam is done: untied from the techno firing it and from its
		// owner (when that is a techno) where they still name it.
		TechnoClass * const firer = beam->unknown_0; // +0x00
		if (firer != nullptr && firer->FiringRadBeam == beam) { // +0x510
			firer->FiringRadBeam = nullptr;
			beam->unknown_0 = nullptr;
		}
		TechnoClass * const owner = beam->Owner; // +0x04
		if (owner != nullptr && IsTechno(owner) && owner->FiringRadBeam == beam) {
			owner->FiringRadBeam = nullptr;
			beam->Owner = nullptr;
		}
		int const index = Array.FindItemIndex(beam); // slot 4
		if (index != -1) {
			Array.RemoveItem(index); // inlined; the index checked below Count
		}
		// operator delete (0x7C8B3D) without a destructor; RadBeam has none.
		delete beam;
	}
}

// gamemd 0x659650 RadBeam::UpdateBeam() (?)
bool RadBeam::UpdateBeam()
{
	if (!unknown_8) { // +0x08
		unknown_8 = true;
		MeasureLine(*this);
	}
	if (unknown_58 && Owner != nullptr) { // +0x58, +0x04
		// The target follows the owner: its target coordinates when it is
		// an object (slot 41), else its centre (slot 22).
		CoordStruct buffer;
		TargetLocation = IsObject(Owner) ? *Owner->GetTargetCoords(&buffer) : *Owner->GetCenterCoords(&buffer); // +0x30
		MeasureLine(*this);
	}
	if (unknown_9) { // +0x09
		// PrepareBeamSegments' work (0x659A30), with the step divided by
		// the operator (0x65A1B0) and the segment number cleared.
		int const count = FPU::Ftol(FPU::Chop_Divide(unknown_68, unknown_18)); // +0x68, +0x18; 0x7C5F00
		CoordStruct step{unknown_5C, unknown_60, unknown_64};
		unknown_8C = count; // +0x8C
		step /= count;      // 0x65A1B0
		double const phase = FPU::Chop_Divide(static_cast<double>(unknown_7C), static_cast<double>(Period)); // +0x7C, +0x3C
		AndAnotherLocation = step; // +0x90
		unknown_88 = 0;            // +0x88
		unknown_9C = SourceLocation.X; // +0x9C from +0x24
		unknown_A0 = SourceLocation.Y;
		unknown_A4 = SourceLocation.Z;
		unknown_C0 = Color.R; // +0xC0 from +0x20
		unknown_C1 = Color.G;
		unknown_C2 = Color.B;
		unknown_80 = FPU::Chop_Multiply(phase, Amplitude); // +0x80, +0x40
		// Segments until the step times their number reaches the length
		// (a NaN would go on; the length is a root, never NaN). DrawAll's
		// step is at least 10, so the loop ends.
		if (BelowOrUnordered(0.0, unknown_68)) {
			do {
				CalculateBeamSegment(); // 0x659AC0
				DrawSegment(*this);
				++unknown_88;
			} while (BelowOrUnordered(FPU::Chop_Multiply(static_cast<double>(unknown_88), unknown_18), unknown_68));
		}
	}
	if (unknown_58) {
		// The frame count bounces between 0 and the period; never done.
		unknown_7C = WrapAdd(unknown_7C, unknown_54); // +0x7C, +0x54
		if (unknown_7C <= 0 || unknown_7C >= Period) {
			unknown_54 = WrapSub(0, unknown_54);
			if (unknown_7C < 0) {
				unknown_7C = 0;
			}
		}
		return false;
	}
	unknown_7C = WrapAdd(unknown_7C, 1);
	return unknown_7C >= Period;
}

// gamemd 0x659A30 RadBeam::PrepareBeamSegments() (?)
void RadBeam::PrepareBeamSegments()
{
	int const count = FPU::Ftol(FPU::Chop_Divide(unknown_68, unknown_18)); // +0x68, +0x18; 0x7C5F00
	unknown_8C = count; // +0x8C
	CoordStruct const step = SegmentStep(*this, count);
	double const phase = FPU::Chop_Divide(static_cast<double>(unknown_7C), static_cast<double>(Period)); // +0x7C, +0x3C
	AndAnotherLocation = step;     // +0x90
	unknown_9C = SourceLocation.X; // +0x9C from +0x24
	unknown_A0 = SourceLocation.Y;
	unknown_A4 = SourceLocation.Z;
	unknown_80 = FPU::Chop_Multiply(phase, Amplitude); // +0x80, +0x40
	unknown_C0 = Color.R; // +0xC0 from +0x20
	unknown_C1 = Color.G;
	unknown_C2 = Color.B;
}

// gamemd 0x659AC0 RadBeam::CalculateBeamSegment() (?)
void RadBeam::CalculateBeamSegment()
{
	// The wave's span in degrees: twice the length, the length taken as
	// 360 below that (and for a NaN).
	double const length = BelowOrUnordered(unknown_68, 360.0) ? 360.0 : unknown_68; // 0x7F04C0
	double const span = FPU::Chop_Add(length, length);
	int const count = unknown_8C;
	CalculateSegment(*this, [span, count](int index) {
		double const place = FPU::Chop_Multiply(
			FPU::Chop_Divide(static_cast<double>(index), static_cast<double>(count)), span);
		return FPU::Chop_Multiply(DegreesToRadians, place); // 0x839530
	});
}

// gamemd 0x659CA0 RadBeam::UpdateEruption() (?)
bool RadBeam::UpdateEruption()
{
	if (!unknown_8) { // +0x08
		unknown_8 = true;
		MeasureEruption(); // 0x659E30
	}
	if (unknown_9) { // +0x09
		AdvanceEruption(); // 0x659EE0
		unknown_88 = 0;    // +0x88
		if (unknown_8C > 0) {
			do {
				CalculateEruptionSegment(); // 0x659FF0
				DrawSegment(*this);
				++unknown_88;
			} while (unknown_88 < unknown_8C); // +0x8C
		}
	}
	unknown_7C = WrapAdd(unknown_7C, 1); // +0x7C
	return unknown_7C >= Period;         // +0x3C
}

// gamemd 0x659E30 RadBeam::MeasureEruption() (?)
void RadBeam::MeasureEruption()
{
	MeasureLine(*this);
	int const count = FPU::Ftol(FPU::Chop_Divide(unknown_68, unknown_18)); // +0x68, +0x18; 0x7C5F00
	unknown_8C = count; // +0x8C
	AnotherLocation = SegmentStep(*this, count); // +0x70
}

// gamemd 0x659EE0 RadBeam::AdvanceEruption() (?)
void RadBeam::AdvanceEruption()
{
	int const period = Period;     // +0x3C
	int const frame = unknown_7C;  // +0x7C
	int const twice = WrapAdd(frame, frame);
	// Up over the first half of the period, then down (the half toward
	// zero).
	int rise = twice;
	if (frame >= period / 2) {
		// FIX EruptionZeroPeriod: the executable's idiv traps on a period of
		// 0 (or -1 with the most negative count), a crash; this takes the
		// remainder as 0. The trap is raised as SIGFPE by default, since the
		// C++ remainder would be undefined.
		int remainder = 0;
		if (period == 0 || (period == -1 && twice == INT_MIN)) {
			if constexpr (!Fixes::Enabled) {
				std::raise(SIGFPE);
			}
		} else {
			remainder = twice % period;
		}
		rise = WrapSub(period, remainder);
	}
	unknown_80 = FPU::Chop_Multiply(
		FPU::Chop_Divide(static_cast<double>(rise), static_cast<double>(period)), Amplitude); // +0x80, +0x40
	int const push = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(WrapMul(unknown_50, frame)), unknown_48)); // +0x50, +0x48
	unknown_5C = WrapAdd(unknown_5C, WrapMul(AnotherLocation.X, push)); // +0x5C, +0x70
	unknown_60 = WrapAdd(unknown_60, WrapMul(AnotherLocation.Y, push));
	unknown_64 = WrapAdd(unknown_64, WrapMul(AnotherLocation.Z, push));
	unknown_68 = LineLength(unknown_5C, unknown_60, unknown_64);
	int const count = FPU::Ftol(FPU::Chop_Divide(unknown_68, unknown_18)); // +0x18
	unknown_8C = count; // +0x8C
	AndAnotherLocation = SegmentStep(*this, count); // +0x90
}

// gamemd 0x659FF0 RadBeam::CalculateEruptionSegment() (?)
void RadBeam::CalculateEruptionSegment()
{
	int const count = unknown_8C; // +0x8C
	CalculateSegment(*this, [count](int index) {
		double const place = FPU::Chop_Multiply(
			FPU::Chop_Divide(static_cast<double>(index), static_cast<double>(count)), 180.0); // 0x7E5F30
		return FPU::Chop_Multiply(DegreesToRadians, place); // 0x839530
	});
}

// gamemd 0x659560 RadBeam::StopDrawing() (?)
void RadBeam::StopDrawing()
{
	unknown_9 = false; // +0x09
}

// gamemd 0x659570 RadBeam::IsDrawing() const (?)
bool RadBeam::IsDrawing() const
{
	return unknown_9; // +0x09
}

// gamemd 0x659580 RadBeam::SetStep(int) (?)
void RadBeam::SetStep(int step)
{
	unknown_18 = static_cast<double>(step); // +0x18
}

// gamemd 0x659590 RadBeam::DrawLine(CoordStruct const *, CoordStruct const *, short) const (?)
void RadBeam::DrawLine(CoordStruct const * from, CoordStruct const * to, short color) const
{
	Point2D start{};
	Point2D end{};
	TacticalClass::Instance->CoordsToClient(from, &start); // 0x887324; 0x6D2140
	TacticalClass::Instance->CoordsToClient(to, &end);
	RectangleStruct clip = DSurface::ViewBounds; // 0x886FA0, copied
	if (Line_In_Bounds(&start, &end, &clip)) {   // 0x7BC2B0
		int const nearDepth = WrapSub(WrapSub(unknown_C, TacticalClass::AdjustForZ(from->Z)), 2); // +0x0C; 0x6D20E0
		int const farDepth = WrapSub(-2, TacticalClass::AdjustForZ(to->Z));
		DSurface::Temp->DrawLineColor_AZ(&DSurface::ViewBounds, &start, &end, static_cast<unsigned>(static_cast<int>(color)),
			static_cast<unsigned>(nearDepth), static_cast<unsigned>(farDepth), false); // 0x887314, slot 13
	}
}

// gamemd 0x6599C0 RadBeam::MeasureBeam() (?)
void RadBeam::MeasureBeam()
{
	MeasureLine(*this);
}

// The vector functions the executable holds for RadBeam * (Array's
// vtables): byte for byte the template bodies of runtime/vectorclass.h
// (tools/vectors.py compared each normalized pseudocode with the
// instantiation the template was converted from; ledger/vectors.tsv names
// it).
// gamemd 0x65A4A0 VectorClass<RadBeam *>::~VectorClass() (deleting)
// gamemd 0x65A4F0 DynamicVectorClass<RadBeam *>::~DynamicVectorClass() (deleting)
template VectorClass<RadBeam *>::~VectorClass();
// gamemd 0x65A240 VectorClass<RadBeam *>::operator==(VectorClass<RadBeam *> const &) const
template bool VectorClass<RadBeam *>::operator==(VectorClass<RadBeam *> const &) const;
// gamemd 0x65A280 VectorClass<RadBeam *>::SetCapacity(int, RadBeam * *)
template bool VectorClass<RadBeam *>::SetCapacity(int, RadBeam * *);
// gamemd 0x65A3C0 DynamicVectorClass<RadBeam *>::SetCapacity(int, RadBeam * *)
template bool DynamicVectorClass<RadBeam *>::SetCapacity(int, RadBeam * *);
// gamemd 0x65A330 VectorClass<RadBeam *>::Clear()
template void VectorClass<RadBeam *>::Clear();
// gamemd 0x65A1E0 DynamicVectorClass<RadBeam *>::Clear()
template void DynamicVectorClass<RadBeam *>::Clear();
// gamemd 0x65A360 VectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const
template int VectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const;
// gamemd 0x65A470 DynamicVectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const
template int DynamicVectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const;
// gamemd 0x65A3A0 VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const
// gamemd 0x65A210 VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const;
// gamemd 0x65A230 VectorClass<RadBeam *>::GetItem(int) const
template RadBeam * VectorClass<RadBeam *>::GetItem(int) const;
