#include "laserdraw/laserdrawclass.h"

#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"

DynamicVectorClass<LaserDrawClass *> LaserDrawClass::Array;

// gamemd 0x54FE60 LaserDrawClass::LaserDrawClass(CoordStruct, CoordStruct, int, BYTE, ColorStruct, ColorStruct, ColorStruct, int, bool, bool, float, float)
LaserDrawClass::LaserDrawClass(CoordStruct source, CoordStruct target, int zAdjust, unsigned char unknown,
	ColorStruct innerColor, ColorStruct outerColor, ColorStruct outerSpread,
	int duration, bool blinks, bool fades, float startIntensity, float endIntensity)
{
	// The progress counter's own constructor (stopped, step 1) ...
	Progress.Value = 0;
	Progress.HasChanged = false;
	Progress.Timer.StartTime = Unsorted::CurrentFrame;
	Progress.Timer.TimeLeft = 0;
	Progress.Rate = 0;
	Progress.Step = 1;
	Thickness = 1;
	IsHouseColor = false;
	IsSupported = false;
	Source = source;
	Target = target;
	ZAdjust = zAdjust;
	field_40 = unknown;
	Duration = duration;
	Blinks = blinks;
	BlinkState = false;
	Fades = fades;
	StartIntensity = startIntensity;
	EndIntensity = endIntensity;
	// ... then started at one frame per step. (The timer's clock word is
	// stored from a stack word that is not a clock; it carries no data and
	// is left alone here.)
	Progress.Value = 0;
	Progress.Rate = 1;
	Progress.Timer.StartTime = Unsorted::CurrentFrame;
	Progress.Timer.TimeLeft = 1;
	InnerColor = innerColor;
	OuterColor = outerColor;
	OuterSpread = outerSpread;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x54FFB0 LaserDrawClass::~LaserDrawClass()
LaserDrawClass::~LaserDrawClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to LaserDrawClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x551370 VectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *)
template bool VectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *);
// gamemd 0x551420 VectorClass<LaserDrawClass *>::Clear()
template void VectorClass<LaserDrawClass *>::Clear();
// gamemd 0x5514B0 DynamicVectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *)
template bool DynamicVectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *);
// gamemd 0x5512D0 DynamicVectorClass<LaserDrawClass *>::Clear()
template void DynamicVectorClass<LaserDrawClass *>::Clear();
// gamemd 0x551560 DynamicVectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const
template int DynamicVectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for LaserDrawClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x551590 VectorClass<LaserDrawClass *>::~VectorClass() (deleting)
// gamemd 0x5515E0 DynamicVectorClass<LaserDrawClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LaserDrawClass *>::~VectorClass();
// gamemd 0x551330 VectorClass<LaserDrawClass *>::operator==(VectorClass<LaserDrawClass *> const &) const
template bool VectorClass<LaserDrawClass *>::operator==(VectorClass<LaserDrawClass *> const &) const;
// gamemd 0x551450 VectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const
template int VectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const;
// gamemd 0x551490 VectorClass<LaserDrawClass *>::GetItemIndex(LaserDrawClass * const *) const
// gamemd 0x551300 VectorClass<LaserDrawClass *>::GetItemIndex(LaserDrawClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LaserDrawClass *>::GetItemIndex(LaserDrawClass * const *) const;
// gamemd 0x551320 VectorClass<LaserDrawClass *>::GetItem(int) const
template LaserDrawClass * VectorClass<LaserDrawClass *>::GetItem(int) const;

// gamemd 0x550000 LaserDrawClass::DeleteAll() (?)
void LaserDrawClass::DeleteAll()
{
	while (Array.Count != 0) { // 0xABC888
		LaserDrawClass * const laser = Array.Items[0];
		if (laser != nullptr) {
			delete laser; // the destructor in line (leaves Array), then the free
		}
	}
}

// gamemd 0x550150 LaserDrawClass::UpdateAll() (?)
void LaserDrawClass::UpdateAll()
{
	for (int i = Array.Count - 1; i >= 0; --i) {
		LaserDrawClass * const laser = Array.Items[i];
		StageClass & progress = laser->Progress;
		if (progress.Timer.GetTimeLeft() == 0 && progress.Rate != 0) { // +0x08, +0x14
			progress.HasChanged = true; // +0x04
			progress.Value += progress.Step; // +0x18
			// The timer's clock word gets a stack word; left alone here.
			progress.Timer.Start(progress.Rate);
		} else {
			progress.HasChanged = false;
		}
		if (laser->Blinks) { // +0x50
			laser->BlinkState = !laser->BlinkState; // +0x51
		}
		if (laser->Duration <= progress.Value) { // +0x4C
			delete laser; // the destructor in line (leaves Array), then the free
		}
	}
}

namespace {

// The steps the two outer lines are moved by (both ends alike), per
// eighth of the beam's direction (a function-local static at 0xABC738
// that the first Draw fills, guard bit 0 of 0xABC8B8, its destructor
// 0x5509E0 registered with atexit; constant here). As the executable has
// them: eighths 0 and 5 are the same, eighth 6 steps the second line left.
struct OuterSteps
{
	Point2D First;  // 0xABC738 + eighth * 16
	Point2D Second; // 0xABC740 + eighth * 16
};

OuterSteps const OuterLines[8] = {
	{{0, -1}, {1, 0}},
	{{0, -1}, {0, 1}},
	{{1, 0}, {0, 1}},
	{{-1, 0}, {1, 0}},
	{{-1, 0}, {0, 1}},
	{{0, -1}, {1, 0}},
	{{0, -1}, {-1, 0}},
	{{-1, 0}, {1, 0}},
};

Point2D Moved(Point2D const & point, Point2D const & step)
{
	return Point2D{point.X + step.X, point.Y + step.Y};
}

// A channel of the outer colour: the colour's own plus the draw, at
// least 0 and at most 255.
unsigned char Outer_Channel(unsigned char color, int draw)
{
	int value = color + draw;
	if (value < 0) {
		value = 0;
	}
	if (value > 0xFF) {
		value = 0xFF;
	}
	return static_cast<unsigned char>(value);
}

} // namespace

// gamemd 0x550240 LaserDrawClass::DrawAll() (?)
void LaserDrawClass::DrawAll()
{
	int const count = Array.Count; // 0xABC888, read once
	for (int i = count - 1; i >= 0; --i) {
		Array.Items[i]->Draw(); // 0x550260
	}
}

// gamemd 0x550260 LaserDrawClass::Draw() (?)
void LaserDrawClass::Draw()
{
	if (Duration <= 0) { // +0x4C
		return;
	}
	if (IsHouseColor) { // +0x20
		DrawHouseColor(); // 0x5509F0
		return;
	}
	if (BlinkState) { // +0x51
		return;
	}

	// The direction in eighths: atan2 (0x4CAE30) less pi/2 (0x7E2820)
	// times -32768/pi (0x7E2818), truncated (_ftol) and kept as 16 bits,
	// then rounded to eighths. (The original reloads the 16 bits as a
	// dword whose upper half is a stack word; the eighth never depends
	// on it.)
	double const angle = Math::atan2(static_cast<double>(Source.Y) - static_cast<double>(Target.Y),
		static_cast<double>(Target.X) - static_cast<double>(Source.X));
	double const scaled = FPU::Chop_Multiply(FPU::Chop_Subtract(angle, 1.5707963267948966), -10430.060040584269);
	unsigned const facing = static_cast<unsigned short>(FPU::Ftol(scaled));
	int const eighth = static_cast<int>(((facing >> 12) + 1) >> 1 & 7);

	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	Point2D start{};
	tactical->CoordsToClient(&Source, &start); // 0x6D2140
	Point2D end{};
	tactical->CoordsToClient(&Target, &end);
	unsigned const startZ = static_cast<unsigned>(ZAdjust - TacticalClass::AdjustForZ(Source.Z) - 2); // +0x3C; 0x6D20E0
	unsigned const endZ = static_cast<unsigned>(-TacticalClass::AdjustForZ(Target.Z) - 2);

	// The outer colour, moved at random.
	bool outer = true;
	ColorStruct outerColor{0, 0, 0};
	unsigned outerPixel = 0;
	if (OuterColor.R == 0 && OuterColor.G == 0 && OuterColor.B == 0) { // +0x44
		outer = false;
	} else {
		Randomizer & random = Randomizer::Global; // 0x886B88
		int const red = random.RandomRanged(-OuterSpread.R, OuterSpread.R); // +0x47; 0x65C7E0
		int const green = random.RandomRanged(-OuterSpread.G, OuterSpread.G);
		int const blue = random.RandomRanged(-OuterSpread.B, OuterSpread.B);
		outerColor.R = Outer_Channel(OuterColor.R, red);
		outerColor.G = Outer_Channel(OuterColor.G, green);
		outerColor.B = Outer_Channel(OuterColor.B, blue);
		outerPixel = Drawing::RGB_To_Int(outerColor.R, outerColor.G, outerColor.B); // the shifts at 0x8A0DD0, in line
	}

	float intensity = 1.0f;
	if (Fades) { // +0x52
		// (Start - End) * (Duration - Value) / Duration + End, on the x87.
		double value = FPU::Chop_Subtract(StartIntensity, EndIntensity); // +0x54, +0x58
		value = FPU::Chop_Multiply(value, static_cast<double>(Duration - Progress.Value));
		value = FPU::Chop_Divide(value, static_cast<double>(Duration));
		intensity = FPU::Chop_To_Float(FPU::Chop_Add(value, EndIntensity));
	}

	Surface * const surface = DSurface::Temp;                 // 0x887314
	RectangleStruct const * const clip = &DSurface::ViewBounds; // 0x886FA0
	OuterSteps const & steps = OuterLines[eighth];
	Point2D const firstStart = Moved(start, steps.First);
	Point2D const firstEnd = Moved(end, steps.First);
	Point2D const secondStart = Moved(start, steps.Second);
	Point2D const secondEnd = Moved(end, steps.Second);

	if (GameOptionsClass::Instance.DetailLevel == 0) { // 0xA8EB78
		unsigned const innerPixel = Drawing::RGB_To_Int(InnerColor.R, InnerColor.G, InnerColor.B); // +0x41
		surface->DrawLineColor_AZ(clip, &start, &end, innerPixel, startZ, endZ, false); // slot 13
		if (outer) {
			surface->DrawLineColor_AZ(clip, &firstStart, &firstEnd, outerPixel, startZ, endZ, false);
			surface->DrawLineColor_AZ(clip, &secondStart, &secondEnd, outerPixel, startZ, endZ, false);
		}
		return;
	}
	if (Blinks) { // +0x50
		surface->DrawSubtractiveLine_AZ(clip, &start, &end, &InnerColor, startZ, endZ, false, true, true, true,
			intensity); // slot 15
		if (outer) {
			surface->DrawSubtractiveLine_AZ(clip, &firstStart, &firstEnd, &outerColor, startZ, endZ, false, true, true,
				true, 1.0f);
			surface->DrawSubtractiveLine_AZ(clip, &secondStart, &secondEnd, &outerColor, startZ, endZ, false, true,
				true, true, 1.0f);
		}
		return;
	}
	if (outer) {
		surface->DrawRGBMultiplyingLine_AZ(clip, &firstStart, &firstEnd, &outerColor, intensity, startZ, endZ); // slot 16
		surface->DrawRGBMultiplyingLine_AZ(clip, &secondStart, &secondEnd, &outerColor, intensity, startZ, endZ);
		surface->DrawRGBMultiplyingLine_AZ(clip, &start, &end, &InnerColor, intensity, startZ, endZ);
		return;
	}
	surface->DrawSubtractiveLine_AZ(clip, &start, &end, &InnerColor, startZ, endZ, false, InnerColor.R != 0,
		InnerColor.G != 0, InnerColor.B != 0, intensity);
}

// pending 0x5509F0 LaserDrawClass::DrawHouseColor() (?)
void LaserDrawClass::DrawHouseColor()
{
	Pending::Call<void>(0x5509F0, this);
}
