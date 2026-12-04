#include "runtime/refcountptr.h"

// gamemd 0x65D430 RefCountPtr::RefCountPtr()
// (?) named by behavior, see the header
RefCountPtr::RefCountPtr()
{
	Pointer = nullptr;
}

// gamemd 0x65D440 RefCountPtr::RefCountPtr(RefCounted *) (?)
// The count (+0x04) is stepped directly, not through a call.
RefCountPtr::RefCountPtr(RefCounted * object)
{
	Pointer = object;
	if (object != nullptr) {
		++object->RefCount; // +0x04
	}
}

// gamemd 0x65D4B0 RefCountPtr::RefCountPtr(RefCountPtr const &) (?)
RefCountPtr::RefCountPtr(RefCountPtr const & other)
{
	Pointer = other.Pointer; // +0x04
	if (Pointer != nullptr) {
		++Pointer->RefCount; // +0x04
	}
}

// gamemd 0x65D460 RefCountPtr::~RefCountPtr()
// gamemd 0x65D4D0 RefCountPtr::~RefCountPtr() (deleting)
// (?) named by behavior, see the header. The deleting one (slot 0 of the
// vtable 0x7F094C) has the body in line, then frees the object with bit 0
// (operator delete 0x7C8B3D).
RefCountPtr::~RefCountPtr()
{
	RefCounted * object = Pointer;
	if (object != nullptr) {
		// Cleared before the call, so Release() cannot see a live pointer.
		Pointer = nullptr;
		object->Release();
	}
}

// gamemd 0x65D480 RefCountPtr::Assign(RefCounted * object)
// (?) named by behavior, see the header
void RefCountPtr::Assign(RefCounted * object)
{
	if (object != Pointer) {
		if (object != nullptr) {
			object->RefCount += 1;
		}
		RefCounted * old = Pointer;
		if (old != nullptr) {
			Pointer = nullptr;
			old->Release();
		}
		Pointer = object;
	}
}

// gamemd 0x65D660 RefCounted::~RefCounted() (?)
// gamemd 0x65D6A0 RefCounted::~RefCounted() (deleting)
RefCounted::~RefCounted()
{
	// Only the store of the vtable (0x7F0954), which the compiler makes.
}

// gamemd 0x65D670 RefCounted::Release() (?)
void RefCounted::Release()
{
	RefCount -= 1; // +0x04
	// The executable also tests `this` against null before the call.
	if (RefCount == 0) {
		delete this; // slot 0 with 1 (0x65D6A0 for the base: operator delete 0x7C8B3D)
	}
}
