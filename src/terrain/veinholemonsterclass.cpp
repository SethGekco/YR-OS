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
