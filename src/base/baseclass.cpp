#include "base/baseclass.h"

// gamemd 0x42F380 BaseClass::FailedToPlaceNode(BaseNodeClass*)
int BaseClass::FailedToPlaceNode(BaseNodeClass * node)
{
	if (node == nullptr) {
		return 0;
	}
	return ++node->Attempts;
}
