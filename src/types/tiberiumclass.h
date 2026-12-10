#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

#include "runtime/structures.h"
#include "runtime/timer.h"

class AnimTypeClass;
class OverlayTypeClass;
class PriorityQueueClass;
struct PriorityQueueNode;

// The bookkeeping of one of an ore's two cell processes (spreading and
// growing): a queue of cells, a byte per map cell and a timer. 0x1C bytes.
// Names and offsets from YRpp's TiberiumClass.h (TiberiumLogic).
struct TiberiumLogic
{
	int Count = 0;                                // +0x00
	PriorityQueueClass * Queue = nullptr;         // +0x04
	bool * CellIndexesWithTiberium = nullptr;     // +0x08  one byte per cell, indexed by ToSurfaceIndex
	PriorityQueueNode * Nodes = nullptr;          // +0x0C
	CDTimerClass Timer;                           // +0x10
};

// An ore type ([Tiberiums] in rulesmd.ini): an AbstractTypeClass followed
// by the ore keys; names from YRpp's TiberiumClass.h. The INI constructor
// (0x7216C0) is converted; the member initializers are the default
// constructor's (the loading path, see AbstractTypeClass(), and the
// tests'), not the INI constructor's.
class TiberiumClass : public AbstractTypeClass
{
public:
	TiberiumClass() = default;

	// The INI constructor: AbstractTypeClass's part named `id`, the keys
	// at their defaults (both percentages 0.1), both logic timers started
	// now with nothing left, then the type joins Array (its index the
	// count before) and the invalid-type notification list. No Create_ID.
	explicit TiberiumClass(char const * id);

	// The type leaves the invalid-type notification list and Array, its
	// spread blocks are freed (the spread count kept) and its growth
	// blocks freed as FreeGrowthLogic frees them; then the debris list and
	// AbstractTypeClass's part. A test that attaches blocks of its own
	// nulls them before the type dies.
	~TiberiumClass() override;

	// Slot 25 (+0x64): the type's own section. The INI's section cache is
	// reset, then AbstractTypeClass's keys (false when that fails); then
	// Spread, SpreadPercentage, Growth, GrowthPercentage, Value, Power,
	// Color (a colour scheme's name) and Debris, the fields the defaults.
	// Image (default -1) picks the first overlay: -1 leaves the image
	// fields; 2 is overlay type 27 with 12 frames and images (NumSlopes
	// kept); 3 and 4 are 127 and 147, any other 102, each with 12 frames
	// and images and 8 slopes. True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x7236E0 TiberiumClass::Size() const
	int Size() const override { return 0x128; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 7 (+0x1C), IPersistStream: AbstractClass's answer plus four
	// bytes for each debris animation and four for their count. The sum is
	// added to the low half of `size` only (no carry into the high half).
	long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const override;

	// Slot 5 (+0x14): both cell processes' blocks are freed and the
	// debris list emptied before the read; AbstractClass's part (a
	// failure is answered as it is); the no-init constructor (both timers
	// restarted with nothing left); Image swizzled; the count and the
	// debris types' addresses read unchecked, appended and swizzled; the
	// six block pointers nulled. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (a failure is answered), then
	// the count and each debris type's address, unchecked. 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image). The debris list's words and the
	// block pointers are written but never read back.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13 (+0x34): AbstractTypeClass's part, then the spread and
	// growth rates, the value, power and colour, and the frame and image
	// counts.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 10 (+0x28): `object` has died. It is taken out of the debris
	// list (every entry that is it) and forgotten as the image. `removed`
	// is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// gamemd 0x7236F0 TiberiumClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Tiberium; }

	// Slot 16 (+0x40).
	// gamemd 0x723700 TiberiumClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// (?) Marks `cell` as holding none of any ore: clears its byte in the
	// SpreadLogic.CellIndexesWithTiberium array of every tiberium type
	// (indexed by ToSurfaceIndex). The arrays are not checked for null.
	// A function on the cell in the executable (ECX the CellStruct).
	// Named by behavior.
	static void ClearSpreadCell(CellStruct const & cell);

	// (?) Builds the spreading queue afresh: SpreadLogic's count, queue
	// and cell bytes are emptied (the queue's first Count + 1 node slots
	// are nulled, the bytes of every map cell cleared), then every cell
	// of the map (MapClass's cell iterator) that holds this ore and can
	// spread it (CellClass::CanTiberiumSpread) is queued with key 0 and
	// its byte set. Named by behavior.
	// Quirk kept (it is the queue's insert, inlined): a queue with no room
	// left takes no node, but the node's slot is used up and the cell's
	// byte is set all the same.
	void RebuildSpreadQueue();

	// (?) Queues `cell` for spreading unless it cannot spread or its byte
	// says it is queued already: key = this frame plus 0..49 frames drawn
	// from the scenario's generator (the absolute value of a draw, modulo
	// 50). The queue is built afresh first when fewer than 20 node slots
	// would be left (Count >= SurfaceDataCount() - 20). Named by behavior.
	void RegisterForSpread(CellStruct const * cell);

	// (?) The growth twin of RebuildSpreadQueue: GrowthLogic's count,
	// queue and cell bytes are emptied, then every cell of the map that
	// holds this ore and can grow more of it (CellClass::CanTiberiumGrow)
	// is queued with key 0 and its byte set. The same full-queue quirk.
	// Named by behavior.
	void RebuildGrowthQueue();

	// Queues `cell` for growing when less than 12 units of ore lie on it
	// (CellClass::OverlayData below 11; whether the cell holds ore at all
	// is not asked): key = this frame plus 0..49 frames drawn from the
	// scenario's generator (the absolute value of a draw, modulo 50). The
	// queue is built afresh first when more than SurfaceDataCount() - 10
	// node slots are used. Unlike RegisterForSpread it does not ask
	// whether the cell is queued already. YRpp's name.
	void RegisterForGrowth(CellStruct const * cell);

	// (?) For every ore type (Array): SpreadLogic's
	// blocks are freed and nulled and its count zeroed, as in
	// FreeAllSpreadLogic; then a new queue (Count 0, Capacity
	// SurfaceDataCount(), LMost null, RMost -1, Capacity + 1 node slots
	// nulled), a block of SurfaceDataCount() nodes and one of as many cell
	// bytes, and RebuildSpreadQueue. A failed queue allocation is not
	// checked (the rebuild reads it). Named by behavior.
	static void InitAllSpreadLogic();

	// (?) For every ore type: SpreadLogic's queue has its node slots 0 to
	// Count nulled and its count zeroed, then its slot block and itself are
	// freed; the node block and the cell bytes are freed; each pointer is
	// nulled and the count zeroed. Named by behavior.
	static void FreeAllSpreadLogic();

	// (?) The GrowthLogic twins of the two above (RebuildGrowthQueue in
	// place of RebuildSpreadQueue). Named by behavior.
	static void InitAllGrowthLogic();
	static void FreeAllGrowthLogic();

	// (?) One ore type's SpreadLogic blocks freed and nulled and its count
	// zeroed (the queue's node slots 0 to Count nulled first), as in
	// FreeAllSpreadLogic. Named by behavior.
	void FreeSpreadLogic();
	// (?) The GrowthLogic twin. Named by behavior.
	void FreeGrowthLogic();

	// (?) One ore type's part of InitAllSpreadLogic (0x722770, which holds
	// it in line): SpreadLogic freed as FreeSpreadLogic frees it, made new
	// and RebuildSpreadQueue. Nothing calls it. Named by behavior.
	void InitSpreadLogic();
	// (?) The GrowthLogic twin (0x723260, RebuildGrowthQueue).
	void InitGrowthLogic();

	// (?) A step of spreading (LogicClass::Update through Spread_All):
	// nothing without a queue, with an empty one or with SpreadPercentage
	// not above 0.00001. Otherwise up to n cells spread, n = 1 + |draw| %
	// m (m = the queue's count times SpreadPercentage, truncated, held to
	// 5..25). The queue is built afresh first when its count is above
	// SurfaceDataCount() - 20. Each cell taken off the queue counts the
	// neighbours that could take ore (CellClass::CanTiberiumGerminate with
	// no ore named): none clears its byte; otherwise the cell spreads
	// (CellClass::SpreadTiberium, unforced; its answer is not read), it
	// counts as one of the n and, with more than one such neighbour, is
	// queued again with key 0 and its byte set. Named by behavior.
	void SpreadStep();

	// (?) A step of growing: the GrowthLogic twin with m held to 5..50 and
	// n cells taken off the queue whatever happens to them (rebuilt first
	// when the count is above SurfaceDataCount() - 2n). A cell of this ore
	// grows (CellClass::GrowTiberium, its answer not read); with fewer than
	// 12 units on it after that it is queued again, key = this frame plus
	// the absolute value of a draw's remainder modulo 50, its byte set,
	// and offered for spreading (RegisterForSpread); with 12 its byte is
	// cleared. A cell of another ore or none is dropped with its byte left
	// set. Named by behavior.
	void GrowthStep();

	// (?) For every ore type whose SpreadLogic timer has run out:
	// SpreadStep, then the timer restarted for Spread frames. Nothing
	// while the scenario's TiberiumGrowthEnabled (+0x34A6) is off. Called
	// by LogicClass::Update every frame. Named by behavior.
	static void Spread_All();

	// (?) The growing twin: GrowthStep, then the GrowthLogic timer
	// restarted for Growth frames, times 0.3 when the scenario's
	// TiberiumGrows flag is set (truncated). Named by behavior.
	static void Growth_All();

	// (?) The [Tiberiums] list of `ini`: for each entry with a value (read
	// into 24 bytes), the ore type at the index the entry's key names
	// (atoi), or a new one named by the value when the index is not below
	// the count; then that type reads its section (slot 25). True. Called
	// by RulesClass::Read_File. Named by behavior.
	static bool Read_All(INIClass * ini);

	int ArrayIndex = -1;  // +0x98
	int Spread = 0;                // +0x9C
	double SpreadPercentage = 0.0; // +0xA0
	int Growth = 0;                // +0xA8
	double GrowthPercentage = 0.0; // +0xB0

	// Every ore type (YRpp: TiberiumClass::Array), the
	// DynamicVectorClass<TiberiumClass*> at 0xB0F4E8 (Items +0x4, Count
	// +0x10); the storage code indexes it by Tiberium type.
	static DynamicVectorClass<TiberiumClass *> Array; // 0xB0F4E8

	// (?) Does nothing (a lone ret): the first step of a loaded game's
	// rebuild after the house types (ScenarioClass::Post_Load_Game).
	// Named by its place.
	static void Init_After_Load();

	int Value = 0;  // +0xB8 credits per unit of ore
	int Power = 0;  // +0xBC
	int Color = 0;  // +0xC0
	DynamicVectorClass<AnimTypeClass *> Debris;  // +0xC4  YRpp TypeList (Items +0xC8, Count +0xD4)
	OverlayTypeClass * Image = nullptr;  // +0xE0  the first of the ore's overlay types
	int NumFrames = 0;                   // +0xE4
	int NumImages = 0;                   // +0xE8  overlay types from Image on that are this ore
	int NumSlopes = 0;                   // +0xEC  the slope overlays after them
	TiberiumLogic SpreadLogic;           // +0xF0
	TiberiumLogic GrowthLogic;           // +0x10C
};
