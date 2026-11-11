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
// Not converted: the destructor (0x74C9F0); DestroyAll (0x74EA30),
// DeleteAll (0x74D760) and UpdateAllVeinholes (0x74CDF0) delete monsters
// through the compiler's meanwhile.
class VeinholeMonsterClass : public ObjectClass
{
public:
	// The loading path and the tests: nothing but ObjectClass's
	// construction.
	VeinholeMonsterClass() = default;

	// A monster on `cell`. The fields are set (VeinTimer counts [General]
	// VeinholeGrowthRate frames from now, the other two timers nothing)
	// and the object gets its id; a cell that is not eligible
	// (IsCellEligibleForVeinHole) ends it there, with the object neither
	// listed nor placed. Otherwise it joins Array; outside scenario setup
	// the nine cells around `cell` are dug into a crater (each one level
	// lower, its slope and ramp tile from a fixed 3 x 3 table, the middle
	// flat on tile 0); the animation timer runs 4 frames from now with
	// MonsterFrameIdx -1; the growth data is allocated ([General]
	// MaxVeinholeGrowth nodes, a heap of that capacity, the monster's vein
	// map and - once - the shared one, each one byte per surface index);
	// the object is put on the map at the cell's centre (ObjectClass's
	// Unlimbo) with the Strength of the [General] VeinholeTypeClass type as
	// its health, and entered in TargetIndex.
	explicit VeinholeMonsterClass(CellStruct const * cell);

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

	// Slot 91 (+0x16C): ObjectClass's body, then by its answer: a monster
	// that was hurt and lives (Unchanged, NowYellow, NowRed) goes to state
	// 2 next and holds it for 120 frames (UpdateStateTimer); one that died
	// goes to state 3 next and announces its pointer (not as removed);
	// Unaffected and PostMortem change nothing.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// Gathers the monster's full vein cells afresh: the node count, the
	// heap and VeinCount start over, and every cell of the map (the map's
	// cell iterator) that carries a full vein (overlay 0x7E with a stage
	// above 0x2F) and that this monster's vein map marks gets a node,
	// while nodes are left ([General] MaxVeinholeGrowth): the cell, keyed
	// 1000 less its distance in cells from the monster (the game's square
	// root, truncated), pushed onto the heap (smallest key on top; a full
	// heap takes no more but the node stays used) with LMost and RMost
	// following the highest and lowest node address. VeinCount counts
	// the nodes made. A surface index outside the map's is skipped.
	void RecalculateSpread();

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
