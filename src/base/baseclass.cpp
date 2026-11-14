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
