#pragma once

#include "core/basicstructures.h"
#include "object/objectclass.h"
#include "runtime/priorityqueue.h"
#include "runtime/timer.h"

class CellClass;
struct SHPStruct;

// A veinhole monster (YRpp VeinholeMonsterClass.h): an ObjectClass (0xAC
// bytes; the constructor at 0x74C5B0 calls ObjectClass's, and the vtable
// at 0x7F6510 keeps ObjectClass's slots) followed by the growth logic and
// the animation state, 0x108 bytes in all. The veins a monster has grown
// are a byte map by surface index (ToSurfaceIndex), with a heap of the
// cells that hold a full vein, ordered by closeness to the monster.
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

	// The loading constructor (YRpp's noinit_t), which LoadVector runs over
	// the object image it read: ObjectClass's, then VeinTimer starts now
	// with no time left, the monster joins Array (the inlined AddItem),
	// and it gets fresh growth data: [General] MaxVeinholeGrowth nodes, an
	// empty heap of that capacity (LMost 0, RMost -1), the shared map if
	// there is none, and its own vein map. Nothing else is set.
	explicit VeinholeMonsterClass(NoInit tag);

	// Every monster from a saved game (`stream`): the monsters there are
	// now are deleted (DeleteAll's body), a fresh shared map is read (the
	// old block is not given back), then for each saved monster: its old
	// address (handed to the swizzle manager), its 0x108-byte image, the
	// loading constructor, its vein map, its nodes, the heap's Count and
	// Capacity and Capacity node indices (entries 0 .. Capacity - 1, each
	// made a node of the new block); then it is entered in TargetIndex.
	// False on the first failed read (true when all went through). A
	// __fastcall static with the stream in ECX; YRpp says HRESULT, but the
	// answer is AL.
	static bool LoadVector(IStream * stream);

	// Writes what LoadVector reads: the count, the shared map, and for
	// each monster its address, its image, its vein map, its nodes and
	// the heap (Count, Capacity, then entries 0 .. Capacity - 1 as node
	// indices: (entry - Nodes) / 8, an empty entry included). False when
	// one of the first five writes fails; a failed write in the heap part
	// moves on to the next monster. A __fastcall static with the stream
	// in ECX (YRpp lists a vector in EDX, which is not read; YRpp says
	// HRESULT, the answer is AL).
	static bool SaveVector(IStream * stream);

	// Not game functions: the monster's own fields in the object image at
	// their offsets (after ObjectClass's; see AbstractClass::Pack_Image).
	// The three growth blocks travel as the low 32 bits of their
	// addresses and are not taken back: LoadVector gives the monster
	// fresh ones.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 8 (+0x20). The veins of the 5 x 5 cells around the monster go
	// (both byte maps cleared; a cell with overlay 0x7E or a veins-type
	// overlay is sent to the radar, its picture redrawn and its overlay
	// cleared); the monster is taken off the map (InLimbo set, IsOnMap
	// cleared) and, while it has health, its pointer announced as
	// removed; the growth data is freed; the monster leaves Array and
	// TargetIndex. Then ObjectClass's destructor.
	~VeinholeMonsterClass() override;

	// Slot 23 (+0x5C): one logic frame: the animation frame steps on
	// when its timer runs out; the state machine (0 idle, 1 something
	// near, 2 hurt: puffs gas, 3 dying: the crater turns to veins); the
	// growth step every [General] VeinholeGrowthRate frames, or, for a
	// dead monster, a shrink step (one to four vein cells removed) every
	// VeinholeShrinkRate frames; finally the next state is entered when
	// the animation reached the state's last frame, or the frame to draw
	// is picked.
	void Update() override;

	// Draws every monster (DrawIt, last first).
	static void DrawAll();

	// Loads the monster's picture for `theater` ("VEINHOLE.<extension>")
	// into Image. A __fastcall static with the theater in ECX.
	static void TheaterInit(int theater);

	// Draws a live monster: frame MonsterFrameToDraw (0 under fog) of
	// Image at the cell's centre, lifted by its level, entered in the
	// view's selectable objects first. A dead one is not drawn.
	void DrawIt();

	// The growth step: while there is room for nodes ([General]
	// MaxVeinholeGrowth less 40, VeinCount at most that less 100) and
	// veins may grow (the scenario's VeinGrowthEnabled), one to five
	// cells are taken off the heap; a cell without a full vein grows
	// veins; a full vein offers its four side neighbours (on the usable
	// area, at most one level apart, where veins may grow, not yet
	// claimed in the shared map) as new nodes, due a random 1 to 50
	// "turns" from now.
	void UpdateGrowth();

	// (?) The shrink step of a dead monster: one to four cells are taken
	// off the heap and their veins removed (RemoveFrom). Named by
	// behavior; no caller converted.
	void ShrinkStep();

	// Rebuilds every monster's growth data. With `reset` each monster's
	// data and the shared map are freed and allocated afresh (as the
	// constructor does); the shared map is made if missing. Then every
	// cell's Veinhole flag is cleared, the shared map zeroed, each
	// monster gathers its cells (a dead one RecalculateSpread, a live
	// one RecalculateCellVector), and every veins cell no monster claims
	// loses its overlay. A __fastcall static with the flag in CL.
	static void InitVeinGrowthData(bool reset);

	// (?) Frees the monster's growth data: the heap (emptied first), the
	// nodes, the vein map; NextFreeNodeIndex 0. Named by behavior.
	void FreeGrowthData();

	// Gathers the monster's vein cells by flooding out from the 5 x 5
	// cells around it: every veins cell reached is marked (the Veinhole
	// cell flag, both byte maps) and counted; a cell where veins may
	// still grow gets a node (key 0) while nodes are left. YRpp:
	// Func_74E1C0_RecalculateCellVector.
	void RecalculateCellVector();

	// The monster dies into veins: its cell and four side neighbours
	// become veins (the corners lose their overlay), the 5 x 5 cells
	// around grow veins, the spread is gathered again
	// (RecalculateSpread), the zones around the cell worked out again,
	// and IsDead set.
	void Recalculate();

	// The monster gives up the veins on `cell` (a full vein, overlay 0x7E
	// with frame 0x30 or more; anything else is left alone): its veins
	// go (CellClass::RemoveVeins) and VeinCount drops; each side
	// neighbour left without an overlay is cleared from both byte maps
	// and, if it held a vein edge before, is taken off the heap of a
	// live monster; the cell itself, if it still has an overlay, becomes
	// a new node of a live monster, due a random 1 to 50 "turns" from
	// now, or, without one, is cleared from both byte maps.
	void RemoveFrom(CellClass * cell);

	// The monster's picture (0xB1D2EC), loaded by TheaterInit.
	static SHPStruct * Image;

	// Slot 30 (+0x78): no layer (-1): the monster is drawn by its own code.
	// gamemd 0x74F330 VeinholeMonsterClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::None; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x74F320 VeinholeMonsterClass::Size() const
	int Size() const override { return 0x108; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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
	// nothing else (the image is Pack_Image's).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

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
