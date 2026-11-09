#pragma once

#include "runtime/timer.h"

struct ClassID;  // types/technotypeclass.h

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
// 0x6B7D50 / 0x6B7D80.
// MERGE: the AbstractClass base (0x24 bytes) and the vtable.
class SpawnManagerClass
{
public:
	// Slot 11 (+0x2C): 65, YRpp AbstractType::SpawnManager. (A plain member
	// like Size below, until the class derives from AbstractClass.)
	// gamemd 0x6B8130 SpawnManagerClass::WhatAmI() const
	int WhatAmI() const { return 0x41; }

	// Slot 12 (+0x30): the object's size in bytes.
	// (Plain members until the class derives from AbstractClass: MERGE as
	// overrides of slots 12 and 3 then.)
	// gamemd 0x6B8120 SpawnManagerClass::Size() const
	int Size() const { return 0x74; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const;

	// Queues `target` as the next target unless it is the current one.
	void SetTarget(AbstractClass * target);

	// Makes the queued NewTarget the Target and clears it; false when none
	// was queued.
	bool UpdateTarget();

	// Nodes not respawning.
	int CountAliveSpawns() const;

	// Nodes docked (idle or reloading).
	int CountDockedSpawns() const;

	// Nodes taking off, plus preparing missiles that are on the map.
	int CountLaunchingSpawns() const;

	SpawnControl ** SpawnedNodes_Items;  // +0x3C DynamicVectorClass::Items
	int SpawnedNodes_Count;              // +0x48 DynamicVectorClass::Count
	AbstractClass * Target;              // +0x68
	AbstractClass * NewTarget;           // +0x6C
};
