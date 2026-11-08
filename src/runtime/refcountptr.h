#pragma once

// An intrusive reference-counted smart pointer and the shape of what it
// points at. The pseudocode shows the pointee has a vtable, a count at +0x04
// and a release routine in vtable slot 2; the callers are the Internet-game
// (WOL) code at 0x764000-0x768000. Neither the executable's strings nor
// YRpp name these, so both are named by behavior. Converted from gamemd
// 0x65D430 / 0x65D460 / 0x65D480.

// (?) The pointee's base: only what RefCountPtr touches.
class RefCounted
{
public:
	virtual ~RefCounted() = default;     // slot 0 (assumed to be the destructor)
	virtual void Unknown_04() = 0;        // slot 1, never called here
	virtual void Release() = 0;           // slot 2: drops one reference

	int RefCount = 0;  // +0x04, incremented directly by the pointer, not through a call
};

// (?) Holds one reference on a RefCounted object. It has a vtable of its own
// in the original (0x7F094C), hence the virtual destructor.
class RefCountPtr
{
public:
	RefCountPtr();
	virtual ~RefCountPtr();

	// Takes a reference on `object`, releases the old one, stores `object`.
	void Assign(RefCounted * object);

	RefCountPtr(RefCountPtr const &) = delete;
	RefCountPtr & operator=(RefCountPtr const &) = delete;

	RefCounted * Pointer;  // +0x04
};
