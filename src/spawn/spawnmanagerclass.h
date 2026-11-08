#pragma once

#include "runtime/timer.h"

class AbstractClass;
class AircraftClass;

// One spawned aircraft (or missile) of a carrier. Names from YRpp's
// SpawnManagerClass.h.
struct SpawnControl
{
	// YRpp SpawnNodeStatus.
	enum : int
	{
		Idle = 0,       // docked, waiting for a target
		TakeOff = 1,
		Preparing = 2,
		Attacking = 3,
		Returning = 4,
		Reloading = 6,  // docked, reloading
		Dead = 7,       // respawning
	};

	// 0x18 bytes in the executable (32-bit pointers).
	AircraftClass * Unit;    // +0x00
	int Status;              // +0x04
	CDTimerClass SpawnTimer; // +0x08
	int IsSpawnMissile;      // +0x14 BOOL
};

// The aircraft a carrier or missile launcher spawns. Names from YRpp's
// SpawnManagerClass.h; only the fields the converted methods touch are
// declared (the two words of the embedded DynamicVectorClass<SpawnControl*>
// SpawnedNodes at +0x38). Converted from gamemd 0x6B7B90 / 0x6B7D30 /
// 0x6B7D50. CountLaunchingSpawns (0x6B7D80) waits for the ObjectClass and
// TechnoTypeClass fields it reads.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class SpawnManagerClass
{
public:
	// Queues `target` as the next target unless it is the current one.
	void SetTarget(AbstractClass * target);

	// Makes the queued NewTarget the Target and clears it; false when none
	// was queued.
	bool UpdateTarget();

	// Nodes not respawning.
	int CountAliveSpawns() const;

	// Nodes docked (idle or reloading).
	int CountDockedSpawns() const;

	SpawnControl ** SpawnedNodes_Items;  // +0x3C DynamicVectorClass::Items
	int SpawnedNodes_Count;              // +0x48 DynamicVectorClass::Count
	AbstractClass * Target;              // +0x68
	AbstractClass * NewTarget;           // +0x6C
};
