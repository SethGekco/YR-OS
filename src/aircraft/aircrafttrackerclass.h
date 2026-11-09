#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class TechnoClass;

// Keeps track of everything in the air: the map is cut into 20 by 20
// rectangles and each one lists the flying objects last seen over it, so a
// search for aircraft near a cell looks at a few short lists instead of
// every object. 0x2598 bytes; the one instance is at 0x887888. Names from
// YRpp's AircraftTrackerClass.h. (MERGE: FillCurrentVector 0x412B40, which
// gathers the lists around a cell into CurrentVector, is not converted.)
class AircraftTrackerClass
{
public:
	static AircraftTrackerClass Instance; // 0x887888

	// The cell the tracker gives an object that is in no list: Remove
	// stores it as the object's last flight cell. The word at 0x887850,
	// set to (0, 0) by the static initializer at 0x412800 and never
	// written again.
	static CellStruct const NoCell;

	// Which of the 400 lists covers `cell`: the column (X divided by a
	// twentieth of MapCoordBounds.Right) plus twenty times the row (Y
	// divided by a twentieth of MapCoordBounds.Bottom), negative
	// coordinates counted as 0 and both clamped to 19.
	int GetVectorIndex(CellStruct cell) const;

	// Enters `entry` in the list of the cell it is over and has it
	// remember that cell (SetLastFlightMapCoords).
	void Add(TechnoClass * entry);

	// Takes `entry` out of the list of the cell it remembers; it then
	// remembers NoCell.
	void Remove(TechnoClass * entry);

	// The next object of CurrentVector, which loses it; null when the
	// vector is empty.
	TechnoClass * Get();

	// Empties every list and CurrentVector, each keeping its capacity.
	void Clear();

	// `entry` has moved from `oldCell` to `newCell`: it remembers the new
	// cell and changes lists when the two cells are covered by different
	// ones.
	void Update(TechnoClass * entry, CellStruct oldCell, CellStruct newCell);

	DynamicVectorClass<TechnoClass *> TrackerVectors[20][20]; // +0x00    [row][column]
	DynamicVectorClass<TechnoClass *> CurrentVector;          // +0x2580  what the last FillCurrentVector gathered
};
