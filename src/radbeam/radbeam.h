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
// Allocate and the setters (MERGE: the update and drawing code, and the
// loop that retires finished beams).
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

	int unknown_0 = 0;                       // +0x00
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
	bool unknown_C0 = false;                 // +0xC0
	bool unknown_C1 = false;                 // +0xC1  (YRpp leaves it out; the constructor clears it)
	bool unknown_C2 = false;                 // +0xC2  (likewise)
	int unknown_C4 = 0;                      // +0xC4
};
