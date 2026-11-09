#pragma once

#include "core/basicstructures.h"
#include "runtime/randomizer.h"

// The current scenario. Only the fields the converted functions touch are
// declared; names from YRpp's ScenarioClass.h. Converted methods: gamemd
// 0x68BCC0 / 0x68BD80.
class ScenarioClass
{
public:
	static int const WaypointCount = 702;

	// The one scenario; YRpp's ScenarioClass::Instance.
	static ScenarioClass * Instance;  // 0xA8B230

	// Copies waypoint `index` to `dest`. The index is not checked.
	void GetWaypointCoords(CellStruct * dest, int index) const;

	// True when `index` is in range and the waypoint is not the "no waypoint"
	// cell.
	bool IsDefinedWaypoint(int index) const;

	// The scenario's random number generator (trigger delays, ...). Seeded
	// here with 0 only so the class stays default-constructible; the
	// constructor that seeds it is not converted yet.
	Randomizer Random{0u};                // +0x218
	int Difficulty1 = 0;                  // +0x60C  YRpp's name: the difficulty the triggers are filtered by (0 easy, 1 normal, 2 hard)
	CellStruct Waypoints[WaypointCount];  // +0x632
	int TechLevel = 0;                    // +0x1254  the campaign mission's number, which themes are gated by
	int Theater = 0;                      // +0x1258  YRpp TheaterType: 0 temperate, 1 snow, 2 urban, 3 desert, 4 new urban, 5 lunar
	bool TrainCrate = false;              // +0x34A5
	bool TiberiumGrowthEnabled = false;   // +0x34A6
	bool VeinGrowthEnabled = false;       // +0x34A7
	bool IceGrowthEnabled = false;        // +0x34A8
};

// (?) The cell a waypoint holds when it is not set: a zero-initialized global
// at 0xB05458 that nothing in the pseudocode writes, so it stays (0, 0).
// Named by behavior.
extern CellStruct UndefinedWaypointCell;
