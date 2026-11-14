#include "base/baseclass.h"

#include "runtime/crc.h"

// gamemd 0x42F180 BaseClass::ComputeCRC(CRCEngine &) const
void BaseClass::ComputeCRC(CRCEngine & crc) const
{
	crc(BaseNodes.Count);
	// The count is read again on every pass, the items through the
	// vector each time.
	for (int i = 0; i < BaseNodes.Count; ++i) {
		crc(BaseNodes.Items[i].BuildingTypeIndex);
		crc(BaseNodes.Items[i].MapCoords.X);
		crc(BaseNodes.Items[i].MapCoords.Y);
	}
}

// gamemd 0x42F380 BaseClass::FailedToPlaceNode(BaseNodeClass*)
int BaseClass::FailedToPlaceNode(BaseNodeClass * node)
{
	if (node == nullptr) {
		return 0;
	}
	return ++node->Attempts;
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"

// gamemd 0x42F260 BaseClass::MarkNodePlaced(BuildingClass *) (?)
void BaseClass::MarkNodePlaced(BuildingClass * building)
{
	BaseNodeClass * found = nullptr;
	if (building->Owner == Owner) { // +0x21C, +0x74
		for (int i = 0; i < BaseNodes.Count; ++i) {
			BaseNodeClass * const node = &BaseNodes.Items[i];
			if (building->Type->ArrayIndex == node->BuildingTypeIndex) { // +0x520, +0xDF8
				CellStruct where;
				CellStruct const * const at = building->GetMapCoords(&where); // slot 110
				if (at->X == node->MapCoords.X && at->Y == node->MapCoords.Y) {
					found = node;
					break;
				}
			}
		}
	}
	if (found == nullptr) {
		if (building->Type->UndeploysInto == nullptr) { // +0x408
			return;
		}
		for (int i = 0; i < BaseNodes.Count; ++i) {
			BaseNodeClass * const node = &BaseNodes.Items[i];
			if (node->BuildingTypeIndex == building->Type->ArrayIndex && !node->Placed) {
				found = node;
				break;
			}
		}
		if (found == nullptr) {
			return;
		}
	}
	found->Placed = true; // +0x08
	found->Attempts = 0;  // +0x0C
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BaseNodeClass: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x42FB50 VectorClass<BaseNodeClass>::~VectorClass() (deleting)
// gamemd 0x42F970 DynamicVectorClass<BaseNodeClass>::~DynamicVectorClass() (deleting)
template VectorClass<BaseNodeClass>::~VectorClass();
// gamemd 0x42FAB0 VectorClass<BaseNodeClass>::Clear()
template void VectorClass<BaseNodeClass>::Clear();
// gamemd 0x42F3A0 DynamicVectorClass<BaseNodeClass>::Clear()
template void DynamicVectorClass<BaseNodeClass>::Clear();
// gamemd 0x42FB30 VectorClass<BaseNodeClass>::GetItemIndex(BaseNodeClass const *) const
// gamemd 0x42F3D0 VectorClass<BaseNodeClass>::GetItemIndex(BaseNodeClass const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BaseNodeClass>::GetItemIndex(BaseNodeClass const *) const;
// gamemd 0x42F3F0 VectorClass<BaseNodeClass>::GetItem(int) const
template BaseNodeClass VectorClass<BaseNodeClass>::GetItem(int) const;
// The five below (vectors.tsv: "differs"; read in the disassembly, wave
// 15b) are the template bodies over the 16-byte node: equality is
// BaseNodeClass's operator== (type and cell, the words at +0x00, +0x04 and
// +0x06), SetCapacity copies whole nodes (four dwords each).
// gamemd 0x42F490 VectorClass<BaseNodeClass>::operator==(VectorClass<BaseNodeClass> const &) const
template bool VectorClass<BaseNodeClass>::operator==(VectorClass<BaseNodeClass> const &) const;
// gamemd 0x42F9C0 VectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *)
template bool VectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *);
// gamemd 0x42F4F0 DynamicVectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *)
template bool DynamicVectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *);
// gamemd 0x42FAE0 VectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const
template int VectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const;
// gamemd 0x42F5E0 DynamicVectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const
template int DynamicVectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const;
