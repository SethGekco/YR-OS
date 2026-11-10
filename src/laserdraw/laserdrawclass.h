#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"

// A laser beam being drawn (YRpp LaserDrawClass.h), 0x5C bytes. Converted
// from gamemd 0x54FE60 / 0x54FFB0; the update and the drawing are later
// conversions.
class LaserDrawClass
{
public:
	// A beam from `source` to `target` lasting `duration` frames, its
	// progress counter started at one step per frame; appended to Array
	// (when the vector takes it).
	LaserDrawClass(CoordStruct source, CoordStruct target, int zAdjust, unsigned char unknown,
		ColorStruct innerColor, ColorStruct outerColor, ColorStruct outerSpread,
		int duration, bool blinks, bool fades, float startIntensity, float endIntensity);

	// Leaves Array.
	~LaserDrawClass();

	static DynamicVectorClass<LaserDrawClass *> Array; // 0xABC878

	StageClass Progress;               // +0x00
	int Thickness = 1;                 // +0x1C  only used with IsHouseColor
	bool IsHouseColor = false;         // +0x20
	bool IsSupported = false;          // +0x21
	CoordStruct Source;                // +0x24
	CoordStruct Target;                // +0x30
	int ZAdjust = 0;                   // +0x3C
	unsigned char field_40 = 0;        // +0x40  YRpp: field_40
	ColorStruct InnerColor{0, 0, 0};   // +0x41
	ColorStruct OuterColor{0, 0, 0};   // +0x44
	ColorStruct OuterSpread{0, 0, 0};  // +0x47
	int Duration = 0;                  // +0x4C
	bool Blinks = false;               // +0x50
	bool BlinkState = false;           // +0x51
	bool Fades = false;                // +0x52
	float StartIntensity = 0.0f;       // +0x54
	float EndIntensity = 0.0f;         // +0x58
};
