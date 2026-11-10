#pragma once

#include "core/basicstructures.h"

class BeaconClass;

// The map beacons players place, three per house (YRpp
// BeaconManagerClass.h). One instance, at 0x89C3B0. Only the two
// bookkeeping functions, the constructor and the destructor are converted
// (MERGE: LoadArt, Draw, PlaceBeacon, DeleteBeacon, DrawRadar).
class BeaconManagerClass
{
public:
	// No beacons, no count, no radar animation period. The original leaves
	// the other size fields as the memory held them (zero for the static
	// instance); the default member initializers zero them here.
	BeaconManagerClass();

	// Frees the beacons like Reset.
	~BeaconManagerClass();

	// Frees every beacon (raw, as the original: no BeaconClass destructor
	// runs) once any was allocated.
	void Reset();

	// Whether the house has a free beacon slot. The house index is not
	// checked against the eight rows.
	bool CanPlaceBeacon(int houseIndex) const;

	// Clears flag 2 of every beacon (MapClass::UnselectAll calls it, so
	// the flag marks a selected beacon); nothing before any beacon was
	// allocated. Named by behavior.
	void DeselectAll();

	// The first beacon (house by house) less than 128 leptons from the
	// point, or null. Named by behavior.
	BeaconClass * BeaconAt(int x, int y, int z) const;

	// The first beacon with flag 2 (selected) that belongs to house
	// `houseIndex`, or with -1 to any house; null when there is none.
	// Named by behavior.
	BeaconClass * SelectedBeacon(int houseIndex) const;

	BeaconClass * Beacons[8][3] = {};  // +0x00
	int AllocatedCount = 0;            // +0x60
	Point2D BeaconSize{};              // +0x64
	int BeaconFrameCount = 0;          // +0x6C
	Point2D RadarBeaconSize{};         // +0x70
	int RadarBeaconFrameCount = 0;     // +0x78
	int RadarBeaconAnimPeriod = 0;     // +0x7C

	static BeaconManagerClass Instance; // 0x89C3B0
};
