#include "laserdraw/laserdrawclass.h"

#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "library/delta3.h"
#include "library/library.h"
#include "library/performancegpu.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"

// gamemd 0x54FDC0 LaserDrawClass::Array initializer (?)
// gamemd 0x54FE00 LaserDrawClass::Array exit routine (?)
DynamicVectorClass<LaserDrawClass *> LaserDrawClass::Array; // 0xABC878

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

// gamemd 0x550080 LaserDrawClass::Update() (?)
void LaserDrawClass::Update()
{
	StageClass & progress = Progress;
	if (progress.Timer.GetTimeLeft() == 0 && progress.Rate != 0) { // +0x08, +0x14
		progress.HasChanged = true; // +0x04
		progress.Value += progress.Step; // +0x18
		// The timer's clock word gets a stack word; left alone here.
		progress.Timer.Start(progress.Rate);
	} else {
		progress.HasChanged = false;
	}
	if (Blinks) { // +0x50
		BlinkState = !BlinkState; // +0x51
	}
	if (Duration <= progress.Value) { // +0x4C
		delete this; // the destructor in line (leaves Array), then the free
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

// gamemd 0x5509E0 LaserDrawClass::Draw OuterLines exit routine (?)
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
	if constexpr (Library::Points) {
		// LIBRARY Performance (YR OS's own) LaserGlow=: this frame's glow
		// starts.
		Library::Performance::Laser_Frame(DSurface::Temp);
	}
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

	if constexpr (Library::Points) {
		// LIBRARY Performance (YR OS's own) LaserGlow=: the beam's glow.
		if (Library::Performance::Laser_Glow_On()) {
			Library::Performance::Laser_Glow(DSurface::Temp, start, end, InnerColor, intensity);
		}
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

namespace {

// The steps the side lines of a house-coloured beam are moved by, per
// eighth of its direction: First for the line between the start's and the
// end's first copies, Second for the other (a function-local static at
// 0xABC7F8 that the first DrawHouseColor fills, guard bit 0 of 0xABC7C8,
// its destructor 0x5512C0 registered with atexit; constant here). As the
// executable has them: eighths 4 to 7 repeat 0 to 3.
struct SideSteps
{
	Point2D First;  // 0xABC7F8 + eighth * 16
	Point2D Second; // 0xABC800 + eighth * 16
};

// gamemd 0x5512C0 LaserDrawClass::DrawHouseColor SideLines exit routine (?)
SideSteps const SideLines[8] = {
	{{-1, -1}, {1, 1}},
	{{0, -1}, {0, 1}},
	{{-1, 1}, {1, -1}},
	{{-1, 0}, {1, 0}},
	{{-1, -1}, {1, 1}},
	{{0, -1}, {0, 1}},
	{{-1, 1}, {1, -1}},
	{{-1, 0}, {1, 0}},
};

// A channel twice as bright, at most 255.
unsigned char Doubled(unsigned char channel)
{
	unsigned const value = static_cast<unsigned>(channel) * 2;
	return static_cast<unsigned char>(value > 0xFF ? 0xFF : value);
}

// Each channel halved (shr 1).
ColorStruct Halved(ColorStruct const & color)
{
	return ColorStruct{static_cast<unsigned char>(color.R >> 1), static_cast<unsigned char>(color.G >> 1),
		static_cast<unsigned char>(color.B >> 1)};
}

// A copy of `color` moved `level`/256 of the way to white (0x6612C0 toward
// the white on the stack) and packed with the Drawing shifts (in line).
unsigned Whitened(ColorStruct color, int level)
{
	ColorStruct const white{0xFF, 0xFF, 0xFF};
	AdjustColor(color, level, white);
	return Drawing::RGB_To_Int(color.R, color.G, color.B);
}

} // namespace

// gamemd 0x5509F0 LaserDrawClass::DrawHouseColor() (?)
void LaserDrawClass::DrawHouseColor()
{
	// The direction in eighths, as Draw takes it (the 16 bits reloaded as
	// a dword whose upper half is that of Target.X, which the stack slot
	// held before; the eighth never depends on it).
	double const angle = Math::atan2(static_cast<double>(Source.Y) - static_cast<double>(Target.Y),
		static_cast<double>(Target.X) - static_cast<double>(Source.X)); // 0x4CAE30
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

	// Additive lines while the frame rate keeps up (the minimum asked
	// first) and the detail is not the lowest; solid ones otherwise.
	unsigned const minimum = Detail::GetMinFrameRate(); // 0x55AF60
	bool const additive = !(FPSCounter::CurrentFrameRate < minimum) // 0xABCD44, unsigned
		&& GameOptionsClass::Instance.DetailLevel != 0; // 0xA8EB78

	float intensity = 1.0f;
	if (Fades) { // +0x52
		// (Start - End) * (Duration - Value) / Duration + End, on the x87.
		double value = FPU::Chop_Subtract(StartIntensity, EndIntensity); // +0x54, +0x58
		value = FPU::Chop_Multiply(value, static_cast<double>(Duration - Progress.Value)); // +0x4C, +0x00
		value = FPU::Chop_Divide(value, static_cast<double>(Duration));
		intensity = FPU::Chop_To_Float(FPU::Chop_Add(value, EndIntensity));
	}
	// The solid lines' share of white: the intensity times the float 255
	// (0x7E2220), truncated (_ftol).
	int const level = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(intensity), 255.0));

	// The core line's colour and the first side lines': a supported beam
	// twice as bright (each channel at most 255) for both; otherwise the
	// inner colour, and half of it at the sides.
	ColorStruct full;
	ColorStruct current;
	if (IsSupported) { // +0x21
		full = ColorStruct{Doubled(InnerColor.R), Doubled(InnerColor.G), Doubled(InnerColor.B)}; // +0x41
		current = full;
	} else {
		full = InnerColor;
		current = Halved(InnerColor);
	}

	// Thickness pairs of side lines, from the core outward: each pair's
	// ends move one more step a line, by the eighth's steps (an odd eighth
	// both coordinates every line; an even one x of the first and y of the
	// second on odd lines, the other coordinates on even lines). Each pair
	// is drawn in `current`, which then becomes the inner colour after a
	// supported beam's first pair, and is halved after any other; the
	// pairs stop when every halved channel is below 8 (additive) or 0x40
	// (solid). The Direct3D scene's flag (0x8A0DF0) would skip the drawing
	// and the colour's step; it is only ever cleared (WinMain, 0x6BB9A0;
	// see DisplayClass::vt_entry_44), so that branch is left out.
	if constexpr (Library::Points) {
		// LIBRARY Performance (YR OS's own) LaserGlow=: the beam's glow.
		if (Library::Performance::Laser_Glow_On()) {
			Library::Performance::Laser_Glow(DSurface::Temp, start, end, full, intensity);
		}
	}
	Surface * const surface = DSurface::Temp;                   // 0x887314
	RectangleStruct const * const clip = &DSurface::ViewBounds; // 0x886FA0
	SideSteps const & steps = SideLines[eighth];
	bool const oddEighth = (eighth & 1) != 0;
	Point2D firstStart = start;
	Point2D firstEnd = end;
	Point2D secondStart = start;
	Point2D secondEnd = end;
	for (int line = 1; line <= Thickness; ++line) { // +0x1C, read each time
		if (oddEighth) {
			firstStart = Moved(firstStart, steps.First);
			firstEnd = Moved(firstEnd, steps.First);
			secondStart = Moved(secondStart, steps.Second);
			secondEnd = Moved(secondEnd, steps.Second);
		} else if ((line & 1) != 0) {
			firstStart.X += steps.First.X;
			firstEnd.X += steps.First.X;
			secondStart.Y += steps.Second.Y;
			secondEnd.Y += steps.Second.Y;
		} else {
			firstStart.Y += steps.First.Y;
			firstEnd.Y += steps.First.Y;
			secondStart.X += steps.Second.X;
			secondEnd.X += steps.Second.X;
		}
		if (additive) {
			surface->DrawRGBMultiplyingLine_AZ(clip, &firstStart, &firstEnd, &current, intensity, startZ, endZ); // slot 16
			surface->DrawRGBMultiplyingLine_AZ(clip, &secondStart, &secondEnd, &current, intensity, startZ, endZ);
		} else {
			unsigned const pixel = Whitened(current, level);
			surface->DrawLineColor_AZ(clip, &firstStart, &firstEnd, pixel, startZ, endZ, false); // slot 13
			surface->DrawLineColor_AZ(clip, &secondStart, &secondEnd, pixel, startZ, endZ, false);
		}
		if (IsSupported && line == 1) {
			current = InnerColor;
			continue;
		}
		ColorStruct const next = Halved(current);
		int const faint = additive ? 8 : 0x40;
		if (next.R < faint && next.G < faint && next.B < faint) {
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): on to Thickness, in this colour.
				if (Library::Delta3::Laser_Thick()) {
					continue;
				}
			}
			break;
		}
		current = next;
	}

	// The core line, in the full colour. (With the Direct3D scene, its
	// triangle list (0x8A0E10) and a ZBuffer the executable makes two
	// shaded triangles of the beam instead, through 0x4A35A0, 0x4A35F0 and
	// 0x4A3840; never there, left out as above.)
	if (additive) {
		surface->DrawRGBMultiplyingLine_AZ(clip, &start, &end, &full, intensity, startZ, endZ); // slot 16
		return;
	}
	surface->DrawLineColor_AZ(clip, &start, &end, Whitened(full, level), startZ, endZ, false); // slot 13
}
