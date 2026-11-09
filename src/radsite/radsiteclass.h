#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class LightSourceClass;

// A patch of radiation on the map (YRpp RadSiteClass.h): an AbstractClass
// (0x24 bytes) followed by its light source, timers and levels. Converted
// from gamemd 0x65B4C0 / 0x65B4D0 / 0x65B4F0 / 0x65B510 / 0x65B1E0 /
// 0x65B3C0.
class RadSiteClass : public AbstractClass
{
public:
	// Every radiation site: the DynamicVectorClass<RadSiteClass*> at
	// 0xB04BD0.
	static DynamicVectorClass<RadSiteClass *> Array;

	// A site with both timers started on the current frame and nothing
	// else set (the tint is left as it is), appended to Array.
	RadSiteClass();

	// gamemd 0x65B3C0 RadSiteClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::RadSite; }

	void SetBaseCell(CellStruct const * cell);

	// Spread in cells and, derived, in leptons (cell centre of the far side).
	void SetSpread(int spread);
	int GetSpread() const;

	// The level, and the duration it implies: level * Rules
	// RadDurationMultiple frames, with the whole time still left.
	void SetRadLevel(int level);

	// The level scaled by the time left: RadTimeLeft * RadLevel / RadDuration
	// (integer division), 0 when there is no duration.
	int GetRadLevel() const;

	LightSourceClass * LightSource = nullptr; // +0x24
	CDTimerClass RadLevelTimer;  // +0x28 counts down RadLevelDelay
	CDTimerClass RadLightTimer;  // +0x34 counts down RadLightDelay
	CellStruct BaseCell{};       // +0x40
	int Spread = 0;              // +0x44 in cells
	int SpreadInLeptons = 0;     // +0x48
	int RadLevel = 0;            // +0x4C
	int LevelSteps = 0;          // +0x50
	int Intensity = 0;           // +0x54
	int Tint[3] = {};            // +0x58 YRpp TintStruct (red, green, blue); the constructor leaves it alone
	int IntensitySteps = 0;      // +0x64
	int IntensityDecrement = 0;  // +0x68
	int RadDuration = 0;         // +0x6C frames the site lasts
	int RadTimeLeft = 0;         // +0x70 frames remaining
};
