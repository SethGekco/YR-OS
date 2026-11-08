#pragma once

// Westwood's intrusive doubly linked list (names from YRpp GenericList.h).
// A list owns two sentinel nodes; a node is "in a list" when both links
// are set.

class GenericNode
{
public:
	GenericNode();
	// Slot 0 of the vtable. The original destructor unlinks the node; it is
	// not converted here (MERGE: destructor at its own address).
	virtual ~GenericNode() = default;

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
	virtual ~GenericList() = default; // slot 0

	GenericNode * First() const { return FirstNode.Next(); }
	GenericNode * Last() const { return LastNode.Prev(); }

	GenericNode FirstNode; // +0x04
	GenericNode LastNode;  // +0x10
};
