#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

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
	AircraftClass * Unit = nullptr; // +0x00
	int Status = 0;                 // +0x04
	CDTimerClass SpawnTimer;        // +0x08
	int IsSpawnMissile = 0;         // +0x14 BOOL
};

// The aircraft a carrier or missile launcher spawns. Names from YRpp's
// SpawnManagerClass.h; only the fields the converted methods touch are
// declared (the two words of the embedded DynamicVectorClass<SpawnControl*>
// SpawnedNodes at +0x38). Converted from gamemd 0x6B7B90 / 0x6B7D30 /
// 0x6B7D50 / 0x6B7D80 / 0x6B7100 / 0x6B7BB0 / 0x6B7C60.
// An AbstractClass (0x24 bytes): the vtable at 0x7F3650 has AbstractClass's
// 24 slots and shares its bodies at slots 0, 1, 2, 4, 7, 9 and 10
// (PointerExpired, 0x410480: nothing); every slot of its own is converted
// (Load, Save, the destructor, CRC, Update). The default constructor is
// the tests' (no Array entry, the two timers stopped), so a test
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
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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

	// The loading path and the tests: everything zero, no nodes, not in
	// Array.
	SpawnManagerClass() = default;

	// The spawns of `owner`: up to `spawnCount` nodes, each with a new
	// object of `spawnType` made for the owner's house (type slot 35), put
	// in limbo and told who spawned it; IsSpawnMissile is 1 for the type
	// of one of the three rockets of the rules (V3Rocket, DMisl, CMisl).
	// Quirk kept: a node whose object could not be made is not listed
	// (and not freed). The update timer starts at 20 frames; the manager
	// joins Array.
	SpawnManagerClass(TechnoClass * owner, AircraftTypeClass * spawnType, int spawnCount, int regenRate, int reloadRate);

	// Slot 8 (+0x20): during a game the spawns are killed (KillNodes);
	// then the nodes are freed (last first), the vector is emptied and the
	// manager leaves Array.
	~SpawnManagerClass() override;

	// The class factory's object (TClassFactory<SpawnManagerClass>'s
	// CreateInstance, 0x6C0A10, makes it before Load): no owner, type or
	// nodes, both timers started now with no time, appended to Array. A
	// constructor of its own here (the factory, locomotion/classfactory,
	// asks for it by this tag) so the default one stays the tests'.
	struct Registered {};
	explicit SpawnManagerClass(Registered);

	// (?) 0x6B6FA0, YRpp's noinit_t constructor run over an object the C++
	// default constructor made (AbstractClass's no-init part, 0x4101C0):
	// the node vector made new and empty (no storage, a step of 10; the
	// executable drops the old Items pointer, here the vector frees it)
	// and both timers started now with nothing left. Not added to Array;
	// nothing else changes. No caller in the executable.
	void ConstructLoading();

	// Slot 23 (+0x5C), YRpp's AI: every 10 frames each node's spawn moves
	// on through its states (launched from the carrier at its FLH when a
	// target waits, attacking, returning, landing and reloading, made
	// anew once its respawn time is up), then the manager's own state
	// (0 waiting for a target in range, 1 launching, 2 attacking) moves
	// on.
	void Update() override;

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: the base's image, the
	// node count and each node's 0x18 bytes; Load makes the nodes anew and
	// has every spawn, the owner, the spawn type and both targets
	// swizzled.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the saved-game image (AbstractClass).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every spawn manager: the vector at 0xB0B880 (the generated
	// SpawnManagerClass_Array of game/initialvalues.h).
	static DynamicVectorClass<SpawnManagerClass *> & Array; // 0xB0B880

	TechnoClass * Owner = nullptr;                 // +0x24 the carrier
	AircraftTypeClass * SpawnType = nullptr;       // +0x28 what it spawns
	int SpawnCount = 0;                            // +0x2C
	int RegenRate = 0;                             // +0x30 frames until a lost spawn is replaced
	int ReloadRate = 0;                            // +0x34
	DynamicVectorClass<SpawnControl *> SpawnedNodes; // +0x38  (Items at +0x3C, Count at +0x48)
	CDTimerClass UpdateTimer;                      // +0x50
	CDTimerClass SpawnTimer;                       // +0x5C
	AbstractClass * Target = nullptr;              // +0x68
	AbstractClass * NewTarget = nullptr;           // +0x6C
	int Status = 0;                                // +0x70 YRpp SpawnManagerStatus
};
