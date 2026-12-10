#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

class LightSourceClass;

// A patch of radiation on the map (YRpp RadSiteClass.h): an AbstractClass
// (0x24 bytes) followed by its light source, timers and levels.
class RadSiteClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): AbstractClass's part (a failure is answered as it
	// is); the no-init constructor: both timers restarted on the current
	// frame with nothing left (so both run out at the next Update); the
	// light source swizzled. Its answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 23 (+0x5C): one frame of the site. RadTimeLeft goes down by
	// one; when the level timer has run out the cells lose a step
	// (DecreaseRadiation) and it restarts for [Radiation] RadLevelDelay;
	// when the light timer has run out the light dims a step
	// (DecreaseLight, inlined) and it restarts for RadLightDelay. With no
	// time left (RadTimeLeft not above 0) the site deletes itself (slot 8).
	void Update() override;

	// Slot 13 (+0x34): only the base's words.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x65B3A0 RadSiteClass::Size() const
	int Size() const override { return 0x74; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Every radiation site: the DynamicVectorClass<RadSiteClass*> at
	// 0xB04BD0.
	static DynamicVectorClass<RadSiteClass *> Array;

	// A site with both timers started on the current frame and nothing
	// else set (the tint is left as it is), appended to Array.
	RadSiteClass();

	// The base cell's site is cleared (MapClass::GetCellAt, so a map must
	// be there; the cell's site is not compared with this one), the
	// pointer announced as gone, the light source deleted and the site
	// taken out of Array.
	~RadSiteClass() override;

	// (?) The no-init constructor (0x65B2A0, nothing calls it: Load has
	// it in line) on an object already made: AbstractClass's (0x4101C0,
	// the vtables), then both timers started on the current frame with
	// nothing left (their Clock words kept). Nothing else is written.
	void ConstructNoInit();

	// gamemd 0x65B3C0 RadSiteClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::RadSite; }

	void SetBaseCell(CellStruct const * cell);

	// Spread in cells and, derived, in leptons (cell centre of the far side).
	void SetSpread(int spread);
	int GetSpread() const;

	// The level, and the duration it implies: level * Rules
	// RadDurationMultiple frames, with the whole time still left.
	void SetRadLevel(int level);

	// YRpp Add: more radiation on a working site. What is left of the
	// level (RadLevel * RadTimeLeft / RadDuration on the x87, truncated) is
	// taken off the cells (Deactivate), `amount` added to it, the duration
	// started afresh for the new level and the site activated again.
	void Add(int amount);

	// The level scaled by the time left: RadTimeLeft * RadLevel / RadDuration
	// (integer division), 0 when there is no duration.
	int GetRadLevel() const;

	// The share of RadLevel that reaches `cell`: falling off in a straight
	// line with the distance between the cells' coordinates, 0 beyond
	// SpreadInLeptons. A site without spread divides 0 by 0 for its own
	// cell (NaN), as the original does.
	double GetRadLevelAt(CellStruct const * cell) const;

	// Adds each cell's share to the cells of the square of Spread cells
	// around BaseCell (CellClass::RadLevel_Increase).
	void Radiate();

	// Takes one step (the share divided by LevelSteps) off every cell of
	// the square.
	void DecreaseRadiation();

	// Takes what is left off every cell of the square: the step times
	// RadTimeLeft / [Radiation] RadLevelDelay + 1.
	void Deactivate();

	// The site starts: both timers run from now ([Radiation] RadLevelDelay
	// and RadLightDelay), the light's intensity is RadLevel times
	// RadLightFactor and its tint the RadColor scaled to 0..1000 times
	// RadTintFactor (each at most 2000, truncated); in a snow theater the
	// colour's red and blue count as -128. The steps down are RadDuration
	// divided by each delay, the intensity's step the intensity divided by
	// its steps. A site without a light source gets a new one at its base
	// cell's centre (the spread for its reach, detail level 0, lit at
	// once); one with a light changes its levels. Then the cells are
	// radiated (Radiate).
	void Activate();

	// One step down of the light: its intensity less IntensityDecrement,
	// the tint scaled by RadTimeLeft / RadDuration (integer arithmetic),
	// relit at once. The light source is not checked for null.
	void DecreaseLight();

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
