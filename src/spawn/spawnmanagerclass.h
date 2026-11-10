#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"

class AircraftClass;
class AircraftTypeClass;
class TechnoClass;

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
// 0x6B7D50 / 0x6B7D80 / 0x6B7100 / 0x6B7BB0 / 0x6B7C60.
// An AbstractClass (0x24 bytes): the vtable at 0x7F3650 has AbstractClass's
// 24 slots and shares its bodies at slots 0, 1, 2, 4, 7, 9 and 10
// (PointerExpired, 0x410480: nothing). The slots it overrides with
// unconverted code are not declared and answer AbstractClass's bodies
// meanwhile (MERGE): Load 0x6B7F10 (slot 5), Save 0x6B80B0 (slot 6) and
// the destructor 0x6B8140 (slot 8). The constructor (0x6B6C90) is not
// converted either: the implicit one runs AbstractClass's and leaves this
// class's fields alone (the two timers start stopped), so a test
// value-initializes the object.
class SpawnManagerClass : public AbstractClass
{
public:
	// Slot 11 (+0x2C): 65, YRpp AbstractType::SpawnManager.
	// gamemd 0x6B8130 SpawnManagerClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::SpawnManager; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6B8120 SpawnManagerClass::Size() const
	int Size() const override { return 0x74; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 13 (+0x34): the base's words, then the status, the ids of the
	// queued and the current target, what is left on the spawn and the
	// update timer, the node count, the spawn count and the ids of the
	// spawned type and the owner.
	void ComputeCRC(CRCEngine & crc) const override;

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

	// Takes every spawn away (YRpp KillNodes): a docked or reloading one
	// is destroyed (UnInit, slot 62), one taking off leaves the kamikaze
	// list and is destroyed, any other is handed to the kamikaze list
	// with the manager's target and forgotten. Each node becomes Dead and
	// its respawn timer starts now: RegenRate frames when the carrier is
	// dead (no health, or not alive), no time otherwise. Dead nodes are
	// left alone. Goes from the last node to the first.
	void KillNodes();

	// Gives the target up (YRpp ResetTarget): a missile that is still
	// preparing is handed to the kamikaze list with the old target, the
	// list's own timer restarted with 2 frames, and unlinked (see below);
	// then the status returns to 0 and both targets are dropped.
	void ResetTarget();

	// `object` is going away (YRpp UnlinkPointer). The target: dropped,
	// and the whole target reset when no new target waits. The new
	// target: dropped. A spawn (searched from the last node): the node
	// becomes Dead with RegenRate frames on its timer, unless the spawn
	// still has health, is not a kamikaze and the node is no missile
	// (IsSpawnMissile other than 1), which leaves everything alone. The
	// carrier: KillNodes and ResetTarget.
	void UnlinkPointer(AbstractClass * object);

	TechnoClass * Owner;                 // +0x24 the carrier
	AircraftTypeClass * SpawnType;       // +0x28 what it spawns
	int SpawnCount;                      // +0x2C
	int RegenRate;                       // +0x30 frames until a lost spawn is replaced
	int ReloadRate;                      // +0x34
	SpawnControl ** SpawnedNodes_Items;  // +0x3C DynamicVectorClass::Items
	int SpawnedNodes_Count;              // +0x48 DynamicVectorClass::Count
	CDTimerClass UpdateTimer;            // +0x50
	CDTimerClass SpawnTimer;             // +0x5C
	AbstractClass * Target;              // +0x68
	AbstractClass * NewTarget;           // +0x6C
	int Status;                          // +0x70 YRpp SpawnManagerStatus
};
