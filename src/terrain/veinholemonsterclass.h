#pragma once

#include "core/basicstructures.h"
#include "object/objectclass.h"
#include "runtime/priorityqueue.h"
#include "runtime/timer.h"


// A veinhole monster (YRpp VeinholeMonsterClass.h): an ObjectClass (0xAC
// bytes; the constructor at 0x74C5B0 calls ObjectClass's, and the vtable
// at 0x7F6510 keeps ObjectClass's slots) followed by the growth logic and
// the animation state, 0x108 bytes in all. The veins a monster has grown
// are a byte map by surface index (ToSurfaceIndex), with a heap of the
// cells that hold a full vein, ordered by closeness to the monster.
// Not converted: the destructor (0x74C9F0), so DestroyAll (0x74EA30),
// DeleteAll (0x74D760) and UpdateAllVeinholes (0x74CDF0), which delete
// monsters, wait; RecalculateSpread (0x74E6B0) is not converted yet (the
// PriorityQueueClass LMost / RMost fields and RulesClass::MaxVeinholeGrowth
// it reads are declared now).
class VeinholeMonsterClass : public ObjectClass
{
public:
	// Slot 30 (+0x78): no layer (-1): the monster is drawn by its own code.
	// gamemd 0x74F330 VeinholeMonsterClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::None; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x74F320 VeinholeMonsterClass::Size() const
	int Size() const override { return 0x108; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Items and Count of the DynamicVectorClass<VeinholeMonsterClass*>
	// VeinholeMonsterClass::Array at 0xB1D290 (MERGE when the vector exists).
	// Every monster: the DynamicVectorClass<VeinholeMonsterClass*> at
	// 0xB1D290 (YRpp VeinholeMonsterClass::Array). ArrayItems and
	// ArrayCount are references into it, kept for the code written
	// against the pair.
	static DynamicVectorClass<VeinholeMonsterClass *> Array;
	static VeinholeMonsterClass **& ArrayItems;  // 0xB1D294
	static int & ArrayCount;                     // 0xB1D2A0

	// Deletes every monster (last first; null entries are skipped) and
	// empties Array, giving its storage back.
	static void DeleteAll();

	// Every monster is updated (slot 23, last first); then every dead one
	// whose vein queue is empty is deleted (DestroyAll's pass).
	static void UpdateAllVeinholes();

	// Deletes every monster that is dead (IsDead) and whose queue of vein
	// cells is empty, last first. The entry is read before it is tested
	// for null in the original; a null entry is skipped here.
	static void DestroyAll();

	// gamemd 0x74F310 VeinholeMonsterClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::VeinholeMonster; }

	// The last monster in the array whose Position is `cell`, or null. A
	// member in YRpp (__fastcall with the cell in ECX); a static here.
	static VeinholeMonsterClass * GetVeinholeMonsterFrom(CellStruct const * cell);

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else. (No class of the chain packs fields of its own yet:
	// MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 34 (+0x88): every monster is of the one terrain type [General]
	// VeinholeTypeClass names (YRpp calls this GetTerrainType).
	ObjectTypeClass * GetType() const override;

	// Slot 91 (+0x16C). MERGE: the monster's body (0x74D5D0) calls
	// ObjectClass's (0x5F5390), which is not converted. The class is made
	// directly by tests and stays concrete, so until then a monster takes
	// no damage: nothing is changed and the answer is Unaffected.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		(void)damage; (void)distance; (void)warhead; (void)attacker;
		(void)ignoreDefenses; (void)preventPassengerEscape; (void)attackingHouse;
		return DamageState::Unaffected;
	}

	// The last monster in the array whose vein map marks `cell`, or null.
	// The map is read at the cell's surface index without a range check,
	// as in the original.
	static VeinholeMonsterClass * GetVeinholeMonsterAt(CellStruct const * cell);

	// Whether a monster may be placed on `cell`: always while a scenario
	// is being set up (ScenarioInit); else no other monster within two
	// cells, the cell above ground level 0, and it and its eight
	// neighbours flat, clear and on the same level.
	static bool IsCellEligibleForVeinHole(CellStruct const & cell);

	// Frees every monster's growth data (heap, nodes, vein map) and the
	// shared map; DeleteVeinholeGrowthData frees the shared map alone.
	static void ClearVeinGrowthData();
	static void DeleteVeinholeGrowthData();

	// The byte map by surface index the growth code shares between the
	// monsters (0xB1D2F0; name by behavior (?)), allocated by
	// InitVeinGrowthData (0x74DE90).
	static unsigned char * SharedVeinMap;

	// YRpp's VeinholeLogic GrowthLogic, flat.
	int NextFreeNodeIndex = 0;                      // +0xAC  nodes handed out of Nodes
	PriorityQueueClass * Queue = nullptr;           // +0xB0  the heap of full vein cells
	PriorityQueueNode * Nodes = nullptr;            // +0xB4  [General] MaxVeinholeGrowth of them
	CDTimerClass VeinTimer;                         // +0xB8
	unsigned char * CellIndexesWithVeins = nullptr; // +0xC4  one byte per surface index

	int CurrentState = 0;                           // +0xC8
	int NextState = 0;                              // +0xCC
	int MonsterFrameIdx = 0;                        // +0xD0
	bool IsAnimationUpToDate = false;               // +0xD4
	CDTimerClass UpdateAnimationFrameTimer;         // +0xD8
	int AnimationUpdatePeriod = 0;                  // +0xE4
	int MonsterFrameIdxChange = 0;                  // +0xE8
	CDTimerClass UpdateStateTimer;                  // +0xEC
	CellStruct Position{};                          // +0xF8  the cell the monster sits on
	int MonsterFrameToDraw = 0;                     // +0xFC
	bool IsDead = false;                            // +0x100
	bool DontPuffGas = false;                       // +0x101
	int VeinCount = 0;                              // +0x104  cells queued by RecalculateSpread
};
