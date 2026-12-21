#include "types/tiberiumclass.h"

#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "map/mapclass.h"

#include "saveload/classids.h"
#include "types/technotypeclass.h"

// gamemd 0x721640 TiberiumClass::Array initializer (?)
// gamemd 0x721680 TiberiumClass::Array exit routine (?)
DynamicVectorClass<TiberiumClass *> TiberiumClass::Array; // 0xB0F4E8

#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"

// gamemd 0x7216C0 TiberiumClass::TiberiumClass(char const *)
// The stores in the executable's order (the debris list built in place
// through VectorClass's constructor 0x525680 with no items, emptied
// through its slot 3 after the append).
TiberiumClass::TiberiumClass(char const * id)
	: AbstractTypeClass(id) // 0x410800
{
	SpreadPercentage = 0.1; // +0xA0  0x3FB999999999999A
	GrowthPercentage = 0.1; // +0xB0
	ArrayIndex = -1;        // +0x98
	Spread = 0;             // +0x9C
	Growth = 0;             // +0xA8
	Value = 0;              // +0xB8
	Power = 0;              // +0xBC
	Color = 0;              // +0xC0
	Image = nullptr;        // +0xE0
	NumFrames = 0;          // +0xE4
	NumImages = 0;          // +0xE8
	NumSlopes = 0;          // +0xEC
	SpreadLogic.Count = 0;                          // +0xF0
	SpreadLogic.Queue = nullptr;                    // +0xF4
	SpreadLogic.CellIndexesWithTiberium = nullptr;  // +0xF8
	SpreadLogic.Nodes = nullptr;                    // +0xFC
	SpreadLogic.Timer.StartTime = Unsorted::CurrentFrame; // +0x100  0xA8ED84
	SpreadLogic.Timer.TimeLeft = 0;                 // +0x108
	GrowthLogic.Count = 0;                          // +0x10C
	GrowthLogic.Queue = nullptr;                    // +0x110
	GrowthLogic.CellIndexesWithTiberium = nullptr;  // +0x114
	GrowthLogic.Nodes = nullptr;                    // +0x118
	GrowthLogic.Timer.TimeLeft = 0;                 // +0x124
	GrowthLogic.Timer.StartTime = Unsorted::CurrentFrame; // +0x11C
	// The index is the count before the append, kept when the append
	// fails (DynamicVectorClass::AddItem inlined, growth through slot 2).
	ArrayIndex = Array.Count; // 0xB0F4F8
	TiberiumClass * const self = this;
	Array.AddItem(self);
	Debris.Clear(); // +0xC4, slot 3
	AbstractClass * const listener = this;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener); // 0xB0F670
}

// gamemd 0x721DC0 TiberiumClass::ComputeCRC(CRCEngine &) const
void TiberiumClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Spread);    // +0x9C
	crc(Growth);    // +0xA8
	crc(Value);     // +0xB8
	crc(Power);     // +0xBC
	crc(Color);     // +0xC0
	crc(NumFrames); // +0xE4
	crc(NumImages); // +0xE8
}

// gamemd 0x721E40 TiberiumClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TiberiumClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xC53DD373, 0x11D2151E, 0x60007581, 0xB55B0508.
	*id = ClassIds::Tiberium;
	return 0;
}

// gamemd 0x7220A0 TiberiumClass::GetSizeMax(ULARGE_INTEGER *) const
long OPENYR_SYSTEM_CALL TiberiumClass::GetSizeMax(unsigned long long * size) const
{
	long const result = AbstractClass::GetSizeMax(size);
	// The answer is a 32-bit HRESULT: negative (E_POINTER) leaves `size`
	// alone.
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// Only the low dword is added to (add [esi], ecx): quirk kept.
	unsigned const low = static_cast<unsigned>(*size) + static_cast<unsigned>(Debris.Count) * 4u + 4u;
	*size = (*size & 0xFFFFFFFF00000000ull) | low;
	return 0;
}

// gamemd 0x722140 TiberiumClass::PointerExpired(AbstractClass *, bool)
void TiberiumClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// From the last entry down; DynamicVectorClass::RemoveItem inlined.
	for (int i = Debris.Count - 1; i >= 0; --i) {
		if (reinterpret_cast<AbstractClass *>(Debris.Items[i]) == object) {
			Debris.RemoveItem(i);
		}
	}
	if (reinterpret_cast<AbstractClass *>(Image) == object) {
		Image = nullptr;
	}
}

// gamemd 0x722AB0 TiberiumClass::ClearSpreadCell(CellStruct const &) (?)
void TiberiumClass::ClearSpreadCell(CellStruct const & cell)
{
	int const index = ToSurfaceIndex(cell);
	// The count is read again after every store, as in the original.
	for (int i = 0; i < Array.Count; ++i) {
		Array.Items[i]->SpreadLogic.CellIndexesWithTiberium[index] = false;
	}
}

// The vector functions the executable holds for TiberiumClass *: byte for byte the
// template bodies of runtime/vectorclass.h (each compared with the
// instantiation the template was converted from).
// gamemd 0x7239F0 VectorClass<TiberiumClass *>::~VectorClass() (deleting)
// gamemd 0x723A40 DynamicVectorClass<TiberiumClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TiberiumClass *>::~VectorClass();
// gamemd 0x723790 VectorClass<TiberiumClass *>::operator==(VectorClass<TiberiumClass *> const &) const
template bool VectorClass<TiberiumClass *>::operator==(VectorClass<TiberiumClass *> const &) const;
// gamemd 0x7237D0 VectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *)
template bool VectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *);
// gamemd 0x723910 DynamicVectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *)
template bool DynamicVectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *);
// gamemd 0x723880 VectorClass<TiberiumClass *>::Clear()
template void VectorClass<TiberiumClass *>::Clear();
// gamemd 0x723730 DynamicVectorClass<TiberiumClass *>::Clear()
template void DynamicVectorClass<TiberiumClass *>::Clear();
// gamemd 0x7238B0 VectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const
template int VectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const;
// gamemd 0x7239C0 DynamicVectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const
template int DynamicVectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const;
// gamemd 0x7238F0 VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const
// gamemd 0x723760 VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const;
// gamemd 0x723780 VectorClass<TiberiumClass *>::GetItem(int) const
template TiberiumClass * VectorClass<TiberiumClass *>::GetItem(int) const;

#include "cell/cellclass.h"
#include "game/globals.h"
#include "runtime/fpu.h"
#include "runtime/priorityqueue.h"
#include "scenario/scenarioclass.h"

#include <cstddef>
#include <cstdint>
#include <new>

namespace {

// A queue node's first word holds the cell (the four bytes of a
// CellStruct).
int CellWord(CellStruct const & cell)
{
	return static_cast<int>(static_cast<unsigned short>(cell.X)
		| static_cast<unsigned>(static_cast<unsigned short>(cell.Y)) << 16);
}

// The priority queue's insert, inlined in each of the functions below:
// the node rises while its parent's key is larger (an unordered compare
// stops the climb); LMost / RMost follow the highest and lowest node
// address. A full queue (Count + 1 not below Capacity, unsigned) takes
// nothing.
void QueueInsert(PriorityQueueClass * queue, PriorityQueueNode * node)
{
	float const key = node->Key;
	unsigned index = static_cast<unsigned>(queue->Count) + 1;
	if (index >= static_cast<unsigned>(queue->Capacity)) {
		return;
	}
	while (index > 1) {
		PriorityQueueNode * const parent = queue->Nodes[index >> 1];
		if (!(parent->Key > key)) {
			break;
		}
		queue->Nodes[index] = parent;
		index >>= 1;
	}
	queue->Nodes[index] = node;
	++queue->Count;
	if (queue->LMost < node) {
		queue->LMost = node;
	}
	if (node < queue->RMost) {
		queue->RMost = node;
	}
}

// The first half of both rebuilds: the count, the queue's node slots 0
// to Count inclusive, the queue's count and every map cell's byte.
void EmptyLogic(TiberiumLogic & logic)
{
	logic.Count = 0;
	PriorityQueueClass * const queue = logic.Queue;
	for (int i = 0; i <= queue->Count; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Count = 0;
	for (int i = SurfaceDataCount() - 1; i >= 0; --i) {
		logic.CellIndexesWithTiberium[i] = false;
	}
}

} // namespace

// gamemd 0x7228B0 TiberiumClass::RebuildSpreadQueue() (?)
void TiberiumClass::RebuildSpreadQueue()
{
	EmptyLogic(SpreadLogic); // +0xF0
	MapClass::Instance.CellIteratorReset();
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr;
		cell = MapClass::Instance.CellIteratorNext()) {
		if (cell->GetContainedTiberiumIndex() == ArrayIndex && cell->CanTiberiumSpread()) {
			PriorityQueueNode * const node = &SpreadLogic.Nodes[SpreadLogic.Count];
			node->Unknown00 = CellWord(cell->MapCoords); // +0x24
			node->Key = 0.0f;
			++SpreadLogic.Count;
			QueueInsert(SpreadLogic.Queue, node);
			SpreadLogic.CellIndexesWithTiberium[ToSurfaceIndex(cell->MapCoords)] = true;
		}
	}
}

// gamemd 0x722AF0 TiberiumClass::RegisterForSpread(CellStruct const *) (?)
void TiberiumClass::RegisterForSpread(CellStruct const * cell)
{
	int const index = ToSurfaceIndex(*cell);
	if (!MapClass::Instance.GetCellAt(*cell)->CanTiberiumSpread() || SpreadLogic.CellIndexesWithTiberium[index]) {
		return;
	}
	if (SpreadLogic.Count >= SurfaceDataCount() - 20) {
		RebuildSpreadQueue();
	}
	PriorityQueueNode * const node = &SpreadLogic.Nodes[SpreadLogic.Count];
	node->Unknown00 = CellWord(*cell);
	// cdq / xor / sub: the absolute value (the most negative draw stays
	// negative, and its remainder with it), then idiv 50.
	int draw = ScenarioClass::Instance->Random.Random(); // +0x218
	int const sign = draw >> 31;
	draw = static_cast<int>((static_cast<unsigned>(draw) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
	node->Key = static_cast<float>(draw % 50 + Unsorted::CurrentFrame);
	++SpreadLogic.Count;
	QueueInsert(SpreadLogic.Queue, node);
	// The index is worked out a second time.
	SpreadLogic.CellIndexesWithTiberium[ToSurfaceIndex(*cell)] = true;
}

// gamemd 0x7233A0 TiberiumClass::RebuildGrowthQueue() (?)
void TiberiumClass::RebuildGrowthQueue()
{
	EmptyLogic(GrowthLogic); // +0x10C
	MapClass::Instance.CellIteratorReset();
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr;
		cell = MapClass::Instance.CellIteratorNext()) {
		if (cell->GetContainedTiberiumIndex() == ArrayIndex && cell->CanTiberiumGrow()) {
			PriorityQueueNode * const node = &GrowthLogic.Nodes[GrowthLogic.Count];
			node->Unknown00 = CellWord(cell->MapCoords); // +0x24
			node->Key = 0.0f;
			++GrowthLogic.Count;
			QueueInsert(GrowthLogic.Queue, node);
			GrowthLogic.CellIndexesWithTiberium[ToSurfaceIndex(cell->MapCoords)] = true;
		}
	}
}

// gamemd 0x7235A0 TiberiumClass::RegisterForGrowth(CellStruct const *)
void TiberiumClass::RegisterForGrowth(CellStruct const * cell)
{
	int const index = ToSurfaceIndex(*cell);
	if (MapClass::Instance.GetCellAt(*cell)->OverlayData >= 11) { // +0x11E
		return;
	}
	if (SurfaceDataCount() - 10 < GrowthLogic.Count) {
		RebuildGrowthQueue();
	}
	PriorityQueueNode * const node = &GrowthLogic.Nodes[GrowthLogic.Count];
	node->Unknown00 = CellWord(*cell);
	// cdq / xor / sub: the absolute value (the most negative draw stays
	// negative, and its remainder with it), then idiv 50; fild, fstp
	// DWORD.
	int draw = ScenarioClass::Instance->Random.Random(); // +0x218
	int const sign = draw >> 31;
	draw = static_cast<int>((static_cast<unsigned>(draw) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
	node->Key = FPU::Chop_To_Float(static_cast<double>(draw % 50 + Unsorted::CurrentFrame));
	++GrowthLogic.Count;
	QueueInsert(GrowthLogic.Queue, node);
	GrowthLogic.CellIndexesWithTiberium[index] = true;
}

namespace {

// The freeing half shared by the four functions below (inlined in each):
// the queue's node slots 0 to Count nulled (its slot block not checked for
// null) and its count zeroed, the queue deleted (its deleting destructor
// 0x5AC340 with 1: the slot block, then the queue); then the node block
// (+0x0C) and the cell bytes (+0x08); the count (+0x00) last.
void FreeLogic(TiberiumLogic & logic)
{
	if (PriorityQueueClass * const queue = logic.Queue; queue != nullptr) {
		for (int i = 0; i <= queue->Count; ++i) {
			queue->Nodes[i] = nullptr;
		}
		queue->Count = 0;
		delete queue; // 0x5AC340
		logic.Queue = nullptr;
	}
	if (logic.Nodes != nullptr) {
		::operator delete(logic.Nodes);
		logic.Nodes = nullptr;
	}
	if (logic.CellIndexesWithTiberium != nullptr) {
		::operator delete(logic.CellIndexesWithTiberium);
		logic.CellIndexesWithTiberium = nullptr;
	}
	logic.Count = 0;
}

// The allocating half: the node block (SurfaceDataCount() eight-byte
// nodes), the cell bytes (raw; the rebuild clears them), then the queue
// (0x14 bytes): Count 0, Capacity SurfaceDataCount(), LMost null, RMost
// -1 and a block of Capacity + 1 slots, all nulled.
void AllocateLogic(TiberiumLogic & logic)
{
	logic.Nodes = static_cast<PriorityQueueNode *>(::operator new(
		static_cast<std::size_t>(SurfaceDataCount()) * sizeof(PriorityQueueNode), std::nothrow));
	logic.CellIndexesWithTiberium = static_cast<bool *>(::operator new(
		static_cast<std::size_t>(SurfaceDataCount()), std::nothrow));
	PriorityQueueClass * const queue = new (std::nothrow) PriorityQueueClass;
	if (queue != nullptr) {
		int const capacity = SurfaceDataCount();
		queue->LMost = nullptr;
		queue->RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0}); // 0xFFFFFFFF
		queue->Count = 0;
		queue->Capacity = capacity;
		queue->Nodes = static_cast<PriorityQueueNode **>(::operator new(
			static_cast<std::size_t>(capacity) * sizeof(PriorityQueueNode *) + sizeof(PriorityQueueNode *), std::nothrow));
		for (int i = 0; i <= queue->Capacity; ++i) {
			queue->Nodes[i] = nullptr;
		}
	}
	logic.Queue = queue;
}

} // namespace

// gamemd 0x722770 TiberiumClass::InitSpreadLogic() (?)
void TiberiumClass::InitSpreadLogic()
{
	FreeLogic(SpreadLogic); // +0xF0
	AllocateLogic(SpreadLogic);
	RebuildSpreadQueue(); // 0x7228B0
}

// gamemd 0x723260 TiberiumClass::InitGrowthLogic() (?)
void TiberiumClass::InitGrowthLogic()
{
	FreeLogic(GrowthLogic); // +0x10C
	AllocateLogic(GrowthLogic);
	RebuildGrowthQueue(); // 0x7233A0
}

// gamemd 0x722240 TiberiumClass::InitAllSpreadLogic() (?)
void TiberiumClass::InitAllSpreadLogic()
{
	for (int i = 0; i < Array.Count; ++i) { // 0xB0F4F8
		Array.Items[i]->InitSpreadLogic(); // 0xB0F4EC; inlined: 0x722770
	}
}

// gamemd 0x722390 TiberiumClass::FreeAllSpreadLogic() (?)
void TiberiumClass::FreeAllSpreadLogic()
{
	for (int i = 0; i < Array.Count; ++i) {
		FreeLogic(Array.Items[i]->SpreadLogic); // +0xF0
	}
}

// gamemd 0x722D00 TiberiumClass::InitAllGrowthLogic() (?)
void TiberiumClass::InitAllGrowthLogic()
{
	for (int i = 0; i < Array.Count; ++i) {
		Array.Items[i]->InitGrowthLogic(); // inlined: 0x723260
	}
}

// gamemd 0x722E50 TiberiumClass::FreeAllGrowthLogic() (?)
void TiberiumClass::FreeAllGrowthLogic()
{
	for (int i = 0; i < Array.Count; ++i) {
		FreeLogic(Array.Items[i]->GrowthLogic); // +0x10C
	}
}

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x721E80 TiberiumClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TiberiumClass::Load(IStream * stream)
{
	// Before anything is read: both cell processes' blocks are freed and
	// nulled and their counts zeroed (the freeing half inlined twice), and
	// the debris list is emptied (its slot 3).
	FreeLogic(SpreadLogic); // +0xF0
	FreeLogic(GrowthLogic); // +0x10C
	Debris.Clear();         // +0xC4
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place: AbstractTypeClass's (0x410960),
	// the debris list's (DynamicVectorClass 0x525250 with no items), both
	// logic timers restarted with nothing left (CDTimerClass::Start(0),
	// 0x46B640), the vtables.
	AbstractTypeClass::ConstructNoInit();
	Debris.Clear();
	Debris.IsInitialized = true;   // +0xD0
	Debris.CapacityIncrement = 10; // +0xD8
	SpreadLogic.Timer.Start(0);    // +0x100
	GrowthLogic.Timer.Start(0);    // +0x11C
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Image)); // +0xE0; 0x6CF240
	// Then the TypeList constructor (0x67A470) over the debris list once
	// more: it is empty already.
	// The count goes through the this argument's stack slot and each
	// address through the stream argument's; neither read is checked.
	// A failed read leaves the slot as it was: at first the object's (or
	// the stream's) address, so a failed count read loops that many times.
	// Modelling: the addresses' low 32 bits (the executable's are 32-bit).
	int count = static_cast<int>(reinterpret_cast<std::uintptr_t>(this));
	unsigned id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(stream));
	if constexpr (Fixes::Enabled) {
		// FIX TiberiumLoadStaleWords: the executable reads the debris
		// count and addresses into its argument slots, so a failed read
		// leaves the object's or the stream's address there (a failed
		// count read loops that many times); this starts both at 0.
		count = 0;
		id = 0;
	}
	stream->Read(&count, 4, nullptr); // slot +0x0C
	for (int i = 0; i < count; ++i) {
		stream->Read(&id, 4, nullptr);
		AnimTypeClass * const debris = TriggerImage::FromId<AnimTypeClass>(id);
		Debris.AddItem(debris); // 0x5253B0
	}
	for (int i = 0; i < Debris.Count; ++i) { // +0xD4, read again each step
		swizzle.Swizzle(reinterpret_cast<void **>(&Debris.Items[i])); // +0xC8
	}
	// The image's block pointers are the saving game's: all six are
	// nulled (the counts keep the image's values).
	GrowthLogic.Queue = nullptr;                   // +0x110
	GrowthLogic.CellIndexesWithTiberium = nullptr; // +0x114
	GrowthLogic.Nodes = nullptr;                   // +0x118
	SpreadLogic.Queue = nullptr;                   // +0xF4
	SpreadLogic.CellIndexesWithTiberium = nullptr; // +0xF8
	SpreadLogic.Nodes = nullptr;                   // +0xFC
	return 0;
}

// gamemd 0x7220D0 TiberiumClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TiberiumClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The count goes through the clearDirty argument's stack slot and the
	// loop runs to what that slot holds; the writes are not checked.
	int const count = Debris.Count; // +0xD4
	stream->Write(&count, 4, nullptr);
	for (int i = 0; i < count; ++i) {
		unsigned const id = TriggerImage::IdOf(Debris.Items[i]); // +0xC8, the address cut to 32 bits
		stream->Write(&id, 4, nullptr);
	}
	return 0;
}

namespace {

void Pack_Logic(unsigned char * image, int at, TiberiumLogic const & logic)
{
	using namespace TriggerImage;
	Put32(image, at + 0x00, static_cast<unsigned>(logic.Count));
	Put32(image, at + 0x04, IdOf(logic.Queue));
	Put32(image, at + 0x08, IdOf(logic.CellIndexesWithTiberium));
	Put32(image, at + 0x0C, IdOf(logic.Nodes));
	Put32(image, at + 0x10, static_cast<unsigned>(logic.Timer.StartTime));
	Put32(image, at + 0x14, static_cast<unsigned>(logic.Timer.Clock));
	Put32(image, at + 0x18, static_cast<unsigned>(logic.Timer.TimeLeft));
}

// The blocks are not taken back (Load frees what the object held before
// the read and nulls the pointers after it).
void Unpack_Logic(unsigned char const * image, int at, TiberiumLogic & logic)
{
	using namespace TriggerImage;
	logic.Count = static_cast<int>(Get32(image, at + 0x00));
	logic.Timer.StartTime = static_cast<int>(Get32(image, at + 0x10));
	logic.Timer.Clock = static_cast<int>(Get32(image, at + 0x14));
	logic.Timer.TimeLeft = static_cast<int>(Get32(image, at + 0x18));
}

} // namespace

void TiberiumClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	if (Size() < 0x128) {
		return;
	}
	Put32(image, 0x98, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x9C, static_cast<unsigned>(Spread));
	std::memcpy(image + 0xA0, &SpreadPercentage, 8);
	Put32(image, 0xA8, static_cast<unsigned>(Growth));
	std::memcpy(image + 0xB0, &GrowthPercentage, 8);
	Put32(image, 0xB8, static_cast<unsigned>(Value));
	Put32(image, 0xBC, static_cast<unsigned>(Power));
	Put32(image, 0xC0, static_cast<unsigned>(Color));
	// The debris list's words (its vtable at +0xC4 stays zero).
	Put32(image, 0xC8, IdOf(Debris.Items));
	Put32(image, 0xCC, static_cast<unsigned>(Debris.Capacity));
	image[0xD0] = Debris.IsInitialized ? 1 : 0;
	image[0xD1] = Debris.IsAllocated ? 1 : 0;
	Put32(image, 0xD4, static_cast<unsigned>(Debris.Count));
	Put32(image, 0xD8, static_cast<unsigned>(Debris.CapacityIncrement));
	Put32(image, 0xE0, IdOf(Image));
	Put32(image, 0xE4, static_cast<unsigned>(NumFrames));
	Put32(image, 0xE8, static_cast<unsigned>(NumImages));
	Put32(image, 0xEC, static_cast<unsigned>(NumSlopes));
	Pack_Logic(image, 0xF0, SpreadLogic);
	Pack_Logic(image, 0x10C, GrowthLogic);
}

void TiberiumClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	if (Size() < 0x128) {
		return;
	}
	ArrayIndex = static_cast<int>(Get32(image, 0x98));
	Spread = static_cast<int>(Get32(image, 0x9C));
	std::memcpy(&SpreadPercentage, image + 0xA0, 8);
	Growth = static_cast<int>(Get32(image, 0xA8));
	std::memcpy(&GrowthPercentage, image + 0xB0, 8);
	Value = static_cast<int>(Get32(image, 0xB8));
	Power = static_cast<int>(Get32(image, 0xBC));
	Color = static_cast<int>(Get32(image, 0xC0));
	// The debris list (+0xC4 .. +0xDB) is made anew by Load.
	Image = FromId<OverlayTypeClass>(Get32(image, 0xE0)); // an id until swizzled
	NumFrames = static_cast<int>(Get32(image, 0xE4));
	NumImages = static_cast<int>(Get32(image, 0xE8));
	NumSlopes = static_cast<int>(Get32(image, 0xEC));
	Unpack_Logic(image, 0xF0, SpreadLogic);
	Unpack_Logic(image, 0x10C, GrowthLogic);
}

#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "overlaytype/overlaytypeclass.h"

#include <cstring>

// gamemd 0x721A50 TiberiumClass::LoadFromINI(CCINIClass *)
bool TiberiumClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	char const * const section = ID; // +0x24
	Spread = ini->ReadInteger(section, "Spread", Spread);                              // +0x9C
	SpreadPercentage = ini->ReadDouble(section, "SpreadPercentage", SpreadPercentage); // +0xA0
	Growth = ini->ReadInteger(section, "Growth", Growth);                              // +0xA8
	GrowthPercentage = ini->ReadDouble(section, "GrowthPercentage", GrowthPercentage); // +0xB0
	Value = ini->ReadInteger(section, "Value", Value);                                 // +0xB8
	Power = ini->ReadInteger(section, "Power", Power);                                 // +0xBC
	Color = ini->ReadColorString(section, "Color", Color);                             // +0xC0; 0x474A90

	// Debris (+0xC4): with a value, a new list of the animations named
	// (strtok over ",", AnimTypeClass::FindOrAllocate, the unknown ones
	// passed over, an empty name ends it); without one, a copy of the list
	// itself; either copy (0x5255F0) is assigned back (0x525060 and the
	// counts). The TypeList's word at +0x18 (+0xDC), copied from the
	// temporary's (never set), stays zero here.
	char name[0x80];
	if (ini->ReadString(section, "Debris", "", name, sizeof(name)) != 0) { // 0x889F64
		DynamicVectorClass<AnimTypeClass *> list(0, nullptr); // 0x525250
		for (char * token = std::strtok(name, ","); token != nullptr && *token != '\0';
			token = std::strtok(nullptr, ",")) {
			AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(token); // 0x428B80
			if (type != nullptr) {
				list.AddItem(type); // 0x5253B0
			}
		}
		Debris = DynamicVectorClass<AnimTypeClass *>(list);
	} else {
		Debris = DynamicVectorClass<AnimTypeClass *>(Debris);
	}

	// The overlay types are read from OverlayTypeClass::Array's items
	// (0xA83D84) unchecked.
	auto const overlay = [](int index) -> OverlayTypeClass * {
		if constexpr (Fixes::Enabled) {
			// FIX TiberiumOverlayBound: the executable reads the image's
			// overlay type past the list's count unchecked (garbage C++
			// cannot reproduce; the default reads past it); this gives
			// null then.
			return index < OverlayTypeClass::Array.Count ? OverlayTypeClass::Array.Items[index] : nullptr;
		}
		return OverlayTypeClass::Array.Items[index]; // unchecked
	};
	// A jump table on Image + 1 (0x721CF8).
	switch (ini->ReadInteger(section, "Image", -1)) {
	case -1:
		return true;
	case 2:
		Image = overlay(27);  // +0xE0 (Items +0x6C)
		NumFrames = 12;       // +0xE4
		NumImages = 12;       // +0xE8
		return true;
	case 3:
		Image = overlay(127); // Items +0x1FC
		break;
	case 4:
		Image = overlay(147); // Items +0x24C
		break;
	default:
		Image = overlay(102); // Items +0x198
		break;
	}
	NumSlopes = 8;            // +0xEC
	NumFrames = 12;
	NumImages = 12;
	return true;
}

// gamemd 0x7236D0 TiberiumClass::Init_After_Load() (?)
void TiberiumClass::Init_After_Load()
{
}

// gamemd 0x722A20 TiberiumClass::FreeSpreadLogic() (?)
void TiberiumClass::FreeSpreadLogic()
{
	FreeLogic(SpreadLogic); // +0xF0
}

// gamemd 0x723510 TiberiumClass::FreeGrowthLogic() (?)
void TiberiumClass::FreeGrowthLogic()
{
	FreeLogic(GrowthLogic); // +0x10C
}

namespace {

// The cell a queue node holds (its first word).
CellStruct NodeCell(PriorityQueueNode const * node)
{
	unsigned const word = static_cast<unsigned>(node->Unknown00);
	return CellStruct{static_cast<short>(word & 0xFFFFu), static_cast<short>(word >> 16)};
}

// The first node of a step: the top taken off by hand (the last node in
// its place, the last slot cleared, the count one less), then the queue's
// own SiftDown (0x5AD870) from the top. The nodes after it are taken by
// the pop the steps inline (PriorityQueueClass::Pop, which differs from
// SiftDown for a NaN key). Null for an empty queue.
PriorityQueueNode * PopFirst(PriorityQueueClass * queue)
{
	if (queue->Count == 0) {
		return nullptr;
	}
	PriorityQueueNode * const top = queue->Nodes[1];
	queue->Nodes[1] = queue->Nodes[queue->Count];
	queue->Nodes[queue->Count] = nullptr;
	--queue->Count;
	queue->SiftDown(1);
	return top;
}

// The number of cells a step handles: 1 + |draw| % m, m = the queue's
// count times the percentage (fild; fmul; _ftol, chopped) held to
// 5..`most`. cdq / xor / sub: the absolute value (the most negative draw
// stays negative, and its remainder with it).
int StepCount(int queued, double percentage, int most)
{
	int limit = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(queued), percentage));
	if (limit < 5) {
		limit = 5;
	} else if (limit > most) {
		limit = most;
	}
	int draw = ScenarioClass::Instance->Random.Random(); // +0x218; 0x65C780
	int const sign = draw >> 31;
	draw = static_cast<int>((static_cast<unsigned>(draw) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
	return draw % limit + 1;
}

} // namespace

// gamemd 0x722440 TiberiumClass::SpreadStep() (?)
void TiberiumClass::SpreadStep()
{
	PriorityQueueClass * queue = SpreadLogic.Queue; // +0xF4
	if (queue == nullptr || queue->Count == 0) {
		return;
	}
	// fcomp against 0x7E3810 (1e-05) with C0 | C3 tested: not above it,
	// or not a number, returns.
	if (!(SpreadPercentage > 1e-05)) { // +0xA0
		return;
	}
	int const spreads = StepCount(queue->Count, SpreadPercentage, 25);
	if (SpreadLogic.Queue->Count > SurfaceDataCount() - 20) {
		RebuildSpreadQueue(); // 0x7228B0
	}
	int spread = 0;
	PriorityQueueNode * node = PopFirst(SpreadLogic.Queue);
	if (spreads <= 0) {
		return;
	}
	while (node != nullptr) {
		CellClass * const cell = MapClass::Instance.GetCellAt(NodeCell(node)); // 0x87F7E8; 0x5657A0
		int open = 0;
		for (int facing = 0; facing < 8; ++facing) {
			// GetNeighbourCell's answer is used unchecked.
			if (cell->GetNeighbourCell(static_cast<FacingType>(facing))->CanTiberiumGerminate(nullptr)) { // 0x481810; 0x4838E0
				++open;
			}
		}
		if (open == 0) {
			SpreadLogic.CellIndexesWithTiberium[ToSurfaceIndex(cell->MapCoords)] = false; // +0xF8; 0x42B1C0
		} else {
			cell->SpreadTiberium(false); // 0x483780
			++spread;
			if (open > 1) {
				// Queued again with key 0 (the insert inlined; a full queue
				// takes no node, but the node slot is used and the byte set
				// all the same).
				PriorityQueueNode * const again = &SpreadLogic.Nodes[SpreadLogic.Count]; // +0xFC, +0xF0
				again->Unknown00 = CellWord(cell->MapCoords); // +0x24
				again->Key = 0.0f;
				++SpreadLogic.Count;
				QueueInsert(SpreadLogic.Queue, again);
				SpreadLogic.CellIndexesWithTiberium[ToSurfaceIndex(cell->MapCoords)] = true;
			}
		}
		if (spread >= spreads) {
			return;
		}
		node = SpreadLogic.Queue->Pop(); // inlined
	}
}

// gamemd 0x722F00 TiberiumClass::GrowthStep() (?)
void TiberiumClass::GrowthStep()
{
	PriorityQueueClass * queue = GrowthLogic.Queue; // +0x110
	if (queue == nullptr || queue->Count == 0) {
		return;
	}
	if (!(GrowthPercentage > 1e-05)) { // +0xB0; 0x7E3810
		return;
	}
	int const grows = StepCount(queue->Count, GrowthPercentage, 50);
	if (GrowthLogic.Queue->Count > SurfaceDataCount() - grows * 2) {
		RebuildGrowthQueue(); // 0x7233A0
	}
	int taken = 0;
	PriorityQueueNode * node = PopFirst(GrowthLogic.Queue);
	if (grows <= 0) {
		return;
	}
	while (node != nullptr) {
		CellStruct const at = NodeCell(node);
		CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
		if (cell->GetContainedTiberiumIndex() == ArrayIndex) { // 0x485010; +0x98
			cell->GrowTiberium(); // 0x483710
			if (cell->OverlayData < 11) { // +0x11E
				PriorityQueueNode * const again = &GrowthLogic.Nodes[GrowthLogic.Count]; // +0x118, +0x10C
				again->Unknown00 = node->Unknown00;
				// idiv 50 first, then cdq / xor / sub on the remainder:
				// the absolute value of the remainder (unlike
				// RegisterForGrowth's remainder of the absolute value);
				// fild, fstp DWORD.
				int const draw = ScenarioClass::Instance->Random.Random(); // +0x218
				int remainder = draw % 50;
				int const sign = remainder >> 31;
				remainder = (remainder ^ sign) - sign;
				again->Key = FPU::Chop_To_Float(static_cast<double>(remainder + Unsorted::CurrentFrame)); // 0xA8ED84
				// The byte is set before the insert here.
				GrowthLogic.CellIndexesWithTiberium[ToSurfaceIndex(at)] = true; // +0x114
				++GrowthLogic.Count;
				QueueInsert(GrowthLogic.Queue, again);
				RegisterForSpread(&at); // 0x722AF0, handed the node's cell
			} else {
				GrowthLogic.CellIndexesWithTiberium[ToSurfaceIndex(at)] = false;
			}
		}
		++taken;
		if (taken >= grows) {
			return;
		}
		node = GrowthLogic.Queue->Pop(); // inlined
	}
}

// gamemd 0x7221B0 TiberiumClass::Spread_All() (?)
void TiberiumClass::Spread_All()
{
	if (!ScenarioClass::Instance->TiberiumGrowthEnabled) { // 0xA8B230, +0x34A6
		return;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xB0F4F8, read again each step
		// The timer's GetTimeLeft inlined.
		if (Array.Items[i]->SpreadLogic.Timer.GetTimeLeft() != 0) { // +0x100
			continue;
		}
		Array.Items[i]->SpreadStep(); // 0x722440
		// Restarted: the frame now and Spread frames. The Clock word gets
		// an uninitialized stack word in the executable; it is left alone
		// here.
		TiberiumClass * const tiberium = Array.Items[i];
		tiberium->SpreadLogic.Timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
		tiberium->SpreadLogic.Timer.TimeLeft = tiberium->Spread; // +0x108; +0x9C
	}
}

// gamemd 0x722C40 TiberiumClass::Growth_All() (?)
void TiberiumClass::Growth_All()
{
	if (!ScenarioClass::Instance->TiberiumGrowthEnabled) { // +0x34A6
		return;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i]->GrowthLogic.Timer.GetTimeLeft() != 0) { // +0x11C
			continue;
		}
		Array.Items[i]->GrowthStep(); // 0x722F00
		// The factor is chosen after the step: 0.3 (0x7E5138) with the
		// TiberiumGrows flag, else 1.0 (0x7E1718); fild Growth; fmul;
		// _ftol.
		double const factor = (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::TiberiumGrows)) != 0
			? 0.3 : 1.0;
		TiberiumClass * const tiberium = Array.Items[i];
		int const frames = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(tiberium->Growth), factor)); // +0xA8
		tiberium->GrowthLogic.Timer.StartTime = Unsorted::CurrentFrame; // +0x11C
		// The Clock word (+0x120) gets an uninitialized stack word; left
		// alone here.
		tiberium->GrowthLogic.Timer.TimeLeft = frames; // +0x124
	}
}

#include <cstdlib>

// gamemd 0x721D10 TiberiumClass::Read_All(CCINIClass *) (?)
bool TiberiumClass::Read_All(INIClass * ini)
{
	char const * const section = "Tiberiums"; // 0x84492C
	int const count = ini->GetKeyCount(section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(section, i); // 0x526CC0
		char name[0x18];
		if (ini->ReadString(section, key, "", name, sizeof(name)) <= 0) { // 0x528A10; 0x889F64
			continue;
		}
		int const index = std::atoi(key); // 0x7C9BFD
		TiberiumClass * tiberium;
		if (index < Array.Count) {
			if constexpr (Fixes::Enabled) {
				// FIX TiberiumNegativeIndex: the executable reads a
				// negative entry before the list's items (garbage C++
				// cannot reproduce; the default reads before them) and
				// loads through it; this passes the entry over.
				if (index < 0) {
					continue;
				}
			}
			tiberium = Array.Items[index]; // 0xB0F4EC, unchecked
		} else {
			tiberium = new TiberiumClass(name); // 0x128 bytes; 0x7216C0
		}
		tiberium->LoadFromINI(ini); // slot 25
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 (Ares 0.5): the kind's heal and damage keys.
			Library::Gamma5::Read_Tiberium(tiberium, ini);
			// LIBRARY Delta3 MinimapColor= (Phobos 0.3).
			Library::Delta3::Read_Ore_Keys(tiberium, ini);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): the kinds this file does not list
		// read their sections from it too.
		Library::Delta6::Read_Unlisted_Tiberiums(ini);
	}
	return true;
}

// gamemd 0x721880 TiberiumClass::~TiberiumClass()
// gamemd 0x723710 TiberiumClass::~TiberiumClass() (deleting)
TiberiumClass::~TiberiumClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Out of the invalid-type notification list first, then Array (each
	// the list's search, slot 4, and DynamicVectorClass::RemoveItem
	// inlined): the reverse of the warhead's order.
	{
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
		AbstractClass * const listener = this;
		int const index = listeners.FindItemIndex(listener);
		if (index != -1 && index < listeners.Count) {
			listeners.RemoveItem(index);
		}
	}
	{
		TiberiumClass * const self = this;
		int const index = Array.FindItemIndex(self); // 0xB0F4E8
		if (index != -1 && index < Array.Count) {
			Array.RemoveItem(index);
		}
	}
	// SpreadLogic's blocks: the node block (+0xFC), the cell bytes (+0xF8),
	// then the queue (+0xF4, its deleting destructor inlined: the slot
	// block, then the queue) without nulling its slots first; each pointer
	// nulled. Quirk kept: the spread count (+0xF0) is left as it is.
	::operator delete(SpreadLogic.Nodes); // +0xFC
	SpreadLogic.Nodes = nullptr;
	::operator delete(SpreadLogic.CellIndexesWithTiberium); // +0xF8
	SpreadLogic.CellIndexesWithTiberium = nullptr;
	if (PriorityQueueClass * const queue = SpreadLogic.Queue; queue != nullptr) { // +0xF4
		delete queue; // 0x5AC340 inlined
	}
	SpreadLogic.Queue = nullptr;
	// GrowthLogic's blocks as FreeGrowthLogic frees them (inlined): the
	// queue's slots nulled and the queue deleted, the node block, the cell
	// bytes, the count zeroed.
	FreeLogic(GrowthLogic); // +0x10C
	// Debris' destructor (+0xC4, inlined), then
	// AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}
