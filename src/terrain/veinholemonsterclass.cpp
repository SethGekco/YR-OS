#include "terrain/veinholemonsterclass.h"

#include "types/technotypeclass.h"

DynamicVectorClass<VeinholeMonsterClass *> VeinholeMonsterClass::Array;
VeinholeMonsterClass **& VeinholeMonsterClass::ArrayItems = VeinholeMonsterClass::Array.Items;
int & VeinholeMonsterClass::ArrayCount = VeinholeMonsterClass::Array.Count;

// gamemd 0x74CD60 VeinholeMonsterClass::GetVeinholeMonsterFrom(CellStruct*)
VeinholeMonsterClass * VeinholeMonsterClass::GetVeinholeMonsterFrom(CellStruct const * cell)
{
	// Scanned from the last entry down; the entries are dereferenced
	// without a null check, as in the original.
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = ArrayItems[i];
		if (monster->Position.X == cell->X && monster->Position.Y == cell->Y) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}

// gamemd 0x74F2D0 VeinholeMonsterClass::GetClassID(ClassID *) const
long VeinholeMonsterClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5192D06A, 0x11D2C632, 0x60000BB9, 0xED09C808.
	*id = ClassID{0x5192D06A, 0xC632, 0x11D2, {0xB9, 0x0B, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "terraintype/terraintypeclass.h"

#include <new>

unsigned char * VeinholeMonsterClass::SharedVeinMap = nullptr;

// gamemd 0x74EF00 VeinholeMonsterClass::GetTerrainType()
ObjectTypeClass * VeinholeMonsterClass::GetType() const
{
	return RulesClass::Instance->VeinholeTypeClass;
}

// gamemd 0x74CDB0 VeinholeMonsterClass::GetVeinholeMonsterAt(CellStruct*)
VeinholeMonsterClass * VeinholeMonsterClass::GetVeinholeMonsterAt(CellStruct const * cell)
{
	for (int i = ArrayCount - 1; i >= 0; --i) {
		// The index is worked out anew for every monster, as the original
		// does.
		int const index = ToSurfaceIndex(*cell);
		if (ArrayItems[i]->CellIndexesWithVeins[index] != 0) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}

// gamemd 0x74D670 VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct&)
bool VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct const & cell)
{
	if (Unsorted::ScenarioInit >= 1) {
		return true;
	}
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass const * const monster = ArrayItems[i];
		int dx = cell.X - monster->Position.X;
		if (dx < 0) {
			dx = -dx;
		}
		if (dx < 3) {
			int dy = cell.Y - monster->Position.Y;
			if (dy < 0) {
				dy = -dy;
			}
			if (dy < 3) {
				return false;
			}
		}
	}
	char const level = MapClass::Instance.GetCellAt(cell)->Level;
	if (level < 1) {
		return false;
	}
	for (int dy = -1; dy < 2; ++dy) {
		for (int dx = -1; dx < 2; ++dx) {
			// 16-bit sums, as the original's.
			CellStruct const where{static_cast<short>(cell.X + static_cast<short>(dx)),
				static_cast<short>(cell.Y + static_cast<short>(dy))};
			CellClass const * const near = MapClass::Instance.GetCellAt(where);
			if (near->SlopeIndex != 0 || near->Land != LandType::Clear || near->Level != level) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x74E100 VeinholeMonsterClass::ClearVeinGrowthData()
void VeinholeMonsterClass::ClearVeinGrowthData()
{
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = ArrayItems[i];
		if (PriorityQueueClass * const queue = monster->Queue) {
			// The heap is emptied (slots 0 to Count) before it goes.
			for (int n = 0; n <= queue->Count; ++n) {
				queue->Nodes[n] = nullptr;
			}
			queue->Count = 0;
			::operator delete(queue->Nodes);
			::operator delete(queue);
			monster->Queue = nullptr;
		}
		if (monster->Nodes != nullptr) {
			::operator delete(monster->Nodes);
			monster->Nodes = nullptr;
		}
		if (monster->CellIndexesWithVeins != nullptr) {
			::operator delete(monster->CellIndexesWithVeins);
			monster->CellIndexesWithVeins = nullptr;
		}
		monster->NextFreeNodeIndex = 0;
	}
	if (SharedVeinMap != nullptr) {
		::operator delete(SharedVeinMap);
		SharedVeinMap = nullptr;
	}
}

// gamemd 0x74E880 VeinholeMonsterClass::DeleteVeinholeGrowthData()
void VeinholeMonsterClass::DeleteVeinholeGrowthData()
{
	if (SharedVeinMap != nullptr) {
		::operator delete(SharedVeinMap);
		SharedVeinMap = nullptr;
	}
}

#include "runtime/priorityqueue.h"

#include "isotiletype/isometrictiletypeclass.h"
#include "target/targetindex.h"

#include <cstdint>
#include <cstring>

// gamemd 0x74C5B0 VeinholeMonsterClass::VeinholeMonsterClass(CellStruct*)
VeinholeMonsterClass::VeinholeMonsterClass(CellStruct const * cell)
{
	// ObjectClass::ObjectClass() (0x5F3900) has run.
	NextFreeNodeIndex = 0;                                     // +0xAC
	Queue = nullptr;                                           // +0xB0
	Nodes = nullptr;                                           // +0xB4
	VeinTimer.StartTime = Unsorted::CurrentFrame;              // +0xB8
	VeinTimer.TimeLeft = RulesClass::Instance->VeinholeGrowthRate; // +0xC0; rules +0xE0
	CellIndexesWithVeins = nullptr;                            // +0xC4
	CurrentState = 0;                                          // +0xC8
	NextState = 0;                                             // +0xCC
	MonsterFrameIdx = 0;                                       // +0xD0
	IsAnimationUpToDate = false;                               // +0xD4
	UpdateAnimationFrameTimer.StartTime = Unsorted::CurrentFrame; // +0xD8
	UpdateAnimationFrameTimer.TimeLeft = 0;                    // +0xE0
	AnimationUpdatePeriod = 0;                                 // +0xE4
	MonsterFrameIdxChange = 1;                                 // +0xE8
	UpdateStateTimer.StartTime = Unsorted::CurrentFrame;       // +0xEC
	UpdateStateTimer.TimeLeft = 0;                             // +0xF4
	Position = *cell;                                          // +0xF8
	MonsterFrameToDraw = 0;                                    // +0xFC
	IsDead = false;                                            // +0x100
	DontPuffGas = false;                                       // +0x101
	VeinCount = 0;                                             // +0x104
	Create_ID(); // 0x410230
	if (!IsCellEligibleForVeinHole(*cell)) { // 0x74D670
		return;
	}
	// DynamicVectorClass::AddItem inlined on the vector at 0xB1D290.
	Array.AddItem(this);
	if (Unsorted::ScenarioInit == 0) {
		// The crater: the table at 0x845F48, rows by Y, columns by X.
		static unsigned char const Slopes[3][3] = {
			{0x0B, 0x04, 0x0C},
			{0x03, 0x00, 0x01},
			{0x0A, 0x02, 0x09},
		};
		for (int dy = -1; dy < 2; ++dy) {
			for (int dx = -1; dx < 2; ++dx) {
				CellStruct const at{static_cast<short>(cell->X + dx), static_cast<short>(cell->Y + dy)};
				CellClass * const around = MapClass::Instance.GetCellAt(at); // 0x5657A0
				unsigned char const slope = Slopes[dy + 1][dx + 1];
				around->SlopeIndex = slope; // +0x11C
				if (slope == 0) {
					around->IsoTileTypeIndex = 0; // +0x38
				} else {
					around->IsoTileTypeIndex = (slope - 1) + IsometricTileTypeClass::RampBase; // 0xABC1D8
				}
				around->Height = 0;                                        // +0x11A
				around->Level = static_cast<char>(around->Level - 1);      // +0x11B
			}
		}
	}
	UpdateAnimationFrameTimer.StartTime = Unsorted::CurrentFrame; // +0xD8
	AnimationUpdatePeriod = 4;                                    // +0xE4
	// (+0xDC, the timer's clock word, takes an uninitialized stack word
	// in the original; left alone here.)
	UpdateAnimationFrameTimer.TimeLeft = 4;                       // +0xE0
	MonsterFrameIdxChange = 0;                                    // +0xE8
	MonsterFrameIdx = -1;                                         // +0xD0
	int const growth = RulesClass::Instance->MaxVeinholeGrowth; // rules +0xDC
	// The game's operator new answers null when it cannot serve a size
	// (a negative count is a huge one); so does this.
	Nodes = growth >= 0
		? static_cast<PriorityQueueNode *>(::operator new(static_cast<std::size_t>(growth) * sizeof(PriorityQueueNode), std::nothrow))
		: nullptr;
	PriorityQueueClass * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass), std::nothrow));
	if (queue != nullptr) {
		// The heap's constructor, inlined: 1-based, so one pointer more
		// than the capacity, all null.
		queue->Count = 0;
		queue->Capacity = growth;
		queue->Nodes = growth >= 0
			? static_cast<PriorityQueueNode **>(::operator new((static_cast<std::size_t>(growth) + 1) * sizeof(PriorityQueueNode *), std::nothrow))
			: nullptr;
		queue->LMost = nullptr;
		queue->RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0}); // -1: every address is lower
		// (The original writes the nulls without testing the block.)
		if (queue->Nodes != nullptr) {
			for (int i = 0; i <= queue->Capacity; ++i) {
				queue->Nodes[i] = nullptr;
			}
		}
	}
	Queue = queue;
	// The heap's Clear, inlined: entries 0 .. Count are nulled and the
	// count reset. (The original does this through a null heap as well;
	// nothing is written here then.)
	if (queue != nullptr) {
		if (queue->Nodes != nullptr) {
			for (int i = 0; i <= queue->Count; ++i) {
				queue->Nodes[i] = nullptr;
			}
		}
		queue->Count = 0;
	}
	// The two byte maps are raw heap blocks in the original (the growth
	// code fills them before it reads them); zeroed here.
	if (SharedVeinMap == nullptr) { // 0xB1D2F0
		std::size_t const size = static_cast<std::size_t>(SurfaceDataCount()); // 0x42B1F0
		SharedVeinMap = static_cast<unsigned char *>(::operator new(size, std::nothrow));
		if (SharedVeinMap != nullptr) {
			std::memset(SharedVeinMap, 0, size);
		}
	}
	{
		std::size_t const size = static_cast<std::size_t>(SurfaceDataCount());
		CellIndexesWithVeins = static_cast<unsigned char *>(::operator new(size, std::nothrow));
		if (CellIndexesWithVeins != nullptr) {
			std::memset(CellIndexesWithVeins, 0, size);
		}
	}
	CoordStruct coords{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
	coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
	// ObjectClass's body, called directly (0x5F4EC0).
	ObjectClass::Unlimbo(coords, DirType::North);
	// The type is not checked for null, as in the original.
	Health = RulesClass::Instance->VeinholeTypeClass->Strength; // +0x6C; rules +0xFF4; type +0xA0
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table
	// that cannot grow leaves the monster out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
}

// gamemd 0x74D760 VeinholeMonsterClass::DeleteAll()
void VeinholeMonsterClass::DeleteAll()
{
	// Each monster goes through its own slot 8. (The class's destructor
	// is not converted yet: the compiler's runs here, which leaves Array
	// alone, as the count read once at the start assumes.)
	for (int i = Array.Count - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = Array.Items[i];
		if (monster != nullptr) {
			delete monster;
		}
	}
	// DynamicVectorClass::Clear inlined.
	Array.Count = 0;
	if (Array.Items != nullptr && Array.IsAllocated) {
		::operator delete(Array.Items);
		Array.Items = nullptr;
	}
	Array.IsAllocated = false;
	Array.Capacity = 0;
}

// gamemd 0x74EA30 VeinholeMonsterClass::DestroyAll()
void VeinholeMonsterClass::DestroyAll()
{
	// The items pointer is fetched again after every deletion; the count
	// only once.
	for (int i = Array.Count - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = Array.Items[i];
		if (monster != nullptr && monster->IsDead && monster->Queue->Count == 0) {
			delete monster;
		}
	}
}

// gamemd 0x74CDF0 VeinholeMonsterClass::UpdateAllVeinholes()
void VeinholeMonsterClass::UpdateAllVeinholes()
{
	for (int i = Array.Count - 1; i >= 0; --i) {
		Array.Items[i]->Update();
	}
	// DestroyAll's loop, inlined (with the count as it is now).
	for (int i = Array.Count - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = Array.Items[i];
		if (monster != nullptr && monster->IsDead && monster->Queue->Count == 0) {
			delete monster;
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VeinholeMonsterClass *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x74F650 VectorClass<VeinholeMonsterClass *>::~VectorClass() (deleting)
// gamemd 0x74F6A0 DynamicVectorClass<VeinholeMonsterClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VeinholeMonsterClass *>::~VectorClass();
// gamemd 0x74F3C0 VectorClass<VeinholeMonsterClass *>::operator==(VectorClass<VeinholeMonsterClass *> const &) const
template bool VectorClass<VeinholeMonsterClass *>::operator==(VectorClass<VeinholeMonsterClass *> const &) const;
// gamemd 0x74F400 VectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *)
template bool VectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *);
// gamemd 0x74F540 DynamicVectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *)
template bool DynamicVectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *);
// gamemd 0x74F4B0 VectorClass<VeinholeMonsterClass *>::Clear()
template void VectorClass<VeinholeMonsterClass *>::Clear();
// gamemd 0x74F360 DynamicVectorClass<VeinholeMonsterClass *>::Clear()
template void DynamicVectorClass<VeinholeMonsterClass *>::Clear();
// gamemd 0x74F4E0 VectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const
template int VectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const;
// gamemd 0x74F5F0 DynamicVectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const
template int DynamicVectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const;
// gamemd 0x74F520 VectorClass<VeinholeMonsterClass *>::GetItemIndex(VeinholeMonsterClass * const *) const
// gamemd 0x74F390 VectorClass<VeinholeMonsterClass *>::GetItemIndex(VeinholeMonsterClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VeinholeMonsterClass *>::GetItemIndex(VeinholeMonsterClass * const *) const;
// gamemd 0x74F3B0 VectorClass<VeinholeMonsterClass *>::GetItem(int) const
template VeinholeMonsterClass * VectorClass<VeinholeMonsterClass *>::GetItem(int) const;

// gamemd 0x74EEE0 VeinholeMonsterClass::Save(IStream*, BOOL)
long VeinholeMonsterClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x74D5D0 VeinholeMonsterClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState VeinholeMonsterClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	DamageState const result = ObjectClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse);
	if (result == DamageState::Unaffected) {
		return result;
	}
	if (result == DamageState::NowDead) {
		NextState = 3; // +0xCC
		AbstractClass::AnnounceExpiredPointer(this, false);
		return result;
	}
	if (result == DamageState::PostMortem) {
		return DamageState::PostMortem;
	}
	// Hurt: state 2 next, held for 120 frames. (The timer's clock word,
	// +0xF0, takes an uninitialized stack word in the original; it is left
	// alone.)
	NextState = 2;
	UpdateStateTimer.StartTime = Unsorted::CurrentFrame; // +0xEC
	UpdateStateTimer.TimeLeft = 0x78;                    // +0xF4
	return result;
}

#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x74E6B0 VeinholeMonsterClass::RecalculateSpread()
void VeinholeMonsterClass::RecalculateSpread()
{
	PriorityQueueClass * const queue = Queue; // +0xB0 (not checked for null)
	NextFreeNodeIndex = 0; // +0xAC
	// The heap's Clear, inlined.
	for (int i = 0; i <= queue->Count; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Count = 0;
	VeinCount = 0; // +0x104
	MapClass::Instance.CellIteratorReset(); // 0x578350
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr; // 0x578290
		cell = MapClass::Instance.CellIteratorNext()) {
		if (cell->OverlayTypeIndex != 0x7E || cell->OverlayData < 0x30) { // +0x44, +0x11E
			continue;
		}
		int const index = ToSurfaceIndex(cell->MapCoords); // +0x24; 0x42B1C0
		if (index < 0 || index >= SurfaceDataCount() || CellIndexesWithVeins[index] == 0 // 0x42B1F0; +0xC4
			|| NextFreeNodeIndex >= RulesClass::Instance->MaxVeinholeGrowth) { // rules +0xDC
			continue;
		}
		PriorityQueueNode * const node = &Nodes[NextFreeNodeIndex]; // +0xB4
		// The node's first word is the cell (X in the low half).
		node->Unknown00 = static_cast<int>(static_cast<unsigned short>(cell->MapCoords.X)
			| (static_cast<unsigned>(static_cast<unsigned short>(cell->MapCoords.Y)) << 16));
		double const dy = static_cast<double>(static_cast<int>(cell->MapCoords.Y) - static_cast<int>(Position.Y)); // +0xFA
		double const dx = static_cast<double>(static_cast<int>(cell->MapCoords.X) - static_cast<int>(Position.X)); // +0xF8
		int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(dy, dy), FPU::Chop_Multiply(dx, dx)))); // 0x4CAC40
		node->Key = static_cast<float>(1000 - distance);
		++NextFreeNodeIndex;
		// The heap's insert, inlined: 1-based, unsigned positions, the
		// smaller key nearer the top; a heap at its capacity takes no
		// more.
		unsigned position = static_cast<unsigned>(queue->Count) + 1;
		if (position < static_cast<unsigned>(queue->Capacity)) {
			while (position > 1) {
				unsigned const parent = position >> 1;
				if (queue->Nodes[parent]->Key <= node->Key) {
					break;
				}
				queue->Nodes[position] = queue->Nodes[parent];
				position = parent;
			}
			queue->Nodes[position] = node;
			++queue->Count;
			// Addresses compared unsigned: the highest and the lowest
			// node handed in so far.
			if (reinterpret_cast<std::uintptr_t>(queue->LMost) < reinterpret_cast<std::uintptr_t>(node)) {
				queue->LMost = node;
			}
			if (reinterpret_cast<std::uintptr_t>(node) < reinterpret_cast<std::uintptr_t>(queue->RMost)) {
				queue->RMost = node;
			}
		}
		++VeinCount;
	}
}
