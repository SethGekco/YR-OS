#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"

// A laser beam being drawn (YRpp LaserDrawClass.h), 0x5C bytes. Converted
// from gamemd 0x54FE60 / 0x54FFB0, the update and deletion from 0x550150 /
// 0x550000, the drawing from 0x550240 / 0x550260 (wave 19b; the
// house-coloured beam 0x5509F0 is pending).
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

	// (?) Deletes the first beam of Array until the list is empty (the
	// destructor takes each out). Quirk kept: a null first entry is never
	// taken out, so the loop does not end. Called when a scenario is
	// cleared (0x534450). Named by behavior.
	static void DeleteAll();

	// (?) Every beam, from the last: its progress counter steps (the
	// StageClass update in line: once its timer has run out and while it
	// has a Rate, Value grows by Step, HasChanged is set and the timer
	// starts again for Rate frames; otherwise HasChanged is cleared), a
	// blinking beam flips BlinkState, and a beam whose Value has reached
	// its Duration is deleted. Called once a frame by LogicClass::Update.
	// Named by behavior.
	static void UpdateAll();

	// (?) Every beam drawn (Draw), from the last in Array to the first;
	// the count is read once. Named by behavior; TacticalClass::Render
	// calls it (wave 19b; the forwarder in pending/seams_layers is closed
	// by its owner).
	static void DrawAll();

	// (?) The beam drawn on DSurface::Temp within DSurface::ViewBounds:
	// nothing while Duration is not positive or in the dark half of a
	// blink (BlinkState); a house-coloured beam is DrawHouseColor's. The
	// ends are CoordsToClient's of Source and Target, their depths 2 less
	// than AdjustForZ of their heights, the start's raised by ZAdjust (not
	// the end's: quirk kept). With an OuterColor (any channel set) two
	// outer lines run beside the inner one, both ends moved by one of eight
	// fixed pairs of one-pixel steps chosen by the beam's direction
	// (atan2 of Source.Y - Target.Y over Target.X - Source.X, turned into
	// a 16-bit facing, rounded to eighths), in OuterColor with each channel
	// moved by a draw of the global randomizer within -OuterSpread to
	// +OuterSpread (red, green, blue in that order) and clamped to 0..255.
	// The intensity is 1, or with Fades the share of the time left between
	// EndIntensity and StartIntensity. Detail level 0: solid lines (slot
	// 13, the colours packed), inner first. Blinks: soft lines (slot 15,
	// every channel, the outer ones at intensity 1), inner first.
	// Otherwise: with an outer colour additive lines (slot 16), outer
	// first; without, a soft line (slot 15) over the inner colour's
	// non-zero channels. No depth is written. Named by behavior.
	void Draw();

	// (?) The house-coloured beam (IsHouseColor; Thickness lines), 0x5509F0:
	// pending (it draws through three line helpers of the lower range,
	// 0x4A35A0, 0x4A35F0 and 0x4A3840, not converted). Handler signature
	// void(LaserDrawClass *). Named by behavior.
	void DrawHouseColor();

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
