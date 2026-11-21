#include "runtime/refcountptr.h"

// gamemd 0x65D430 RefCountPtr::RefCountPtr()
// (?) named by behavior, see the header
RefCountPtr::RefCountPtr()
{
	Pointer = nullptr;
}

// gamemd 0x65D460 RefCountPtr::~RefCountPtr()
// (?) named by behavior, see the header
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
