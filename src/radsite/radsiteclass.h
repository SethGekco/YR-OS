#pragma once

#include "core/basicstructures.h"

// A patch of radiation on the map. Names from YRpp's RadSiteClass.h; only
// the fields the converted setters and getter touch are declared. Converted
// from gamemd 0x65B4C0 / 0x65B4D0 / 0x65B4F0 / 0x65B510.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class RadSiteClass
{
public:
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

	CellStruct BaseCell;  // +0x40
	int Spread;           // +0x44 in cells
	int SpreadInLeptons;  // +0x48
	int RadLevel;         // +0x4C
	int RadDuration;      // +0x6C frames the site lasts
	int RadTimeLeft;      // +0x70 frames remaining
};
