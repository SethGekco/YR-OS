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
