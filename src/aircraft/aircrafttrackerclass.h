#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class CellClass;
struct IStream;
class TechnoClass;

// Keeps track of everything in the air: the map is cut into 20 by 20
// rectangles and each one lists the flying objects last seen over it, so a
// search for aircraft near a cell looks at a few short lists instead of
// every object. 0x2598 bytes; the one instance is at 0x887888. Names from
// YRpp's AircraftTrackerClass.h.
class AircraftTrackerClass
{
public:
	static AircraftTrackerClass Instance; // 0x887888

	AircraftTrackerClass() = default;
	// Every list cleared and given back a block of its old capacity (an
	// empty one), which the members' destructors then free.
	~AircraftTrackerClass();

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

	// Adds to CurrentVector (which is not emptied first) the lists around
	// `cell`: its own, then those on the four straight arms from `range`
	// cells away back toward it (east, north, south, west), then per
	// diagonal as many lists as the shorter of its two arms is long, and
	// when both arms are longer than one list the two lists a knight's move
	// away. A range under 2 counts as 1. Lists the grid's edge folds onto
	// each other are added once per visit.
	void FillCurrentVector(CellClass * cell, int range);

	// (?) Appends every object of list `index` to CurrentVector, in order;
	// an object the vector cannot take is dropped. Named by behavior.
	void AppendList(int index);

	// (?) The index of the list `columns` to the right of and `rows` below
	// list `index`, column and row each clamped to 0..19. Named by
	// behavior; the executable's function does not use its `this`.
	static int NeighborIndex(int index, int columns, int rows);

	// (?) The saved game's part (the game's load code calls it): for each
	// of the 400 lists in memory order a count, then that many 4-byte
	// object ids, appended (an id the list cannot take is lost); then the
	// first `count` items of the list go to the swizzle manager. Quirk
	// kept: those are the ones just read only when the list was empty. A
	// failed read answers its error at once; 0 otherwise. Named by
	// behavior.
	long Load(IStream * stream);
	// (?) The other way: per list its Count and each item's 4-byte id. A
	// failed write answers its error at once; 0 otherwise. Named by
	// behavior.
	long Save(IStream * stream);

	DynamicVectorClass<TechnoClass *> TrackerVectors[20][20]; // +0x00    [row][column]
	DynamicVectorClass<TechnoClass *> CurrentVector;          // +0x2580  what the last FillCurrentVector gathered
};
