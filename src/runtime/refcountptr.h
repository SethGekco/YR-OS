#pragma once

// An intrusive reference-counted smart pointer and the shape of what it
// points at. The pseudocode shows the pointee has a vtable, a count at +0x04
// and a release routine in vtable slot 2; the callers are the Internet-game
// (WOL) code at 0x764000-0x768000. Neither the executable's strings nor
// YRpp name these, so both are named by behavior. Converted from gamemd
// 0x65D430 / 0x65D440 / 0x65D460 / 0x65D480 / 0x65D4B0.

// (?) The pointee's base: only what RefCountPtr touches (vtable 0x7F0954,
// ReferenceCounted in the ledger's vtable list).
class RefCounted
{
public:
	// Slot 0, the deleting destructor: nothing but the vtable store.
	virtual ~RefCounted();
	// Slot 1 (?): takes one argument and answers false (0x65D690: xor al,
	// al; ret 4). Every class of the ledger's vtable list derived from it
	// (PlayerProfile and the WorldDominationTour classes) keeps this body.
	// gamemd 0x65D690 RefCounted::Unknown_04(int) (?)
	virtual bool Unknown_04(int argument)
	{
		(void)argument;
		return false;
	}
	// Slot 2: drops one reference; at 0 the object deletes itself (slot 0
	// with 1).
	virtual void Release();

	int RefCount = 0;  // +0x04, incremented directly by the pointer, not through a call
};

// (?) Holds one reference on a RefCounted object. It has a vtable of its own
// in the original (0x7F094C), hence the virtual destructor.
class RefCountPtr
{
public:
	RefCountPtr();
	// Holds `object` (a reference taken unless it is null).
	explicit RefCountPtr(RefCounted * object);
	// Holds what `other` holds (a reference taken unless it is null).
	RefCountPtr(RefCountPtr const & other);
	virtual ~RefCountPtr();

	// Takes a reference on `object`, releases the old one, stores `object`.
	void Assign(RefCounted * object);

	RefCountPtr & operator=(RefCountPtr const &) = delete;

	RefCounted * Pointer;  // +0x04
};
