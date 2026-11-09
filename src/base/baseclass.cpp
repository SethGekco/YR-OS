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
