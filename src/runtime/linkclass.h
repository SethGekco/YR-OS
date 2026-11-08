#pragma once

// A doubly linked list node that is its own list: every operation walks to
// the head or tail from any member. The base of the UI gadgets (YRpp
// LinkClass.h); converted from gamemd 0x556550-0x556730. Everything but
// the constructors is virtual, and the operations call each other through
// the vtable, so a derived class may redefine the walk.
class LinkClass
{
public:
	LinkClass() : Next(nullptr), Prev(nullptr) {}

	// Starts unlinked, then links itself right after `other`.
	LinkClass(LinkClass & other);

	// Leaves the list (Remove with the result dropped).
	virtual ~LinkClass();

	// Slots 1 and 2; the seeded Ghidra pass gave them pseudocode.
	// gamemd 0x556620 LinkClass::GetNext()
	virtual LinkClass * GetNext() const { return Next; }
	// gamemd 0x556630 LinkClass::GetPrev()
	virtual LinkClass * GetPrev() const { return Prev; }

	// Leaves its list (Remove) and links itself after `other` (Add), both
	// through the vtable; assigning a node to itself does nothing.
	LinkClass & operator=(LinkClass & other);

	// Leaves its list, then links itself right after `other`; returns the
	// head of that list.
	virtual LinkClass * Add(LinkClass & other);

	// Leaves its list, then becomes the last node of `other`'s list;
	// returns that list's head.
	virtual LinkClass * AddTail(LinkClass & other);

	// Leaves its list, then becomes the first node of `other`'s list;
	// returns itself.
	virtual LinkClass * AddHead(LinkClass & other);

	// The first / last node of this node's list. YRpp declares a LinkClass
	// argument; the executable takes none (plain `ret`).
	virtual LinkClass * HeadOfList();
	virtual LinkClass * TailOfList();

	// Forgets both links without telling the neighbours.
	virtual void Zap();

	// Unlinks this node and returns the head of the list it left (null
	// when it was alone).
	virtual LinkClass * Remove();

	LinkClass * Next;  // +0x04
	LinkClass * Prev;  // +0x08
};
