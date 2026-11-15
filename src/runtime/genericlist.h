#pragma once

// Westwood's intrusive doubly linked list (names from YRpp GenericList.h).
// A list owns two sentinel nodes; a node is "in a list" when both links
// are set.

class GenericNode
{
public:
	GenericNode();
	// Slot 0 of the vtable: takes the node out of its list when it is in
	// one (both links set), both links then cleared.
	virtual ~GenericNode();

	// Inserts `node` right after this one, taking it out of any list it is
	// in first.
	void Link(GenericNode * node);

	GenericNode * Next() const { return NextNode; }
	GenericNode * Prev() const { return PrevNode; }

	GenericNode * NextNode; // +0x04
	GenericNode * PrevNode; // +0x08
};

class GenericList
{
public:
	GenericList();
	// Slot 0: takes out every node still in the list, from the front (the
	// nodes are not deleted); then the two sentinels' destructors.
	virtual ~GenericList();

	GenericNode * First() const { return FirstNode.Next(); }
	GenericNode * Last() const { return LastNode.Prev(); }

	GenericNode FirstNode; // +0x04
	GenericNode LastNode;  // +0x10
};
