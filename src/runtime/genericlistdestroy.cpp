// GenericNode's and GenericList's destructors (wave 18, lower range).

#include "runtime/genericlist.h"

// gamemd 0x40E390 GenericNode::~GenericNode() (deleting)
// gamemd 0x52AE20 GenericNode::~GenericNode() (deleting)
// (0x52AE20 is a second copy of the same body, called from its own
// vtable users.)
GenericNode::~GenericNode()
{
	// The vtable 0x7E1B0C set; the original tests the node's own address
	// as well.
	if (NextNode != nullptr && PrevNode != nullptr) { // +0x04, +0x08
		PrevNode->NextNode = NextNode;
		NextNode->PrevNode = PrevNode;
		PrevNode = nullptr;
		NextNode = nullptr;
	}
}

// gamemd 0x40E3E0 GenericList::~GenericList() (deleting)
// gamemd 0x5B46E0 GenericList::~GenericList() (deleting)
// (0x5B46E0 is a second copy of the same body.)
GenericList::~GenericList()
{
	// The vtable 0x7E1B04 set; then each node after FirstNode (+0x08) that
	// is in a list is taken out, until LastNode (whose next link is null)
	// follows FirstNode. LastNode's and FirstNode's destructors follow (in
	// line in the executable).
	for (GenericNode * node = FirstNode.NextNode; node != nullptr && node->NextNode != nullptr && node->PrevNode != nullptr;
		node = FirstNode.NextNode) {
		node->PrevNode->NextNode = node->NextNode;
		node->NextNode->PrevNode = node->PrevNode;
		node->PrevNode = nullptr;
		node->NextNode = nullptr;
	}
}
