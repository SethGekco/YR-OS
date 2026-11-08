#include "runtime/genericlist.h"

// gamemd 0x40E320 GenericNode::GenericNode()
GenericNode::GenericNode()
	: NextNode(nullptr)
	, PrevNode(nullptr)
{
}

// gamemd 0x40E340 GenericNode::Link(GenericNode *)
void GenericNode::Link(GenericNode * node)
{
	// Take `node` out of its current list when it is in one (both links
	// set). The original tests the pointer itself as well, then writes
	// through it unconditionally below, so a null `node` is a crash there
	// too.
	if (node != nullptr && node->NextNode != nullptr && node->PrevNode != nullptr) {
		node->PrevNode->NextNode = node->NextNode;
		node->NextNode->PrevNode = node->PrevNode;
		node->PrevNode = nullptr;
		node->NextNode = nullptr;
	}

	node->PrevNode = this;
	node->NextNode = NextNode;
	if (NextNode != nullptr) {
		NextNode->PrevNode = node;
	}
	NextNode = node;
}

// gamemd 0x52ACE0 GenericList::GenericList()
GenericList::GenericList()
{
	// The two sentinels are constructed with null links and then joined;
	// the original has Link() inlined here, including its unlink test,
	// which can never pass on a node that was just constructed.
	FirstNode.Link(&LastNode);
}
