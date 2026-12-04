#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class TechnoClass;

// The kinds of beam (YRpp GeneralDefinitions.h RadBeamType). Allocate gives
// a RadBeam kind a drawing step (+0x18) of 10, the others 20.
enum class RadBeamType : unsigned int
{
	Temporal = 0,
	RadBeam = 1,
	Eruption = 2,
};

// A wavy beam drawn between two points: a desolator's radiation beam, the
// Chrono Legionnaire's beam, a magnetron's beam and the rad eruption
// (YRpp RadBeam.h), 0xC8 bytes, no vtable. Field names are YRpp's; the
// unknown ones keep YRpp's offset names. Converted: the constructor,
// Allocate, the setters, and (wave 19b) the update and drawing code and the
// loop that retires finished beams.
//
// How a beam is drawn (all names by behavior): the line from the source to
// the target is cut into segments the step (+0x18) long, each drawn as a
// line through the depth buffer on DSurface::Temp; a sine across the
// segments lifts each segment's ends in height (the amplitude scaled by the
// frame count +0x7C over the period) and dims their colour with the lift.
// The RadBeam kind runs its frame count up to the period (or, with +0x58,
// bounces it between 0 and the period and follows its owner's position);
// the Eruption kind sweeps its frame count over the period, its target
// moving along +0x70 by a step +0x48 * +0x50 * frame each frame.
class RadBeam
{
public:
	// Every beam: the DynamicVectorClass<RadBeam*> at 0xB04A60 (YRpp
	// RadBeam::Array). Allocate appends to it.
	static DynamicVectorClass<RadBeam *> Array;

	// Everything zero but Type (`type`), unknown_9 and unknown_54 (1). The
	// fields the executable's constructor leaves alone (+0x14, +0x5C to
	// +0x78, +0x80 to +0xBC, +0xC4) are zero here too.
	explicit RadBeam(RadBeamType type);

	// A new beam of `type` (a __fastcall static, the type in ECX), appended
	// to Array (a failure to grow leaves it out), its step (+0x18) 10.0 for
	// the RadBeam kind and 20.0 for the others.
	static RadBeam * Allocate(RadBeamType type);

	// The setters: each stores its argument in one field.
	void SetColor(ColorStruct const & color);           // +0x20
	void SetZAdjust(int adjust);                        // +0x0C (?)
	void SetCoordsSource(CoordStruct const & location); // +0x24
	void SetCoordsTarget(CoordStruct const & location); // +0x30
	void SetPeriod(int period);                         // +0x3C (?)
	void SetAmplitude(double amplitude);                // +0x40 (?)
	void SetUnknown48(double value);                    // +0x48 (?)
	void SetUnknown50(int value);                       // +0x50 (?)
	void SetUnknown54(int value);                       // +0x54 (?)
	void SetUnknown58(bool value);                      // +0x58 (?)

	// (?) Every beam's frame (TacticalClass::Render calls it with
	// DSurface::Temp on the tactical surface): the RadBeam kind's step is
	// set from the frame rate (10 / (rate / requested rate)^3, truncated,
	// kept to 10..100) and the beam updated and drawn; an Eruption beam
	// still drawing (+0x09) stops drawing at random, more likely the more
	// eruption beams draw and the slower the game runs; other kinds are
	// left alone. A finished beam is untied from the techno at +0x00 and
	// from its owner (a techno) when their FiringRadBeam is this beam, taken
	// out of Array and freed. Last beam first. Named by behavior.
	static void DrawAll();

	// (?) The RadBeam kind's frame; true when the beam is done. The first
	// frame measures the line (+0x5C, its length +0x68); with +0x58 the
	// target follows the owner (its target coordinates for an object, else
	// its centre) and the line is measured again. While drawing (+0x09) the
	// segments are drawn (PrepareBeamSegments' work, inlined, then each
	// segment's line until the step times the count reaches the length).
	// Then with +0x58 the frame count moves by +0x54 and turns at 0 and at
	// the period (never done); otherwise it counts up, done at the period.
	// Named by behavior.
	bool UpdateBeam();

	// (?) The work UpdateBeam does inline before its segments: the segment
	// count (+0x8C, the length over the step, truncated), the segment step
	// (+0x90: the line over the count, toward zero; the line itself for no
	// segments), the first segment's start at the source (+0x9C), the full
	// colour (+0xC0) and the lift (+0x80, the frame count over the period
	// times the amplitude). No caller in the executable. Named by
	// behavior.
	void PrepareBeamSegments();

	// (?) A RadBeam-kind segment (number +0x88 of +0x8C): its ends (+0x9C,
	// +0xA8) along the line, lifted by the sine of the place on the line
	// (twice the length, at least 720, as the angle in degrees), and its
	// colour (+0xC0) dimmed to half and up with the lift of the far end
	// (+0xB8, the factor). Named by behavior.
	void CalculateBeamSegment();

	// (?) The Eruption kind's frame; true when the beam is done (the frame
	// count reaching the period). The first frame measures the line
	// (MeasureEruption); while drawing (+0x09) the line is moved on
	// (AdvanceEruption) and each segment drawn. Named by behavior.
	bool UpdateEruption();

	// (?) The Eruption kind's measure: the line (+0x5C), its length
	// (+0x68), the segment count (+0x8C) and the line over the count
	// (+0x70, toward zero; the line itself for no segments). Named by
	// behavior.
	void MeasureEruption();

	// (?) The Eruption kind's frame step: the lift (+0x80) rises and falls
	// once over the period; the line grows by +0x70 times (+0x50 * frame
	// count * +0x48, truncated) and is measured again (+0x68, +0x8C, the
	// segment step +0x90). Named by behavior.
	void AdvanceEruption();

	// (?) An Eruption segment: as CalculateBeamSegment, but the angle is
	// the place on the line times 180 degrees (half a wave). Named by
	// behavior.
	void CalculateEruptionSegment();

	// (?) Stops the drawing: unknown_9 cleared. No caller in the
	// executable. Named by behavior.
	void StopDrawing();

	// (?) unknown_9: the beam still draws. No caller in the executable.
	// Named by behavior.
	bool IsDrawing() const;

	// (?) The drawing step (+0x18) set to `step`. No caller in the
	// executable. Named by behavior.
	void SetStep(int step);

	// (?) A line from `from` to `to` in `color` (a short, sign-extended),
	// drawn as DrawSegment draws a segment: both ends put on the screen
	// through the tactical view, clipped to a copy of the view's
	// rectangle and, when some is left, drawn on DSurface::Temp through
	// the depth buffer (the near depth the Z adjustment +0x0C less the
	// lift for from's height less 2, the far -2 less the lift for to's).
	// No caller in the executable. Named by behavior.
	void DrawLine(CoordStruct const * from, CoordStruct const * to, short color) const;

	// (?) The line from the source to the target (+0x5C) and its length
	// (+0x68), the measure UpdateBeam holds in line. No caller in the
	// executable. Named by behavior.
	void MeasureBeam();

	// The techno that fires this beam (?): DrawAll unties it from a
	// finished beam when its FiringRadBeam (+0x510) is the beam. Nothing
	// converted sets it (YRpp: unknown_0).
	TechnoClass * unknown_0 = nullptr;       // +0x00
	TechnoClass * Owner = nullptr;           // +0x04
	bool unknown_8 = false;                  // +0x08
	bool unknown_9 = true;                   // +0x09  (YRpp leaves it out; the constructor sets 1)
	// The screen-height difference between the two ends when they differ
	// in Y (YRpp's comment on unknown_C); TechnoClass sets it.
	int unknown_C = 0;                       // +0x0C
	RadBeamType Type = RadBeamType::Temporal; // +0x10
	int unknown_14 = 0;                      // +0x14
	double unknown_18 = 0.0;                 // +0x18
	ColorStruct Color{};                     // +0x20
	CoordStruct SourceLocation{};            // +0x24
	CoordStruct TargetLocation{};            // +0x30
	int Period = 0;                          // +0x3C
	double Amplitude = 0.0;                  // +0x40
	double unknown_48 = 0.0;                 // +0x48
	int unknown_50 = 0;                      // +0x50
	int unknown_54 = 1;                      // +0x54
	bool unknown_58 = false;                 // +0x58
	int unknown_5C = 0;                      // +0x5C
	int unknown_60 = 0;                      // +0x60
	int unknown_64 = 0;                      // +0x64
	double unknown_68 = 0.0;                 // +0x68
	CoordStruct AnotherLocation{};           // +0x70
	int unknown_7C = 0;                      // +0x7C
	double unknown_80 = 0.0;                 // +0x80
	int unknown_88 = 0;                      // +0x88
	int unknown_8C = 0;                      // +0x8C
	CoordStruct AndAnotherLocation{};        // +0x90
	int unknown_9C = 0;                      // +0x9C
	int unknown_A0 = 0;                      // +0xA0
	int unknown_A4 = 0;                      // +0xA4
	int unknown_A8 = 0;                      // +0xA8
	int unknown_AC = 0;                      // +0xAC
	int unknown_B0 = 0;                      // +0xB0
	int unknown_B4 = 0;                      // +0xB4
	double unknown_B8 = 0.0;                 // +0xB8
	// The segment's colour (R, G, B), dimmed with its lift; YRpp declares
	// +0xC0 a bool.
	unsigned char unknown_C0 = 0;            // +0xC0
	unsigned char unknown_C1 = 0;            // +0xC1  (YRpp leaves it out; the constructor clears it)
	unsigned char unknown_C2 = 0;            // +0xC2  (likewise)
	int unknown_C4 = 0;                      // +0xC4
};

// (?) Vector3D<int>::operator/= as the executable has it (a __thiscall
// answering the coordinates, its one caller RadBeam::UpdateBeam): each
// component divided by `divisor` toward zero; a divisor of 0 leaves them
// alone. MERGE: belongs with the shared Vector3D operators in
// core/basicstructures.h; declared here until their owner takes it.
CoordStruct & operator/=(CoordStruct & coords, int divisor);
